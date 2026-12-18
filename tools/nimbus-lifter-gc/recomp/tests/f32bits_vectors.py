# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Bit-exact P9 conversion checks against the separately compiled owned prelude.

Shard [start,end) over the full 32-bit input domain. Every shard runs all four
rounding modes with DAZ/FTZ off and on (x86 test host). Arbitrary double stores
also cover every exponent, both signs and fraction boundary/bit patterns.
The candidate is printed from the same typed expressions used by the pass.
"""
from recomp.workspace import SOURCE_ROOT
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

from recomp.backend.cprint import expression
from recomp.ir.ops import Type, Value
from recomp.passes.f32bits import load_bits, store_bits


DRIVER = r'''
#include "nimbus_prelude.h"
#include <fenv.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#if defined(__x86_64__)
#include <xmmintrin.h>
#endif
f64 ref_load(u32); f64 opt_load(u32);
u32 ref_store(f64); u32 opt_store(f64);
static void store_check(u64 bits) {
    f64 value=nimbus_f64_from_bits(bits);
    u32 a=ref_store(value), b=opt_store(value);
    if(a!=b) { fprintf(stderr,"store %016" PRIx64 " %08x %08x\n",bits,a,b);exit(1); }
}
int main(int argc,char **argv) {
    if(argc!=3)return 2;
    u64 first=strtoull(argv[1],0,0), end=strtoull(argv[2],0,0);
    if(first>=end || end>0x100000000ull)return 2;
    const int rounding[]={FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO};
    fenv_t saved; fegetenv(&saved);
    for(unsigned mode=0;mode<8;++mode) {
        if(fesetround(rounding[mode&3]))return 3;
#if defined(__x86_64__)
        unsigned csr=_mm_getcsr(); csr=(mode&4)?(csr|0x8040u):(csr&~0x8040u);_mm_setcsr(csr);
        const unsigned control=csr&0xffc0u;
#endif
        feclearexcept(FE_ALL_EXCEPT);
        for(u64 word=first;word<end;++word) {
            f64 a=ref_load((u32)word), b=opt_load((u32)word);
            if(nimbus_f64_bits(a)!=nimbus_f64_bits(b)) {
                fprintf(stderr,"load mode%u %08x %016" PRIx64 " %016" PRIx64 "\n",
                        mode,(u32)word,nimbus_f64_bits(a),nimbus_f64_bits(b));return 1;
            }
            if(ref_store(a)!=opt_store(a)) { fprintf(stderr,"round-trip %08x\n",(u32)word);return 1; }
        }
        for(unsigned sign=0;sign<2;++sign)
          for(unsigned exponent=0;exponent<2048;++exponent)
           for(unsigned bit=0;bit<52;++bit) {
            u64 base=((u64)sign<<63)|((u64)exponent<<52);
            store_check(base);store_check(base|0xfffffffffffffull);
            store_check(base|((1ull<<bit)-1));store_check(base|(1ull<<bit));
            store_check(base|((1ull<<bit)+1));
           }
        /* Match production E1: host control is observable, sticky host
           exception flags are not. The unchanged reference can set them. */
        if(fegetround()!=rounding[mode&3])return 1;
#if defined(__x86_64__)
        if((_mm_getcsr()&0xffc0u)!=control)return 1;
#endif
    }
    fesetenv(&saved);
    printf("{\"pass\":true,\"start\":%" PRIu64 ",\"end\":%" PRIu64
           ",\"modes\":8,\"words_per_mode\":%" PRIu64 ",\"structured_stores_per_mode\":1064960}\n",
           first,end,end-first);
    return 0;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--start', type=lambda value: int(value, 0), default=0)
    parser.add_argument('--end', type=lambda value: int(value, 0), default=1 << 20)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if not 0 <= args.start < args.end <= 1 << 32:
        parser.error('range must be a nonempty subset of [0,2^32)')
    args.out.mkdir(parents=True, exist_ok=False)
    runtime = SOURCE_ROOT / 'runtime/nimbus-cpu-r2/include'
    candidate = ('#include "nimbus_prelude.h"\n'
                 'f64 opt_load(u32 v0) { return ' + expression(load_bits(Value(0, Type.U32))) + '; }\n'
                 'u32 opt_store(f64 v0) { return ' + expression(store_bits(Value(0, Type.F64))) + '; }\n')
    reference = ('#include "nimbus_prelude.h"\n'
                 'f64 ref_load(u32 x) { return nimbus_f64_from_f32_bits(x); }\n'
                 'u32 ref_store(f64 x) { return nimbus_f32_bits_from_f64(x); }\n')
    for name, text in [('candidate.c', candidate), ('reference.c', reference), ('driver.c', DRIVER)]:
        (args.out / name).write_text(text)
    binary = args.out / 'vectors'
    command = ['clang-20', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
               '-ffp-contract=off', '-fno-fast-math', '-fno-lto', '-I' + str(runtime),
               *(['-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.sanitize else []),
               *(str(args.out / name) for name in ('candidate.c', 'reference.c', 'driver.c')),
               '-lm', '-o', str(binary)]
    subprocess.run(command, check=True)
    run = [str(binary), str(args.start), str(args.end)]
    result = subprocess.run(run, capture_output=True, text=True)
    (args.out / 'run.log').write_text(result.stdout + result.stderr)
    if result.returncode:
        raise RuntimeError('conversion vectors failed: ' + result.stderr)
    report = json.loads(result.stdout)
    report.update(compile_command=command, run_command=run, sanitizer=args.sanitize,
                  binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),
                  source_sha256={name: hashlib.sha256((args.out / name).read_bytes()).hexdigest()
                                 for name in ('candidate.c', 'reference.c', 'driver.c')},
                  prelude_sha256=hashlib.sha256((runtime / 'nimbus_prelude.h').read_bytes()).hexdigest(),
                  host_fp_control='rounding and MXCSR mask 0xFFC0, matching production E1',
                  host_fp_sticky_flags='outside production E1 comparison; reference-only probe also sets flags',
                  full_domain=args.start == 0 and args.end == 1 << 32)
    (args.out / 'result.json').write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()

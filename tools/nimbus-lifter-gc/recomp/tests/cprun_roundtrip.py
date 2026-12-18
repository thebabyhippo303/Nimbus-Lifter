# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""P10 actual store(load(word)) == word check, independent of P9 equivalence.

Default range is the entire U32 domain, in all four rounding modes and both
DAZ/FTZ settings on x86. Separate translation units and no LTO keep the owned
runtime conversions in the tested path. Run only via capped remote rrun.
"""
from recomp.workspace import SOURCE_ROOT
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

DRIVER = r'''
#include "nimbus_prelude.h"
#include <fenv.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#if defined(__x86_64__)
#include <xmmintrin.h>
#endif
f64 tested_load(u32);
u32 tested_store(f64);
int main(int argc, char **argv) {
    if(argc!=3)return 2;
    u64 first=strtoull(argv[1],0,0), end=strtoull(argv[2],0,0);
    if(first>=end || end>0x100000000ull)return 2;
    const int modes[]={FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO};
    fenv_t saved; fegetenv(&saved);
    for(unsigned mode=0;mode<8;++mode) {
        if(fesetround(modes[mode&3]))return 3;
#if defined(__x86_64__)
        unsigned csr=_mm_getcsr();
        csr=(mode&4)?csr|0x8040u:csr&~0x8040u; _mm_setcsr(csr);
#endif
        for(u64 word=first;word<end;++word) {
            u32 actual=tested_store(tested_load((u32)word));
            if(actual!=(u32)word) {
                fprintf(stderr,"mode=%u input=%08x roundtrip=%08x\n", mode,(u32)word,actual);
                return 1;
            }
        }
        if(fegetround()!=modes[mode&3])return 1;
#if defined(__x86_64__)
        if((_mm_getcsr()&0xffc0u)!=(csr&0xffc0u))return 1;
#endif
    }
    fesetenv(&saved);
    printf("{\"pass\":true,\"start\":%" PRIu64 ",\"end\":%" PRIu64
           ",\"modes\":8,\"words_per_mode\":%" PRIu64 "}\n",first,end,end-first);
    return 0;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--start', type=lambda s: int(s, 0), default=0)
    parser.add_argument('--end', type=lambda s: int(s, 0), default=1 << 32)
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if not 0 <= args.start < args.end <= 1 << 32:
        parser.error('range must be a nonempty subset of [0,2^32)')
    args.out.mkdir(parents=True, exist_ok=False)
    runtime = SOURCE_ROOT / 'runtime/nimbus-cpu-r2/include'
    sources = {'load.c': '#include "nimbus_prelude.h"\nf64 tested_load(u32 x) { return nimbus_f64_from_f32_bits(x); }\n',
               'store.c': '#include "nimbus_prelude.h"\nu32 tested_store(f64 x) { return nimbus_f32_bits_from_f64(x); }\n',
               'driver.c': DRIVER}
    for name, source in sources.items():
        (args.out / name).write_text(source)
    binary = args.out / 'roundtrip'
    command = ['clang-20', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
               '-ffp-contract=off', '-fno-fast-math', '-fno-lto', '-I' + str(runtime),
               *(['-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.sanitize else []),
               *(str(args.out / name) for name in sources), '-lm', '-o', str(binary)]
    subprocess.run(command, check=True)
    run = [str(binary), str(args.start), str(args.end)]
    result = subprocess.run(run, capture_output=True, text=True)
    (args.out / 'run.log').write_text(result.stdout + result.stderr)
    if result.returncode:
        raise RuntimeError('P10 roundtrip failed: ' + result.stderr)
    report = json.loads(result.stdout)
    report.update(claim='runtime_store(runtime_load(word)) == word',
                  compile_command=command, run_command=run, sanitizer=args.sanitize,
                  full_domain=args.start == 0 and args.end == 1 << 32,
                  binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),
                  source_sha256={name: hashlib.sha256((args.out / name).read_bytes()).hexdigest() for name in sources},
                  prelude_sha256=hashlib.sha256((runtime / 'nimbus_prelude.h').read_bytes()).hexdigest(),
                  qualification='arithmetic identity only; no E1/C9 or memory-fusion claim')
    (args.out / 'result.json').write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    main()

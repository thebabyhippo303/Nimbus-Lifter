# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from recomp.workspace import SOURCE_ROOT
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

from recomp.backend.cprint import emit
from recomp.backend.header import emit as header
from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.effects import runtime_table
from recomp.passes import apply_candidate, validate_candidates


class FPFastTests(unittest.TestCase):
    def test_mode_guard_and_pipeline_order(self):
        validate_candidates(['fpfast', 'promote-state', 'dcpromote', 'f32bits'])
        with self.assertRaises(ValueError): validate_candidates(['promote-state', 'fpfast'])
        start = 0x80001000
        image = Image((Section(0, start, bytes.fromhex('EC22182A4E800020'), True),), start)
        fn = apply_candidate('fpfast', build(image, FunctionRange(start, start + 8)), runtime_table())
        text, _ = emit(fn, 'fpfast-test')
        self.assertIn('nimbus_recomp_fast_fp()', text)
        self.assertIn('nimbus_recomp_fp_operand', text)
        self.assertIn('nimbus_ppc_fadds(cpu,', text)
        self.assertNotIn('__asm__', text)

    def test_real_runtime_both_modes_rounding_ni_aliases_and_special_values(self):
        runtime = SOURCE_ROOT / 'runtime/nimbus-cpu-r2'
        functions = []
        for opcode in (20, 21, 25):
            for d, a, b in ((1, 2, 3), (2, 2, 3), (3, 2, 3), (2, 2, 2)):
                for record in (0, 1):
                    start = 0x80001000 + len(functions) * 8
                    word = (59 << 26) | (d << 21) | (a << 16) | (b << (6 if opcode == 25 else 11)) | (opcode << 1) | record
                    image = Image((Section(0, start, struct.pack('>II', word, 0x4E800020), True),), start)
                    functions.append(build(image, FunctionRange(start, start + 8)))
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); (root / 'funcs').mkdir()
            (root / 'generated.h').write_text(header([fn.range for fn in functions], 0x80001000, 'fpfast-test'))
            includes = []; cases = []
            for index, fn in enumerate(functions):
                fast = apply_candidate('fpfast', fn, runtime_table())
                full = apply_candidate('promote-state', fast, runtime_table())
                for label, body in [('raw', fn), ('fast', fast), ('full', full)]:
                    symbol = f'fn_{index}_{label}'
                    (root / 'funcs' / (symbol + '.c')).write_text(emit(body, 'fpfast-test', symbol)[0])
                    includes.append(f'#include "funcs/{symbol}.c"')
                cases.append('{fn_%d_raw,fn_%d_fast,fn_%d_full,0x%Xu}' % (index,index,index,fn.range.start))
            driver = r'''
#include <assert.h>
#include <stdio.h>
#include <xmmintrin.h>
unsigned char sagas_gp_buf[NIMBUS_GP_CAP+8]; unsigned sagas_gp_n;
int sagas_gp_direct; unsigned char *sagas_vmem; char sagas_fm_dep; int sagas_fp_fast;
typedef struct { NimbusFunction raw,fast,full; u32 start; } Case;
int main(void) {
    Case cases[]={CASES};
    const u64 bits[]={0,0x8000000000000000ull,1,0x8000000000000001ull,
        0x3ff0000000000000ull,0xbff0000000000000ull,0x7ff0000000000000ull,
        0xfff0000000000000ull,0x7ff0000000000001ull,0xfff8000000000001ull,
        0xffffffffffffffffull,0x3810000000000000ull,0x380fffffffffffffull,
        0x47efffffe0000000ull,0x3ff0000008000000ull,0x7fefffffffffffffull};
    unsigned checks=0;
    for(unsigned n=0;n<sizeof(cases)/sizeof(cases[0]);++n)
     for(unsigned exact=0;exact<2;++exact)
      for(unsigned control=0;control<8;++control)
       for(unsigned seed=0;seed<256;++seed) {
        NimbusCPU before={0},a,b,c;
        for(unsigned j=0;j<32;++j) {
            before.gpr[j]=seed*1664525u+j;
            before.fpr[j]=nimbus_f64_from_bits(bits[(seed+j)%16]);
            before.ps1[j]=nimbus_f64_from_bits(bits[(seed/16+j)%16]);
        }
        before.fpr[2]=nimbus_f64_from_bits(bits[seed%16]);
        before.fpr[3]=nimbus_f64_from_bits(bits[seed/16]);
        before.pc=cases[n].start;before.lr=0x80009998u;before.downcount=1234;
        before.msr=(seed%17)?0x2000u:0;before.fpscr=0x82004000u|control;before.cr=0x12345678u;
        nimbus_ppc_set_fp_status_exact((int)exact);sagas_fp_fast=!exact;
        a=before;nimbus_ppc_fpscr_control_updated(&a);cases[n].raw(&a);unsigned ca=_mm_getcsr()&0xffc0u;
        b=before;nimbus_ppc_fpscr_control_updated(&b);cases[n].fast(&b);unsigned cb=_mm_getcsr()&0xffc0u;
        c=before;nimbus_ppc_fpscr_control_updated(&c);cases[n].full(&c);unsigned cc=_mm_getcsr()&0xffc0u;
        if(memcmp(&a,&b,sizeof(a)) || memcmp(&a,&c,sizeof(a)) || ca!=cb || ca!=cc) {
            fprintf(stderr,"case%u exact%u control%u seed%u pc%08x/%08x fpscr%08x/%08x\n",
                    n,exact,control,seed,a.pc,b.pc,a.fpscr,b.fpscr);return 1;
        }
        ++checks;
       }
    printf("%u real-runtime FP comparisons per candidate passed\n",checks);
    return 0;
}
'''.replace('CASES', ','.join(cases))
            (root / 'driver.c').write_text('\n'.join(includes) + '\n' + driver)
            command = ['clang-20', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                       '-DNIMBUS_NO_FASTMEM', '-DNIMBUS_NO_LEGACY_NAMES',
                       '-ffp-contract=off', '-fno-fast-math', '-fno-strict-aliasing',
                       '-I' + str(runtime / 'include'), str(root / 'driver.c'),
                       str(runtime / 'src/nimbus_cpu.c'), '-lm', '-o', str(root / 'test')]
            compiled = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(compiled.returncode, 0, compiled.stderr)
            ran = subprocess.run([str(root / 'test')], capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stderr)
            self.assertIn('98304 real-runtime FP comparisons', ran.stdout)

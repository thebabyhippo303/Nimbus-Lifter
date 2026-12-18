# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from recomp.workspace import SOURCE_ROOT
from pathlib import Path
import hashlib
import json
import os
import shutil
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
from recomp.ir.ops import Expr, Node, Value, Type, const
from recomp.passes.fpinline import fpinline
from recomp.passes.promote_state import promote_state
from recomp.tests.test_promote import all_nodes, function


class FPInlineTests(unittest.TestCase):
    def test_unknown_and_dynamic_indices_decline(self):
        for name, args in [('nimbus_ppc_frsp', (const(32), const(1))),
                           ('nimbus_ppc_fdivs', (const(1), const(2))),
                           ('nimbus_ppc_fsub', (const(1), const(2), Expr('state', ('gpr[3]',)))),
                           ('nimbus_ppc_fcmp', (const(8), const(0, Type.F64), const(1, Type.F64), const(0)))]:
            raw = function(0x1000, [[Node('call', (name, args))]])
            self.assertEqual(fpinline(raw), raw)

    def test_retains_fp_checks_and_fallback_effects(self):
        word = (59 << 26) | (1 << 21) | (2 << 16) | (3 << 11) | (18 << 1)
        image = Image((Section(0, 0x80001000, struct.pack('>II', word, 0x4e800020), True),), 0x80001000)
        raw = build(image, FunctionRange(0x80001000, 0x80001008))
        result = fpinline(raw)
        calls = [n.args[0] for r in result.instructions for n in all_nodes(r.nodes) if n.op == 'call']
        self.assertEqual(calls.count('nimbus_ppc_fp_available_inline'), 1)
        self.assertIn('nimbus_ppc_fdivs', calls)
        self.assertIn('nimbus_ppc_single_result_', calls)
        self.assertTrue(runtime_table().lookup('nimbus_ppc_single_result_').may_raise)
        self.assertEqual([r.cost for r in raw.instructions], [r.cost for r in result.instructions])

    def test_real_runtime_modes_edges_random_and_fenv(self):
        runtime = SOURCE_ROOT / 'runtime/nimbus-cpu-r2'
        functions = []
        for kind in range(4):
            for d, a, b in ((1, 2, 3), (2, 2, 3), (3, 2, 3), (2, 2, 2)):
                for record in (0, 1):
                    if kind == 0: word = (59 << 26) | (d << 21) | (a << 16) | (b << 11) | (18 << 1) | record
                    elif kind == 1: word = (63 << 26) | (d << 21) | (b << 11) | (12 << 1) | record
                    elif kind == 2: word = (63 << 26) | (d << 21) | (a << 16) | (b << 11) | (20 << 1) | record
                    else: word = (63 << 26) | ((d % 8) << 23) | (a << 16) | (b << 11) | ((32 if record else 0) << 1)
                    start = 0x80001000 + len(functions) * 8
                    image = Image((Section(0, start, struct.pack('>II', word, 0x4e800020), True),), start)
                    functions.append((kind, build(image, FunctionRange(start, start + 8))))
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); (root / 'funcs').mkdir()
            (root / 'generated.h').write_text(header([fn.range for _,fn in functions], 0x80001000, 'fpinline-test'))
            includes = []; cases = []
            for index, (kind, fn) in enumerate(functions):
                fast = fpinline(fn)
                full = promote_state(fast)
                for label, body in [('raw', fn), ('fast', fast), ('full', full)]:
                    symbol = f'fn_{index}_{label}'
                    (root / 'funcs' / (symbol + '.c')).write_text(emit(body, 'fpinline-test', symbol)[0])
                    if label != 'raw':
                        includes += ['#define nimbus_ppc_' + n + ' counted_' + n for n in ('fdivs','frsp','fsub','fcmp')]
                    includes.append(f'#include "funcs/{symbol}.c"')
                    if label != 'raw':
                        includes += ['#undef nimbus_ppc_' + n for n in ('fdivs','frsp','fsub','fcmp')]
                cases.append('{fn_%d_raw,fn_%d_fast,fn_%d_full,0x%Xu,%d}' % (index,index,index,fn.range.start,kind))
            prefix = r'''
#include "generated.h"
#include <fenv.h>
#include <stdio.h>
#include <xmmintrin.h>
unsigned char sagas_gp_buf[NIMBUS_GP_CAP+8]; unsigned sagas_gp_n;
int sagas_gp_direct; unsigned char *sagas_vmem; char sagas_fm_dep; int sagas_fp_fast;
static unsigned long long fallback[4];
static void counted_fdivs(NimbusCPU*c,u8 d,u8 a,u8 b){++fallback[0];nimbus_ppc_fdivs(c,d,a,b);}
static void counted_frsp(NimbusCPU*c,u8 d,u8 b){++fallback[1];nimbus_ppc_frsp(c,d,b);}
static void counted_fsub(NimbusCPU*c,u8 d,u8 a,u8 b){++fallback[2];nimbus_ppc_fsub(c,d,a,b);}
static void counted_fcmp(NimbusCPU*c,u8 d,f64 a,f64 b,bool o){++fallback[3];nimbus_ppc_fcmp(c,d,a,b,o);}
'''
            driver = r'''
typedef struct { NimbusFunction raw,fast,full; u32 start; unsigned kind; } Case;
static u64 random_bits(u64 *seed) {*seed^=*seed<<13;*seed^=*seed>>7;*seed^=*seed<<17;return *seed;}
int main(void) {
    Case cases[]={CASES};
    const u64 bits[]={0,0x8000000000000000ull,1,0x8000000000000001ull,
        0x3ff0000000000000ull,0xbff0000000000000ull,0x7ff0000000000000ull,
        0xfff0000000000000ull,0x7ff0000000000001ull,0xfff8000000000001ull,
        0xffffffffffffffffull,0x3810000000000000ull,0x380fffffffffffffull,
        0x47efffffe0000000ull,0x3ff0000008000000ull,0x7fefffffffffffffull,
        0x0010000000000000ull,0x000fffffffffffffull,0x3ff0000010000000ull,
        0x47effffff0000000ull,0x36a0000000000000ull,0x369fffffffffffffull,
        0x3fe0000000000000ull,0xc000000000000000ull};
    unsigned long long checks=0,eligible[2][4]={{0}},rejected[2][4]={{0}};
    u64 rng=0x123456789abcdefull;
    for(unsigned n=0;n<sizeof(cases)/sizeof(cases[0]);++n)
     for(unsigned exact=0;exact<2;++exact)
      for(unsigned control=0;control<8;++control)
       for(unsigned seed=0;seed<1600;++seed) {
        NimbusCPU before={0},a,b,c;
        for(unsigned j=0;j<32;++j) {
            before.gpr[j]=seed*1664525u+j;
            before.fpr[j]=nimbus_f64_from_bits(bits[(seed+j)%24]);
            before.ps1[j]=nimbus_f64_from_bits(bits[(seed/24+j)%24]);
        }
        before.fpr[2]=nimbus_f64_from_bits(seed<576?bits[seed%24]:random_bits(&rng));
        before.fpr[3]=nimbus_f64_from_bits(seed<576?bits[seed/24]:random_bits(&rng));
        before.pc=cases[n].start;before.lr=0x80009998u;before.downcount=-4097+(seed%3);
        before.msr=(seed%31)?0x2000u:0;before.fpscr=((u32)random_bits(&rng)&~7u)|control;
        before.cr=0x12345678u;before.xer=(u32)random_bits(&rng);
        nimbus_ppc_set_fp_status_exact((int)exact);sagas_fp_fast=!exact;
        a=before;nimbus_ppc_fpscr_control_updated(&a);feclearexcept(FE_ALL_EXCEPT);_mm_setcsr(_mm_getcsr()&~0x3fu);cases[n].raw(&a);
        unsigned ca=_mm_getcsr()&0xffffu;int fa=fetestexcept(FE_ALL_EXCEPT);
        unsigned long long old=fallback[cases[n].kind];
        b=before;nimbus_ppc_fpscr_control_updated(&b);feclearexcept(FE_ALL_EXCEPT);_mm_setcsr(_mm_getcsr()&~0x3fu);cases[n].fast(&b);
        unsigned cb=_mm_getcsr()&0xffffu;int fb=fetestexcept(FE_ALL_EXCEPT);
        if(before.msr&0x2000) {++eligible[exact][cases[n].kind];rejected[exact][cases[n].kind]+=fallback[cases[n].kind]-old;}
        c=before;nimbus_ppc_fpscr_control_updated(&c);feclearexcept(FE_ALL_EXCEPT);_mm_setcsr(_mm_getcsr()&~0x3fu);cases[n].full(&c);
        unsigned cc=_mm_getcsr()&0xffffu;int fc=fetestexcept(FE_ALL_EXCEPT);
        if(memcmp(&a,&b,sizeof(a)) || memcmp(&a,&c,sizeof(a)) || ca!=cb || ca!=cc || fa!=fb || fa!=fc) {
            fprintf(stderr,"case%u kind%u exact%u control%u seed%u fpscr%08x/%08x/%08x flags%x/%x/%x a=%016llx b=%016llx\n",
                    n,cases[n].kind,exact,control,seed,a.fpscr,b.fpscr,c.fpscr,fa,fb,fc,
                    (unsigned long long)nimbus_f64_bits(before.fpr[2]),(unsigned long long)nimbus_f64_bits(before.fpr[3]));return 1;
        }
        ++checks;
       }
    printf("{\"pass\":true,\"comparisons_per_candidate\":%llu,\"modes\":[",checks);
    for(unsigned mode=0;mode<2;++mode) {
        if(mode)printf(",");printf("{\"exact\":%u,\"operations\":[",mode);
        for(unsigned kind=0;kind<4;++kind) {
            if(kind)printf(",");printf("{\"kind\":%u,\"eligible\":%llu,\"accepted\":%llu,\"fallback\":%llu}",kind,eligible[mode][kind],eligible[mode][kind]-rejected[mode][kind],rejected[mode][kind]);
        }
        printf("]}");
    }
    printf("]}\n");return 0;
}
'''.replace('CASES', ','.join(cases))
            (root / 'driver.c').write_text(prefix + '\n'.join(includes) + '\n' + driver)
            command = ['clang-20', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                       '-DNIMBUS_NO_FASTMEM', '-DNIMBUS_NO_LEGACY_NAMES',
                       '-ffp-contract=off', '-fno-fast-math', '-fno-strict-aliasing',
                       '-I' + str(runtime / 'include'), str(root / 'driver.c'),
                       str(runtime / 'src/nimbus_cpu.c'), '-lm', '-o', str(root / 'test')]
            compiled = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(compiled.returncode, 0, compiled.stderr)
            ran = subprocess.run([str(root / 'test')], capture_output=True, text=True, timeout=120)
            self.assertEqual(ran.returncode, 0, ran.stderr)
            report = json.loads(ran.stdout)
            for op in report['modes'][0]['operations']: self.assertGreater(op['accepted'], 0)
            for op in report['modes'][1]['operations']: self.assertEqual(op['accepted'], 0)
            if os.environ.get('FPINLINE_TEST_ARTIFACTS'):
                out = Path(os.environ['FPINLINE_TEST_ARTIFACTS']);shutil.copytree(root, out)
                report.update(compile_command=command,run_command=[str(root/'test')],
                              runtime_sha256=hashlib.sha256((runtime/'src/nimbus_cpu.c').read_bytes()).hexdigest(),
                              binary_sha256=hashlib.sha256((root/'test').read_bytes()).hexdigest(),
                              source_sha256={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in root.rglob('*') if p.is_file() and p.name!='test'})
                (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')


if __name__ == '__main__': unittest.main()

# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from pathlib import Path
import subprocess
import tempfile
import unittest

from recomp.backend.cprint import emit
from recomp.ir.ops import Node, Type, const, expr
from recomp.ir.verify import verify
from recomp.passes.promote_state import promote_state
from recomp.passes.dcpromote import dcpromote
from recomp.tests.test_promote import function, lifted, effect, TestEffects, HEADER


def state(slot):
    return expr('state', slot, type=Type.F64 if slot.startswith(('fpr[', 'ps1[')) else Type.U32)


def write(slot, value):
    return Node('write', (slot, value))


def fixture():
    stop = Node('return', ())
    return function(0x80001000, [
        [write('fpr[3]', state('fpr[2]')), write('ps1[3]', state('ps1[2]')),
         write('cr:0', expr('&', state('gpr[2]'), const(15))),
         write('xer:ca', expr('&', state('gpr[3]'), const(1))),
         write('lr', const(0x80001008)), write('ctr', expr('+', state('gpr[7]'), const(1))),
         Node('if', (expr('&', state('gpr[0]'), const(1)),
                     (write('fpr[3]', state('fpr[1]')),),
                     (Node('call', ('lane_writer', (state('gpr[0]'),))),))),
         Node('call', ('readall', ())), write('fpr[4]', state('fpr[3]')),
         write('ps1[4]', state('ps1[3]')), write('gpr[9]', state('cr')),
         write('gpr[10]', state('xer')),
         Node('if', (expr('&', state('gpr[0]'), const(2)), (stop,), ())),
         Node('jump', (0x80001004,))],
        [Node('array_write', ('fpr', expr('&', state('gpr[6]'), const(31)), state('fpr[4]'))),
         write('ps1[5]', expr('array_state', 'fpr', expr('&', state('gpr[6]'), const(31)), type=Type.F64)),
         write('cr', state('gpr[8]')), write('xer', state('gpr[9]')),
         write('gpr[11]', state('cr:2')), write('gpr[12]', state('xer:so')),
         Node('call', ('readall', ())), Node('jump', (0x80001008,))],
        [write('gpr[20]', expr('+', state('gpr[20]'), const(1))),
         write('ps1[6]', state('ps1[5]')), write('ctr', expr('-', state('ctr'), const(1))),
         Node('if', (expr('<=', expr('state', 'downcount', type=Type.I64), const(-4096, Type.I64), type=Type.BOOL),
                     (stop,), ())),
         Node('if', (expr('!=', state('ctr'), const(0), type=Type.BOOL),
                     (Node('jump', (0x80001008,)),), ())), stop],
    ])


def effects():
    return TestEffects({'lane_writer': effect(('gpr[1]',), ('fpr[3]', 'ps1[3]', 'cr', 'xer', 'lr', 'ctr')),
                        'readall': effect(('*',)), 'escape': effect(('*',), ('*',))})


class FullStatePromotionTests(unittest.TestCase):
    def test_all_register_families_and_explicit_edges(self):
        promoted = promote_state(fixture(), effects())
        for slot in ('gpr[0]', 'fpr[3]', 'ps1[3]', 'cr:0', 'cr:7',
                     'xer:so', 'xer:ov', 'xer:ca', 'xer:count', 'lr', 'ctr'):
            self.assertIn(slot, promoted.promoted_slots)
        self.assertTrue(promoted.explicit_state_flushes)
        self.assertEqual(len(promoted.entry_reload), 3)
        text, _ = emit(promoted, 'full-state-test')
        self.assertIn('f64 n_fpr_3 = cpu->fpr[3];', text)
        self.assertIn('f64 n_ps1_3 = cpu->ps1[3];', text)
        verify(promoted, effects())

    def test_dead_after_helper_is_not_eagerly_reloaded(self):
        fn = function(0x80001000, [[write('fpr[3]', state('fpr[1]')),
             Node('call', ('lane_writer', (const(0),))),
             write('fpr[3]', state('fpr[2]')), Node('return', ())]])
        result = promote_state(fn, effects())
        nodes = result.instructions[0].nodes
        call = next(i for i, node in enumerate(nodes) if node.op == 'call')
        self.assertFalse(any(node.op == 'state_reload' and 'fpr[3]' in node.args[0]
                             for node in nodes[call + 1:]))

    def test_pointer_escape_declines_and_bad_types_fail(self):
        fn = function(0x80001000, [[Node('call', ('escape', (expr('address', state('fpr[3]')),))),
                                   Node('return', ())]])
        self.assertIs(promote_state(fn, effects()), fn)
        fn = function(0x80001000, [[write('gpr[3]', expr('state', 'fpr[3]')), Node('return', ())]])
        with self.assertRaisesRegex(ValueError, 'read type'):
            promote_state(fn, effects())

    def test_compiled_states_payloads_aliases_loops_and_resume(self):
        functions = [fixture(),
                     lifted(0x80003000, [0x38630001, 0x4200FFFC, 0x4E800020]),
                     lifted(0x80004000, [0x38630001, 0x4800000D, 0x38840001, 0x48010000, 0x4E800020]),
                     function(0x80005000, [[write('fpr[5]', state('ps1[4]')), write('gpr[2]', const(9))]])]
        header = HEADER.replace('s64 downcount;', 's64 downcount; f64 fpr[32], ps1[32];')
        header = header.replace('#endif', 'void lane_writer(NimbusCPU *,u32);\nvoid readall(NimbusCPU *);\n#endif')
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); (root / 'funcs').mkdir(); (root / 'generated.h').write_text(header)
            includes = []; pairs = []
            for index, fn in enumerate(functions):
                full = promote_state(fn, effects())
                for label, version in [('raw', fn), ('full', full), ('dc', dcpromote(full, effects()))]:
                    symbol = f'fn_{index}_{label}'
                    (root / 'funcs' / (symbol + '.c')).write_text(emit(version, 'full-state-test', symbol)[0])
                    includes.append(f'#include "funcs/{symbol}.c"')
                pairs.append('{fn_%d_raw,fn_%d_full,fn_%d_dc,0x%Xu,%du}' %
                             (index,index,index,fn.range.start,len(fn.instructions)))
            driver = r'''
#include <assert.h>
void lane_writer(NimbusCPU *c,u32 flag) {
    if (flag & 4) { c->fpr[3]=c->fpr[0]; c->ps1[3]=c->ps1[0];
        c->cr ^= c->gpr[1]; c->xer ^= 0xa000007fu; c->lr+=4; c->ctr=3; }
}
void readall(NimbusCPU *c) {
    u64 a,b; memcpy(&a,&c->fpr[3],8); memcpy(&b,&c->ps1[3],8);
    unsigned i=c->trace_count++ % 60;
    c->trace[i]=(u32)(a^(a>>32)^b^(b>>32))^c->cr^c->xer^c->lr^c->ctr;
}
typedef struct { NimbusFunction raw,full,dc; u32 start,words; } Case;
int main(void) {
    Case cases[] = {PAIRS};
    u64 patterns[]={0,0x8000000000000000ull,1,0xffffffffffffffffull,
                    0x7ff0000000000001ull,0xfff8000000000001ull,0x3ff0000000000000ull};
    for(unsigned n=0;n<sizeof(cases)/sizeof(cases[0]);++n)
      for(unsigned entry=0;entry<=cases[n].words;++entry)
       for(unsigned seed=0;seed<64;++seed) {
        NimbusCPU a={0},b,c;
        for(unsigned j=0;j<32;++j) {
            a.gpr[j]=(seed*1664525u+j*1013904223u);
            u64 bits=patterns[(j+seed)%7]; memcpy(&a.fpr[j],&bits,8);
            bits=patterns[(j+seed+3)%7]; memcpy(&a.ps1[j],&bits,8);
        }
        a.gpr[0]=seed;a.gpr[6]=seed%32;a.gpr[7]=seed%5;
        a.cr=0xfedcba98u^seed;a.xer=0xf12345ffu^seed;
        a.pc=cases[n].start+4*entry;a.lr=cases[n].start+8;a.ctr=1+seed%5;
        a.downcount=(seed%3==0)?-4094:64;
        b=a;c=a;cases[n].raw(&a);cases[n].full(&b);cases[n].dc(&c);
        assert(memcmp(&a,&b,sizeof(a))==0);assert(memcmp(&a,&c,sizeof(a))==0);
       }
    return 0;
}
'''.replace('PAIRS', ','.join(pairs))
            (root / 'driver.c').write_text('\n'.join(includes) + '\n' + driver)
            command = ['clang-20', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                       '-ffp-contract=off', '-fno-fast-math', str(root / 'driver.c'), '-o', str(root / 'test')]
            result = subprocess.run(command, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            result = subprocess.run([str(root / 'test')], capture_output=True, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stderr)

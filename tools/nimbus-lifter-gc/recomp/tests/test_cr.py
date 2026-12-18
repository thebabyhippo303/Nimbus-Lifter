# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path
from types import SimpleNamespace
import unittest

from recomp.backend.cprint import emit
from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.effects import Effects, runtime_table
from recomp.ir.ops import Function, InstructionIR, Node, const, expr
from recomp.ir.verify import verify
from recomp.passes import apply_candidate, validate_candidates
from recomp.passes.cr import promote_cr


def effect(reads=(), writes=(), raises=False, dispatch=False):
    return Effects(frozenset(reads), frozenset(writes), raises, dispatch, False)


class TestEffects:
    def __init__(self, entries=None):
        self.entries = {'fcmp_like': effect((), ('cr', 'fpscr')),
                        'cr_observer': effect(('cr',), ()),
                        'wildcard': effect(('*',), ('*',)), **(entries or {})}
    def lookup(self, name):
        if name not in self.entries: raise ValueError('no runtime effects for ' + name)
        return self.entries[name]


def state(slot): return expr('state', slot)
def write(slot, value): return Node('write', (slot, value))


def function(start, rows, return_points=()):
    instructions = []
    for index, nodes in enumerate(rows):
        instruction = SimpleNamespace(address=start + 4 * index, word=0, name='cmpi')
        instructions.append(InstructionIR(instruction, list(nodes), cost=1, block=start))
    return Function(FunctionRange(start, start + 4 * len(rows)), instructions,
                    return_points, frozenset())


def lifted(start, words):
    image = Image((Section(0, start, struct.pack('>' + str(len(words)) + 'I', *words), True),), start)
    return build(image, FunctionRange(start, start + 4 * len(words)))


# cmpi cr0,r3,5 ; addic. r3,r3,1 ; blr
WORDS = (0x2C030005, 0x34630001, 0x4E800020)

HEADER = '''#ifndef CR_STUB_H
#define CR_STUB_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
typedef uint32_t u32; typedef uint64_t u64; typedef int32_t s32; typedef int64_t s64;
typedef float f32; typedef double f64;
typedef struct NimbusCPU {
    u32 gpr[32],pc,lr,ctr,cr,xer,fpscr,exception;
    s64 downcount;
} NimbusCPU;
typedef void (*NimbusFunction)(NimbusCPU *);
#endif
'''

DRIVER = '''
#include "generated.h"
#include <assert.h>
void raw_fn(NimbusCPU *); void cr_fn(NimbusCPU *);
int main(void) {
    for (u32 seed = 0; seed < 64; ++seed) {
        NimbusCPU a, b; memset(&a, 0, sizeof(a));
        a.gpr[3] = seed * 2654435761u; a.cr = 0x12345678u ^ seed;
        a.xer = 0x80000000u | (seed << 3); a.lr = 0x80009999u;
        a.pc = 0x80001000u; a.downcount = 1000;
        memcpy(&b, &a, sizeof(b));
        raw_fn(&a); cr_fn(&b);
        assert(memcmp(&a, &b, sizeof(a)) == 0);
    }
    return 0;
}
'''


class CRPromotionTests(unittest.TestCase):
    def test_whole_read_flushes_only_its_group(self):
        fn = function(0x80001000, [[write('cr:0', const(10)), write('xer:ca', const(1)),
                                    write('gpr[3]', state('cr')),
                                    write('cr:2', state('cr:0')), Node('return', ())]])
        result = promote_cr(fn, TestEffects())
        self.assertEqual(result.promoted_slots, ('cr:0', 'cr:2', 'xer:ca'))
        self.assertEqual(result.promotion_producer, 'cr')
        nodes = result.instructions[0].nodes
        whole = next(i for i, n in enumerate(nodes) if n.op == 'write' and n.args[0] == 'gpr[3]')
        self.assertEqual(nodes[whole - 1].op, 'state_flush')
        self.assertEqual(nodes[whole - 1].args, (('cr:0',),))
        self.assertTrue(any(n.op == 'local_write' and n.args[0] == 'cr:2' for n in nodes))
        verify(result, TestEffects())

    def test_whole_write_reloads_group(self):
        fn = function(0x80001000, [[write('cr:1', const(4)), write('cr', const(0xABCDEF0)),
                                    write('gpr[4]', state('cr:1')), Node('return', ())]])
        result = promote_cr(fn, TestEffects())
        nodes = result.instructions[0].nodes
        whole = next(i for i, n in enumerate(nodes) if n.op == 'write' and n.args[0] == 'cr')
        self.assertEqual(nodes[whole + 1].op, 'state_reload')
        self.assertEqual(nodes[whole + 1].args, (('cr:1',),))
        verify(result, TestEffects())

    def test_call_effects_synchronize_cr_group(self):
        fn = function(0x80001000, [[write('cr:0', const(8)), Node('call', ('fcmp_like', ())),
                                    write('gpr[5]', state('cr:0')), Node('return', ())]])
        result = promote_cr(fn, TestEffects())
        nodes = result.instructions[0].nodes
        call = next(i for i, n in enumerate(nodes) if n.op == 'call')
        self.assertEqual(nodes[call - 1].op, 'state_flush')
        self.assertEqual(nodes[call - 1].args, (('cr:0',),))
        self.assertEqual(nodes[call + 1].op, 'state_reload')
        self.assertEqual(nodes[call + 1].args, (('cr:0',),))
        verify(result, TestEffects())

    def test_lifted_compare_uses_field_locals(self):
        fn = lifted(0x80001000, WORDS)
        result = apply_candidate('cr', fn, runtime_table())
        self.assertIn('cr:0', result.promoted_slots)
        self.assertIn('xer:ca', result.promoted_slots)
        text, _ = emit(result, 'testhash', 'cr_fn')
        self.assertIn('u32 n_cr_0 = ', text)
        self.assertIn('& 15u', text)
        self.assertNotIn('n_cr:', text)
        verify(result, runtime_table())
        with self.assertRaisesRegex(ValueError, 'only one candidate'):
            validate_candidates(['promote', 'cr'])

    @unittest.skipUnless(shutil.which('cc'), 'cc required')
    def test_compiled_raw_and_cr_agree(self):
        raw = lifted(0x80001000, WORDS)
        promoted = apply_candidate('cr', lifted(0x80001000, WORDS), runtime_table())
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); (root / 'funcs').mkdir()
            (root / 'generated.h').write_text(HEADER)
            (root / 'funcs' / 'raw.c').write_text(emit(raw, 'testhash', 'raw_fn')[0])
            (root / 'funcs' / 'cr.c').write_text(emit(promoted, 'testhash', 'cr_fn')[0])
            (root / 'main.c').write_text(DRIVER)
            exe = root / 'cr_test'
            subprocess.run(['cc', '-Wall', '-Wextra', '-Werror', '-I', str(root),
                            str(root / 'main.c'), str(root / 'funcs' / 'raw.c'),
                            str(root / 'funcs' / 'cr.c'), '-o', str(exe)],
                           check=True, capture_output=True, text=True)
            subprocess.run([str(exe)], check=True, capture_output=True, text=True)


if __name__ == '__main__':
    unittest.main()

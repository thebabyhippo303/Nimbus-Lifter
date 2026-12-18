# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import shutil
import subprocess
import tempfile
from pathlib import Path
from dataclasses import replace
from types import SimpleNamespace
import unittest

from recomp.backend.cprint import emit
from recomp.frontend.ranges import FunctionRange
from recomp.ir.effects import Effects
from recomp.ir.ops import Function, InstructionIR, Node, Type, const, expr
from recomp.ir.verify import verify
from recomp.passes import apply_candidate, validate_candidates
from recomp.passes.cr import promote_cr
from recomp.passes.dcpromote import dcpromote


def effect(reads=(), writes=(), raises=False, dispatch=False):
    return Effects(frozenset(reads), frozenset(writes), raises, dispatch, False)


class TestEffects:
    def __init__(self, entries=None):
        self.entries = {'dispatcher': effect(('*',), ('*',), True, True),
                        'pure': effect(), **(entries or {})}
    def lookup(self, name):
        if name not in self.entries: raise ValueError('no runtime effects for ' + name)
        return self.entries[name]


def dc_read(): return expr('state', 'downcount', type=Type.I64)
def write(slot, value): return Node('write', (slot, value))


def function(start, rows):
    instructions = []
    for index, nodes in enumerate(rows):
        instruction = SimpleNamespace(address=start + 4 * index, word=0, name='addi')
        instructions.append(InstructionIR(instruction, list(nodes), cost=3, block=start))
    return Function(FunctionRange(start, start + 4 * len(rows)), instructions, (), frozenset())


def fixture():
    budget_stop = Node('if', (expr('<=', dc_read(), const(-256, Type.I64), type=Type.BOOL),
                              (Node('return', ()),), ()))
    return function(0x80001000, [
        [budget_stop, Node('call', ('pure', ())), Node('call', ('dispatcher', ())),
         write('gpr[4]', expr('cast', dc_read(), type=Type.U32)), Node('return', ())],
        [write('gpr[5]', const(9)), Node('return', ())],
    ])


HEADER = '''#ifndef DC_STUB_H
#define DC_STUB_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
typedef uint32_t u32; typedef uint64_t u64; typedef int32_t s32; typedef int64_t s64;
typedef float f32; typedef double f64;
typedef struct NimbusCPU {
    u32 gpr[32],pc,lr,ctr,cr,xer,exception;
    s64 downcount;
    s64 trace[8]; unsigned trace_count;
} NimbusCPU;
typedef void (*NimbusFunction)(NimbusCPU *);
void pure(NimbusCPU *cpu);
void dispatcher(NimbusCPU *cpu);
#endif
'''

DRIVER = '''
#include "generated.h"
#include <assert.h>
void raw_fn(NimbusCPU *); void dc_fn(NimbusCPU *);
void pure(NimbusCPU *cpu) { (void)cpu; }
void dispatcher(NimbusCPU *cpu) {
    cpu->trace[cpu->trace_count++] = cpu->downcount;
    cpu->downcount += 7;
}
int main(void) {
    for (s64 dc = -300; dc <= 300; dc += 7) {
        for (unsigned e = 0; e < 2; ++e) {
            NimbusCPU a, b; memset(&a, 0, sizeof(a));
            a.pc = 0x80001000u + 4 * e; a.downcount = dc; a.gpr[4] = 99;
            memcpy(&b, &a, sizeof(b));
            raw_fn(&a); dc_fn(&b);
            assert(memcmp(&a, &b, sizeof(a)) == 0);
        }
    }
    return 0;
}
'''


class DCPromoteTests(unittest.TestCase):
    def test_candidate_order_and_state_attribution(self):
        for name in ('promote', 'promote-selective', 'cr'):
            validate_candidates([name, 'dcpromote'])
            with self.assertRaises(ValueError):
                validate_candidates(['dcpromote', name])
        with self.assertRaises(ValueError):
            validate_candidates(['dcpromote', 'dcpromote'])
        fn = fixture()
        fn.instructions[0].nodes.insert(0, write('cr:0', const(8)))
        result = dcpromote(promote_cr(fn, TestEffects()), TestEffects())
        self.assertEqual(result.promotion_producer, 'cr')
        self.assertTrue(result.dc_local)
        _, mapping = emit(result, 'testhash')
        self.assertTrue(any(row['producer'] == 'cr' for row in mapping))
        self.assertTrue(any(row['producer'] == 'dcpromote' for row in mapping))

    def test_effects_without_dispatch_still_synchronize(self):
        for name, summary, reload in (
                ('reader', effect(('downcount',)), False),
                ('wild_reader', effect(('*',)), False),
                ('writer', effect((), ('downcount',)), True),
                ('wild_writer', effect((), ('*',)), True),
                ('exception', effect(raises=True), False)):
            with self.subTest(name=name):
                fn = function(0x80001000, [[Node('call', (name, ())), Node('return', ())]])
                result = dcpromote(fn, TestEffects({name: summary}))
                self.assertEqual([node.op for node in result.instructions[0].nodes],
                                 ['state_flush', 'call'] +
                                 (['state_reload'] if reload else []) + ['return'])

    def test_explicit_downcount_write_refreshes_local(self):
        fn = function(0x80001000, [[write('downcount', const(123, Type.I64)),
                                   Node('return', ())]])
        result = dcpromote(fn, TestEffects())
        self.assertEqual([n.op for n in result.instructions[0].nodes],
                         ['write', 'state_reload', 'return'])

    def test_dispatch_calls_wrapped_pure_calls_not(self):
        result = dcpromote(fixture(), TestEffects())
        self.assertTrue(result.dc_local)
        nodes = result.instructions[0].nodes
        disp = next(i for i, n in enumerate(nodes) if n.op == 'call' and n.args[0] == 'dispatcher')
        self.assertEqual(nodes[disp - 1].op, 'state_flush')
        self.assertEqual(nodes[disp - 1].args, (('downcount',),))
        self.assertEqual(nodes[disp + 1].op, 'state_reload')
        pure = next(i for i, n in enumerate(nodes) if n.op == 'call' and n.args[0] == 'pure')
        self.assertNotEqual(nodes[pure - 1].op, 'state_flush')
        cond = nodes[0].args[0]
        self.assertEqual(cond.args[0].op, 'local')
        self.assertEqual(cond.args[0].type, Type.I64)
        verify(result, TestEffects())

    def test_unknown_call_and_double_apply_fail(self):
        bad = function(0x80001000, [[Node('call', ('unlisted', ())), Node('return', ())]])
        with self.assertRaisesRegex(ValueError, 'no runtime effects'):
            dcpromote(bad, TestEffects())
        once = dcpromote(fixture(), TestEffects())
        with self.assertRaisesRegex(ValueError, 'already promoted'):
            dcpromote(once, TestEffects())

    def test_emitted_c_charges_local_and_flushes_at_exits(self):
        text, _ = emit(dcpromote(fixture(), TestEffects()), 'testhash', 'dc_fn')
        self.assertIn('s64 n_downcount = cpu->downcount;', text)
        self.assertIn('n_downcount -= 3;', text)
        self.assertIn('cpu->downcount = n_downcount;', text)
        self.assertIn('n_downcount = cpu->downcount;', text)
        self.assertNotIn('cpu->downcount -=', text)

    @unittest.skipUnless(shutil.which('cc'), 'cc required')
    def test_compiled_cr_then_downcount_agrees_with_raw(self):
        fn = fixture()
        fn.instructions[0].nodes.insert(0, write('cr:0', const(8)))
        combined = dcpromote(promote_cr(fn, TestEffects()), TestEffects())
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); (root / 'funcs').mkdir()
            (root / 'generated.h').write_text(HEADER)
            for symbol, body in [('raw_fn', fn), ('dc_fn', combined)]:
                (root / 'funcs' / (symbol + '.c')).write_text(emit(body, 'testhash', symbol)[0])
            (root / 'main.c').write_text(DRIVER)
            exe = root / 'combined'
            subprocess.run(['cc', '-Wall', '-Wextra', '-Werror', '-I', str(root),
                            str(root / 'main.c'), str(root / 'funcs/raw_fn.c'),
                            str(root / 'funcs/dc_fn.c'), '-o', str(exe)],
                           check=True, capture_output=True, text=True)
            subprocess.run([str(exe)], check=True, capture_output=True, text=True)

    @unittest.skipUnless(shutil.which('cc'), 'cc required')
    def test_compiled_raw_and_dcpromote_agree(self):
        raw_text, _ = emit(fixture(), 'testhash', 'raw_fn')
        dc_text, _ = emit(apply_candidate('dcpromote', fixture(), TestEffects()),
                          'testhash', 'dc_fn')
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); (root / 'funcs').mkdir()
            (root / 'generated.h').write_text(HEADER)
            (root / 'funcs' / 'raw.c').write_text(raw_text)
            (root / 'funcs' / 'dc.c').write_text(dc_text)
            (root / 'main.c').write_text(DRIVER)
            exe = root / 'dc_test'
            subprocess.run(['cc', '-Wall', '-Wextra', '-Werror', '-I', str(root),
                            str(root / 'main.c'), str(root / 'funcs' / 'raw.c'),
                            str(root / 'funcs' / 'dc.c'), '-o', str(exe)],
                           check=True, capture_output=True, text=True)
            subprocess.run([str(exe)], check=True, capture_output=True, text=True)

    @unittest.skipUnless(shutil.which('cc'), 'cc required')
    def test_compiled_observers_and_budget_boundaries(self):
        effects = TestEffects({'reader': effect(('downcount',)),
                               'writer': effect((), ('downcount',)),
                               'exception': effect(('downcount',), raises=True)})
        observe = function(0x80001000, [[
            Node('call', ('reader', ())), Node('call', ('writer', ())),
            Node('call', ('exception', ())),
            write('downcount', expr('+', dc_read(), const(11, Type.I64), type=Type.I64)),
            Node('return', ())]])
        stop = Node('if', (expr('<=', dc_read(), const(-4096, Type.I64), type=Type.BOOL),
                           (Node('return', ()),), ()))
        loop = function(0x80001000, [[stop,
            write('gpr[5]', expr('+', expr('state', 'gpr[5]'), const(1))),
            Node('jump', (0x80001000,))]])
        loop = replace(loop, budget=4096)
        resume = function(0x80001000, [[write('pc', const(0x80001004)), Node('resume', ())],
                                       [write('gpr[5]', const(1)), Node('return', ())]])
        resume.instructions[0].instruction.name = 'bclr'
        resume = replace(resume, budget=4096, return_points=(0x80001004,))
        header = HEADER.replace('#endif', 'void reader(NimbusCPU *);\n'
                               'void writer(NimbusCPU *);\nvoid exception(NimbusCPU *);\n#endif')
        driver = '''
#include "generated.h"
#include <assert.h>
void raw_fn(NimbusCPU *); void dc_fn(NimbusCPU *);
void reader(NimbusCPU *cpu) { cpu->trace[cpu->trace_count++] = cpu->downcount; }
void writer(NimbusCPU *cpu) { if (cpu->gpr[0]) cpu->downcount += 7; }
void exception(NimbusCPU *cpu) { reader(cpu); cpu->exception = 1; }
int main(void) {
    /* The first row charges 3: these reach -4097, -4096, -4095. */
    for (s64 dc = -4094; dc <= -4092; ++dc) {
        for (u32 mutate = 0; mutate < 2; ++mutate) {
            NimbusCPU a = {0}, b;
            a.pc = 0x80001000u; a.downcount = dc; a.gpr[0] = mutate;
            b = a; raw_fn(&a); dc_fn(&b);
            assert(memcmp(&a, &b, sizeof(a)) == 0);
            CHECK_BOUNDARY
        }
    }
    return 0;
}
'''
        for name, fn in [('observers', observe), ('backedge', loop), ('resume', resume)]:
            with self.subTest(name=name), tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp); (root / 'funcs').mkdir()
                (root / 'generated.h').write_text(header)
                for symbol, body in [('raw_fn', fn), ('dc_fn', dcpromote(fn, effects))]:
                    (root / 'funcs' / (symbol + '.c')).write_text(emit(body, 'testhash', symbol)[0])
                check = '' if name == 'observers' else 'assert(a.gpr[5] == (dc == -4092));'
                (root / 'main.c').write_text(driver.replace('CHECK_BOUNDARY', check))
                exe = root / 'boundary'
                subprocess.run(['cc', '-Wall', '-Wextra', '-Werror', '-I', str(root),
                                str(root / 'main.c'), str(root / 'funcs/raw_fn.c'),
                                str(root / 'funcs/dc_fn.c'), '-o', str(exe)],
                               check=True, capture_output=True, text=True)
                subprocess.run([str(exe)], check=True, capture_output=True, text=True)


if __name__ == '__main__':
    unittest.main()

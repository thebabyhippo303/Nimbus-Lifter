# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Experimental selective promotion contracts; execution belongs on remote builders."""
import copy
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from dataclasses import replace

from recomp.backend.cprint import emit
from recomp.ir.ops import Expr, Node, const, expr
from recomp.ir.verify import verify
from recomp.passes.promote import promote
from recomp.tests.test_promote import TestEffects, function, lifted, state, write, add, effect
from recomp.passes.promote_selective import select, walk, implicit_exit_sites, MODEL


class SubsetContracts(unittest.TestCase):
    def test_ties_and_single_write_decline_with_original_ir_identity(self):
        for rows in ([[write('gpr[3]', const(7)), Node('return', ())]],
                     [[write('cr', state('gpr[3]')), Node('return', ())]]):
            raw = function(0x80001000, rows)
            selected, ledger = select(raw, TestEffects())
            self.assertIs(selected, raw)
            self.assertEqual(emit(selected, 'test'), emit(raw, 'test'))
            self.assertFalse(any(row['selected'] for row in ledger['decisions']))

    def test_readonly_reuse_promotes_without_exit_writes(self):
        raw = function(0x80002000, [[write('cr', state('gpr[3]'))] for _ in range(4)])
        selected, ledger = select(raw, TestEffects())
        self.assertEqual(selected.promoted_slots, ('gpr[3]',))
        self.assertEqual(selected.written_slots, ())
        decision = ledger['decisions'][0]
        self.assertEqual(decision['raw_state_accesses'], 4)
        self.assertEqual(decision['promoted_state_accesses'], 1)
        self.assertEqual(decision['implicit_exit_flushes'], 0)

    def test_mixed_selection_preserves_original_and_restores_other_slots(self):
        raw = function(0x80003000, [[write('gpr[5]', state('gpr[4]'))]] +
            [[write('gpr[3]', add(state('gpr[3]'), state('gpr[6]')))] for _ in range(8)])
        before = copy.deepcopy(raw)
        selected, ledger = select(raw, TestEffects())
        self.assertEqual(raw, before)
        self.assertEqual(selected.promoted_slots, ('gpr[3]', 'gpr[6]'))
        self.assertEqual(selected.written_slots, ('gpr[3]',))
        self.assertEqual(selected.instructions[0].nodes[0].op, 'write')
        self.assertEqual(selected.instructions[0].nodes[0].args[1].op, 'state')
        self.assertTrue(all(row['static_saving'] > 0 for row in ledger['decisions'] if row['selected']))
        verify(selected, TestEffects())

    def test_dynamic_alias_keeps_selected_slot_flush_reload(self):
        raw = function(0x80004000,
            [[write('gpr[3]', add(state('gpr[3]'), const(1)))] for _ in range(8)] +
            [[Node('array_write', ('gpr', state('gpr[4]'), const(77)))]] +
            [[write('gpr[3]', add(state('gpr[3]'), const(1)))] for _ in range(8)])
        selected, _ = select(raw, TestEffects())
        self.assertEqual(selected.promoted_slots, ('gpr[3]',))
        nodes = selected.instructions[8].nodes
        self.assertEqual([node.op for node in nodes], ['state_flush', 'array_write', 'state_reload'])
        self.assertEqual(nodes[0].args, (('gpr[3]',),))
        self.assertEqual(nodes[2].args, (('gpr[3]',),))
        self.assertEqual(nodes[1].args[1].op, 'state')

    def test_helper_observer_and_maywrite_barriers_are_not_pruned_for_selected(self):
        raw = function(0x80005000,
            [[write('gpr[3]', add(state('gpr[3]'), const(1)))] for _ in range(8)] +
            [[Node('call', ('observer', (const(1),)))]] +
            [[write('gpr[3]', add(state('gpr[3]'), const(1)))] for _ in range(8)])
        selected, ledger = select(raw, TestEffects())
        self.assertEqual(selected.promoted_slots, ('gpr[3]',))
        self.assertEqual([node.op for node in selected.instructions[8].nodes],
                         ['state_flush', 'call', 'state_reload'])
        self.assertGreater(ledger['decisions'][0]['explicit_flushes'], 0)
        self.assertGreater(ledger['decisions'][0]['explicit_reloads'], 0)

    def test_escaping_address_declines_and_unknown_helper_fails(self):
        raw = function(0x80006000, [[Node('call', ('pure', (expr('address', state('gpr[3]')),)))]] )
        selected, ledger = select(raw, TestEffects())
        self.assertIs(selected, raw)
        self.assertEqual(ledger['all_promoted_slots'], [])
        unknown = function(0x80007000, [[Node('call', ('unknown_helper', ()))]] )
        with self.assertRaises(ValueError): select(unknown, TestEffects())

    def test_resume_exit_inventory_and_all_entry_identity_are_preserved(self):
        raw = lifted(0x80008000, [0x38630001, 0x4800000D, 0x38840001, 0x48010000, 0x4E800020])
        full = promote(raw)
        # Every IR return plus entry/fallthrough and resume budget/default.
        returns = sum(isinstance(item, Node) and item.op == 'return'
                      for row in full.instructions for item in walk(row.nodes))
        self.assertEqual(implicit_exit_sites(full), returns + 4)
        from recomp.ir.effects import runtime_table
        selected, _ = select(raw, runtime_table())
        self.assertEqual(selected.return_points, raw.return_points)
        self.assertEqual(selected.budget, raw.budget)
        self.assertEqual(selected.cycle_regions, raw.cycle_regions)
        self.assertEqual([row.instruction.address for row in selected.instructions],
                         [row.instruction.address for row in raw.instructions])
        for row in raw.instructions:
            self.assertIn(f'case 0x{row.instruction.address:08X}u:', emit(selected, 'test')[0])


    def test_counter_model_preserves_frozen_private_per_slot_ledgers(self):
        fixtures = {
            'mixed': function(0x8000A000, [[write('gpr[5]', state('gpr[4]'))]] +
                [[write('gpr[3]', add(state('gpr[3]'), state('gpr[6]')))] for _ in range(8)] +
                [[write('pc', state('lr')), Node('return', ())]]),
            'read_only': function(0x8000C000, [[write('cr', state('gpr[3]'))] for _ in range(4)] +
                [[write('pc', state('lr')), Node('return', ())]]),
            'selected_alias': function(0x8000E000,
                [[write('gpr[3]', add(state('gpr[3]'), state('gpr[6]')))] for _ in range(8)] +
                [[Node('array_write', ('gpr', state('gpr[4]'), const(77)))]] +
                [[write('gpr[3]', add(state('gpr[3]'), state('gpr[6]')))] for _ in range(8)] +
                [[write('pc', state('lr')), Node('return', ())]]),
            'selected_observer': function(0x8000F000,
                [[write('gpr[3]', add(state('gpr[3]'), state('gpr[6]')))] for _ in range(8)] +
                [[Node('call', ('observer', (const(2),))),
                  Node('call', ('fault', (expr('&', state('gpr[6]'), const(2)),))),
                  Node('if', (state('exception'), (Node('return', ()),), ())),
                  write('pc', state('lr')), Node('return', ())]]),
            'escaped': function(0x8000D000, [[Node('call', ('escaped', (expr('address', state('gpr[3]')),))),
                write('pc', state('lr')), Node('return', ())]]),
        }
        observed = ('gpr[3]', 'gpr[4]', 'gpr[5]', 'pc', 'downcount')
        effects = TestEffects({'observer': effect(('gpr', 'pc', 'downcount'), ('gpr[3]',)),
            'fault': effect((*observed, 'exception'), ('pc', 'exception'), True),
            'escaped': effect(observed, ('gpr[3]',))})
        expected = json.loads(Path(__file__).with_name('fixtures').joinpath('promote_selective_private_ledgers.json').read_text())
        for name, raw in fixtures.items():
            with self.subTest(fixture=name):
                _, ledger = select(raw, effects)
                self.assertEqual(ledger['model'], MODEL)
                self.assertFalse(ledger['qualified'])
                for key in ('decisions', 'selected_slots', 'all_promoted_slots', 'implicit_exit_sites'):
                    self.assertEqual(ledger[key], expected['fixtures'][name]['ledger'][key])

    def test_selective_attribution_includes_entry_and_implicit_exit_transfers(self):
        raw = function(0x8000A000,
            [[write('gpr[3]', add(state('gpr[3]'), const(1)))] for _ in range(12)] + [[Node('return', ())]])
        full = promote(raw, TestEffects())
        selected, _ = select(raw, TestEffects())
        self.assertEqual(selected.promoted_slots, full.promoted_slots)
        self.assertEqual(full.promotion_producer, 'promote')
        self.assertEqual(selected.promotion_producer, 'promote-selective')
        full_text, full_map = emit(full, 'same-option')
        selected_text, selected_map = emit(selected, 'same-option')
        self.assertEqual(full_text, selected_text)
        for mapping, producer in ((full_map, 'promote'), (selected_map, 'promote-selective')):
            transfers = [row for row in mapping if row['ir_op'] in ('local_init', 'state_flush', 'state_reload')]
            self.assertTrue(transfers)
            self.assertTrue(all(row['producer'] == producer for row in transfers))
        with self.assertRaisesRegex(ValueError, 'promotion producer'):
            verify(replace(selected, promotion_producer='unknown'), TestEffects())

    def test_compiled_raw_selected_profitable_observer_alias_all_entries(self):
        from recomp.tests.test_promote import HEADER, DRIVER, observer_function, alias_function
        loop = lifted(0x80003000, [0x38630001, 0x4200FFFC, 0x4E800020])
        resume = lifted(0x80004000, [0x38630001, 0x4800000D, 0x38840001, 0x48010000, 0x4E800020])
        indirect = function(0x80006000, [[write('gpr[3]', const(40)),
            Node('observe_indirect', (const(0xDEAD0000), const(0x80006004), 0x80006000, 0x80006008)),
            write('gpr[4]', state('gpr[3]')), write('pc', state('lr')), Node('return', ())]])
        mixed = function(0x8000A000,
            [[write('gpr[3]', add(state('gpr[3]'), state('gpr[6]')))] for _ in range(8)] +
            [[Node('call', ('observer', (const(1),))), Node('array_write', ('gpr', state('gpr[4]'), const(77)))]] +
            [[write('gpr[3]', add(state('gpr[3]'), state('gpr[6]')))] for _ in range(8)] +
            [[write('pc', state('lr')), Node('return', ())]])
        functions = {'OBSERVER': observer_function(), 'ALIAS': alias_function(), 'LOOP': loop,
            'RESUME': resume, 'FALL': function(0x80005000, [[write('gpr[3]', const(123))]]),
            'INDIRECT': indirect, 'MIXED': mixed}
        selected_mixed, _ = select(mixed, TestEffects())
        self.assertEqual(selected_mixed.promoted_slots, ('gpr[3]', 'gpr[6]'))
        self.assertNotIn('gpr[4]', selected_mixed.promoted_slots)
        extra = """
    for(unsigned seed=1;seed<=16;++seed) {
        const s64 budgets[]={-258,-257,-256,-255,0,1000};
        for(unsigned b=0;b<sizeof budgets/sizeof budgets[0];++b)
            for(unsigned entry=0;entry<=18;++entry)
                compare(MIXED_RAW,MIXED_PROMOTED,seed,0x8000A000u+4u*entry,budgets[b]);
    }
"""
        driver = DRIVER.replace('    return 0;', extra + '    return 0;')
        with tempfile.TemporaryDirectory(prefix='nimbus-promote-selective-', dir='/tmp') as temporary:
            root = Path(temporary); (root/'funcs').mkdir(); (root/'generated.h').write_text(HEADER)
            includes = []
            for label, raw in functions.items():
                selected, _ = select(raw, TestEffects())
                for suffix, version in (('RAW', raw), ('PROMOTED', selected)):
                    symbol = raw.range.symbol + '_' + suffix.lower()
                    text, _ = emit(version, 'selective-test', symbol)
                    (root/'funcs'/(symbol+'.c')).write_text(text)
                    includes.append(f'#include "funcs/{symbol}.c"')
                    driver = driver.replace(label+'_'+suffix, symbol)
            (root/'driver.c').write_text('\n'.join(includes)+'\n'+driver)
            compiled = subprocess.run(['clang-20','-std=c11','-O2','-Wall','-Wextra','-Werror',
                str(root/'driver.c'),'-o',str(root/'contract')],capture_output=True,text=True)
            self.assertEqual(compiled.returncode, 0, compiled.stderr)
            ran = subprocess.run([str(root/'contract')], capture_output=True, text=True)
            self.assertEqual(ran.returncode, 0, ran.stderr)


if __name__ == '__main__':
    unittest.main(verbosity=2)

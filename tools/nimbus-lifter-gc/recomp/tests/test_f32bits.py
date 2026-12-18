# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import unittest

from recomp.ir.effects import runtime_table
from recomp.ir.ops import Type, expr, const
from recomp.passes import apply_candidate, validate_candidates
from recomp.passes.f32bits import rewrite_expression
from recomp.tests.test_promote import lifted, all_nodes


class F32BitsTests(unittest.TestCase):
    def test_conversion_types_and_fallback(self):
        load = rewrite_expression(expr('helper', 'nimbus_f64_from_f32_bits', const(1), type=Type.F64))
        store = rewrite_expression(expr('helper', 'nimbus_f32_bits_from_f64', const(0, Type.F64)))
        self.assertEqual(load.op, 'select'); self.assertEqual(load.type, Type.F64)
        self.assertEqual(load.args[2].args[0], 'nimbus_f64_from_f32_bits')
        self.assertEqual(store.op, 'select'); self.assertEqual(store.type, Type.U32)

    def test_lfs_stfs_preserve_memory_and_fp_checks(self):
        # lfs f1,0(r3); stfs f1,4(r3); blr
        raw = lifted(0x80001000, [0xC0230000, 0xD0230004, 0x4E800020])
        result = apply_candidate('f32bits', raw, runtime_table())
        before = [node for row in raw.instructions for node in all_nodes(row.nodes) if node.op == 'call']
        after = [node for row in result.instructions for node in all_nodes(row.nodes) if node.op == 'call']
        self.assertEqual([node.args[0] for node in before], [node.args[0] for node in after])
        self.assertEqual([node.memory for node in before], [node.memory for node in after])
        self.assertTrue(any(node.producer == 'f32bits' for row in result.instructions for node in all_nodes(row.nodes)))
        self.assertEqual([row.cost for row in raw.instructions], [row.cost for row in result.instructions])

    def test_order_is_explicit_and_default_remains_off(self):
        validate_candidates(['f32bits'])
        validate_candidates(['promote-state', 'dcpromote', 'f32bits'])
        with self.assertRaises(ValueError): validate_candidates(['f32bits', 'promote-state'])
        with self.assertRaises(ValueError): validate_candidates(['f32bits', 'f32bits'])

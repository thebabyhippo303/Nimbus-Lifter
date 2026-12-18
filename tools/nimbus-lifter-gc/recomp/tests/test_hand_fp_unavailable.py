# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import unittest
from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.ops import Node
from recomp.hand.gen.fp_unavailable import generate, selected_rows


class UnavailableEntryTests(unittest.TestCase):
    def function(self):
        # lfs f1,0(r3); lfs f2,4(r3); blr: the owned lifter owns FP checks.
        data = bytes.fromhex('C0230000C04300044E800020')
        image = Image((Section(0, 0x802D5780, data, True),), 0x802D5780)
        return build(image, FunctionRange(0x802D5780, 0x802D578C))

    def test_only_immediate_fp_checks_are_handled(self):
        function = self.function()
        self.assertEqual([r.instruction.address for r in selected_rows(function)], [0x802D5780, 0x802D5784])
        source, _ = generate(function, 'fixture')
        self.assertIn('case 0x802D5784u:', source)
        self.assertNotIn('case 0x802D5788u:', source)
        self.assertNotIn('nimbus_mem_read32', source)
        self.assertIn('cpu->downcount -= 3;', source)

    def test_prefix_side_effect_refuses_generation(self):
        function = self.function()
        row = function.instructions[0]
        row.nodes = [Node('return', ()), *row.nodes]
        with self.assertRaisesRegex(ValueError, 'immediate unavailable exit'):
            selected_rows(function)


if __name__ == '__main__':
    unittest.main()

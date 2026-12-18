# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from recomp.workspace import SOURCE_ROOT
import unittest
from pathlib import Path
from recomp.ir.effects import runtime_table


class EffectTests(unittest.TestCase):
    def test_header_complete(self):
        table=runtime_table()
        table.check_header(SOURCE_ROOT/'runtime/nimbus-cpu-r2/include/nimbus_cpu.h')
        self.assertTrue(table.lookup('nimbus_mem_read32').observes_downcount)
        self.assertFalse(table.lookup('nimbus_ppc_fres').observes_downcount)
        with self.assertRaises(ValueError):table.lookup('unclassified_runtime_call')

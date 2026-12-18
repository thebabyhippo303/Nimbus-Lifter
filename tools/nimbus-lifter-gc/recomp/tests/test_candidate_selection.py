# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from recomp.selection import candidate_functions
from recomp.tests.test_frontend import image_bytes


class CandidateSelectionTests(unittest.TestCase):
    def test_selection_is_strict_and_empty_is_explicit(self):
        known=['func_80001000','func_80001008']
        self.assertIsNone(candidate_functions(None,known))
        self.assertEqual(candidate_functions('',known),frozenset())
        for invalid in ('func_80001000,func_80001000','func_80009999','80001000'):
            with self.assertRaises(ValueError):candidate_functions(invalid,known)

    def test_cli_gates_only_selected_function_without_dropping_others(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);dol=root/'main.dol';mapping=root/'main.map';names=root/'names.txt'
            dol.write_bytes(image_bytes((0x38630001,0x4E800020,0x38840001,0x4E800020)))
            mapping.write_text('80001000 8 one\n80001008 8 two\n')
            common=[sys.executable,'-m','recomp','emit','--dol',str(dol),'--map',str(mapping),
                    '--candidate-pass','promote']
            for label,selection in [('subset','func_80001008\n'),('empty','')]:
                names.write_text(selection)
                result=subprocess.run([*common,'--candidate-functions','@'+str(names),
                                       '--out',str(root/label)],capture_output=True,text=True)
                self.assertEqual(result.returncode,0,result.stderr)
                manifest=json.loads((root/label/'manifest.json').read_text())
                self.assertEqual(manifest['function_count'],2)
                policies=manifest['options']['functions']
                self.assertEqual(policies['func_80001000']['candidate_passes'],[])
                self.assertEqual(policies['func_80001008']['candidate_passes'],['promote'] if selection else [])
                self.assertNotIn('n_gpr_3',(root/label/'funcs/func_80001000.c').read_text())
            names.write_text('func_80009999\n')
            result=subprocess.run([*common,'--candidate-functions','@'+str(names),'--out',str(root/'bad')],
                                  capture_output=True,text=True)
            self.assertNotEqual(result.returncode,0)
            self.assertFalse((root/'bad').exists())

# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Discovery CLI truth provenance, independent of boundary scoring."""

import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from recomp.tests.test_frontend import image_bytes


class DiscoveryCliTests(unittest.TestCase):
    def test_truth_basis_labels_synthetic_named_and_mixed_maps(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)
            image=root/'small.dol'
            image.write_bytes(image_bytes((0x38600001,0x4E800020,0x38800002,0x4E800020)))
            cases=(
                ('synthetic_function_starts',('func_80001000','func_80001008'),0),
                ('named_map',('InitializeScene','RenderFrame'),2),
                ('mixed',('func_80001000','RenderFrame'),1),
            )
            for basis,names,named_count in cases:
                with self.subTest(basis=basis):
                    truth=root/(basis+'.map')
                    payload=(f'80001000 8 {names[0]}\n'
                             f'80001008 8 {names[1]}\n').encode()
                    truth.write_bytes(payload)
                    out=root/basis
                    result=subprocess.run([sys.executable,'-m','recomp','discover',
                                           '--dol',str(image),'--truth',str(truth),
                                           '--out',str(out)],capture_output=True,text=True)
                    self.assertEqual(result.returncode,0,result.stderr)
                    report=json.loads((out/'discovery.json').read_text())
                    source=report['truth_source']
                    self.assertEqual(source['path'],str(truth.resolve()))
                    self.assertEqual(source['sha256'],hashlib.sha256(payload).hexdigest())
                    self.assertEqual(source['basis'],basis)
                    self.assertEqual(source['format'],'map')
                    self.assertEqual(source['parsed_starts'],2)
                    self.assertEqual(source['in_text_starts'],2)
                    self.assertEqual(source['named_starts'],named_count)
                    self.assertEqual(source['placeholder_starts'],2-named_count)
                    self.assertEqual(source['independence'],'not_established')
                    self.assertEqual(report['truth']['basis'],basis)
                    self.assertEqual(report['truth']['starts'],2)
                    self.assertIn('precision',report['truth'])
                    self.assertIn('recall',report['truth'])
                    compact=json.loads(result.stdout)
                    self.assertEqual(compact['truth_source'],source)
                    self.assertEqual(compact['truth']['basis'],basis)


if __name__=='__main__':
    unittest.main()

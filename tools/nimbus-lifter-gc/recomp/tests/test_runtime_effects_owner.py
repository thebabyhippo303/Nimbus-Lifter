# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from recomp.workspace import SOURCE_ROOT
import hashlib
import json
from pathlib import Path
import tempfile
import unittest

from recomp.ir.effects import Table, runtime_table


class RuntimeEffectsOwnerTests(unittest.TestCase):
    def test_runtime_publication_is_authoritative_and_semantics_match_previous_step(self):
        table=runtime_table()
        root=SOURCE_ROOT
        self.assertEqual(table.source_path,(root/'runtime/nimbus-cpu-r2/effects.json').resolve())
        self.assertEqual(table.source_sha256,hashlib.sha256(table.source_path.read_bytes()).hexdigest())
        previous=Table(Path(__file__).resolve().parents[1]/'runtime_effects_r2.json')
        self.assertEqual(table.entries,previous.entries)
        self.assertEqual(table.sha256,previous.sha256)
        table.check_header(root/'runtime/nimbus-cpu-r2/include/nimbus_cpu.h')

    def test_changed_runtime_policy_changes_effects_and_identity(self):
        with tempfile.TemporaryDirectory() as temporary:
            path=Path(temporary)/'effects.json'
            data={'schema':1,'groups':[{'names':['ppc_owned_test'],'reads':['cr'],
                  'writes':[],'may_raise':False,'may_dispatch':False,'gather_pipe':False}]}
            path.write_text(json.dumps(data))
            first=Table(path,namespace='nimbus-r2',module_hooks=True)
            data['groups'][0]['writes']=['xer'];path.write_text(json.dumps(data))
            second=Table(path,namespace='nimbus-r2',module_hooks=True)
            self.assertNotEqual(first.sha256,second.sha256)
            self.assertEqual(second.lookup('nimbus_ppc_owned_test').writes,frozenset(('xer',)))
            with self.assertRaises(ValueError):second.lookup('ppc_owned_test')

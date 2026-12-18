# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest

from recomp.bisect_gate import Inconclusive, classify, minimize, run


class BisectTests(unittest.TestCase):
    def test_interacting_regression_is_one_minimal(self):
        def check(items):
            return 'fail' if {'b', 'f'} <= set(items) else 'pass'
        self.assertEqual(minimize(tuple('abcdefgh'), check), ('b', 'f'))
        with self.assertRaises(Inconclusive):
            minimize(('a',), lambda items: 'unknown')
        with self.assertRaises(Inconclusive):
            minimize(('a',), lambda items: 'fail')

    def test_completed_ram_mismatch_is_distinct_from_infrastructure_failure(self):
        with tempfile.TemporaryDirectory() as tmp:
            core=Path(tmp)/'core.so';core.write_bytes(b'owned synthetic core')
            row={'process_exit':0,'completed':True,'expected_ram_hash':'0'*16,
                 'final_ram_hash':'1'*16,'pass':False,
                 'errors':['final RAM hash does not match expected RAM hash'],
                 'hashes':{'core':{'path':str(core),'sha256':hashlib.sha256(core.read_bytes()).hexdigest()}}}
            self.assertEqual(classify(row,core,1),'fail')
            for changed in (row|{'timed_out':True}, row|{'completed':False},
                            row|{'errors':['runtime error']}, row|{'expected_ram_hash':None}):
                with self.assertRaises(Inconclusive):classify(changed,core,1)
            with self.assertRaises(Inconclusive):
                classify(row|{'pass':True,'errors':[]},core,0)
            core.write_bytes(b'changed')
            with self.assertRaises(Inconclusive):classify(row,core,1)

    def test_command_trials_bind_core_and_keep_receipts(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp); tree=root/'tree';tree.mkdir()
            functions=['func_80001000','func_80001004','func_80001008','func_8000100C']
            (tree/'manifest.json').write_text(json.dumps({'functions':[{'symbol':name} for name in functions]}))
            helper=root/'gate.py'
            helper.write_text('''import hashlib,json,pathlib,sys
mode,names,trial=sys.argv[1:]
trial=pathlib.Path(trial); selected=pathlib.Path(names).read_text().split()
core=trial/'core.so'
if mode=='prepare':
 core.write_bytes(('fixture '+','.join(selected)).encode());sys.exit(0)
failed='func_80001008' in selected
record={'process_exit':0,'completed':True,'pass':not failed,
 'expected_ram_hash':'0'*16,'final_ram_hash':('1' if failed else '0')*16,
 'errors':['final RAM hash does not match expected RAM hash'] if failed else [],
 'hashes':{'core':{'path':str(core),'sha256':hashlib.sha256(core.read_bytes()).hexdigest()}}}
(trial/'receipt.json').write_text(json.dumps(record))
sys.exit(int(failed))
''')
            base=[sys.executable,str(helper)]
            recipe={'schema':1,'core':'{trial}/core.so',
                    'prepare':[[*base,'prepare','{functions}','{trial}']],
                    'gates':[{'command':[*base,'gate','{functions}','{trial}'],
                              'receipt':'{trial}/receipt.json'}]}
            result=run(tree,recipe,root/'result')
            self.assertTrue(result['complete'])
            self.assertEqual(result['minimal_failing_functions'],['func_80001008'])
            self.assertFalse(result['qualified'])
            self.assertTrue(all(row['core_sha256'] and row['receipts'] for row in result['trials']))
            limited=run(tree,recipe,root/'limited',max_trials=2)
            self.assertFalse(limited['complete'])
            self.assertEqual(limited['blocker'],'trial budget exhausted')
            for budget in (0, float('nan'), float('inf')):
                with self.assertRaises(ValueError):
                    run(tree,recipe,root/'invalid-budget',max_seconds=budget)

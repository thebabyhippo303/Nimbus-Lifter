# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Batch progress receipts never stand in for E1 comparison coverage."""

from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
from types import SimpleNamespace
import tempfile
import unittest
from unittest.mock import patch

from recomp.tests.production_adapter import BatchCheckpoints, install_batch_checkpoints


class ProductionCheckpointTests(unittest.TestCase):
    def test_completed_batch_records_identity_without_changing_result(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            context = root / 'input-context.json'
            context.write_text('{"manifest_sha256":"' + 'a' * 64 + '"}\n')
            calls = []
            result = {'func_80001000': {'func': 'func_80001000', 'status': 'fail', 'failed': 1},
                      'func_80002000': {'func': 'func_80002000', 'status': 'pass', 'failed': 0}}
            def original(builder, arguments, functions, log):
                calls.append([item['name'] for item in functions])
                return result
            harness = SimpleNamespace(run_batch=original)
            install_batch_checkpoints(harness, root / 'checkpoints', context)
            arguments = SimpleNamespace(seed=202, cases=2000)
            functions = [{'name': 'func_80002000'}, {'name': 'func_80001000'}]
            self.assertIs(harness.run_batch(None, arguments, functions, None), result)
            self.assertEqual(calls, [['func_80002000', 'func_80001000']])
            files = list((root / 'checkpoints').glob('batch-*.json'))
            self.assertEqual(len(files), 1)
            receipt = json.loads(files[0].read_text())
            self.assertEqual(receipt['status'], 'completed_batch_unqualified')
            self.assertEqual(receipt['batch_names'], ['func_80001000', 'func_80002000'])
            self.assertEqual(receipt['results'], result)
            self.assertEqual(receipt['seed'], 202)
            self.assertEqual(receipt['cases'], 2000)
            self.assertEqual(receipt['checkpoint_context'], {'manifest_sha256': 'a' * 64})
            self.assertEqual(len(receipt['batch_names_sha256']), 64)

    def test_distinct_batch_names_have_distinct_atomic_files(self):
        with tempfile.TemporaryDirectory() as temporary:
            checkpoints = BatchCheckpoints(temporary)
            arguments = SimpleNamespace(seed=101, cases=3)
            with ThreadPoolExecutor(max_workers=2) as pool:
                first_job = pool.submit(checkpoints.write, arguments,
                                        [{'name': 'func_80001000'}], {})
                second_job = pool.submit(checkpoints.write, arguments,
                                         [{'name': 'func_80002000'}], {})
                first, second = first_job.result(), second_job.result()
            self.assertNotEqual(first, second)
            self.assertEqual(len(list(Path(temporary).glob('batch-*.json'))), 2)
            with self.assertRaisesRegex(ValueError, 'duplicate completed batch'):
                checkpoints.write(arguments, [{'name': 'func_80001000'}], {})

    def test_context_drift_and_write_failure_fail_closed(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            context = root / 'context.json'
            context.write_text('{"build":"one"}')
            checkpoints = BatchCheckpoints(root / 'checkpoints', context)
            arguments = SimpleNamespace(seed=101, cases=1)
            batch = [{'name': 'func_80001000'}]
            context.write_text('{"build":"two"}')
            with self.assertRaisesRegex(ValueError, 'changed during comparison'):
                checkpoints.write(arguments, batch, {})
            context.write_text('{"build":"one"}')
            with patch('recomp.tests.production_adapter.os.link', side_effect=OSError('disk full')):
                with self.assertRaisesRegex(OSError, 'disk full'):
                    checkpoints.write(arguments, batch, {})
            self.assertEqual(list((root / 'checkpoints').iterdir()), [])


if __name__ == '__main__':
    unittest.main()

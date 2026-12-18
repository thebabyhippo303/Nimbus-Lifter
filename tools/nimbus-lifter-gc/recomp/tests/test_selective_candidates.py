# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Explicit CLI and identity boundaries for experimental selective promotion."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from recomp.__main__ import emit
from recomp.tests.test_frontend import image_bytes
from recomp.tests.check_promotion import check_tree
from recomp.passes import validate_candidates


class SelectiveCandidateCliTests(unittest.TestCase):
    def fixture(self, root):
        image, mapping = root/'small.dol', root/'small.map'
        words = (0x38630001,) * 16 + (0x4E800020,)
        image.write_bytes(image_bytes(words))
        mapping.write_text(f'80001000 {len(words)*4:X} repeated_increment\n')
        return image, mapping

    def invoke(self, *args):
        return subprocess.run([sys.executable, '-m', 'recomp', 'emit', *map(str, args)],
                              capture_output=True, text=True)

    def test_default_off_and_distinct_candidate_source_option_function_identities(self):
        with tempfile.TemporaryDirectory(prefix='nimbus-selective-cli-') as temporary:
            root = Path(temporary); image, mapping = self.fixture(root)
            manifests = {}
            for name in ('raw', 'promote', 'promote-selective'):
                out = root/name
                args = () if name == 'raw' else ('--candidate-pass', name)
                result = self.invoke('--dol', image, '--map', mapping, '--out', out, *args)
                self.assertEqual(result.returncode, 0, result.stderr)
                manifest = manifests[name] = json.loads((out/'manifest.json').read_text())
                source = (out/'funcs/func_80001000.c').read_bytes()
                self.assertEqual(manifest['functions'][0]['sha256'], hashlib.sha256(source).hexdigest())
                self.assertIn(manifest['options_hash'].encode(), source.splitlines()[0])
                self.assertEqual(manifest['options_hash'], hashlib.sha256(json.dumps(
                    manifest['options'], sort_keys=True, separators=(',', ':')).encode()).hexdigest())
                self.assertEqual(manifest['validation']['status'], 'not_gated')
                self.assertEqual(manifest['validation']['passes'], [])
                policy = manifest['options']['functions']['func_80001000']
                self.assertEqual(policy['passes'], [])
                if name == 'raw':
                    self.assertNotIn('candidate_passes', manifest['options'])
                    self.assertNotIn('candidate_passes', manifest['validation'])
                    self.assertNotIn('candidate_passes', policy)
                    self.assertNotIn(b'n_gpr_3', source)
                else:
                    self.assertEqual(manifest['options']['candidate_passes'], [name])
                    self.assertEqual(manifest['validation']['candidate_passes'], [name])
                    self.assertEqual(policy['candidate_passes'], [name])
                    self.assertIn(b'n_gpr_3', source)
                    index = json.loads((out/'lines.json').read_text())
                    transfers = [row for record in index['files'].values()
                        for row in json.loads((out/record['path']).read_text())
                        if row['ir_op'] in ('local_init', 'state_flush', 'state_reload')]
                    self.assertTrue(transfers)
                    self.assertTrue(all(row['producer'] == name for row in transfers))
            self.assertEqual(len({row['options_hash'] for row in manifests.values()}), 3)
            report = check_tree(root/'promote-selective')
            self.assertTrue(report['pass'], report['validation_errors'])
            self.assertFalse(report['qualified'])
            self.assertEqual(report['inspection_candidate'], 'promote-selective')
            selected = report['functions']['func_80001000']
            self.assertTrue(selected['recorded_candidate_enabled'])
            self.assertEqual(selected['candidate_pass'], 'promote-selective')
            self.assertFalse(selected['selection_ledger']['qualified'])
            self.assertTrue(selected['selection_ledger']['decisions'])
            # Existing full text-regalloc gate must not accept a selective tree
            # as its promote-only input or hide any further opportunities.
            from recomp.tests.test_regalloc_nimbus import audit_module
            with self.assertRaisesRegex(ValueError, 'explicit promote candidate'):
                audit_module.audit_tree(root/'promote-selective', report)

    def test_mutable_policy_excludes_selective_candidate(self):
        with tempfile.TemporaryDirectory(prefix='nimbus-selective-mutable-') as temporary:
            root = Path(temporary); image, mapping = self.fixture(root)
            game = root/'game.yaml'
            game.write_text(json.dumps({'schema':1,'game':'GZEE70','defaults':{'passes':[], 'mutable':True}}))
            out = root/'mutable'
            result = self.invoke('--game', game, '--dol', image, '--map', mapping,
                                 '--out', out, '--candidate-pass', 'promote-selective')
            self.assertEqual(result.returncode, 0, result.stderr)
            manifest = json.loads((out/'manifest.json').read_text())
            self.assertEqual(manifest['options']['functions']['func_80001000']['candidate_passes'], [])
            self.assertNotIn('n_gpr_3', (out/'funcs/func_80001000.c').read_text())
            report = check_tree(out)
            self.assertTrue(report['pass'], report['validation_errors'])
            self.assertEqual(report['functions']['func_80001000']['decision'], 'decline_mutable_policy')

    def test_repeated_or_combined_variants_fail_before_new_or_existing_output_mutation(self):
        with tempfile.TemporaryDirectory(prefix='nimbus-selective-reject-') as temporary:
            root = Path(temporary); image, mapping = self.fixture(root)
            for index, choices in enumerate((('promote','promote-selective'),
                                            ('promote-selective','promote'),
                                            ('promote-selective','promote-selective'))):
                for existing in (False, True):
                    out = root/f'out-{index}-{existing}'
                    if existing:
                        out.mkdir(); (out/'sentinel').write_text('keep')
                    args = tuple(value for choice in choices for value in ('--candidate-pass', choice))
                    result = self.invoke('--dol', image, '--map', mapping, '--out', out, *args)
                    self.assertNotEqual(result.returncode, 0)
                    if existing:
                        self.assertEqual([path.name for path in out.iterdir()], ['sentinel'])
                        self.assertEqual((out/'sentinel').read_text(), 'keep')
                    else: self.assertFalse(out.exists())

    def test_direct_emit_guard_precedes_input_reads_or_output_creation(self):
        from types import SimpleNamespace
        with tempfile.TemporaryDirectory(prefix='nimbus-selective-direct-') as temporary:
            out = Path(temporary)/'never-created'
            # No DOL/config fields exist: the mutual-exclusion guard must run first.
            with self.assertRaisesRegex(ValueError, 'mutually exclusive'):
                emit(SimpleNamespace(candidate_pass=['promote','promote-selective'], out=str(out)))
            self.assertFalse(out.exists())
        validate_candidates([])
        validate_candidates(['promote'])
        validate_candidates(['promote-selective'])
        with self.assertRaises(ValueError): validate_candidates(['unknown'])


if __name__ == '__main__': unittest.main(verbosity=2)

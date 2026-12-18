# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Synthetic evidence checks; these do not compile or execute emitted C."""
import hashlib
import json
from pathlib import Path
import struct
import tempfile
import unittest

from recomp import VERSION
from recomp.__main__ import guest_hash
from recomp.backend.cprint import emit
from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange
from recomp.ir.build import build
from recomp.ir.effects import Effects, runtime_table
from recomp.ir.ops import Node, expr
from recomp.tests.check_promotion import check_tree, promotion_choice


def sha(data):
    return hashlib.sha256(data).hexdigest()


def store_manifest(root, manifest):
    options_hash = sha(json.dumps(manifest['options'], sort_keys=True, separators=(',', ':')).encode())
    manifest['options_hash'] = options_hash
    (root / 'manifest.json').write_text(json.dumps(manifest))


def make_tree(root, *, candidate=False, words=(0x38630001, 0x4E800020), budget=256, mutable=False):
    root.mkdir()
    (root / 'funcs').mkdir()
    start = 0x80001000
    data = struct.pack('>' + str(len(words)) + 'I', *words)
    end = start + len(data)
    symbol = f'func_{start:08X}'
    policy = {'budget': budget, 'passes': [], 'mutable': mutable, 'hand': None}
    options = {'version': VERSION, 'ranges': [[start, end]], 'functions': {symbol: policy}}
    validation = {'passes': [], 'hand_units': []}
    if candidate:
        options['candidate_passes'] = ['promote']
        validation['candidate_passes'] = ['promote']
        policy['candidate_passes'] = [] if mutable else ['promote']
    manifest = {'schema': 1, 'version': VERSION, 'ir_backend': 'clang', 'options': options,
                'validation': validation, 'function_count': 1, 'functions': []}
    store_manifest(root, manifest)
    image = Image((Section(0, start, data, True),), start)
    function = build(image, FunctionRange(start, end), budget)
    if candidate and not mutable:
        function, _ = promotion_choice(function, runtime_table())
    source = emit(function, manifest['options_hash'])[0].encode()
    (root / 'funcs' / (symbol + '.c')).write_bytes(source)
    manifest['functions'] = [{'symbol': symbol, 'start': start, 'end': end, 'sha256': sha(source),
                              'guest_hash': guest_hash(data), 'mutable': mutable, 'hand': None}]
    store_manifest(root, manifest)
    return manifest


class PromotionInspectionTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name) / 'tree'
        self.symbol = 'func_80001000'

    def tearDown(self):
        self.temporary.cleanup()

    def modify_source(self, manifest, replace):
        path = self.root / 'funcs' / (self.symbol + '.c')
        data = replace(path.read_bytes())
        path.write_bytes(data)
        manifest['functions'][0]['sha256'] = sha(data)
        store_manifest(self.root, manifest)

    def test_raw_gpr_body_has_a_real_promotion_opportunity(self):
        make_tree(self.root)
        report = check_tree(self.root)
        self.assertEqual(report['recognized'], 1)
        self.assertEqual(report['remaining_changes'], 1)
        self.assertEqual(report['changed_functions'], [self.symbol])
        self.assertEqual(report['raw_opportunity_functions'], 1)
        self.assertFalse(report['pass'])
        self.assertEqual(report['functions'][self.symbol]['decision'], 'promote')

    def test_recorded_promote_reproduces_the_body_and_leaves_no_change(self):
        make_tree(self.root, candidate=True, words=(0x38630001, 0x4BFFFFFC), budget=73)
        report = check_tree(self.root)
        self.assertTrue(report['pass'], report['validation_errors'])
        self.assertEqual(report['recognized'], report['function_count'])
        self.assertEqual(report['remaining_changes'], 0)
        self.assertEqual(report['raw_opportunity_functions'], 1)
        self.assertFalse(report['qualified'])
        row = report['functions'][self.symbol]
        self.assertEqual(row['budget'], 73)
        self.assertEqual(row['current_body_sha256'], row['reproduced_body_sha256'])
        self.assertNotEqual(row['raw_body_sha256'], row['with_promote_body_sha256'])

    def test_no_gpr_body_explicitly_declines(self):
        make_tree(self.root, words=(0x4E800020,))
        report = check_tree(self.root)
        self.assertTrue(report['pass'], report['validation_errors'])
        self.assertEqual(report['recognized'], 1)
        self.assertEqual(report['functions'][self.symbol]['decision'], 'decline_no_static_gpr_state')

    def test_mutable_candidate_policy_is_replayed_as_a_decline(self):
        make_tree(self.root, candidate=True, mutable=True)
        report = check_tree(self.root)
        self.assertTrue(report['pass'], report['validation_errors'])
        self.assertFalse(report['functions'][self.symbol]['recorded_promote_enabled'])
        self.assertEqual(report['functions'][self.symbol]['decision'], 'decline_mutable_policy')

    def test_escaped_gpr_address_has_an_explicit_existing_pass_decline(self):
        start = 0x80001000
        data = struct.pack('>2I', 0x38630001, 0x4E800020)
        function = build(Image((Section(0, start, data, True),), start), FunctionRange(start, start + 8))
        function.instructions[0].nodes.append(Node('call', ('test_pure', (expr('address', expr('state', 'gpr[3]')),))))

        class TestEffects:
            def lookup(self, name):
                if name == 'test_pure':
                    return Effects(frozenset(), frozenset(), False, False, False)
                return runtime_table().lookup(name)

        target, reason = promotion_choice(function, TestEffects())
        self.assertIs(target, function)
        self.assertEqual(reason, 'decline_escaped_gpr_address')

    def test_annotation_coverage_and_order_must_be_complete(self):
        for edit in (
            lambda data: data.replace(b'pc=80001004', b'pc=80001000'),
            lambda data: data.replace(b'@nimbus pc=80001004', b'@missing pc=80001004'),
            lambda data: data.replace(b'word=4E800020', b'word=4E800021'),
        ):
            with self.subTest(edit=edit):
                root = self.root
                if root.exists():
                    self.root = root.with_name(root.name + '-next')
                manifest = make_tree(self.root, candidate=True)
                self.modify_source(manifest, edit)
                report = check_tree(self.root)
                self.assertFalse(report['pass'])
                self.assertEqual(report['recognized'], 0)

    def test_hashed_but_changed_c_body_cannot_be_counted_as_recognized(self):
        manifest = make_tree(self.root, candidate=True)
        self.modify_source(manifest, lambda data: data + b'/* extra body text */\n')
        report = check_tree(self.root)
        self.assertFalse(report['pass'])
        self.assertEqual(report['recognized'], 0)
        self.assertTrue(any('reproduce current C body' in error for error in report['validation_errors']))

    def test_recorded_budget_must_reproduce_the_actual_loop_body(self):
        manifest = make_tree(self.root, candidate=True, words=(0x38630001, 0x4BFFFFFC), budget=73)
        policy = manifest['options']['functions'][self.symbol]
        policy['budget'] = 74
        previous_hash = manifest['options_hash']
        store_manifest(self.root, manifest)
        self.modify_source(manifest, lambda data: data.replace(
            previous_hash.encode(), manifest['options_hash'].encode(), 1))
        report = check_tree(self.root)
        self.assertFalse(report['pass'])
        self.assertEqual(report['recognized'], 0)
        self.assertTrue(any('reproduce current C body' in error for error in report['validation_errors']))

    def test_missing_function_file_fails_complete_recognition(self):
        make_tree(self.root, candidate=True)
        (self.root / 'funcs' / (self.symbol + '.c')).unlink()
        report = check_tree(self.root)
        self.assertFalse(report['pass'])
        self.assertEqual(report['recognized'], 0)

    def test_manifest_source_and_options_hashes_are_checked(self):
        manifest = make_tree(self.root, candidate=True)
        source = self.root / 'funcs' / (self.symbol + '.c')
        source.write_bytes(source.read_bytes() + b'\n')
        report = check_tree(self.root)
        self.assertFalse(report['pass'])
        self.assertTrue(any('SHA-256 mismatch' in error for error in report['validation_errors']))
        manifest['functions'][0]['sha256'] = sha(source.read_bytes())
        manifest['options_hash'] = '0' * 64
        (self.root / 'manifest.json').write_text(json.dumps(manifest))
        report = check_tree(self.root)
        self.assertTrue(any('options_hash' in error for error in report['validation_errors']))

    def test_unsupported_pass_and_hand_attachments_are_rejected(self):
        manifest = make_tree(self.root, candidate=True)
        manifest['options']['functions'][self.symbol]['passes'] = ['unknown']
        store_manifest(self.root, manifest)
        report = check_tree(self.root)
        self.assertFalse(report['pass'])
        self.assertEqual(report['recognized'], 0)
        manifest['options']['functions'][self.symbol]['passes'] = []
        manifest['functions'][0]['hand'] = 'test_hand'
        store_manifest(self.root, manifest)
        report = check_tree(self.root)
        self.assertFalse(report['pass'])
        self.assertTrue(any('hand attachments' in error for error in report['validation_errors']))


if __name__ == '__main__':
    unittest.main()

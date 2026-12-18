# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Synthetic, source-only checks for the private provider derivation rules."""

import tempfile
from pathlib import Path
import unittest
from unittest.mock import patch

from recomp.tools import stage_sagas_native_providers as native


class SagasNativeProviderStageTests(unittest.TestCase):
    def test_floating_argument_and_result_claims_are_exact_and_idempotent(self):
        original = "\n".join(old for old, _ in native.FP_FIXES)
        changed, counts = native.fp_claims(original)
        self.assertEqual(counts, (1, 1, 1))
        self.assertNotEqual(changed, original)
        self.assertEqual(native.fp_claims(changed), (changed, (0, 0, 0)))

    def test_exact_native_header_fp_claims_only_on_pinned_origin(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            original = root / 'native_modules.h'
            cached = root / 'cache' / 'native_modules.h'
            cached.parent.mkdir()
            green = ('\n'.join(old for old, _ in native.FP_HEADER_FIXES) + '\n').encode()
            changed, counts = native.fp_claims(green.decode(), native.FP_HEADER_FIXES)
            self.assertEqual(counts, (1, 1))
            self.assertEqual(native.fp_claims(changed, native.FP_HEADER_FIXES),
                             (changed, (0, 0)))
            original.write_bytes(green)
            cached.write_text(changed)
            with patch.object(native, 'FP_HEADER_ORIGINS',
                              {original: (native.digest(green), native.digest(changed.encode()))}):
                receipt = native.derive_cached(
                    cached, original, {'source_pins': {str(original): native.digest(green)},
                                       'include_dirs': []},
                    {'patches': []}, set(), set(), {})
            self.assertEqual(receipt['cached_sha256'], native.digest(changed.encode()))
            self.assertEqual(receipt['fp_claim_counts'], [1, 1, 0])

    def test_directlink_uses_selected_target_and_preserves_unknown_call(self):
        original = ('#include "tw_prelude.h"\n'
                    'hy_call_i(ctx, 0x80001000u, 0, 0, 0, 0);\n'
                    'hy_call_v(ctx, 0x80002000u, 0, 0, 0, 0);\n')
        result = native.directlink(original, {0x80001000}, set())
        self.assertIn('hy_call_i_dl(ctx, 0x80001000, (void*)hy_80001000, 1,', result)
        self.assertIn('hy_call_v(ctx, 0x80002000u,', result)
        self.assertEqual(native.directlink(result, {0x80001000}, set()), result)

    def test_native_tune_binds_the_current_index(self):
        original = 'hy_call_v(ctx, 0x80001000u, 1, args, 0, 0);\n'
        result = native.tuned_native_calls(original, {0x80001000: 371}, '/owned/llvm_native_calls.h')
        self.assertIn('nm_v(ctx, 0x80001000u, 1, args, 0, 0,hy_80001000,371u)', result)
        self.assertTrue(result.startswith('#include "/owned/llvm_native_calls.h"\n'))

    def test_prepare_clone_rewrites_only_an_existing_quoted_include(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = root / 'unit.c'
            header = root / 'owned.h'
            header.write_text('/* owned interface */\n')
            source.write_text('#include "owned.h"\n#include "missing.h"\nint x;\n')
            result = native.clone_includes(source, {'include_dirs': []})
            self.assertIn(f'#include "{native.cloned_path(header)}"', result)
            self.assertIn('#include "missing.h"', result)
            self.assertIn('int x;', result)

    def test_unused_stale_header_is_not_read_but_selected_header_fails(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / 'green'
            receipt = root / 'candidate' / 'BUILD.json'
            receipt.parent.mkdir(parents=True)
            header = root / 'unused.h'
            header.write_text('changed after old receipt\n')
            receipt.write_text('{"tools":{"unused.h":"' + 'a' * 64 + '"}}')
            with patch.object(native, 'GREEN_RECEIPTS',
                              {receipt: native.digest(receipt.read_bytes())}), \
                 patch.object(native, 'EXTRA_OWN_HEADERS', {}):
                pins = native.green_header_pins()
                self.assertEqual(pins[header.resolve()], {'a' * 64})
                with self.assertRaisesRegex(ValueError, 'selected header lacks'):
                    native.selected_header_pin(pins, header, native.digest(header.read_bytes()))

    def test_conflicting_historical_header_pins_fail_when_selected(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / 'green'
            first = root / 'candidate' / 'BUILD.json'
            second = root / 'other' / 'BUILD.json'
            for path, marker in ((first, 'a'), (second, 'b')):
                path.parent.mkdir(parents=True)
                path.write_text('{"tools":{"selected.h":"' + marker * 64 + '"}}')
            header = root / 'selected.h'
            header.write_text('owned current bytes\n')
            receipts = {path: native.digest(path.read_bytes()) for path in (first, second)}
            with patch.object(native, 'GREEN_RECEIPTS', receipts), \
                 patch.object(native, 'EXTRA_OWN_HEADERS', {}):
                pins = native.green_header_pins()
                self.assertEqual(pins[header.resolve()], {'a' * 64, 'b' * 64})
                with self.assertRaisesRegex(ValueError, 'selected header lacks'):
                    native.selected_header_pin(pins, header, 'a' * 64)

    def test_unknown_or_changed_green_bytes_fail_before_cached_source_is_read(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            original = root / 'native_random.c'
            cached = root / 'cache' / 'native_random.c'
            original.write_text('#include "tw_prelude.h"\n')
            plan = {'source_pins': {str(original): '0' * 64}, 'include_dirs': []}
            tuning = {'patches': []}
            with self.assertRaisesRegex(ValueError, 'PLAN green source changed'):
                native.derive_cached(cached, original, plan, tuning, set(), set(), {})

    def test_db_pinned_adapter_ignores_later_mutation_of_original_path(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            original = root / 'new_80001000.c'
            cached = root / 'cached_new_80001000.c'
            green = b'int hy_80001000(void) { return 1; }\n'
            original.write_bytes(b'int hy_80001000(void) { return 9; }\n')
            cached.write_bytes(green)
            plan = {'source_pins': {str(original): native.digest(green)}, 'include_dirs': []}
            receipt = native.derive_cached(cached, original, plan, {'patches': []},
                                           set(), set(), {}, {str(original): green})
            self.assertEqual(receipt['green_source_kind'], 'db_matched_adapter')
            self.assertEqual(receipt['cached_sha256'], native.digest(green))

    def test_exact_empty_family_dot_c_gets_c_transform(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            original = root / 'families' / '.c'
            original.parent.mkdir()
            cached = root / 'cache' / '.c'
            cached.parent.mkdir()
            green = '#include "tw_prelude.h"\nhy_call_v(ctx, 0x802CE960u, 0, 0, 0, 0);\n'
            expected = native.directlink(green, set(), {0x802CE960})
            original.write_text(green)
            cached.write_text(expected)
            with patch.object(native, 'ODD_C_ORIGIN', original), \
                 patch.object(native, 'ODD_C_GREEN_SHA256', native.digest(green.encode())), \
                 patch.object(native, 'ODD_C_CACHED_SHA256', native.digest(expected.encode())), \
                 patch.object(native, 'cloned_path', lambda path: cached):
                self.assertTrue(native.is_c_implementation(
                    cached, original, native.digest(green.encode())))
                receipt = native.derive_cached(
                    cached, original,
                    {'source_pins': {str(original): native.digest(green.encode())},
                     'include_dirs': []}, {'patches': []}, set(), {0x802CE960}, {})
            self.assertEqual(receipt['cached_sha256'], native.digest(expected.encode()))

    def test_shared_r30_repair_is_one_declaration_and_hash_bound(self):
        original = b'/* own prefix */\n' + native.R30_DECLARATION + b'return;\n}\n'
        with patch.object(native, 'R30_CACHE_SHA256', native.digest(original)):
            changed = native.repair_shared_r30(original)
            self.assertEqual(changed.count(native.R30_REPAIRED), 1)
            self.assertNotIn(native.R30_DECLARATION, changed)
            with self.assertRaisesRegex(ValueError, 'differs from reviewed'):
                native.repair_shared_r30(original + b'/* changed */')
            with self.assertRaisesRegex(ValueError, 'differs from reviewed'):
                native.repair_shared_r30(changed)

    def test_retarget_clears_old_gate_claims_and_marks_prior_repair_historical(self):
        old_sha, provider_sha = 'a' * 64, 'b' * 64
        row = {'address': '0x80001000', 'kind': 'matched_c',
               'sources': ['/old/individual.c'], 'qualified': True,
               'qualification': {'E1': 'pass'}, 'gate_evidence': {'E3': 'old'},
               'provenance': {'compiled_source_sha256': old_sha,
                              'selected_adapter_sha256': old_sha,
                              'source_matches_selected_adapter': True,
                              'rules_applied': ['old tweak'],
                              'private_repair': {'receipt_path': '/old/r30.json'}}}
        receipt = {'cached_sha256': provider_sha}
        native.retarget_row(row, '/new/shared.c', 'objects/native.o', receipt, old_sha)
        self.assertEqual(row['sources'], ['/new/shared.c'])
        self.assertNotIn('qualification', row)
        self.assertNotIn('gate_evidence', row)
        self.assertNotIn('qualified', row)
        provenance = row['provenance']
        self.assertEqual(provenance['compiled_source_sha256'], provider_sha)
        self.assertFalse(provenance['source_matches_selected_adapter'])
        self.assertEqual(provenance['provider_gate_status'], 'not_gated')
        self.assertEqual(provenance['historical_provider_input']['status'],
                         'superseded_not_provider_qualification')
        self.assertNotIn('private_repair', provenance)
        self.assertEqual(native.source_adapter_comparison([row])['mismatches'], 1)
        provenance['compiled_source_sha256'] = old_sha
        provenance['source_matches_selected_adapter'] = True
        self.assertEqual(native.source_adapter_comparison([row])['mismatches'], 0)
        provenance['source_matches_selected_adapter'] = False
        with self.assertRaisesRegex(ValueError, 'disagrees'):
            native.source_adapter_comparison([row])

    def test_native_without_selected_adapter_is_explicitly_not_applicable(self):
        native_row = {'address': '0x80244C6C', 'kind': 'native',
                      'sources': ['/old/native.c'],
                      'provenance': {'selected_adapter_sha256': None,
                                     'compiled_source_sha256': 'a' * 64,
                                     'source_matches_selected_adapter': False}}
        native.retarget_row(native_row, '/new/provider.c', 'objects/provider.o',
                            {'cached_sha256': 'b' * 64}, 'a' * 64)
        self.assertIsNone(native_row['provenance']['selected_adapter_sha256'])
        self.assertIsNone(native_row['provenance']['source_matches_selected_adapter'])
        scope = native.source_adapter_comparison([native_row])
        self.assertEqual(scope, {'compared_rows': 0, 'not_applicable_rows': 1,
                                 'not_applicable_addresses': ['0x80244C6C'],
                                 'mismatches': 0})
        bad = {'address': '0x80001000', 'kind': 'matched_c',
               'sources': ['/old/matched.c'],
               'provenance': {'selected_adapter_sha256': None}}
        with self.assertRaisesRegex(ValueError, '0x80001000 matched-C'):
            native.retarget_row(bad, '/new/provider.c', 'objects/provider.o',
                                {'cached_sha256': 'b' * 64}, 'a' * 64)


if __name__ == '__main__':
    unittest.main()

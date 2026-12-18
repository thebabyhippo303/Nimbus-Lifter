# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import hashlib
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from recomp import runtime_identity as identity


def sha(data):
    return hashlib.sha256(data).hexdigest()


class RuntimeIdentityTests(unittest.TestCase):
    def test_r2_selection_does_not_require_installing_the_legacy_runtime(self):
        with tempfile.TemporaryDirectory() as temporary:
            r2=Path(temporary)/'r2';r2.mkdir()
            missing=Path(temporary)/'legacy-not-installed'
            with patch.object(identity,'LEGACY_RUNTIME',missing),patch.object(identity,'R2_RUNTIME',r2):
                self.assertEqual(identity.runtime_kind(r2),(r2,'nimbus-cpu-r2'))
                with self.assertRaises(FileNotFoundError):identity.runtime_kind(missing)

    def test_namespace_selects_runtime_and_rejects_canonical_output_on_r1(self):
        with tempfile.TemporaryDirectory() as temporary:
            old=Path(temporary)/'r1';new=Path(temporary)/'r2'
            old.mkdir();new.mkdir()
            with patch.object(identity,'LEGACY_RUNTIME',old),patch.object(identity,'R2_RUNTIME',new):
                self.assertEqual(identity.select_runtime({}),(new,'nimbus-cpu-r2'))
                self.assertEqual(identity.select_runtime({'cpu_namespace':'nimbus-r2'}),
                                 (new,'nimbus-cpu-r2'))
                self.assertEqual(identity.select_runtime({},new),(new,'nimbus-cpu-r2'))
                with self.assertRaisesRegex(ValueError,'requires the published r2'):
                    identity.select_runtime({'cpu_namespace':'nimbus-r2'},old)
                with self.assertRaisesRegex(ValueError,'unsupported emitted CPU namespace'):
                    identity.select_runtime({'cpu_namespace':'unknown'})

    def fixture_r2(self, root):
        required = (
            'README.md', 'include/common/types.h', 'include/cpu/cpu.h',
            'include/cpu/nimbus_types.h', 'include/nimbus_cpu.h',
            'include/nimbus_fp_inline.h', 'include/nimbus_prelude.h',
            'include/nimbus_types.h', 'src/nimbus_cpu.c',
            'src/nimbus_estimates.inc', 'tests/abi_layout.c',
            'tests/difftest.c', 'tests/gen_estimates.c', 'tests/host_syms.c',
            'tests/prelude_oracle_diff.c', 'tests/test_nimbus_prelude.c',
        )
        paths = list(required) + ['tests/wrap.c']
        for relative in paths:
            path = root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('owned fixture: ' + relative + '\n')
        manifest = ''.join(f'{sha((root / relative).read_bytes())}  {relative}\n'
                           for relative in sorted(paths)).encode('ascii')
        (root / 'MANIFEST.sha256').write_bytes(manifest)
        return manifest

    def test_published_r2_manifest_pins_all_files_and_primary_legacy_interfaces(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / 'nimbus-cpu-r2'
            root.mkdir()
            manifest = self.fixture_r2(root)
            digest = sha(manifest)
            with patch.object(identity, 'R2_RUNTIME', root), \
                 patch.object(identity, 'R2_MANIFEST_SHA256', digest):
                snapshot = identity.runtime_snapshot(root)
                self.assertEqual(snapshot['runtime_kind'], 'nimbus-cpu-r2')
                self.assertEqual(snapshot['manifest_sha256'], digest)
                self.assertEqual(snapshot['manifest_file_count'], 17)
                self.assertEqual(len(snapshot['files']), 17)
                self.assertEqual(snapshot['interfaces']['primary_cpu_header']['path'],
                                 str(root / 'include/nimbus_cpu.h'))
                self.assertEqual(snapshot['interfaces']['legacy_cpu_shim']['path'],
                                 str(root / 'include/cpu/cpu.h'))
                self.assertEqual(snapshot['interfaces']['legacy_types_shim']['path'],
                                 str(root / 'include/cpu/nimbus_types.h'))

    def test_published_r2_rejects_file_hash_manifest_and_roster_drift(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / 'nimbus-cpu-r2'
            root.mkdir()
            manifest = self.fixture_r2(root)
            digest = sha(manifest)
            with patch.object(identity, 'R2_RUNTIME', root), \
                 patch.object(identity, 'R2_MANIFEST_SHA256', digest):
                (root / 'src/nimbus_cpu.c').write_text('changed after publication\n')
                with self.assertRaisesRegex(ValueError, 'file hash differs'):
                    identity.runtime_snapshot(root)
                (root / 'src/nimbus_cpu.c').write_text('owned fixture: src/nimbus_cpu.c\n')
                (root / 'unmanifested.txt').write_text('extra\n')
                with self.assertRaisesRegex(ValueError, 'roster differs'):
                    identity.runtime_snapshot(root)
                (root / 'unmanifested.txt').unlink()
                with patch.object(identity, 'R2_MANIFEST_SHA256', '0' * 64):
                    with self.assertRaisesRegex(ValueError, r'MANIFEST\.sha256 identity differs'):
                        identity.runtime_snapshot(root)

    def test_owner_effects_sidecar_does_not_change_compiled_runtime_identity(self):
        with tempfile.TemporaryDirectory() as temporary:
            root=Path(temporary)/'r2';root.mkdir()
            manifest=self.fixture_r2(root)
            metadata=b'{"schema":1,"groups":[]}\n'
            with patch.object(identity,'R2_RUNTIME',root), \
                 patch.object(identity,'R2_MANIFEST_SHA256',sha(manifest)), \
                 patch.object(identity,'R2_EFFECTS_SHA256',sha(metadata)):
                before=identity.runtime_snapshot(root)
                (root/'effects.json').write_bytes(metadata)
                self.assertEqual(identity.runtime_snapshot(root),before)
                (root/'effects.json').write_bytes(metadata+b' ')
                with self.assertRaisesRegex(ValueError,'effects metadata identity differs'):
                    identity.runtime_snapshot(root)

    def test_only_the_two_owned_runtime_roots_are_selectable(self):
        with tempfile.TemporaryDirectory() as temporary:
            with self.assertRaisesRegex(ValueError, 'must be the owned'):
                identity.runtime_kind(temporary)


if __name__ == '__main__':
    unittest.main()

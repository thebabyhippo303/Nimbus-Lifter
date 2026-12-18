# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Coverage for the literal ``.c`` nested translation-source filename."""

from recomp.workspace import TOOL_ROOT
import hashlib
import subprocess
import sys
from pathlib import Path
import tempfile
import unittest

from recomp import VERSION
from recomp.license_gate import _load_similarity, _manifest_external_sources, _source_files
from recomp.replacements import parse
from recomp.source_paths import source_suffix

SIMILARITY = TOOL_ROOT / "tools" / "license-sweep" / "similarity.py"


class SourcePathTests(unittest.TestCase):
    def test_similarity_cli_imports_from_outside_repository_root(self):
        with tempfile.TemporaryDirectory() as temporary:
            result = subprocess.run([sys.executable, str(SIMILARITY), "--help"],
                                    cwd=temporary, text=True, capture_output=True, check=False)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_source_suffix_only_special_cases_literal_dot_c(self):
        self.assertEqual(source_suffix("families/.c"), ".c")
        self.assertEqual(source_suffix("families/extensionless"), "")
        self.assertEqual(source_suffix("families/unit.cpp"), ".cpp")
        self.assertEqual(source_suffix("families/unit.C"), ".C")

    def test_replacement_parser_accepts_nested_dot_c_include_and_rejects_extensionless(self):
        include = {"path": "families/.c", "sha256": "a" * 64, "role": "include",
                   "ownership": "game_derived",
                   "ownership_evidence": {"basis": "game_provenance", "reference": "owned map entry"}}
        registry = parse({"schema": 1, "replacements": [], "external_sources": [include]}, VERSION)
        self.assertEqual(registry.external_sources[0].path, "families/.c")
        invalid = dict(include, path="families/extensionless")
        with self.assertRaisesRegex(ValueError, "external dependency"):
            parse({"schema": 1, "replacements": [], "external_sources": [invalid]}, VERSION)

    def test_license_scan_discovers_and_hash_checks_dot_c_input(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            tree = root / "emitted"
            module = root / "module"
            external = root / "families"
            tree.mkdir(); module.mkdir(); external.mkdir()
            source = external / ".c"
            source.write_text("int source_probe(void) { return 0; }\n", encoding="utf-8")
            expected = hashlib.sha256(source.read_bytes()).hexdigest()
            manifest = {"external_sources": [{"path": "families/.c", "sha256": expected}]}
            manifest_path = tree / "manifest.json"
            manifest_path.write_text("{}\n", encoding="utf-8")

            self.assertEqual(_source_files([external], {".c"}), [source.resolve()])
            self.assertEqual(list(_load_similarity().files_of([external])), [source])
            rows = _manifest_external_sources(manifest, manifest_path, tree, module)
            self.assertEqual(len(rows), 1)
            self.assertEqual(rows[0]["path"], source.resolve())
            self.assertEqual(rows[0]["sha256"], expected)

            source.write_text("int source_probe(void) { return 1; }\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "hash mismatch"):
                _manifest_external_sources(manifest, manifest_path, tree, module)


if __name__ == "__main__":
    unittest.main()

# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Full-roster license evidence across bounded reference shards."""

import hashlib
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from recomp.tools import shard_license_audit as audit


class ShardedLicenseAuditTests(unittest.TestCase):
    def fixture(self, root):
        tree = root / "tree"
        funcs = tree / "funcs"
        funcs.mkdir(parents=True)
        source = funcs / "func_80001000.c"
        words = [f"name_{index:02d}" for index in range(50)]
        source.write_text(" ".join(words) + "\n")
        sha = hashlib.sha256(source.read_bytes()).hexdigest()
        manifest = {"function_count": 1, "options_hash": "shard-options",
                    "functions": [{"symbol": "func_80001000", "sha256": sha}]}
        manifest_path = tree / "manifest.json"
        manifest_path.write_text(json.dumps(manifest))
        build_dir = root / "build"
        build_dir.mkdir()
        build_path = build_dir / "BUILD.json"
        build_path.write_text(json.dumps({
            "schema": 1, "tree": str(tree.resolve()),
            "manifest_sha256": hashlib.sha256(manifest_path.read_bytes()).hexdigest(),
            "options_hash": "shard-options",
            "dependency_sha256": {str(source.resolve()): sha},
            "generated_support_sha256": {},
        }))
        references = root / "refs"
        references.mkdir()
        (references / "part-a.c").write_text(" ".join(words[:30]) + "\n")
        (references / "part-b.c").write_text(" ".join(words[19:]) + "\n")
        allow = root / "allow.json"
        allow.write_text('{"version":1,"entries":[],"runs":[]}\n')
        module = root / "module"
        module.mkdir()
        return tree, build_path, references, allow, module

    def test_cross_shard_long_run_is_not_lost(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            tree, build, refs, allow, module = self.fixture(root)
            out = root / "audit"
            plan = audit.run(tree, build, [refs], allow, out, max_ref_files=1,
                             module_root=module, plan=True)
            self.assertEqual(plan["shard_count"], 2)
            self.assertFalse(out.exists())
            with self.assertRaisesRegex(ValueError, "reference roster count differs"):
                audit.run(tree, build, [refs], allow, out, max_ref_files=1,
                          expected_ref_count=1, module_root=module)
            self.assertFalse(out.exists())
            report = audit.run(tree, build, [refs], allow, out, max_ref_files=1,
                               expected_ref_count=2, module_root=module)
            self.assertEqual(report["status"], "complete")
            self.assertFalse(report["qualified"])
            self.assertTrue(report["review_required"])
            literal = [run for run in report["long_runs"] if run["kind"] == "literal"]
            self.assertTrue(any(run["tokens"] == 50 and len(run["references"]) == 2
                                for run in literal))
            self.assertEqual(report["reference_count"], 2)
            self.assertEqual(len(json.loads((out / "ROSTER.json").read_text())["references"]), 2)
            for number in (1, 2):
                shard = json.loads((out / "shards" / f"shard-{number:04d}.json").read_text())
                self.assertEqual(shard["scope"], "partial_reference_shard")
                self.assertFalse(shard["qualification_allowed"])
                self.assertFalse(any(run["kind"] == "literal" for run in shard["scan"]["long_runs"]))
            self.assertEqual(json.loads((out / "STATUS.json").read_text())["status"], "complete")

    def test_failure_keeps_status_incomplete(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            tree, build, refs, allow, module = self.fixture(root)
            out = root / "audit"
            original = audit.gate.scan
            calls = 0

            def fail_second(*args, **kwargs):
                nonlocal calls
                calls += 1
                if calls == 2:
                    raise ValueError("second reference shard failed")
                return original(*args, **kwargs)

            with patch.object(audit.gate, "scan", side_effect=fail_second):
                with self.assertRaisesRegex(ValueError, "second reference shard failed"):
                    audit.run(tree, build, [refs], allow, out, max_ref_files=1,
                              expected_ref_count=2, module_root=module)
            status = json.loads((out / "STATUS.json").read_text())
            self.assertEqual(status["status"], "incomplete")
            self.assertEqual(status["completed_shards"], 1)
            self.assertFalse(status["qualified"])
            self.assertFalse((out / "AGGREGATE.json").exists())


if __name__ == "__main__":
    unittest.main()

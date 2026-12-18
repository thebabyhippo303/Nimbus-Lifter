# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Synthetic-only equivalence and fail-closed coverage for the reverse audit."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from recomp.tools import reverse_license_audit as reverse
from recomp.tools import shard_license_audit as baseline
from recomp.tools import compare_license_aggregates as comparison

_REAL_MEMORY_LIMIT = reverse._memory_limit


class ReverseAuditTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.tree = self.root / "tree"
        (self.tree / "funcs").mkdir(parents=True)
        self.module = self.root / "module"
        self.module.mkdir()
        self.source = self.tree / "funcs" / "sample.c"
        self.allow = self.root / "allow.json"
        self.allow.write_text('{"version": 1, "entries": [], "runs": []}')
        self.refs = self.root / "refs"
        self.refs.mkdir()
        self.build = self.root / "BUILD.json"
        self.addCleanup(patch.stopall)
        patch.object(reverse, "_memory_limit", side_effect=lambda value: value).start()

    def fixture(self, text, reference_texts):
        self.source.write_text(text)
        manifest = {"functions": [{"symbol": "sample", "sha256": baseline._sha(self.source)}],
                    "function_count": 1, "options_hash": "synthetic"}
        manifest_path = self.tree / "manifest.json"
        manifest_path.write_text(json.dumps(manifest))
        self.build.write_text(json.dumps({"tree": str(self.tree), "options_hash": "synthetic",
                                         "manifest_sha256": baseline._sha(manifest_path),
                                         "dependency_sha256": {str(self.source): baseline._sha(self.source)},
                                         "generated_support_sha256": {}}))
        for index, value in enumerate(reference_texts):
            (self.refs / f"reference-{index}.c").write_text(value)

    def run_reverse(self, name="reverse", **kwargs):
        options = {"ours": [self.source], "module_root": self.module,
                   "max_ref_files": 1, "expected_ref_count": len(list(self.refs.glob("*.c")))}
        options.update(kwargs)
        return reverse.run(None, None, [self.refs], self.allow, self.root / name, **options)

    def assert_equivalent(self, actual, expected):
        for key in ("line_findings", "long_runs", "unreviewed_line_hit_count",
                    "unreviewed_long_run_count", "unused_allowlist_hashes",
                    "unused_run_allowlist", "review_required", "source_count"):
            self.assertEqual(actual[key], expected[key], key)
        self.assertEqual([{key: value for key, value in row.items() if key != "input"}
                          for row in actual["files"]], expected["files"])

    def baseline(self):
        self.baseline_report = baseline.run(
            self.tree, self.build, [self.refs], self.allow, self.root / "baseline",
            module_root=self.module,
            expected_ref_count=len(list(self.refs.glob("*.c"))), max_ref_files=1)
        return self.baseline_report

    def test_cross_reference_union_and_line_provenance_match_sharded_audit(self):
        words = [f"own_identifier_{index}" for index in range(60)]
        common = "int shared_interface_value = 123456;"
        own = " ".join(words) + "\n" + common + "\n"
        # Each reference supplies a different portion. Their overlapping window
        # union must form a run longer than either individual portion.
        self.fixture(own, [" ".join(words[:35]) + "\n" + common,
                           " ".join(words[24:]) + "\n" + common])
        actual = self.run_reverse()
        self.assert_equivalent(actual, self.baseline())
        literal = [row for row in actual["long_runs"] if row["kind"] == "literal"]
        self.assertTrue(any(row["tokens"] >= 60 and row["reference_shards"] == [1, 2]
                            for row in literal))
        self.assertEqual(len(actual["line_findings"][0]["references"]), 2)
        self.assertFalse(actual["qualified"])
        self.assertEqual(actual["scope"], "private_own_sources")
        self.assertEqual(comparison.compare(self.baseline_report, actual), [])

    def test_identifier_and_number_masking_and_reference_excerpt_privacy(self):
        own = "\n".join(f"destination_{index} = {index + 100};" for index in range(16))
        renamed = "\n".join(f"unrelated_{index} = {index + 900};" for index in range(16))
        sentinel = "REFERENCE_PRIVATE_SENTINEL_NEVER_REPORT"
        self.fixture(own, [renamed + "\nint " + sentinel + " = 987654321;\n"])
        actual = self.run_reverse()
        self.assert_equivalent(actual, self.baseline())
        self.assertEqual(actual["files"][0]["token_share"], 0)
        self.assertEqual(actual["files"][0]["renamed_token_share"], 1)
        self.assertGreater(actual["unreviewed_long_run_count"], 0)
        for path in (self.root / "reverse").rglob("*.json"):
            self.assertNotIn(sentinel, path.read_text())

    def test_review_allowances_and_unused_entries_match(self):
        text = "\n".join(f"long_destination_{index} = {index + 100};" for index in range(16))
        self.fixture(text, [text])
        initial = self.run_reverse("initial")
        hit = initial["line_findings"][0]
        run = initial["long_runs"][0]
        self.allow.write_text(json.dumps({"version": 1, "entries": [
            {"sha256": hit["normalized_line_sha256"], "category": "generic", "reason": "synthetic"},
            {"sha256": "f" * 64, "category": "interface", "reason": "unused synthetic"}],
            "runs": [{"kind": run["kind"], "sha256": run["run_sha256"],
                      "category": "generic", "reason": "synthetic"}]}))
        actual = self.run_reverse()
        self.assert_equivalent(actual, self.baseline())
        self.assertTrue(actual["review_required"])
        self.assertIn("f" * 64, actual["unused_allowlist_hashes"])

    def test_full_mode_preserves_manifest_build_dependency_closure(self):
        self.fixture("int emitted_own_value = 123456;", ["int external_own_value = 987654;"])
        external = self.root / "external.c"
        external.write_text("int external_own_value = 987654;")
        build = json.loads(self.build.read_text())
        build["dependency_sha256"][str(external)] = baseline._sha(external)
        self.build.write_text(json.dumps(build))
        result = reverse.run(self.tree, self.build, [self.refs], self.allow, self.root / "full",
                             module_root=self.module, expected_ref_count=1)
        self.assertEqual({row["path"] for row in result["files"]},
                         {str(self.source), str(external)})
        self.assertEqual(result["line_findings"][0]["source_path"], str(external))
        self.assertFalse(result["qualified"])

    def test_reference_count_and_hash_pins_fail_before_output(self):
        self.fixture("int emitted_own_value = 123456;", ["int emitted_own_value = 123456;"])
        with self.assertRaisesRegex(ValueError, "roster count differs"):
            self.run_reverse("bad-count", expected_ref_count=2)
        self.assertFalse((self.root / "bad-count").exists())
        with self.assertRaisesRegex(ValueError, "pinned input hash differs"):
            self.run_reverse("bad-pin", expected_inputs={"allow_sha256": "0" * 64})
        self.assertFalse((self.root / "bad-pin").exists())
        first = self.run_reverse("first")
        pins = {key: first["inputs"][key] for key in reverse._PIN_KEYS if key in first["inputs"]}
        second = self.run_reverse("pinned", expected_inputs=pins)
        self.assertEqual(second["expected_inputs"], pins)

    def assert_incomplete(self, name):
        output = self.root / name
        self.assertFalse((output / "AGGREGATE.json").exists())
        status = json.loads((output / "STATUS.json").read_text())
        self.assertEqual(status["status"], "incomplete")
        self.assertFalse(status["qualified"])
        self.assertIn("error", status)

    def test_own_and_reference_and_allow_drift_fail_closed(self):
        self.fixture("int emitted_own_value = 123456;", ["int emitted_own_value = 123456;"])
        original = reverse._stream_references
        for name, target in (("own-drift", self.source),
                             ("ref-drift", self.refs / "reference-0.c"),
                             ("allow-drift", self.allow)):
            with self.subTest(name=name):
                before = target.read_text()

                def mutate(*args, **kwargs):
                    original(*args, **kwargs)
                    target.write_text(before + "\n/* synthetic drift */\n")

                with patch.object(reverse, "_stream_references", side_effect=mutate):
                    with self.assertRaises(ValueError):
                        self.run_reverse(name)
                self.assert_incomplete(name)
                target.write_text(before)

    def test_memory_cap_honors_a_lower_existing_limit_and_rejects_oversizing(self):
        with patch.object(reverse.resource, "getrlimit", return_value=(1024, 2048)), \
                patch.object(reverse.resource, "setrlimit") as setter, \
                patch.object(reverse.sys, "platform", "linux"):
            self.assertEqual(_REAL_MEMORY_LIMIT(1536), 1024)
            setter.assert_called_once_with(reverse.resource.RLIMIT_AS, (1024, 2048))
        with self.assertRaises(ValueError):
            _REAL_MEMORY_LIMIT(21 * 1024 ** 3)

    def test_new_reference_file_and_memory_exhaustion_fail_closed(self):
        self.fixture("int emitted_own_value = 123456;", ["int emitted_own_value = 123456;"])
        original = reverse._stream_references

        def add_reference(*args, **kwargs):
            original(*args, **kwargs)
            (self.refs / "new.c").write_text("int additional_reference_value = 987654;")

        with patch.object(reverse, "_stream_references", side_effect=add_reference):
            with self.assertRaisesRegex(ValueError, "reference source roster changed"):
                self.run_reverse("new-ref")
        self.assert_incomplete("new-ref")
        (self.refs / "new.c").unlink()
        with patch.object(reverse, "_own_index", side_effect=MemoryError):
            with self.assertRaises(MemoryError):
                self.run_reverse("memory")
        self.assert_incomplete("memory")


if __name__ == "__main__":
    unittest.main()

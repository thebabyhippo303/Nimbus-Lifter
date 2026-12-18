# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import hashlib
import json
from pathlib import Path
import tempfile
import unittest

from recomp.tests.compare_raw import compare_trees


def sha(data):
    return hashlib.sha256(data).hexdigest()


def make_tree(root, functions, *, version="0.1", options_hash="a" * 64):
    (root / "funcs").mkdir(parents=True)
    rows = []
    ranges = []
    for symbol, start, end, body in functions:
        source = (f"/* Nimbus {version}; options {options_hash}. "
                  "Independently emitted from guest instructions. */\n").encode() + body
        (root / "funcs" / f"{symbol}.c").write_bytes(source)
        rows.append({"symbol": symbol, "start": start, "end": end, "sha256": sha(source)})
        ranges.append([start, end])
    manifest = {
        "schema": 1,
        "version": version,
        "options_hash": options_hash,
        "options": {"ranges": ranges},
        "function_count": len(rows),
        "functions": rows,
    }
    (root / "manifest.json").write_text(json.dumps(manifest), encoding="utf-8")


class RawBodyParityTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.reference = self.root / "reference"
        self.candidate = self.root / "candidate"
        self.func = "func_80001000"
        self.body = b'#include "../generated.h"\nvoid func_80001000(NimbusCPU *cpu) {\n    return;\n}\n'

    def tearDown(self):
        self.temporary.cleanup()

    def trees(self, candidate_body=None):
        functions = [(self.func, 0x80001000, 0x80001004, self.body)]
        make_tree(self.reference, functions, version="raw004", options_hash="a" * 64)
        make_tree(self.candidate,
                  [(self.func, 0x80001000, 0x80001004,
                    self.body if candidate_body is None else candidate_body)],
                  version="raw005", options_hash="b" * 64)

    def test_only_known_first_line_identity_comment_is_ignored(self):
        self.trees()
        report = compare_trees(self.reference, self.candidate)
        self.assertTrue(report["pass"])
        self.assertEqual(report["changed_functions"], [])
        self.assertNotEqual(report["reference"]["options_hash"], report["candidate"]["options_hash"])
        self.assertEqual(report["reference"]["identity_comments"][0]["version"], "raw004")

    def test_function_body_change_fails_and_reports_symbol_and_hashes_only(self):
        self.trees(self.body.replace(b"return;", b"cpu->pc = 4;\n    return;"))
        report = compare_trees(self.reference, self.candidate)
        self.assertFalse(report["pass"])
        self.assertEqual([row["symbol"] for row in report["changed_functions"]], [self.func])
        self.assertIn("reference_body_sha256", report["changed_functions"][0])
        self.assertNotIn("body", report["changed_functions"][0])

    def test_manifest_coverage_and_source_hash_mismatches_fail(self):
        self.trees()
        candidate_manifest_path = self.candidate / "manifest.json"
        manifest = json.loads(candidate_manifest_path.read_text(encoding="utf-8"))
        manifest["function_count"] = 2
        manifest["options"]["ranges"].append([0x80002000, 0x80002004])
        candidate_manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
        source_path = self.candidate / "funcs" / f"{self.func}.c"
        source_path.write_bytes(source_path.read_bytes() + b"/* changed */\n")

        report = compare_trees(self.reference, self.candidate)
        self.assertFalse(report["pass"])
        self.assertTrue(any("function_count" in error for error in report["validation_errors"]))
        self.assertTrue(any("SHA-256 mismatch" in error for error in report["validation_errors"]))

    def test_changed_range_fails_even_when_body_bytes_match(self):
        self.trees()
        path=self.candidate/'manifest.json'
        manifest=json.loads(path.read_text())
        manifest['functions'][0]['end']+=4
        manifest['options']['ranges'][0][1]+=4
        path.write_text(json.dumps(manifest))
        report=compare_trees(self.reference,self.candidate)
        self.assertFalse(report['pass'])
        self.assertEqual(report['changed_ranges'],[self.func])
        self.assertEqual(report['changed_functions'],[])


if __name__ == "__main__":
    unittest.main()

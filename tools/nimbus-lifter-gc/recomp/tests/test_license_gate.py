# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import hashlib
import io
import json
from pathlib import Path
import tempfile
import unittest
from contextlib import redirect_stdout

from recomp.license_gate import _build_sources, _print_report, normalized_line_sha, scan, validate_m1_report


class LicenseGateTests(unittest.TestCase):
    def test_m1_threshold_is20_and_historical40_stays_explicit(self):
        source=' '.join(['int','sample','(',')','{','return']+['value','+']*8+['0',';','}'])+'\n'
        with tempfile.TemporaryDirectory() as temporary:
            tree,refs,own,allow,reference,target=self.make_inputs(Path(temporary))
            reference.write_text(source);target.write_text(source)
            allow.write_text('{"version":1,"entries":[],"runs":[]}')
            current=scan(tree,(refs,),allow,module_root=own)
            historical=scan(tree,(refs,),allow,module_root=own,long_run_tokens=40)
            self.assertEqual(current['long_run_threshold_tokens'],20)
            self.assertGreater(current['long_run_count'],0)
            self.assertEqual(historical['long_run_threshold_tokens'],40)
            self.assertEqual(historical['long_run_count'],0)
            self.assertEqual(current['allowlist']['line_entries'],0)
            self.assertEqual(current['allowlist']['run_entries'],0)
            with self.assertRaises(ValueError):
                scan(tree,(refs,),allow,module_root=own,long_run_tokens=11)

    def test_m1_validator_refuses_old_threshold_allowances_or_other_build(self):
        report={'long_run_threshold_tokens':20,'allowlist':{'line_entries':0,'run_entries':0},
                'manifest':{'sha256':'a'*64},'build':{'sha256':'b'*64},'source_count':1,
                'review_required':False,'long_run_count':0,'unreviewed_long_run_count':0}
        validate_m1_report(report,manifest_sha256='a'*64,build_sha256='b'*64)
        for changed in (report|{'long_run_threshold_tokens':40},
                        report|{'allowlist':{'line_entries':1,'run_entries':0}},
                        report|{'build':None}, report|{'review_required':True},
                        report|{'long_run_count':1}):
            with self.assertRaises(ValueError):
                validate_m1_report(changed,manifest_sha256='a'*64,build_sha256='b'*64)
        with self.assertRaises(ValueError):
            validate_m1_report(report,manifest_sha256='c'*64,build_sha256='b'*64)

    def make_inputs(self, root: Path):
        tree = root / "emitted"
        refs = root / "refs"
        own = root / "module"
        tree.mkdir()
        refs.mkdir()
        own.mkdir()
        funcs = tree / "funcs"
        funcs.mkdir()
        emitted = funcs / "func_80000000.c"
        emitted_text = "int emitted_function(void) { return 0; }\n"
        emitted.write_text(emitted_text, encoding="utf-8")
        manifest = {"function_count": 1, "options_hash": "options-test", "functions": [{
            "symbol": "func_80000000",
            "sha256": hashlib.sha256(emitted_text.encode()).hexdigest(),
        }]}
        (tree / "manifest.json").write_text(json.dumps(manifest), encoding="utf-8")
        allow = root / "allow.json"
        ref_file = refs / "reference.c"
        own_file = tree / "unit.c"
        return tree, refs, own, allow, ref_file, own_file

    def make_build(self, root, tree):
        build_dir = root / "build"
        bridge_dir = build_dir / "bridge"
        bridge_dir.mkdir(parents=True)
        names = {
            "nimbus_hy_rt.h": "#define HY_RT 1\n",
            "tw_prelude.h": "#define TW_PRELUDE 1\n",
            "hy_rt_nimbus.c": "int hy_rt_nimbus(void) { return 0; }\n",
            "bridge_fcontext_nimbus.c": "int bridge_fcontext(void) { return 0; }\n",
            "hy_fn_table_nimbus.c": "int hy_fn_table(void) { return 0; }\n",
            "bridge_compat_nimbus.c": "int bridge_compat(void) { return 0; }\n",
            "dc_yield_reach.h": "#define DC_YIELD_REACH 1\n",
        }
        generated = {}
        for name, text in names.items():
            target = bridge_dir / name
            target.write_text(text, encoding="utf-8")
            generated[name] = hashlib.sha256(target.read_bytes()).hexdigest()
        manifest_path = tree / "manifest.json"
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        manifest["context"] = {"bridge_inputs": {name: {} for name in (
            "bridge_source", "runtime_source", "runtime_header", "prelude_header")}}
        manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
        dependencies = {
            str((tree / "funcs" / "func_80000000.c").resolve()): hashlib.sha256(
                (tree / "funcs" / "func_80000000.c").read_bytes()).hexdigest()
        }
        dependencies.update({str((bridge_dir / name).resolve()): digest
                             for name, digest in generated.items()})
        build = {
            "schema": 1,
            "tree": str(tree.resolve()),
            "manifest_sha256": hashlib.sha256(manifest_path.read_bytes()).hexdigest(),
            "options_hash": manifest["options_hash"],
            "dependency_sha256": dependencies,
            "generated_support_sha256": generated,
        }
        build_path = build_dir / "BUILD.json"
        build_path.write_text(json.dumps(build), encoding="utf-8")
        return build_path, generated

    def test_unreviewed_line_reports_only_own_excerpt_and_reference_provenance(self):
        line = "int toolkit_unique_value = 12345;"
        with tempfile.TemporaryDirectory() as tmp:
            tree, refs, own, allow, ref_file, own_file = self.make_inputs(Path(tmp))
            ref_file.write_text(line + "\nGPL_REFERENCE_ONLY_TEXT must stay private\n", encoding="utf-8")
            own_file.write_text(line + "\n", encoding="utf-8")
            (own / "core.py").write_text("def independent_nimbus_code():\n    return 7\n",
                                          encoding="utf-8")
            allow.write_text('{"version":1,"entries":[]}\n', encoding="utf-8")

            report = scan(tree, (refs,), allow, module_root=own)
            hit = next(h for f in report["files"] for h in f["line_hits"])
            self.assertEqual(hit["text"], line)
            self.assertEqual(hit["review"], "unreviewed")
            self.assertEqual(hit["reference_path"], str(ref_file.resolve()))
            self.assertEqual(hit["reference_sha256"], hashlib.sha256(ref_file.read_bytes()).hexdigest())
            rendered = json.dumps(report)
            self.assertNotIn("GPL_REFERENCE_ONLY_TEXT", rendered)
            self.assertTrue(report["review_required"])
            self.assertEqual(report["unreviewed_line_hit_count"], 1)

    def test_exact_line_allowlist_requires_reason_and_unused_entries_are_reported(self):
        line = "struct ABIType { int field; };"
        with tempfile.TemporaryDirectory() as tmp:
            tree, refs, own, allow, ref_file, own_file = self.make_inputs(Path(tmp))
            ref_file.write_text(line + "\n", encoding="utf-8")
            own_file.write_text(line + "\n", encoding="utf-8")
            allowed_hash = normalized_line_sha(line)
            stale_hash = "f" * 64
            allow.write_text(json.dumps({"version": 1, "entries": [
                {"sha256": allowed_hash, "category": "interface", "reason": "required ABI field"},
                {"sha256": stale_hash, "category": "generic", "reason": "stale sample"},
            ]}), encoding="utf-8")

            report = scan(tree, (refs,), allow, module_root=own)
            hit = next(hit for file in report["files"] for hit in file["line_hits"])
            self.assertEqual(hit["review"], "allowed")
            self.assertEqual(hit["category"], "interface")
            self.assertEqual(report["unused_allowlist_hashes"], [stale_hash])
            self.assertTrue(report["review_required"])

    def test_long_matching_run_is_flagged_and_hash_is_reported(self):
        tokens = ["int", "f", "(", ")", "{"] + ["value", "+"] * 22 + ["0", ";", "}"]
        source = " ".join(tokens) + "\n"
        with tempfile.TemporaryDirectory() as tmp:
            tree, refs, own, allow, ref_file, own_file = self.make_inputs(Path(tmp))
            ref_file.write_text(source, encoding="utf-8")
            own_file.write_text(source, encoding="utf-8")
            allow.write_text('{"version":1,"entries":[]}\n', encoding="utf-8")

            report = scan(tree, (refs,), allow, module_root=own)
            self.assertTrue(report["long_run_count"] >= 1)
            self.assertTrue(report["review_required"])
            self.assertRegex(report["long_runs"][0]["run_sha256"], r"^[0-9a-f]{64}$")
            self.assertEqual(report["long_runs"][0]["reference_path"], str(ref_file.resolve()))

    def test_exact_run_hash_allowlist_can_review_literal_and_renamed_runs(self):
        tokens = ["int", "f", "(", ")", "{"] + ["value", "+"] * 22 + ["0", ";", "}"]
        source = " ".join(tokens) + "\n"
        with tempfile.TemporaryDirectory() as tmp:
            tree, refs, own, allow, ref_file, own_file = self.make_inputs(Path(tmp))
            ref_file.write_text(source, encoding="utf-8")
            own_file.write_text(source, encoding="utf-8")
            allow.write_text('{"version":1,"entries":[],"runs":[]}\n', encoding="utf-8")

            findings = scan(tree, (refs,), allow, module_root=own)
            line_hashes = sorted({hit["normalized_line_sha256"]
                                  for file in findings["files"] for hit in file["line_hits"]})
            run_rows = [{"kind": run["kind"], "sha256": run["run_sha256"],
                         "category": "generic", "reason": "reviewed compiler boilerplate"}
                        for run in findings["long_runs"]]
            entries = [{"sha256": digest, "category": "generic", "reason": "reviewed exact line"}
                       for digest in line_hashes]
            allow.write_text(json.dumps({"version": 1, "entries": entries, "runs": run_rows}),
                             encoding="utf-8")
            reviewed = scan(tree, (refs,), allow, module_root=own)
            self.assertTrue(reviewed["long_runs"])
            self.assertTrue(all(row["review"] == "allowed" for row in reviewed["long_runs"]))
            self.assertFalse(reviewed["review_required"])

    def test_manifest_external_hand_source_is_scanned_and_hashed(self):
        line = "int hand_external_symbol = 991;"
        with tempfile.TemporaryDirectory() as tmp:
            tree, refs, own, allow, ref_file, own_file = self.make_inputs(Path(tmp))
            ref_file.write_text(line + "\n", encoding="utf-8")
            external = Path(tmp) / "hand" / "unit.c"
            external.parent.mkdir()
            external.write_text(line + "\n", encoding="utf-8")
            manifest_path = tree / "manifest.json"
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
            manifest["external_sources"] = [{
                "path": str(external),
                "sha256": hashlib.sha256(external.read_bytes()).hexdigest(),
                "role": "hand",
            }]
            manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
            allow.write_text('{"version":1,"entries":[]}\n', encoding="utf-8")

            report = scan(tree, (refs,), allow, module_root=own)
            source_row = next(row for row in report["files"] if row["path"] == str(external))
            self.assertEqual(source_row["input"]["role"], "manifest_external")
            self.assertEqual(source_row["sha256"], hashlib.sha256(external.read_bytes()).hexdigest())
            self.assertEqual(source_row["input"]["manifest_path"], str(manifest_path.resolve()))

    def test_build_generated_support_is_scanned_with_build_provenance(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            tree, refs, own, allow, ref_file, own_file = self.make_inputs(root)
            ref_file.write_text("int bridge_compat(void) { return 0; }\n", encoding="utf-8")
            own_file.write_text("int own_unit(void) { return 1; }\n", encoding="utf-8")
            allow.write_text('{"version":1,"entries":[]}\n', encoding="utf-8")
            build_path, _ = self.make_build(root, tree)

            report = scan(tree, (refs,), allow, module_root=own, build_path=build_path)
            generated = next(row for row in report["files"]
                             if row["input"]["role"] == "build_generated_support")
            self.assertEqual(generated["input"]["build_path"], str(build_path.resolve()))
            self.assertEqual(generated["input"]["build_entry"],
                             "generated_support_sha256.bridge_compat_nimbus.c")
            self.assertEqual(report["build"]["options_hash"], "options-test")
            self.assertTrue(generated["line_hits"])
            self.assertTrue(report["review_required"])

    def test_build_code_dependencies_outside_tree_are_verified_and_scanned(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            tree, refs, own, allow, ref_file, _ = self.make_inputs(root)
            runtime = root / "runtime" / "src"
            runtime.mkdir(parents=True)
            sources = {
                runtime / "nimbus_cpu.c": "int runtime_dependency_probe = 31337;\n",
                runtime / "nimbus_estimates.inc": "static const int estimate_dependency_probe = 19;\n",
                runtime / "entry.S": ".globl assembly_dependency_probe\n",
            }
            for path, contents in sources.items():
                path.write_text(contents, encoding="utf-8")
            metadata = runtime / "estimates.json"
            metadata.write_text('{"own_data":true}\n', encoding="utf-8")
            ref_file.write_text("".join(sources.values()), encoding="utf-8")
            allow.write_text('{"version":1,"entries":[]}\n', encoding="utf-8")
            build_path, _ = self.make_build(root, tree)
            build = json.loads(build_path.read_text(encoding="utf-8"))
            for path in (*sources, metadata):
                build["dependency_sha256"][str(path.resolve())] = hashlib.sha256(path.read_bytes()).hexdigest()
            build_path.write_text(json.dumps(build), encoding="utf-8")

            report = scan(tree, (refs,), allow, module_root=own, build_path=build_path)
            by_path = {row["path"]: row for row in report["files"]}
            for path in sources:
                row = by_path[str(path.resolve())]
                source = row["input"]
                self.assertEqual(source["role"], "build_dependency")
                self.assertEqual(source["build_path"], str(build_path.resolve()))
                self.assertEqual(source["build_entry_path"], str(path.resolve()))
                self.assertEqual(source["build_entry_sha256"], hashlib.sha256(path.read_bytes()).hexdigest())
                self.assertTrue(row["line_hits"])
            self.assertNotIn(str(metadata.resolve()), by_path)
            self.assertEqual(report["build"]["build_dependency_count"], 3)

            original = sources[runtime / "nimbus_cpu.c"]
            (runtime / "nimbus_cpu.c").write_text("int runtime_dependency_probe = 0;\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "dependency hash mismatch"):
                scan(tree, (refs,), allow, module_root=own, build_path=build_path)
            (runtime / "nimbus_cpu.c").write_text(original, encoding="utf-8")
            metadata.write_text('{"own_data":false}\n', encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "dependency hash mismatch"):
                scan(tree, (refs,), allow, module_root=own, build_path=build_path)

    def test_build_rejects_changed_or_omitted_generated_support(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            tree, refs, own, allow, ref_file, own_file = self.make_inputs(root)
            ref_file.write_text("int bridge_compat(void) { return 0; }\n", encoding="utf-8")
            own_file.write_text("int own_unit(void) { return 1; }\n", encoding="utf-8")
            allow.write_text('{"version":1,"entries":[]}\n', encoding="utf-8")
            build_path, generated = self.make_build(root, tree)
            source = build_path.parent / "bridge" / "bridge_compat_nimbus.c"

            source.write_text("int bridge_compat(void) { return 9; }\n", encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "generated bridge support hash mismatch"):
                scan(tree, (refs,), allow, module_root=own, build_path=build_path)

            source.write_text("int bridge_compat(void) { return 0; }\n", encoding="utf-8")
            build = json.loads(build_path.read_text(encoding="utf-8"))
            del build["generated_support_sha256"]["bridge_compat_nimbus.c"]
            build_path.write_text(json.dumps(build), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "omits or adds generated bridge support"):
                scan(tree, (refs,), allow, module_root=own, build_path=build_path)

    def test_build_options_and_tree_dependencies_must_match_manifest(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            tree, refs, own, allow, ref_file, own_file = self.make_inputs(root)
            ref_file.write_text("int reference_value = 42;\n", encoding="utf-8")
            own_file.write_text("int own_unit(void) { return 1; }\n", encoding="utf-8")
            allow.write_text('{"version":1,"entries":[]}\n', encoding="utf-8")
            build_path, _ = self.make_build(root, tree)
            build = json.loads(build_path.read_text(encoding="utf-8"))
            build["options_hash"] = "different-options"
            build_path.write_text(json.dumps(build), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "options_hash"):
                scan(tree, (refs,), allow, module_root=own, build_path=build_path)

            build["options_hash"] = "options-test"
            build["dependency_sha256"] = {}
            build_path.write_text(json.dumps(build), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "omits or changes emitted tree dependency"):
                scan(tree, (refs,), allow, module_root=own, build_path=build_path)

    def test_build_requires_manifest_tree_and_generated_dependency_identity(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            tree, *_ = self.make_inputs(root)
            build_path, _ = self.make_build(root, tree)
            manifest_path = tree / "manifest.json"
            manifest = json.loads(manifest_path.read_text())
            original = json.loads(build_path.read_text())
            for key, value, error in (
                ("manifest_sha256", None, "manifest_sha256"),
                ("manifest_sha256", "f" * 64, "manifest_sha256"),
                ("tree", str(root / "another-tree"), "tree does not match"),
            ):
                with self.subTest(key=key, value=value):
                    build = dict(original)
                    if value is None:
                        del build[key]
                    else:
                        build[key] = value
                    build_path.write_text(json.dumps(build))
                    with self.assertRaisesRegex(ValueError, error):
                        _build_sources(build_path, manifest, manifest_path, tree)
            for digest in (None, "f" * 64):
                with self.subTest(generated_dependency=digest):
                    build = dict(original)
                    dependencies = dict(original["dependency_sha256"])
                    source = str((build_path.parent / "bridge" / "dc_yield_reach.h").resolve())
                    if digest is None:
                        del dependencies[source]
                    else:
                        dependencies[source] = digest
                    build["dependency_sha256"] = dependencies
                    build_path.write_text(json.dumps(build))
                    with self.assertRaisesRegex(ValueError, "generated bridge dependency"):
                        _build_sources(build_path, manifest, manifest_path, tree)
            build_path.write_text(json.dumps(original))
            rows, receipt = _build_sources(build_path, manifest, manifest_path, tree)
            self.assertEqual(len(rows), 7)
            self.assertEqual(receipt["generated_support_count"], 7)

    def test_modern_build_binds_allocator_trace_header_but_legacy_fixture_stays_seven(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            tree, *_ = self.make_inputs(root)
            build_path, _ = self.make_build(root, tree)
            trace = build_path.parent / "bridge" / "nimbus_allocator_trace.h"
            trace.write_text("#define NIMBUS_ALLOCATOR_TRACE_HEADER 1\n", encoding="utf-8")
            build = json.loads(build_path.read_text(encoding="utf-8"))
            digest = hashlib.sha256(trace.read_bytes()).hexdigest()
            build["allocator_trace"] = False
            build["generated_support_sha256"][trace.name] = digest
            build["dependency_sha256"][str(trace.resolve())] = digest
            build_path.write_text(json.dumps(build), encoding="utf-8")
            manifest_path = tree / "manifest.json"
            manifest = json.loads(manifest_path.read_text(encoding="utf-8"))

            rows, receipt = _build_sources(build_path, manifest, manifest_path, tree)
            self.assertEqual(receipt["generated_support_count"], 8)
            self.assertIn(trace.resolve(), {row["path"] for row in rows})

            build["generated_support_sha256"].pop(trace.name)
            build["dependency_sha256"].pop(str(trace.resolve()))
            build_path.write_text(json.dumps(build), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "omits or adds generated bridge support"):
                _build_sources(build_path, manifest, manifest_path, tree)

            build["generated_support_sha256"][trace.name] = digest
            build["dependency_sha256"][str(trace.resolve())] = digest
            build["allocator_trace"] = "false"
            build_path.write_text(json.dumps(build), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "allocator_trace flag must be boolean"):
                _build_sources(build_path, manifest, manifest_path, tree)

    def test_build_accepts_raw_tree_without_bridge_support(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            tree, *_ = self.make_inputs(root)
            build_path, _ = self.make_build(root, tree)
            manifest_path = tree / "manifest.json"
            manifest = json.loads(manifest_path.read_text())
            manifest["context"] = {}
            manifest_path.write_text(json.dumps(manifest))
            build = json.loads(build_path.read_text())
            build["manifest_sha256"] = hashlib.sha256(manifest_path.read_bytes()).hexdigest()
            for source in build["generated_support_sha256"]:
                del build["dependency_sha256"][str((build_path.parent / "bridge" / source).resolve())]
            build["generated_support_sha256"] = {}
            build_path.write_text(json.dumps(build))
            rows, receipt = _build_sources(build_path, manifest, manifest_path, tree)
            self.assertEqual(rows, [])
            self.assertEqual(receipt["generated_support_count"], 0)

    def test_missing_reference_and_empty_unmanifested_tree_fail_closed(self):
        with tempfile.TemporaryDirectory() as tmp:
            tree, refs, own, allow, ref_file, own_file = self.make_inputs(Path(tmp))
            ref_file.write_text("int reference_value = 42;\n", encoding="utf-8")
            allow.write_text('{"version":1,"entries":[]}\n', encoding="utf-8")
            with self.assertRaises(ValueError):
                scan(tree, (refs / "missing.c", refs), allow, module_root=own)
            empty_tree = Path(tmp) / "empty"
            empty_tree.mkdir()
            with self.assertRaises(ValueError):
                scan(empty_tree, (refs,), allow, module_root=own)

    def test_console_findings_are_bounded_and_deduplicated_by_hash(self):
        hits = [{"normalized_line_sha256": f"{i:064x}", "review": "unreviewed",
                 "line": i + 1, "text": f"own line {i}", "reference_path": "/refs/ref.c"}
                for i in range(8)]
        report = {"source_count": 1, "references": [{"path": "/refs/ref.c"}],
                  "unreviewed_line_hit_count": 8, "unreviewed_long_run_count": 0,
                  "files": [{"path": "/own/unit.c", "line_hits": hits}],
                  "long_runs": [], "unused_allowlist_hashes": [],
                  "unused_run_allowlist": []}
        output = io.StringIO()
        with redirect_stdout(output):
            _print_report(report, out=Path("report.json"), show=2)
        rendered = output.getvalue()
        self.assertEqual(rendered.count("REVIEW REQUIRED:"), 2)
        self.assertIn("additional unique findings", rendered)

    def test_bad_allow_categories_fail_closed(self):
        with tempfile.TemporaryDirectory() as tmp:
            tree, refs, own, allow, ref_file, own_file = self.make_inputs(Path(tmp))
            ref_file.write_text("", encoding="utf-8")
            own_file.write_text("", encoding="utf-8")
            allow.write_text(json.dumps({"version": 1, "entries": [{
                "sha256": "a" * 64, "category": "path-exclusion", "reason": "hide it",
            }]}), encoding="utf-8")
            with self.assertRaises(ValueError):
                scan(tree, (refs,), allow, module_root=own)


if __name__ == "__main__":
    unittest.main()

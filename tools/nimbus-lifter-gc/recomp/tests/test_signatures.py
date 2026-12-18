# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import hashlib
import json
import struct
import tempfile
import unittest
from pathlib import Path

from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange
from recomp.frontend.signatures import (
    Database, Signature, build_database, exact_bytes_match, fingerprint,
    exact_sha256, identify, main, score,
)
from recomp.tests.test_frontend import image_bytes


def words(*values):
    return struct.pack(">" + "I" * len(values), *values)


def branch_i(displacement, link=0):
    return (18 << 26) | (displacement & 0x03FFFFFC) | link


def branch_bc(displacement, bo=12, bi=2, link=0, absolute=0):
    return ((16 << 26) | (bo << 21) | (bi << 16) |
            (displacement & 0xFFFC) | (absolute << 1) | link)


class SignatureTests(unittest.TestCase):
    def test_named_map_build_excludes_synthetic_names_and_roundtrips(self):
        base = 0x80001000
        code = words(0x38600001, 0x4E800020, 0x38600002, 0x4E800020)
        image = Image((Section(0, base, code, True),), base)
        functions = (
            FunctionRange(base, base + 8, "OSInit"),
            FunctionRange(base + 8, base + 16, "func_80001008"),
            FunctionRange(base + 16, base + 16, "gap", "gap"),
        )
        db = build_database(image, functions, provenance="fixture.map + fixture.dol")
        self.assertEqual([entry.name for entry in db.entries], ["OSInit"])
        serialized = db.to_json()
        self.assertEqual(Database.from_json(serialized), db)
        self.assertEqual(Database.from_json(serialized).to_json(), serialized)
        self.assertEqual(db.entries[0].exact_sha256, hashlib.sha256(code[:8]).hexdigest())

    def test_size_mismatch_and_unknown_bytes_do_not_match(self):
        base = 0x80001000
        code = words(0x38600001, 0x4E800020)
        image = Image((Section(0, base, code, True),), base)
        db = build_database(image, (FunctionRange(base, base + 8, "OSInit"),),
                            provenance="fixture MAP/DOL")
        self.assertEqual(identify(db, code[:4], base).status, "no_match")
        self.assertEqual(identify(db, words(0x38600002, 0x4E800020), base).status, "no_match")

    def test_duplicate_fingerprint_with_different_names_is_ambiguous(self):
        base = 0x80001000
        code = words(0x38600001, 0x4E800020)
        image = Image((Section(0, base, code + code, True),), base)
        db = build_database(image, (
            FunctionRange(base, base + 8, "OSInit"),
            FunctionRange(base + 8, base + 16, "GXInit"),
        ), provenance="fixture MAP/DOL")
        result = identify(db, code, 0x80002000)
        self.assertEqual(result.status, "ambiguous")
        self.assertEqual(result.candidates, ("GXInit", "OSInit"))
        self.assertIsNone(result.name)

    def test_external_relative_branch_relocation_is_normalized(self):
        original_address = 0x80001000
        moved_address = 0x81001000
        original = words(branch_i(0x100), 0x4E800020)
        moved = words(branch_i(-0x204), 0x4E800020)
        self.assertEqual(fingerprint(original, original_address),
                         fingerprint(moved, moved_address))
        entry = Signature("OSYieldThread", 8, fingerprint(original, original_address),
                          exact_sha256(original), original_address, "fixture MAP/DOL")
        db = Database((entry,))
        self.assertEqual(identify(db, moved, moved_address).status, "no_match")
        normalized = identify(db, moved, moved_address, allow_normalized=True)
        self.assertEqual(normalized.status, "normalized")
        self.assertEqual(normalized.name, "OSYieldThread")
        # Fingerprint relocation is not enough to authorize a hand unit.
        self.assertFalse(exact_bytes_match(db, "OSYieldThread", moved))
        self.assertTrue(exact_bytes_match(db, "OSYieldThread", original))
        colliding = Signature("OtherLibraryName", 8,
                              fingerprint(moved, moved_address), exact_sha256(moved),
                              moved_address, "second MAP/DOL")
        conflicting_db = Database((entry, colliding))
        conflict = identify(conflicting_db, original, original_address)
        self.assertEqual(conflict.status, "ambiguous")
        self.assertEqual(conflict.candidates,
                         ("OSYieldThread", "OtherLibraryName"))

    def test_internal_branch_offset_and_branch_flags_are_preserved(self):
        address = 0x80001000
        # Branch at +0 to +8 inside the function. The displacement remains part
        # of the fingerprint when the body is moved to another address.
        local = words(branch_i(8, link=1), 0x60000000, 0x4E800020)
        shifted_local = words(branch_i(8, link=1), 0x60000000, 0x4E800020)
        self.assertEqual(fingerprint(local, address),
                         fingerprint(shifted_local, 0x81001000))
        self.assertNotEqual(fingerprint(local, address),
                            fingerprint(words(branch_i(4, link=1), 0x60000000,
                                              0x4E800020), address))
        self.assertNotEqual(fingerprint(words(branch_i(0x100, link=1), 0x4E800020), address),
                            fingerprint(words(branch_i(0x100, link=0), 0x4E800020), address))

    def test_bc_normalizes_only_displacement_and_preserves_control_fields(self):
        address = 0x80001000
        first = words(branch_bc(0x100, bo=12, bi=2), 0x4E800020)
        relocated = words(branch_bc(-0x204, bo=12, bi=2), 0x4E800020)
        self.assertEqual(fingerprint(first, address), fingerprint(relocated, 0x81001000))
        self.assertNotEqual(fingerprint(first, address),
                            fingerprint(words(branch_bc(-0x204, bo=13, bi=2),
                                              0x4E800020), 0x81001000))
        self.assertNotEqual(fingerprint(first, address),
                            fingerprint(words(branch_bc(-0x204, bo=12, bi=3),
                                              0x4E800020), 0x81001000))
        # AA makes the target absolute, so the apparent displacement remains.
        absolute = words(branch_bc(0x100, bo=12, bi=2, absolute=1), 0x4E800020)
        self.assertNotEqual(
            fingerprint(absolute, address),
            fingerprint(words(branch_bc(-0x204, bo=12, bi=2, absolute=1),
                              0x4E800020), 0x81001000))

    def test_database_rejects_malformed_hash_and_wrapping_entry(self):
        base = 0x80001000
        code = words(0x38600001, 0x4E800020)
        image = Image((Section(0, base, code, True),), base)
        db = build_database(image, (FunctionRange(base, base + 8, "OSInit"),),
                            provenance="fixture MAP/DOL")
        raw = json.loads(db.to_json())
        raw["entries"][0]["fingerprint"] = 7
        with self.assertRaises(ValueError):
            Database.from_json(json.dumps(raw))
        raw = json.loads(db.to_json())
        raw["entries"][0]["address"] = 0xFFFFFFFC
        with self.assertRaises(ValueError):
            Database.from_json(json.dumps(raw))

    def test_boundary_target_is_external_and_marked_distinct_from_self_branch(self):
        address = 0x80001000
        # +8 lands exactly at the exclusive end of this two-instruction body.
        outside = words(branch_i(8), 0x4E800020)
        self_branch = words(branch_i(0), 0x4E800020)
        self.assertNotEqual(fingerprint(outside, address), fingerprint(self_branch, address))

    def test_score_counts_wrong_name_as_false_positive_and_false_negative(self):
        base = 0x80001000
        code = words(0x38600001, 0x4E800020)
        image = Image((Section(0, base, code, True),), base)
        db = build_database(image, (FunctionRange(base, base + 8, "OSInit"),),
                            provenance="fixture MAP/DOL")
        report = score(db, (("WrongName", code, base),))
        self.assertEqual(report["true_positive"], 0)
        self.assertEqual(report["false_positive"], 1)
        self.assertEqual(report["false_negative"], 1)
        self.assertEqual(report["precision"], 0.0)
        self.assertEqual(report["recall"], 0.0)

    def test_score_reports_precision_recall_ambiguity_and_no_match(self):
        base = 0x80001000
        known = words(0x38600001, 0x4E800020)
        image = Image((Section(0, base, known + known, True),), base)
        db = build_database(image, (
            FunctionRange(base, base + 8, "OSInit"),
            FunctionRange(base + 8, base + 16, "GXInit"),
        ), provenance="fixture MAP/DOL")
        report = score(db, (
            ("OSInit", known, 0x81001000),
            ("Unknown", known, 0x81002000),  # known fingerprint but conflicting candidate names
            ("Other", words(0x60000000, 0x4E800020), 0x81003000),
        ))
        self.assertEqual(report["ambiguous"], 2)
        self.assertEqual(report["no_match"], 1)
        self.assertEqual(report["false_negative"], 3)
        self.assertIsNone(report["precision"])
        self.assertEqual(report["recall"], 0.0)

    def test_cli_build_score_provenance_and_fresh_output(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            dol_path, map_path = root / "input.dol", root / "input.map"
            database_path, report_path = root / "signatures.json", root / "score.json"
            dol_path.write_bytes(image_bytes())
            map_path.write_text("80001000 00000008 OSInit\n", encoding="utf-8")
            self.assertEqual(main(["build", "--dol", str(dol_path), "--map", str(map_path),
                                   "--out", str(database_path)]), 0)
            database = Database.from_json(database_path.read_text(encoding="utf-8"))
            self.assertIn("dol_sha256=", database.entries[0].provenance)
            self.assertIn("map_sha256=", database.entries[0].provenance)
            self.assertEqual(main(["score", "--dol", str(dol_path), "--map", str(map_path),
                                   "--database", str(database_path), "--out", str(report_path)]), 0)
            report = json.loads(report_path.read_text(encoding="utf-8"))
            self.assertEqual(report["mode"], "exact")
            self.assertEqual(report["comparison"], "training_image_overlap")
            self.assertEqual(report["truth_positive_count"], 1)
            self.assertEqual(report["predictions"], 1)
            self.assertEqual(report["precision"], 1.0)
            self.assertEqual(report["recall"], 1.0)
            self.assertNotIn("code", report["cases"][0])
            with self.assertRaises(SystemExit):
                main(["build", "--dol", str(dol_path), "--map", str(map_path),
                      "--out", str(database_path)])

    def test_cli_normalized_mode_and_heldout_image_are_explicit(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            train_dol, heldout_dol = root / "train.dol", root / "heldout.dol"
            map_path = root / "names.map"
            database_path = root / "signatures.json"
            exact_report, normalized_report = root / "exact.json", root / "normalized.json"
            train_dol.write_bytes(image_bytes((branch_i(0x100), 0x4E800020)))
            heldout_dol.write_bytes(image_bytes((branch_i(-0x100), 0x4E800020)))
            map_path.write_text("80001000 00000008 OSYieldThread\n", encoding="utf-8")
            main(["build", "--dol", str(train_dol), "--map", str(map_path),
                  "--out", str(database_path)])
            common = ["score", "--dol", str(heldout_dol), "--map", str(map_path),
                      "--database", str(database_path)]
            main(common + ["--out", str(exact_report)])
            main(common + ["--allow-normalized", "--out", str(normalized_report)])
            exact = json.loads(exact_report.read_text(encoding="utf-8"))
            normalized = json.loads(normalized_report.read_text(encoding="utf-8"))
            self.assertEqual(exact["unmatched_addresses"], [0x80001000])
            self.assertEqual(exact["comparison"], "held_out_image")
            self.assertEqual(normalized["mode"], "exact_then_normalized")
            self.assertEqual(normalized["normalized"], 1)
            self.assertEqual(normalized["cases"][0]["status"], "normalized")
            self.assertEqual(normalized["recall"], 1.0)

    def test_cli_reports_ambiguous_addresses_without_guest_bytes(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            dol_path, training_map = root / "input.dol", root / "train.map"
            target_map, database_path, report_path = root / "target.map", root / "db.json", root / "score.json"
            code = words(0x38600001, 0x4E800020)
            dol_path.write_bytes(image_bytes((0x38600001, 0x4E800020,
                                              0x38600001, 0x4E800020)))
            training_map.write_text("80001000 00000008 OSInit\n80001008 00000008 GXInit\n",
                                    encoding="utf-8")
            target_map.write_text("80001000 00000008 OSInit\n", encoding="utf-8")
            main(["build", "--dol", str(dol_path), "--map", str(training_map),
                  "--out", str(database_path)])
            main(["score", "--dol", str(dol_path), "--map", str(target_map),
                  "--database", str(database_path), "--out", str(report_path)])
            report = json.loads(report_path.read_text(encoding="utf-8"))
            self.assertEqual(report["ambiguous_addresses"], [{
                "address": 0x80001000, "candidates": ["GXInit", "OSInit"]}])
            self.assertEqual(report["precision"], None)
            self.assertEqual(report["recall"], 0.0)
            self.assertNotIn(code.hex(), report_path.read_text(encoding="utf-8"))

    def test_cli_empty_autogenerated_map_has_zero_truth_positives(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            dol_path, named_map, auto_map = root / "input.dol", root / "named.map", root / "auto.map"
            database_path, report_path = root / "db.json", root / "score.json"
            dol_path.write_bytes(image_bytes())
            named_map.write_text("80001000 00000008 OSInit\n", encoding="utf-8")
            auto_map.write_text("80001000 00000008 func_80001000\n", encoding="utf-8")
            main(["build", "--dol", str(dol_path), "--map", str(named_map),
                  "--out", str(database_path)])
            main(["score", "--dol", str(dol_path), "--map", str(auto_map),
                  "--database", str(database_path), "--out", str(report_path)])
            report = json.loads(report_path.read_text(encoding="utf-8"))
            self.assertEqual(report["truth_positive_count"], 0)
            self.assertEqual(report["truth_status"], "no_named_map_functions")
            self.assertIsNone(report["recall"])
            with self.assertRaises(SystemExit):
                main(["build", "--dol", str(dol_path), "--map", str(auto_map),
                      "--out", str(root / "empty.json")])


if __name__ == "__main__":
    unittest.main()

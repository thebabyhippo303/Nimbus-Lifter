# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Contract tests for the independent replacement registry and C interface.

The generated C execution gate belongs to the desktop core build; these tests
check metadata, symbol contracts, and the emitted control flow without private
wrapper code.
"""

import hashlib
import json
from pathlib import Path
import tempfile
import unittest

from recomp import VERSION
from recomp.replacements import Registry, load, from_hand_registry, parse
from recomp.backend import replacements as c_replacements


SHA = "a" * 64
HAND_SOURCE = b"/* synthetic independently written hand unit */\n"
HAND_SOURCE_SHA = hashlib.sha256(HAND_SOURCE).hexdigest()
GUEST_BYTES = bytes.fromhex("386000014E800020")


def receipt(row, expected_gate, **changes):
    result = {"schema": 1, "gate": expected_gate, "pass": True, "symbol": row["wrapper"],
              "guest_sha256": row["guest_sha256"], "emitter_version": VERSION,
              "source_sha256": {"hand/units/sample.c": HAND_SOURCE_SHA}}
    if expected_gate == "E3":
        result.update(forced_fallback=True, fp_available=True, fp_unavailable=True)
    result.update(changes)
    return (json.dumps(result, sort_keys=True) + "\n").encode()


def matched(address, **changes):
    row = {"address": f"0x{address:08X}", "kind": "matched_c",
           "wrapper": f"hy_{address:08X}", "default_enabled": True,
           "has_calls": False, "cycle_rule": "wrapper charges one entry block",
           "provenance": {"store_a_sha256": SHA, "tweak_rules_version": "2026-10-24"},
           "sources": ["external/wrappers.c"]}
    row.update(changes)
    return row


def hand(address, **changes):
    row = {"address": f"0x{address:08X}", "kind": "hand",
           "wrapper": f"func_{address:08X}", "default_enabled": True,
           "has_calls": False, "cycle_rule": "same charges as emitted base",
           "sources": ["hand/units/sample.c"], "guest_bytes": GUEST_BYTES.hex(),
           "guest_sha256": hashlib.sha256(GUEST_BYTES).hexdigest(),
           "name": "sample", "entries": [f"0x{address:08X}"],
           "preconditions": "exact entry and RAM", "state_written": ["gpr3", "pc"],
           "exactness": "matches base for all recorded cases", "tests": ["seed1"],
           "gain": "measured desktop A/B",
           "validated_emitter": VERSION,
           "gates": {"E3": "pass", "E2": "pass", "C9": "pass"}}
    row["gate_evidence"] = {gate: {
        "path": f"runs/{address:08x}/{gate.lower()}.json",
        "sha256": hashlib.sha256(receipt(row, gate)).hexdigest()}
        for gate in ("E3", "E2", "C9")}
    row.update(changes)
    return row


class ReplacementTests(unittest.TestCase):
    def read(self, rows, receipt_changes=None, hand_source=HAND_SOURCE):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "replacements.yaml"
            for row in rows:
                if row.get("kind") != "hand":
                    continue
                for source in row["sources"]:
                    if Path(source).suffix == ".c":
                        source_path = Path(directory) / source
                        source_path.parent.mkdir(parents=True, exist_ok=True)
                        source_path.write_bytes(hand_source)
                for gate in ("E3", "E2", "C9"):
                    contents = receipt(row, gate, **(receipt_changes or {}).get(gate, {}))
                    record = row["gate_evidence"][gate]
                    if receipt_changes and gate in receipt_changes:
                        record["sha256"] = hashlib.sha256(contents).hexdigest()
                    artifact = Path(directory) / record["path"]
                    artifact.parent.mkdir(parents=True, exist_ok=True)
                    artifact.write_bytes(contents)
            paths = sorted({source for row in rows for source in row.get("sources", [])})
            path.write_text(json.dumps({"schema": 1, "replacements": rows,
                                        "external_sources": [
                                            {"path": source, "sha256": HAND_SOURCE_SHA if source.startswith("hand/") else SHA,
                                             "role": "wrapper" if source.startswith("external/") else "hand",
                                             "ownership": "game_derived" if source.startswith("external/") else "owner"}
                                            for source in paths]}))
            return load(path, VERSION)

    def test_order_lookup_and_build_inputs(self):
        registry = self.read([hand(0x80002000), matched(0x80003000, has_calls=True),
                              matched(0x80001000),
                              {"address": "0x80004000", "kind": "native",
                               "wrapper": "nimbus_native_80004000", "default_enabled": False,
                               "has_calls": False, "cycle_rule": "wrapper charges two blocks",
                               "sources": ["external/native.c"]}])
        self.assertEqual([e.address for e in registry.entries],
                         [0x80001000, 0x80003000, 0x80002000, 0x80004000])
        self.assertEqual(registry.matched_count, 2)
        self.assertEqual(registry.hand_bases(), ("func_80002000",))
        self.assertTrue(registry.has_calls(0x80003000))
        self.assertFalse(registry.enabled_default(0x80004000))
        self.assertEqual(registry.direct_kind(0x80001000), "leaf")
        self.assertEqual(registry.direct_kind(0x80002000), "hand")
        self.assertEqual(registry.direct_kind(0x80004000), "dispatch")
        self.assertEqual(registry.direct_kind(0x80005000), "ordinary")
        self.assertEqual(registry.dependencies(),
                         ("external/native.c", "external/wrappers.c", "hand/units/sample.c"))
        self.assertEqual(registry.manifest()["replacements"][2]["qualification"]["name"], "sample")
        self.assertEqual(registry.manifest()["replacements"][2]["qualification"]["source_sha256"],
                         {"hand/units/sample.c": HAND_SOURCE_SHA})
        self.assertTrue(Path(registry.manifest()["replacements"][2]["qualification"]
                             ["gate_evidence"]["E3"]["path"]).is_absolute())

    def test_hand_evidence_and_exact_bytes_are_required(self):
        with self.assertRaisesRegex(ValueError, "E3"):
            self.read([hand(0x80001000, gates={"E3": "pending", "E2": "pass", "C9": "pass"})])
        with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
            self.read([hand(0x80001000, guest_bytes="600000004E800020")])
        with self.assertRaisesRegex(ValueError, "validation for this emitter"):
            self.read([hand(0x80001000, validated_emitter="old")])
        with self.assertRaisesRegex(ValueError, "exact guest instruction bytes"):
            self.read([hand(0x80001000, guest_bytes="")])
        with self.assertRaisesRegex(ValueError, "E3 evidence SHA-256 mismatch"):
            self.read([hand(0x80001000, gate_evidence={
                gate: {"path": f"runs/80001000/{gate.lower()}.json", "sha256": SHA}
                for gate in ("E3", "E2", "C9")})])

    def test_hand_receipts_bind_pass_guest_gate_emitter_and_source(self):
        unit = hand(0x80001000)
        self.assertEqual(self.read([unit]).hand_bases(), ("func_80001000",))
        variants = (
            ("E3", {"schema": 2}),
            ("E3", {"pass": False}),
            ("E3", {"pass": "true"}),
            ("E3", {"guest_sha256": SHA}),
            ("E3", {"gate": "E2"}),
            ("E2", {"symbol": "func_80002000"}),
            ("C9", {"emitter_version": "stale"}),
            ("E2", {"source_sha256": {"hand/units/sample.c": SHA}}),
            ("E3", {"forced_fallback": False}),
            ("E3", {"fp_available": False}),
            ("E3", {"fp_unavailable": False}),
        )
        for gate, changes in variants:
            with self.subTest(gate=gate, changes=changes):
                with self.assertRaisesRegex(ValueError, "evidence receipt|E3 evidence lacks"):
                    self.read([hand(0x80001000)], receipt_changes={gate: changes})
        with self.assertRaisesRegex(ValueError, "hand C source SHA-256 mismatch"):
            self.read([hand(0x80001000)], hand_source=b"/* changed source */\n")

    def test_duplicate_and_provenance_rejected(self):
        with self.assertRaisesRegex(ValueError, "duplicate"):
            self.read([matched(0x80001000), matched(0x80001000)])
        with self.assertRaisesRegex(ValueError, "store A SHA-256"):
            self.read([matched(0x80001000, provenance={})])

    def test_source_hash_is_checked_before_link(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "sample.c"
            path.write_text("/* standalone source */\n")
            registry_path = Path(directory) / "registry.json"
            registry_path.write_text(json.dumps({"schema": 1,
                "replacements": [matched(0x80001000, sources=["sample.c"])],
                "external_sources": [{"path": "sample.c", "sha256": SHA,
                                      "role": "wrapper", "ownership": "game_derived"}]}))
            with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
                load(registry_path, VERSION).verify_external_sources(directory)

    def test_nested_include_requires_ownership_evidence(self):
        row = {"path": "external/included.c", "sha256": SHA,
               "role": "include", "ownership": "game_derived"}
        data = {"schema": 1, "replacements": [], "external_sources": [row]}
        with self.assertRaisesRegex(ValueError, "ownership evidence"):
            parse(data, VERSION)
        row["ownership_evidence"] = {"basis": "game_provenance",
                                     "reference": "pinned source selection manifest entry"}
        registry = parse(data, VERSION)
        self.assertEqual(registry.dependencies(), ())
        self.assertEqual(registry.manifest()["external_sources"][0]["ownership_evidence"],
                         row["ownership_evidence"])

    def test_legacy_hand_import_requires_new_evidence(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "hand.yaml"
            path.write_text(json.dumps({"schema": 1, "units": [
                {"address": "80001000", "status": "candidate"},
                {"address": "80002000", "status": "active", "files": ["unit.c"],
                 "downcount_rule": "same as base", "name": "sample", "entries": ["80002000"],
                 "preconditions": "entry", "state_written": ["pc"],
                 "exactness": "base-equivalent", "tests": ["seed1"], "gain": "measured"}]}))
            with self.assertRaisesRegex(ValueError, "exact guest instruction bytes"):
                from_hand_registry(path, VERSION)

    def test_generated_dispatch_and_legacy_contract(self):
        registry = self.read([hand(0x80002000), matched(0x80001000, has_calls=True)])
        source = c_replacements.emit(registry, (0x80001000, 0x80002000, 0x80003000))
        self.assertIn("int nimbus_dispatch_replacement(NimbusCPU *cpu, u32 address)", source)
        self.assertIn("case 0x80001000u:", source)
        self.assertIn("nimbus_replacement_enabled_flags[0] && hy_80001000(cpu)", source)
        self.assertIn("hy_repl_count = 1u", source)
        self.assertIn("sagas_hybrid_has_calls[1] = {1}", source)
        self.assertIn("hy_range_starts[3]", source)
        self.assertIn('getenv("HY_DISABLE")', source)
        self.assertIn("return 0;", source)
        self.assertIn("hy_enabled", c_replacements.declarations())

    def test_legacy_indices_preserve_native_bridge_position(self):
        native = {"address": "0x80003000", "kind": "native", "wrapper": "hy_80003000",
                  "default_enabled": True, "has_calls": True,
                  "cycle_rule": "native dynamic block charge", "sources": ["external/native.c"],
                  "legacy_index": 1}
        registry = self.read([matched(0x80001000, legacy_index=2), native,
                              matched(0x80002000, legacy_index=0)])
        self.assertEqual(registry.legacy_count, 3)
        self.assertEqual(registry.matched_count, 2)
        self.assertEqual([e.address for e in registry.entries],
                         [0x80002000, 0x80003000, 0x80001000])
        source = c_replacements.emit(registry, (0x80001000, 0x80002000, 0x80003000))
        self.assertIn("hy_repl_count = 3u", source)
        self.assertIn("case 0x80003000u: return 1;", source)
        self.assertIn("sagas_hybrid_has_calls[3] = {0, 1, 0}", source)

    def test_empty_registry_needs_no_wrapper(self):
        source = c_replacements.emit(Registry())
        self.assertNotIn("extern int hy_", source)
        self.assertIn("hy_repl_count = 0u", source)
        self.assertIn("default: return 0;", source)


if __name__ == "__main__":
    unittest.main()

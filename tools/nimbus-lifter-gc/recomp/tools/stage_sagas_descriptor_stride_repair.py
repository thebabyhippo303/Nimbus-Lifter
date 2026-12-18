# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Stage the guest-proven world-descriptor table stride repair privately.

The selected adapter is immutable. This produces a new wrapper and registry
with distinct provenance; the result still needs a game gate before use.
"""

import argparse
import copy
import hashlib
import json
from pathlib import Path

from recomp import VERSION
from recomp import config
from recomp.frontend.dol import load
from recomp.replacements import parse


SAGAS = Path.home() / "sagas-gpu-test"
ADDRESS = "0x8001E35C"
ORIGINAL = SAGAS / "hybrid-refresh-20261021/imported/tw_8001E35C.c"
ORIGINAL_SHA256 = "234766a33e4de17444dfd38e25db5bde2380edb19564191e78bab75e4f14d87c"
DOL_SHA256 = "eaa4457d9c67647ce6901aecf3bc53681b12bc44b7c09532145d4f1b064efdf1"
REPLACEMENTS = (
    (b"(l_var_r27 = (GPTR)(((GPTR)(l_temp_r3) + (u32)(4) * 2u)));",
     b"(l_var_r27 = (GPTR)(((GPTR)(l_temp_r3) + (u32)(4))));"),
    (b"(l_var_r27 = (GPTR)(((GPTR)(l_var_r27) + (u32)(4) * 4u)));",
     b"(l_var_r27 = (GPTR)(((GPTR)(l_var_r27) + (u32)(4))));"),
)
GUEST_WORDS = {
    0x8001E500: 0xA0190000,  # count = *(u16 *)r25
    0x8001E510: 0x3B790004,  # r27 = r25 + 4, first descriptor slot
    0x8001E514: 0x83DB0000,  # r30 = *(u32 *)r27
    0x8001E51C: 0x3B7B0004,  # r27 += 4, next descriptor slot
    0x8001E558: 0x7FC4F378,  # r4 = r30, Curve descriptor argument
    0x8001E55C: 0x480C1F59,  # Curve__Construct call
    0x8001E5E0: 0x3B5A0001,  # count of processed entries += 1
    0x8001E5F0: 0xA0190000,  # reload count for loop condition
    0x8001E5F8: 0x4180FF1C,  # loop back to descriptor load
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def repair_wrapper_bytes(data):
    if sha(data) != ORIGINAL_SHA256:
        raise ValueError("selected wrapper differs from reviewed source hash")
    result = data
    for old, new in REPLACEMENTS:
        if result.count(old) != 1 or new in result:
            raise ValueError("descriptor stride expression is absent, duplicated, or already repaired")
        result = result.replace(old, new, 1)
    return result


def verify_guest_dol(path):
    data = Path(path).read_bytes()
    if sha(data) != DOL_SHA256:
        raise ValueError("guest DOL differs from reviewed image")
    image = load(data)
    for address, expected in GUEST_WORDS.items():
        if int.from_bytes(image.read(address, 4), "big") != expected:
            raise ValueError(f"guest instruction changed at 0x{address:08X}")


def stage(registry_path, expected_registry_sha256, out_dir, dol_path):
    registry_path, out_dir, dol_path = (Path(path).resolve()
                                        for path in (registry_path, out_dir, dol_path))
    if not registry_path.is_relative_to(SAGAS) or not out_dir.is_relative_to(SAGAS) or out_dir.exists():
        raise ValueError("requires a private Sagas registry and fresh private output directory")
    if not isinstance(expected_registry_sha256, str) or len(expected_registry_sha256) != 64:
        raise ValueError("the complete base registry SHA-256 must be specified")
    registry_bytes = registry_path.read_bytes()
    if sha(registry_bytes) != expected_registry_sha256.lower():
        raise ValueError("base registry differs from specified SHA-256")
    verify_guest_dol(dol_path)
    variant = repair_wrapper_bytes(ORIGINAL.read_bytes())
    variant_sha = sha(variant)
    derivative = copy.deepcopy(json.loads(registry_bytes))
    matches = [row for row in derivative["replacements"] if row["address"] == ADDRESS]
    if len(matches) != 1:
        raise ValueError("registry does not contain exactly one reviewed replacement")
    row = matches[0]
    provenance = row["provenance"]
    if row["kind"] != "matched_c" or row["sources"] != [str(ORIGINAL)] or \
            provenance["compiled_source_sha256"] != ORIGINAL_SHA256 or \
            provenance["selected_adapter_sha256"] != ORIGINAL_SHA256 or \
            provenance["source_matches_selected_adapter"] is not True:
        raise ValueError("selected adapter/source provenance changed")
    source_records = [source for source in derivative["external_sources"]
                      if source["path"] == str(ORIGINAL)]
    if len(source_records) != 1 or source_records[0]["sha256"] != ORIGINAL_SHA256 or \
            source_records[0]["role"] != "wrapper" or source_records[0]["ownership"] != "game_derived":
        raise ValueError("external wrapper source record changed")
    old_mismatches = derivative["context"]["source_adapter_mismatches"]
    variant_path = out_dir / "tw_8001E35C.c"
    receipt_path = out_dir / "repair-receipt.json"
    row["sources"] = [str(variant_path)]
    provenance["compiled_source_sha256"] = variant_sha
    provenance["source_matches_selected_adapter"] = False
    provenance["private_repair"] = {
        "basis": "guest descriptor table byte offsets at 0x8001E510 and 0x8001E51C",
        "input_path": str(ORIGINAL), "input_sha256": ORIGINAL_SHA256,
        "output_path": str(variant_path), "output_sha256": variant_sha,
        "selected_adapter_sha256": ORIGINAL_SHA256,
        "guest_dol_sha256": DOL_SHA256, "receipt_path": str(receipt_path),
    }
    source_records[0]["path"] = str(variant_path)
    source_records[0]["sha256"] = variant_sha
    source_records[0]["ownership_evidence"] = {
        "basis": "game_provenance",
        "reference": "repair-receipt.json: reviewed adapter and exact guest DOL instruction facts",
    }
    context = derivative["context"]
    context["source_adapter_mismatches"] = sum(
        entry["kind"] == "matched_c" and
        not entry["provenance"]["source_matches_selected_adapter"]
        for entry in derivative["replacements"])
    if context["source_adapter_mismatches"] != old_mismatches + 1:
        raise ValueError("unexpected adapter mismatch count after repair")
    context.setdefault("private_repairs", []).append({
        "address": ADDRESS, "receipt_path": str(receipt_path),
        "source_sha256": variant_sha, "base_registry_sha256": sha(registry_bytes),
    })
    parse(derivative, VERSION)
    derivative_bytes = (json.dumps(derivative, sort_keys=True, indent=2) + "\n").encode()
    receipt = {
        "schema": 1, "status": "private_source_repair_not_qualified",
        "address": ADDRESS,
        "base_registry": str(registry_path), "base_registry_sha256": sha(registry_bytes),
        "input_wrapper": str(ORIGINAL), "input_sha256": ORIGINAL_SHA256,
        "variant_wrapper": str(variant_path), "variant_sha256": variant_sha,
        "derivative_registry": str(out_dir / "registry.json"),
        "derivative_registry_sha256": sha(derivative_bytes),
        "replacements": [{"old": old.decode(), "new": new.decode(), "occurrence_count": 1}
                         for old, new in REPLACEMENTS],
        "guest_dol": str(dol_path), "guest_dol_sha256": DOL_SHA256,
        "guest_words": {f"0x{address:08X}": f"0x{word:08X}"
                        for address, word in GUEST_WORDS.items()},
        "proof": "guest loop starts at table+4 and advances by four bytes per descriptor",
        "adapter_provenance": "original selected adapter retained as historical input; variant separately reviewed",
    }
    out_dir.mkdir(parents=True)
    variant_path.write_bytes(variant)
    (out_dir / "registry.json").write_bytes(derivative_bytes)
    receipt_path.write_text(json.dumps(receipt, sort_keys=True, indent=2) + "\n")
    return receipt


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--registry", type=Path, required=True)
    parser.add_argument("--registry-sha256", required=True)
    parser.add_argument("--dol", type=Path, default=config.load("GZEE70").input("dol"))
    parser.add_argument("--out-dir", type=Path, required=True)
    args = parser.parse_args(argv)
    receipt = stage(args.registry, args.registry_sha256, args.out_dir, args.dol)
    print(json.dumps({"variant": receipt["variant_wrapper"],
                      "sha256": receipt["variant_sha256"],
                      "receipt": str(args.out_dir / "repair-receipt.json")}, sort_keys=True))


if __name__ == "__main__":
    main()

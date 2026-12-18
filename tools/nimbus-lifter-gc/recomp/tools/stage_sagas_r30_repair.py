# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Stage one hash-bound Sagas wrapper repair in a fresh private directory.

The accepted source and q3 registry remain immutable. This derivative records
that a new compiled wrapper differs from its selected store-D adapter; it does
not inherit or claim the original adapter's qualification for the new bytes.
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
ADDRESS = "0x802A3370"
ORIGINAL = SAGAS / "hybrid-audit-20261020/source/tw/tw_802A3370.c"
ORIGINAL_SHA256 = "b42afdb1bb0b63dde634bb91b338e365b4cb192835fe18de8869be274d74a9a4"
BASE_REGISTRY_SHA256 = "b7c5a30936cd830ae2595fcfc476b6a4759862eb4cd40d23f3f6aab5d13b16de"
DOL_SHA256 = "eaa4457d9c67647ce6901aecf3bc53681b12bc44b7c09532145d4f1b064efdf1"
DECLARATION = b"    s32 l_old;\n"
REPAIRED_DECLARATION = b"    s32 l_old = (s32)ctx->gpr[30];\n"
GUEST_WORDS = {
    0x802A3378: 0xBF810008,  # save r28-r31, including the incoming r30
    0x802A3394: 0x40820058,  # nonzero global skips the true-path r30 assignment
    0x802A33C0: 0x7C7E1B78,  # true path: r30 <- r3, the old value returned by callee
    0x802A33EC: 0x4BFA48DD,  # nonzero path calls alternate texture helper
    0x802A341C: 0x7FC4F378,  # joined path: r4 <- r30 for key-6 restore
    0x802A3420: 0x38600006,  # key argument r3 <- 6
    0x802A3424: 0x4BF9DBD9,  # call restore helper 0x80240FFC
    0x802A3454: 0xBB810008,  # restore saved r28-r31 before return
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def repair_wrapper_bytes(data):
    if sha(data) != ORIGINAL_SHA256:
        raise ValueError("accepted wrapper bytes differ from reviewed source hash")
    if data.count(DECLARATION) != 1 or REPAIRED_DECLARATION in data:
        raise ValueError("reviewed l_old declaration is absent, duplicated, or already changed")
    return data.replace(DECLARATION, REPAIRED_DECLARATION, 1)


def verify_guest_dol(path):
    data = Path(path).read_bytes()
    if sha(data) != DOL_SHA256:
        raise ValueError("guest DOL bytes differ from reviewed image")
    image = load(data)
    for address, expected in GUEST_WORDS.items():
        if int.from_bytes(image.read(address, 4), "big") != expected:
            raise ValueError(f"guest instruction changed at 0x{address:08X}")


def stage(registry_path, out_dir, dol_path):
    registry_path, out_dir, dol_path = (Path(path).resolve()
                                        for path in (registry_path, out_dir, dol_path))
    if (registry_path != SAGAS / "nimbus-registry-audit-q3_sau7k/registry.json" or
            not out_dir.is_relative_to(SAGAS) or out_dir.exists()):
        raise ValueError("requires the exact q3 registry and a new private Sagas output directory")
    verify_guest_dol(dol_path)
    original = ORIGINAL.read_bytes()
    variant = repair_wrapper_bytes(original)
    registry_bytes = registry_path.read_bytes()
    if sha(registry_bytes) != BASE_REGISTRY_SHA256:
        raise ValueError("q3 registry bytes differ from reviewed input hash")
    derivative = copy.deepcopy(json.loads(registry_bytes))
    matches = [row for row in derivative["replacements"] if row["address"] == ADDRESS]
    if len(matches) != 1:
        raise ValueError("registry does not contain exactly one reviewed replacement")
    row = matches[0]
    if row["sources"] != [str(ORIGINAL)] or row["provenance"]["compiled_source_sha256"] != ORIGINAL_SHA256 or \
            row["provenance"]["selected_adapter_sha256"] != ORIGINAL_SHA256 or \
            row["provenance"]["source_matches_selected_adapter"] is not True:
        raise ValueError("q3 selected-adapter/source provenance changed")
    source_records = [source for source in derivative["external_sources"]
                      if source["path"] == str(ORIGINAL)]
    if len(source_records) != 1 or source_records[0]["sha256"] != ORIGINAL_SHA256 or \
            source_records[0]["role"] != "wrapper" or source_records[0]["ownership"] != "game_derived":
        raise ValueError("q3 external wrapper source record changed")
    variant_path = out_dir / "tw_802A3370.c"
    receipt_path = out_dir / "repair-receipt.json"
    variant_sha = sha(variant)
    row["sources"] = [str(variant_path)]
    provenance = row["provenance"]
    provenance["compiled_source_sha256"] = variant_sha
    provenance["source_matches_selected_adapter"] = False
    provenance["private_repair"] = {
        "basis": "guest r30 false-branch state, exact one-declaration source transform",
        "input_path": str(ORIGINAL), "input_sha256": ORIGINAL_SHA256,
        "output_path": str(variant_path), "output_sha256": variant_sha,
        "selected_adapter_sha256": ORIGINAL_SHA256,
        "guest_dol_sha256": DOL_SHA256, "receipt_path": str(receipt_path),
    }
    source_records[0]["path"] = str(variant_path)
    source_records[0]["sha256"] = variant_sha
    source_records[0]["ownership_evidence"] = {
        "basis": "game_provenance",
        "reference": "repair-receipt.json: exact reviewed adapter and guest DOL instruction facts",
    }
    context = derivative["context"]
    context["source_adapter_mismatches"] = sum(
        entry["kind"] == "matched_c" and
        not entry["provenance"]["source_matches_selected_adapter"]
        for entry in derivative["replacements"])
    if context["source_adapter_mismatches"] != 26:
        raise ValueError("derivative adapter mismatch count is unexpected")
    context["private_repairs"] = [{"address": ADDRESS, "receipt_path": str(receipt_path),
                                   "source_sha256": variant_sha,
                                   "base_registry_sha256": sha(registry_bytes)}]
    parse(derivative, VERSION)
    derivative_bytes = (json.dumps(derivative, sort_keys=True, indent=2) + "\n").encode()
    receipt = {
        "schema": 1, "status": "private_source_repair_not_qualified",
        "address": ADDRESS, "base_registry": str(registry_path),
        "base_registry_sha256": sha(registry_bytes),
        "input_wrapper": str(ORIGINAL), "input_sha256": ORIGINAL_SHA256,
        "variant_wrapper": str(variant_path), "variant_sha256": variant_sha,
        "derivative_registry": str(out_dir / "registry.json"),
        "derivative_registry_sha256": sha(derivative_bytes),
        "replacement": {"old": DECLARATION.decode().rstrip("\n"),
                        "new": REPAIRED_DECLARATION.decode().rstrip("\n"),
                        "occurrence_count": 1},
        "guest_dol": str(dol_path), "guest_dol_sha256": DOL_SHA256,
        "guest_words": {f"0x{address:08X}": f"0x{word:08X}"
                        for address, word in GUEST_WORDS.items()},
        "proof": "nonzero global branches over r30 assignment; joined key-6 call consumes incoming r30",
        "adapter_provenance": "q3 original selected adapter retained as historical input only; variant is a separate reviewed repair",
    }
    out_dir.mkdir(parents=True)
    variant_path.write_bytes(variant)
    (out_dir / "registry.json").write_bytes(derivative_bytes)
    receipt_path.write_text(json.dumps(receipt, sort_keys=True, indent=2) + "\n")
    return receipt


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--registry", type=Path,
                        default=SAGAS / "nimbus-registry-audit-q3_sau7k/registry.json")
    parser.add_argument("--dol", type=Path, default=config.load('GZEE70').input('dol'))
    parser.add_argument("--out-dir", type=Path, required=True)
    args = parser.parse_args(argv)
    receipt = stage(args.registry, args.out_dir, args.dol)
    print(json.dumps({"variant": receipt["variant_wrapper"],
                      "sha256": receipt["variant_sha256"],
                      "receipt": str(args.out_dir / "repair-receipt.json")}, sort_keys=True))


if __name__ == "__main__":
    main()

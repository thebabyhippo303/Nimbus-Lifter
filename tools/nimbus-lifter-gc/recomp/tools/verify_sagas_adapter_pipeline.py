# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Reproduce the 25 Sagas PLAN-addition source hashes on the desktop.

This private, metadata-only report does not qualify a registry or compile a
source. It reads owner adapter bytes from the read-only tweaked SQLite snapshot,
replays the owned prepare/tune text transformations in memory, and applies the
owned directlink tool only to 15 hash-checked wrappers from the pre-directlink
archive in a fresh isolated directory. It never opens generated function bodies.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import sqlite3
import subprocess
import sys
import tarfile
import tempfile


HOME = Path.home()
SAGAS = HOME / "sagas-gpu-test"
CORE = SAGAS / "llvm-core-20261022"
DIRECTLINK = SAGAS / "core-opt-20261021/tools/cg/directlink_transform.py"
EXPECTED_TOOLS = {
    "prepare.py": "b94e76977965e8ef17b3177f7f042230d3ef0df3e3c092e12619c19f7fb4cd44",
    "tune.py": "e85c1aa33a60daecc739ad32390e776ce998ae4ab456f9a1d0384d949771907f",
    "directlink_transform.py": "4f56d07a07a387a6f2aa1bdda57351ec018ec7842514fae383fb714e9af0e718",
}
INCLUDE = re.compile(r'^\s*#include\s+"([^"]+)"', re.M)
TUNED_CALL = re.compile(r'\bhy_call_([vifl])\(\s*ctx\s*,\s*0x([0-9A-Fa-f]+)u\s*,')
FUNCTION_SIGNATURE = re.compile(rb'(?m)^\s*(?:void|int|u32|f64|float|double)\s+'
                                rb'(func_[0-9A-Fa-f]{8})\s*\(')


def digest(data):
    return hashlib.sha256(data).hexdigest()


def file_sha(path):
    return digest(Path(path).read_bytes())


def document(path):
    return json.loads(Path(path).read_text())


def function_signature_kinds(data):
    """Count only symbol names and declaration/body terminators, never emit C."""
    declarations, definitions = set(), set()
    for match in FUNCTION_SIGNATURE.finditer(data):
        pos, depth = match.end(), 1
        while pos < len(data) and depth:
            depth += (data[pos] == 40) - (data[pos] == 41)
            pos += 1
        tail = data[pos:pos + 256]
        semicolon, brace = tail.find(b';'), tail.find(b'{')
        name = match[1].decode()
        if brace >= 0 and (semicolon < 0 or brace < semicolon):
            definitions.add(name)
        elif semicolon >= 0:
            declarations.add(name)
        else:
            raise ValueError(f"unclassifiable func signature: {name}")
    return declarations, definitions


def clone_top(adapter, original, include_dirs, pins):
    """The top-level quoted-include rewrite in owned prepare.py clone()."""
    def hostpath(path):
        spelling = str(path)
        if spelling.startswith('/workspace/'):
            return HOME / 'agentlab/luna-01-disk/workspace' / spelling[len('/workspace/'):]
        return Path(path)

    source = hostpath(original).resolve()
    raw = adapter.decode()

    def rewrite(match):
        spelling = Path(match[1])
        choices = ([hostpath(spelling)] if spelling.is_absolute() else
                   [source.parent / spelling] + [Path(directory) / spelling for directory in include_dirs])
        # prepare.py pinned every include it selected. Resolve against that
        # immutable ledger so a later mirror's file presence cannot reorder
        # the historical search result; no included body is opened here.
        target = next((path.resolve() for path in choices
                       if str(path.resolve()) in pins), None)
        if target is None:
            return match[0]
        cache = CORE / "sources/deps" / digest(str(target).encode())[:12] / target.name
        return '#include "' + str(cache) + '"'

    return INCLUDE.sub(rewrite, raw).encode()


def tune_top(cloned, call_indices):
    """The wrapper part of owned tune.py, with the index ledger as its table."""
    text = cloned.decode()
    if 'llvm_native_calls.h' in text:
        return cloned
    edits = []
    for match in TUNED_CALL.finditer(text):
        address = int(match[2], 16)
        if address not in call_indices:
            continue
        pos = text.index('(', match.start()) + 1
        depth = 1
        while depth:
            depth += (text[pos] == '(') - (text[pos] == ')')
            pos += 1
        edits.extend(((match.start(), match.start() + 9, 'nm_' + match[1]),
                      (pos - 1, pos - 1, f',hy_{address:08X},{call_indices[address]}u')))
    if not edits:
        return cloned
    for start, end, replacement in sorted(edits, reverse=True):
        text = text[:start] + replacement + text[end:]
    header = CORE / "sources/support/llvm_native_calls.h"
    return ('#include "' + str(header) + '"\n' + text).encode()


def run(stage, output):
    if os.environ.get("NIMBUS_BUILD_HOST") != "desk":
        raise ValueError("adapter pipeline verification is desktop only")
    stage, output = Path(stage).resolve(), Path(output).resolve()
    if output.exists() or not stage.is_dir() or not output.is_relative_to(stage):
        raise ValueError("output must be new and inside an existing private audit stage")
    if not stage.is_relative_to(SAGAS) or not stage.name.startswith("nimbus-registry-audit-"):
        raise ValueError("stage must be a private Sagas registry audit directory")
    for name, expected in EXPECTED_TOOLS.items():
        path = DIRECTLINK if name == "directlink_transform.py" else CORE / name
        if file_sha(path) != expected:
            raise ValueError(f"owned transform tool changed: {path}")

    plan_path = CORE / "PLAN.json"
    plan = document(plan_path)
    tuning_path = CORE / "TUNING.json"
    tuning = document(tuning_path)
    function_path = CORE / "FUNCTION_MANIFEST.json"
    functions = document(function_path)["rows"]
    call_indices = {int(row["address"], 16): row["replacement_index"]
                    for row in functions if row["kind"] == "replacement"}
    if len(call_indices) != 5935 or sorted(call_indices.values()) != list(range(5935)):
        raise ValueError("function manifest selection/index ledger changed")
    registry_path = stage / "registry.json"
    registry = document(registry_path)
    mismatches = [row for row in registry["replacements"]
                  if row["kind"] == "matched_c" and
                  not row["provenance"]["source_matches_selected_adapter"]]
    if len(mismatches) != 25:
        raise ValueError("expected exactly 25 PLAN-addition adapter/cache mismatches")
    additions = {row["address"]: row for row in plan["additions"]}
    patches = {row["file"]: row for row in tuning["patches"]
               if row["change"] == "guarded native C calls"}
    archive_path = CORE / "sources-pre-directlink.tgz"
    archive_rows = {}
    wanted = {str(Path(row["sources"][0]).relative_to(CORE)): row for row in mismatches}
    with tarfile.open(archive_path, "r:gz") as archive:
        for member in archive:
            if member.name in wanted and member.isfile():
                if member.name in archive_rows:
                    raise ValueError(f"duplicate archived source: {member.name}")
                archive_rows[member.name] = archive.extractfile(member).read()
    if len(archive_rows) != 15:
        raise ValueError("expected exactly 15 wrappers in pre-directlink archive")

    db_path = stage / "snapshot/db/tweaked.sqlite"
    rows = []
    with sqlite3.connect(db_path.as_uri() + "?mode=ro", uri=True) as db:
        for entry in mismatches:
            address = entry["address"]
            addition = additions[address]
            if entry["provenance"]["selection"] != "PLAN.json/additions":
                raise ValueError(f"mismatch not from PLAN addition: {address}")
            selected_sha = entry["provenance"]["selected_adapter_sha256"]
            original = addition["source"]
            if selected_sha != addition["adapter_sha256"] or plan["source_pins"].get(original) != selected_sha:
                raise ValueError(f"adapter does not match original PLAN pin: {address}")
            found = db.execute("select tw_c,tw_c_sha256 from tweaked where tweak_id=? limit 1",
                               (addition["tweak_id"],)).fetchone()
            if not found or found[1] != selected_sha or digest(found[0]) != selected_sha:
                raise ValueError(f"SQLite snapshot adapter bytes differ: {address}")
            cloned = clone_top(found[0], original, plan["include_dirs"], plan["source_pins"])
            source_path = Path(entry["sources"][0])
            patch = patches.get(str(source_path))
            if patch and digest(cloned) != patch["before"]:
                raise ValueError(f"prepare clone does not match TUNING.before: {address}")
            tuned = tune_top(cloned, call_indices) if patch else cloned
            if patch and digest(tuned) != patch["after"]:
                raise ValueError(f"owned tune rewrite does not match TUNING.after: {address}")
            relative = str(source_path.relative_to(CORE))
            archived = archive_rows.get(relative)
            if archived is not None and digest(archived) != digest(tuned):
                raise ValueError(f"pre-directlink archive differs from cloned/tuned wrapper: {address}")
            if archived is None and digest(tuned) != entry["provenance"]["compiled_source_sha256"]:
                raise ValueError(f"uncopied wrapper differs from cloned/tuned bytes: {address}")
            rows.append({"address": address, "original": original, "adapter_sha256": selected_sha,
                         "cloned_sha256": digest(cloned), "tuned_sha256": digest(tuned),
                         "pre_directlink_sha256": digest(archived) if archived is not None else None,
                         "compiled_source": str(source_path),
                         "compiled_sha256": entry["provenance"]["compiled_source_sha256"]})

    workspace = Path(tempfile.mkdtemp(prefix="adapter-provenance-", dir=stage))
    source_root = workspace / "sources"
    source_root.mkdir()
    for relative, data in archive_rows.items():
        if not relative.startswith("sources/deps/") or ".." in Path(relative).parts:
            raise ValueError(f"unexpected archived wrapper path: {relative}")
        destination = workspace / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_bytes(data)
    (source_root / "hy_fn_table.c").write_text(''.join(
        f'int hy_{address:08X}(CPUState*);\n' for address in sorted(call_indices)))
    tree_funcs = workspace / "tree_funcs"
    tree_funcs.mkdir()
    batch_addresses = {address for job in plan["jobs"] if job["kind"] == "batch"
                       for address in job["functions"]}
    for address in batch_addresses:
        (tree_funcs / f"func_{address:08X}.c").touch()  # filename only; no generated C body
    completed = subprocess.run([sys.executable, str(DIRECTLINK), str(source_root),
                                str(tree_funcs), str(plan_path), "--apply"],
                               check=True, capture_output=True, text=True)
    for row in rows:
        if row["pre_directlink_sha256"] is not None:
            replay = workspace / Path(row["compiled_source"]).relative_to(CORE)
            if file_sha(replay) != row["compiled_sha256"]:
                raise ValueError(f"owned directlink replay differs from compiled cache: {row['address']}")
            row["directlink_replay_sha256"] = file_sha(replay)
            relative = str(Path(row["compiled_source"]).relative_to(CORE))
            prior_declarations, prior_definitions = function_signature_kinds(archive_rows[relative])
            after_declarations, after_definitions = function_signature_kinds(replay.read_bytes())
            if after_definitions - prior_definitions:
                raise ValueError(f"directlink unexpectedly introduced func bodies: {row['address']}")
            row["added_func_declarations"] = sorted(after_declarations - prior_declarations)
            row["added_func_definitions"] = []

    report = {
        "schema": 1, "status": "source_provenance_reproduced_not_product_qualified",
        "plan": {"path": str(plan_path), "sha256": file_sha(plan_path)},
        "function_manifest": {"path": str(function_path), "sha256": file_sha(function_path)},
        "tuning": {"path": str(tuning_path), "sha256": file_sha(tuning_path)},
        "pre_directlink_archive": {"path": str(archive_path), "sha256": file_sha(archive_path)},
        "sqlite_snapshot": {"path": str(db_path), "sha256": file_sha(db_path)},
        "registry": {"path": str(registry_path), "sha256": file_sha(registry_path)},
        "tool_sha256": EXPECTED_TOOLS,
        "workspace": str(workspace), "directlink_stdout": completed.stdout.strip(),
        "replayed_count": len(rows), "directlink_replayed_count": len(archive_rows),
        "added_func_declarations": sum(len(row.get("added_func_declarations", ())) for row in rows),
        "added_func_definitions": 0,
        "rows": rows,
    }
    output.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    return report


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args(argv)
    report = run(args.stage, args.output)
    print(json.dumps({"status": report["status"], "replayed_count": report["replayed_count"],
                      "directlink_replayed_count": report["directlink_replayed_count"],
                      "output": str(args.output)}, sort_keys=True))


if __name__ == "__main__":
    main()

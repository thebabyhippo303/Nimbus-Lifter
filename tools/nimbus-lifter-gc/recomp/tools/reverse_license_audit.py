# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Exact OWN-indexed similarity review; always unqualified review evidence.

Run on the Mini with --bench workflow controls supplied by the operator. The
scanner indexes OWN 12-token tuples, streams reference files once, then scans
OWN files again to reconstruct union runs. Python tuple equality resolves hash
collisions: no fingerprint or probabilistic membership affects a finding.
"""
from __future__ import annotations

import argparse
from array import array
import gc
import json
from pathlib import Path
import resource
import sys

from recomp import license_gate as gate
from recomp.tools import shard_license_audit as shared

_GIB = 1024 ** 3
_MAX_MEMORY = 20 * _GIB
_DEFAULT_MEMORY = 18 * _GIB
_PIN_KEYS = {"manifest_sha256", "build_sha256", "allow_sha256",
             "reference_roster_sha256", "source_roster_sha256"}


def _memory_limit(limit):
    """Bound address space, which also bounds resident memory, before indexing."""
    if not isinstance(limit, int) or isinstance(limit, bool) or not 0 < limit <= _MAX_MEMORY:
        raise ValueError("memory limit must be positive and at most 20 GiB")
    if not sys.platform.startswith("linux"):
        raise ValueError("reverse audit requires Linux RLIMIT_AS memory enforcement")
    soft, hard = resource.getrlimit(resource.RLIMIT_AS)
    available = [limit]
    if soft != resource.RLIM_INFINITY:
        available.append(soft)
    if hard != resource.RLIM_INFINITY:
        available.append(hard)
    actual = min(available)
    resource.setrlimit(resource.RLIMIT_AS, (actual, hard))
    return actual


def _digest_rows(rows):
    return gate._sha256(json.dumps(rows, sort_keys=True, separators=(",", ":")).encode())


def _sources(tree, build_path, module_root, ours):
    """Use the same manifest/BUILD closure and extension rules as license_gate."""
    if ours is not None:
        files = gate._source_files(ours, gate._BUILD_CODE_EXTENSIONS)
        if not files:
            raise ValueError("no OWN source files selected")
        # Explicit inputs must not silently vanish through extension filtering.
        for path in ours:
            path = Path(path).expanduser().resolve()
            if not path.exists() or (path.is_file() and path not in files):
                raise ValueError(f"missing or unsupported OWN source input: {path}")
        return files, {}, {str(path): {"role": "private_own_source"} for path in files}
    if tree is None or build_path is None or not tree.is_dir() or not module_root.is_dir():
        raise ValueError("full audit requires emitted --tree, --build and module source directory")
    manifest, manifest_path = gate._tree_manifest(tree)
    external = gate._manifest_external_sources(manifest, manifest_path, tree, module_root)
    build_sources, _ = gate._build_sources(build_path, manifest, manifest_path, tree)
    tree_files = gate._source_files((tree,), gate._TREE_EXTENSIONS)
    module_files = gate._source_files((module_root,), gate._OWN_EXTENSIONS)
    files = sorted(set(tree_files) | set(module_files) |
                   {row["path"] for row in external + build_sources}, key=str)
    metadata = {str(path): {"role": "module_source"} for path in module_files}
    metadata.update({str(path): {"role": "emitted_tree"} for path in tree_files})
    for row in external + build_sources:
        metadata.setdefault(str(row["path"]), {
            "role": "manifest_external" if "manifest_entry" in row else "build_source",
            **{key: value for key, value in row.items() if key != "path"}})
    return files, {"manifest_sha256": shared._sha(manifest_path),
                   "build_sha256": shared._sha(build_path)}, metadata


def _own_index(similarity, files, hashes):
    literal, renamed, lines = {}, {}, {}
    for number, source in enumerate(files, 1):
        if shared._sha(source) != hashes[str(source)]:
            raise ValueError(f"own source changed before indexing: {source}")
        for _, text in similarity.norm_lines(source):
            lines.setdefault(text, {})
        tokens, _ = similarity.tokens(source)
        tokens = [sys.intern(token) for token in tokens]
        renamed_tokens = [sys.intern(token) for token in similarity.renamed(tokens)]
        for values, index in ((tokens, literal), (renamed_tokens, renamed)):
            for position in range(max(0, len(values) - gate._K + 1)):
                index.setdefault(tuple(values[position:position + gate._K]), 0)
        if shared._sha(source) != hashes[str(source)]:
            raise ValueError(f"own source changed while indexing: {source}")
        if number % 1000 == 0:
            print(f"license reverse OWN index: {number}/{len(files)} files", flush=True)
    return literal, renamed, lines


def _stream_references(similarity, roster, literal, renamed, lines, guard, progress):
    """Retain only OWN keys and path/hash provenance, never reference excerpts."""
    previous_shard = 0
    for reference_id, row in enumerate(roster, 1):
        shard = row["shard"]
        if shard != previous_shard:
            if previous_shard:
                progress(previous_shard)
            guard()
            previous_shard = shard
        path = Path(row["path"])
        if shared._sha(path) != row["sha256"]:
            raise ValueError(f"reference changed before scanning: {path}")
        for _, text in similarity.norm_lines(path):
            matches = lines.get(text)
            if matches is not None:
                matches.setdefault(shard, reference_id)
        tokens, _ = similarity.tokens(path)
        for values, index in ((tokens, literal), (similarity.renamed(tokens), renamed)):
            for position in range(max(0, len(values) - gate._K + 1)):
                key = tuple(values[position:position + gate._K])
                if index.get(key) == 0:
                    index[key] = reference_id
        if shared._sha(path) != row["sha256"]:
            raise ValueError(f"reference changed while scanning: {path}")
    if previous_shard:
        progress(previous_shard)
    guard()


def _aggregate(similarity, files, hashes, indexes, line_index, roster, allow_path, metadata):
    line_allow, run_allow = gate._read_allowlist(allow_path)
    findings, runs, file_rows = [], [], []
    for source in files:
        name = str(source)
        if shared._sha(source) != hashes[name]:
            raise ValueError(f"own source changed before aggregation: {source}")
        for line_no, text in similarity.norm_lines(source):
            matched = line_index[text]
            if not matched:
                continue
            digest = gate.normalized_line_sha(text)
            exception = line_allow.get(digest)
            findings.append({"source_path": name, "source_sha256": hashes[name],
                             "line": line_no, "text": text,
                             "normalized_line_sha256": digest,
                             "references": sorted([
                                 {key: roster[ref - 1][key] for key in ("path", "sha256", "shard")}
                                 for ref in matched.values()], key=lambda row: row["path"]),
                             "review": "allowed" if exception else "unreviewed",
                             "category": exception["category"] if exception else None,
                             "reason": exception["reason"] if exception else None})
        tokens, where = similarity.tokens(source)
        row = {"path": name, "sha256": hashes[name], "input": metadata[name],
               "token_window_size": gate._K}
        for is_renamed, values, index in ((False, tokens, indexes[0]),
                                          (True, similarity.renamed(tokens), indexes[1])):
            # Only one file's compact position arrays exist at a time.
            refs = array("I", (index[tuple(values[i:i + gate._K])]
                               for i in range(max(0, len(values) - gate._K + 1))))
            hits = bytearray(bool(ref) for ref in refs)
            for run in shared._run_masks(values, where, hits, refs, roster,
                                         renamed=is_renamed, allow=run_allow):
                run.update(source_path=name, source_sha256=hashes[name])
                runs.append(run)
            prefix = "renamed_" if is_renamed else ""
            row[prefix + "token_share"] = sum(hits) / max(1, len(hits))
            row["longest_" + ("renamed" if is_renamed else "literal") + "_run_tokens"] = shared._longest(hits)
        file_rows.append(row)
        if shared._sha(source) != hashes[name]:
            raise ValueError(f"own source changed while aggregating: {source}")
    findings.sort(key=lambda row: (row["source_path"], row["line"], row["normalized_line_sha256"]))
    runs.sort(key=lambda row: (-row["tokens"], row["source_path"], row["source_line_start"], row["kind"]))
    unused_lines = sorted(line_allow.keys() - {row["normalized_line_sha256"] for row in findings})
    unused_runs = sorted(run_allow.keys() - {(row["kind"], row["run_sha256"]) for row in runs})
    unreviewed_lines = sum(row["review"] == "unreviewed" for row in findings)
    unreviewed_runs = sum(row["review"] == "unreviewed" for row in runs)
    return {"source_count": len(file_rows), "files": file_rows,
            "line_findings": findings, "long_runs": runs,
            "unreviewed_line_hit_count": unreviewed_lines,
            "unreviewed_long_run_count": unreviewed_runs,
            "unused_allowlist_hashes": unused_lines,
            "unused_run_allowlist": [{"kind": kind, "sha256": digest} for kind, digest in unused_runs],
            "review_required": bool(unreviewed_lines or unreviewed_runs or unused_lines or unused_runs)}


def run(tree, build_path, refs, allow_path, out, *, ours=None,
        module_root=gate._MODULE_ROOT, max_ref_bytes=8 * 1024 * 1024,
        max_ref_files=500, expected_ref_count=None, memory_limit_bytes=_DEFAULT_MEMORY,
        expected_inputs=None, plan=False):
    """Run the complete selected roster. --ours is explicitly private evidence."""
    refs = list(refs)
    ours = list(ours) if ours is not None else None
    tree = Path(tree).expanduser().resolve() if tree is not None else None
    build_path = Path(build_path).expanduser().resolve() if build_path is not None else None
    module_root = Path(module_root).expanduser().resolve()
    allow_path, out = (Path(path).expanduser().resolve() for path in (allow_path, out))
    if ours is not None and (tree is not None or build_path is not None):
        raise ValueError("--ours cannot be combined with --tree or --build")
    effective_limit = None if plan else _memory_limit(memory_limit_bytes)
    if out.exists():
        raise ValueError(f"audit output already exists: {out}")
    if not allow_path.is_file():
        raise ValueError("allowlist must exist")
    gate._read_allowlist(allow_path)
    similarity = gate._load_similarity()
    ref_files = gate._reference_files(refs, {ext.lower() for ext in similarity.SRC_EXT})
    if not ref_files:
        raise ValueError("no reference source files found")
    groups = shared._shards(ref_files, max_ref_bytes, max_ref_files)
    own_files, bound_inputs, metadata = _sources(tree, build_path, module_root, ours)
    if set(ref_files) & set(own_files) or (ours is None and any(
            source.is_relative_to(tree) or source.is_relative_to(module_root) for source in ref_files)):
        raise ValueError("reference corpus overlaps Nimbus own source")
    overview = {"reference_count": len(ref_files),
                "reference_bytes": sum(path.stat().st_size for path in ref_files),
                "shard_count": len(groups), "max_ref_bytes": max_ref_bytes,
                "max_ref_files": max_ref_files, "source_count": len(own_files)}
    if plan:
        return {**overview, "requested_memory_limit_bytes": memory_limit_bytes,
                "scope": "private_own_sources" if ours is not None else "complete_supplied_reference_roster"}
    if (not isinstance(expected_ref_count, int) or isinstance(expected_ref_count, bool)
            or expected_ref_count < 1):
        raise ValueError("--run requires a positive --expected-ref-count")
    if len(ref_files) != expected_ref_count:
        raise ValueError(f"reference roster count differs: expected {expected_ref_count}, found {len(ref_files)}")
    roster = [{"path": str(path), "sha256": shared._sha(path),
               "bytes": path.stat().st_size, "shard": number}
              for number, group in enumerate(groups, 1) for path in group]
    source_roster = [{"path": str(path), "sha256": shared._sha(path)} for path in own_files]
    hashes = {row["path"]: row["sha256"] for row in source_roster}
    inputs = {**bound_inputs, "allow_sha256": shared._sha(allow_path),
              "reference_roster_sha256": _digest_rows(roster),
              "source_roster_sha256": _digest_rows(source_roster)}
    pins = {} if expected_inputs is None else expected_inputs
    if (not isinstance(pins, dict) or set(pins) - _PIN_KEYS or any(
            not isinstance(value, str) or not gate._LINE_SHA_RE.fullmatch(value) for value in pins.values())):
        raise ValueError("expected inputs must contain only supported input names and SHA-256 strings")
    for key, value in pins.items():
        if inputs.get(key) != value:
            raise ValueError(f"audit pinned input hash differs: {key}")
    overview["expected_ref_count"] = expected_ref_count
    scope = "private_own_sources" if ours is not None else "complete_supplied_reference_roster"
    out.mkdir(parents=True)
    status = {"schema": 1, "status": "incomplete", "qualified": False,
              "scope": scope, "completed_shards": 0, "shard_count": len(groups),
              "roster_sha256": inputs["reference_roster_sha256"]}
    shared._write_json(out / "STATUS.json", status)
    shared._write_json(out / "ROSTER.json", {"schema": 1, **overview, "scope": scope,
                                              "references": roster, "sources": source_roster,
                                              "roster_sha256": inputs["reference_roster_sha256"]})

    def guard():
        if shared._sha(allow_path) != inputs["allow_sha256"]:
            raise ValueError("allowlist changed during reverse audit")
        if ours is None:
            # Revalidates all BUILD dependencies, including non-code inputs.
            current, current_inputs, _ = _sources(tree, build_path, module_root, None)
            if current != own_files or current_inputs != bound_inputs:
                raise ValueError("manifest, BUILD or OWN source roster changed during reverse audit")
        elif gate._source_files(ours, gate._BUILD_CODE_EXTENSIONS) != own_files:
            raise ValueError("OWN source roster changed during reverse audit")

    def progress(number):
        status["completed_shards"] = number
        shared._write_json(out / "STATUS.json", status)
        print(f"license reverse reference shard {number}/{len(groups)} complete", flush=True)

    # Release this reserve before recording a memory-limit failure. An exception
    # traceback may still retain the failed index frame until the CLI exits.
    emergency_reserve = bytearray(8 * 1024 * 1024)
    try:
        guard()
        literal, renamed, lines = _own_index(similarity, own_files, hashes)
        print(f"license reverse OWN index complete: {len(own_files)} files", flush=True)
        _stream_references(similarity, roster, literal, renamed, lines, guard, progress)
        combined = _aggregate(similarity, own_files, hashes, (literal, renamed), lines,
                              roster, allow_path, metadata)
        del literal, renamed, lines
        gc.collect()
        guard()
        if gate._reference_files(refs, {ext.lower() for ext in similarity.SRC_EXT}) != ref_files:
            raise ValueError("reference source roster changed during reverse audit")
        for row in roster:
            if shared._sha(row["path"]) != row["sha256"]:
                raise ValueError(f"reference changed during reverse audit: {row['path']}")
        for source in own_files:
            if shared._sha(source) != hashes[str(source)]:
                raise ValueError(f"own source changed during reverse audit: {source}")
        guard()
        aggregate = {"schema": 1, "algorithm": "exact_own_tuple_reverse_index_v1",
                     "scope": scope, "qualified": False, "status": "complete", **overview,
                     "roster_sha256": inputs["reference_roster_sha256"],
                     "memory_limit_bytes": effective_limit,
                     "inputs": {"tree": str(tree) if tree else None,
                                "build_path": str(build_path) if build_path else None,
                                "module_root": str(module_root) if ours is None else None,
                                "ours": [str(path) for path in own_files] if ours is not None else None,
                                "allow_path": str(allow_path), **inputs},
                     "expected_inputs": pins, **combined}
        shared._write_json(out / "AGGREGATE.json", aggregate)
        status.update(status="complete", review_required=combined["review_required"])
        shared._write_json(out / "STATUS.json", status)
        return aggregate
    except Exception as exc:
        del emergency_reserve
        # Release the large index before recording an allocation failure.
        if "literal" in locals():
            del literal
        if "renamed" in locals():
            del renamed
        if "lines" in locals():
            del lines
        gc.collect()
        status["error"] = "memory limit exhausted" if isinstance(exc, MemoryError) else str(exc)
        shared._write_json(out / "STATUS.json", status)
        raise


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--plan", action="store_true")
    mode.add_argument("--run", action="store_true")
    parser.add_argument("--tree", type=Path)
    parser.add_argument("--build", type=Path)
    parser.add_argument("--ours", nargs="+", type=Path,
                        help="private source-only evidence; omits tree/BUILD qualification")
    parser.add_argument("--ref", nargs="+", required=True, type=Path)
    parser.add_argument("--allow", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--max-ref-bytes", type=int, default=8 * 1024 * 1024)
    parser.add_argument("--max-ref-files", type=int, default=500)
    parser.add_argument("--expected-ref-count", type=int)
    parser.add_argument("--memory-limit-bytes", type=int, default=_DEFAULT_MEMORY,
                        help="Linux address-space cap, maximum 20 GiB; default 18 GiB")
    parser.add_argument("--expected-inputs", type=Path,
                        help="JSON map of input/roster SHA-256 pins to verify before scanning")
    args = parser.parse_args(argv)
    try:
        pins = None if args.expected_inputs is None else json.loads(args.expected_inputs.read_text())
        result = run(args.tree, args.build, args.ref, args.allow, args.out, ours=args.ours,
                     max_ref_bytes=args.max_ref_bytes, max_ref_files=args.max_ref_files,
                     expected_ref_count=args.expected_ref_count,
                     memory_limit_bytes=args.memory_limit_bytes,
                     expected_inputs=pins, plan=args.plan)
    except (OSError, ValueError, RuntimeError, MemoryError) as exc:
        message = "memory limit exhausted; audit incomplete" if isinstance(exc, MemoryError) else str(exc)
        print(f"reverse license audit error: {message}", file=sys.stderr)
        return 2
    if args.plan:
        print(json.dumps(result, sort_keys=True))
        return 0
    print(json.dumps({"status": result["status"], "review_required": result["review_required"],
                      "qualified": False, "out": str(args.out)}, sort_keys=True))
    return 1 if result["review_required"] else 0


if __name__ == "__main__":
    raise SystemExit(main())

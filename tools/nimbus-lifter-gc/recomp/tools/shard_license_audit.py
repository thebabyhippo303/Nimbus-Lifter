# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Audit a full generated-C reference corpus with bounded reference indexes.

Each shard is only partial evidence. The complete report unions literal and
renamed token-window matches before deciding which long runs need review, so a
run spanning reference shards cannot disappear. Reference text is never copied
into the reports. Run on the desktop against a fresh, private output directory.
"""

import argparse
from array import array
import gc
import hashlib
import json
import os
from pathlib import Path
import sys

from recomp import license_gate as gate


def _sha(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def _write_json(path, value):
    temporary = path.with_name(path.name + ".tmp")
    with temporary.open("w", encoding="utf-8") as stream:
        json.dump(value, stream, sort_keys=True, indent=2)
        stream.write("\n")
    os.replace(temporary, path)


def _shards(paths, max_bytes, max_files):
    if max_bytes < 1 or max_files < 1:
        raise ValueError("reference byte and file limits must be positive")
    groups = []
    current, size = [], 0
    for path in sorted(paths, key=str):
        length = path.stat().st_size
        if length > max_bytes:
            raise ValueError(f"single reference exceeds --max-ref-bytes: {path}")
        if current and (size + length > max_bytes or len(current) >= max_files):
            groups.append(current)
            current, size = [], 0
        current.append(path)
        size += length
    if current:
        groups.append(current)
    return groups


def _run_masks(tokens, where, hits, reference_ids, roster, *, renamed, allow):
    results = []
    index = 0
    while index < len(hits):
        if not hits[index]:
            index += 1
            continue
        end = index + 1
        while end < len(hits) and hits[end]:
            end += 1
        count = end - index + gate._K - 1
        if count >= gate._LONG_RUN_TOKENS:
            used = sorted({reference_ids[position] for position in range(index, end)
                           if reference_ids[position]})
            if not used:
                raise ValueError("matched token window lacks reference provenance")
            digest = gate._sha256("\0".join(tokens[index:end + gate._K - 1]).encode("utf-8"))
            kind = "renamed" if renamed else "literal"
            exception = allow.get((kind, digest))
            results.append({
                "kind": kind, "tokens": count,
                "source_line_start": where[index],
                "source_line_end": where[end + gate._K - 2],
                "run_sha256": digest,
                "references": [roster[ref - 1] for ref in used],
                "reference_shards": sorted({roster[ref - 1]["shard"] for ref in used}),
                "review": "allowed" if exception else "unreviewed",
                "category": exception["category"] if exception else None,
                "reason": exception["reason"] if exception else None,
            })
        index = end
    return results


def _longest(hits):
    best = current = 0
    for matched in hits:
        current = current + 1 if matched else 0
        best = max(best, current)
    return best + gate._K - 1 if best else 0


def _aggregate(states, source_hashes, line_findings, roster, allow_path):
    similarity = gate._load_similarity()
    line_allow, run_allow = gate._read_allowlist(allow_path)
    files, long_runs = [], []
    for source_name in sorted(states):
        source = Path(source_name)
        if _sha(source) != source_hashes[source_name]:
            raise ValueError(f"own source changed during sharded audit: {source}")
        literal, renamed, literal_refs, renamed_refs = states[source_name]
        tokens, where = similarity.tokens(source)
        renamed_tokens = similarity.renamed(tokens)
        if len(literal) != max(0, len(tokens) - gate._K + 1) or len(renamed) != len(literal):
            raise ValueError(f"own token windows changed during audit: {source}")
        for is_renamed, values, hits, refs in ((False, tokens, literal, literal_refs),
                                              (True, renamed_tokens, renamed, renamed_refs)):
            for run in _run_masks(values, where, hits, refs, roster,
                                  renamed=is_renamed, allow=run_allow):
                run["source_path"] = source_name
                run["source_sha256"] = source_hashes[source_name]
                long_runs.append(run)
        files.append({
            "path": source_name, "sha256": source_hashes[source_name],
            "token_window_size": gate._K,
            "token_share": sum(literal) / max(1, len(literal)),
            "renamed_token_share": sum(renamed) / max(1, len(renamed)),
            "longest_literal_run_tokens": _longest(literal),
            "longest_renamed_run_tokens": _longest(renamed),
        })
    lines = [line_findings[key] for key in sorted(line_findings)]
    for line in lines:
        line["references"] = sorted(line["references"].values(), key=lambda row: row["path"])
        exception = line_allow.get(line["normalized_line_sha256"])
        line["review"] = "allowed" if exception else "unreviewed"
        line["category"] = exception["category"] if exception else None
        line["reason"] = exception["reason"] if exception else None
    long_runs.sort(key=lambda row: (-row["tokens"], row["source_path"],
                                    row["source_line_start"], row["kind"]))
    used_lines = {row["normalized_line_sha256"] for row in lines}
    used_runs = {(row["kind"], row["run_sha256"]) for row in long_runs}
    unused_lines = sorted(line_allow.keys() - used_lines)
    unused_runs = sorted(run_allow.keys() - used_runs)
    unreviewed_lines = sum(row["review"] == "unreviewed" for row in lines)
    unreviewed_runs = sum(row["review"] == "unreviewed" for row in long_runs)
    return {
        "source_count": len(files), "files": files,
        "line_findings": lines, "long_runs": long_runs,
        "unreviewed_line_hit_count": unreviewed_lines,
        "unreviewed_long_run_count": unreviewed_runs,
        "unused_allowlist_hashes": unused_lines,
        "unused_run_allowlist": [{"kind": kind, "sha256": digest}
                                 for kind, digest in unused_runs],
        "review_required": bool(unreviewed_lines or unreviewed_runs or unused_lines or unused_runs),
    }


def run(tree, build_path, refs, allow_path, out, *, max_ref_bytes=8 * 1024 * 1024,
        max_ref_files=500, expected_ref_count=None, module_root=gate._MODULE_ROOT,
        plan=False):
    tree = Path(tree).expanduser().resolve()
    build_path = Path(build_path).expanduser().resolve()
    allow_path = Path(allow_path).expanduser().resolve()
    module_root = Path(module_root).expanduser().resolve()
    out = Path(out).expanduser().resolve()
    if out.exists():
        raise ValueError(f"audit output already exists: {out}")
    if not tree.is_dir() or not build_path.is_file() or not allow_path.is_file():
        raise ValueError("emitted tree, BUILD.json, and allowlist must exist")
    similarity = gate._load_similarity()
    ref_files = gate._reference_files(refs, {ext.lower() for ext in similarity.SRC_EXT})
    if not ref_files:
        raise ValueError("no reference source files found")
    if any(source.is_relative_to(tree) or source.is_relative_to(module_root) for source in ref_files):
        raise ValueError("reference corpus overlaps Nimbus own source")
    groups = _shards(ref_files, max_ref_bytes, max_ref_files)
    overview = {"reference_count": len(ref_files),
                "reference_bytes": sum(path.stat().st_size for path in ref_files),
                "shard_count": len(groups), "max_ref_bytes": max_ref_bytes,
                "max_ref_files": max_ref_files}
    if plan:
        return overview
    if expected_ref_count is None or expected_ref_count < 1:
        raise ValueError("--run requires a positive --expected-ref-count")
    if len(ref_files) != expected_ref_count:
        raise ValueError(f"reference roster count differs: expected {expected_ref_count}, found {len(ref_files)}")
    overview["expected_ref_count"] = expected_ref_count

    manifest, manifest_path = gate._tree_manifest(tree)
    # Fail before opening output if BUILD and tree do not bind to one another.
    gate._build_sources(build_path, manifest, manifest_path, tree)
    inputs = {"manifest_sha256": _sha(manifest_path), "build_sha256": _sha(build_path),
              "allow_sha256": _sha(allow_path)}
    roster = []
    for number, group in enumerate(groups, 1):
        for path in group:
            roster.append({"path": str(path), "sha256": _sha(path),
                           "bytes": path.stat().st_size, "shard": number})
    roster_by_path = {row["path"]: index + 1 for index, row in enumerate(roster)}
    roster_hash = gate._sha256(json.dumps(roster, sort_keys=True, separators=(",", ":")).encode())
    out.mkdir(parents=True)
    (out / "shards").mkdir()
    _write_json(out / "ROSTER.json", {"schema": 1, **overview, "references": roster,
                                      "roster_sha256": roster_hash,
                                      "scope": "complete_supplied_reference_roster"})
    status = {"schema": 1, "status": "incomplete", "qualified": False,
              "completed_shards": 0, "shard_count": len(groups),
              "roster_sha256": roster_hash}
    _write_json(out / "STATUS.json", status)

    def guard_inputs():
        for key, path in (("manifest_sha256", manifest_path), ("build_sha256", build_path),
                          ("allow_sha256", allow_path)):
            if _sha(path) != inputs[key]:
                raise ValueError(f"audit input changed during sharded scan: {path}")

    states = {}
    source_hashes = None
    line_findings = {}
    try:
        for number, group in enumerate(groups, 1):
            guard_inputs()
            expected = {row["path"]: row["sha256"] for row in roster if row["shard"] == number}

            def capture(source, tokens, renamed_tokens, literal_hits, renamed_hits,
                        literal_sources, renamed_sources):
                name = str(source)
                if name not in states:
                    size = len(literal_hits)
                    states[name] = (bytearray(size), bytearray(size),
                                    array("I", [0]) * size, array("I", [0]) * size)
                literal, renamed, literal_refs, renamed_refs = states[name]
                if len(literal) != len(literal_hits) or len(renamed) != len(renamed_hits):
                    raise ValueError(f"own source token count changed across shards: {source}")
                for hits, combined, ref_ids, values, index in (
                        (literal_hits, literal, literal_refs, tokens, literal_sources),
                        (renamed_hits, renamed, renamed_refs, renamed_tokens, renamed_sources)):
                    for position, matched in enumerate(hits):
                        if not matched:
                            continue
                        combined[position] = 1
                        if not ref_ids[position]:
                            reference = str(index[tuple(values[position:position + gate._K])])
                            ref_ids[position] = roster_by_path[reference]

            report = gate.scan(tree, group, allow_path, module_root=module_root,
                               build_path=build_path, window_capture=capture)
            actual = {row["path"]: row["sha256"] for row in report["references"]}
            if actual != expected:
                raise ValueError(f"reference roster changed in shard {number}")
            current = {row["path"]: row["sha256"] for row in report["files"]}
            if source_hashes is None:
                source_hashes = current
            elif current != source_hashes:
                raise ValueError(f"own source roster changed in shard {number}")
            for file in report["files"]:
                for hit in file["line_hits"]:
                    key = (file["path"], hit["line"], hit["normalized_line_sha256"])
                    row = line_findings.setdefault(key, {
                        "source_path": file["path"], "source_sha256": file["sha256"],
                        "line": hit["line"], "text": hit["text"],
                        "normalized_line_sha256": hit["normalized_line_sha256"],
                        "references": {},
                    })
                    reference = hit["reference_path"]
                    row["references"][reference] = {
                        "path": reference, "sha256": hit["reference_sha256"],
                        "shard": number}
            _write_json(out / "shards" / f"shard-{number:04d}.json", {
                "schema": 1, "scope": "partial_reference_shard",
                "qualification_allowed": False, "shard": number,
                "shard_count": len(groups), "roster_sha256": roster_hash,
                "scan": report,
            })
            guard_inputs()
            status["completed_shards"] = number
            _write_json(out / "STATUS.json", status)
            print(f"license reference shard {number}/{len(groups)} complete", flush=True)
            del report
            gc.collect()

        for row in roster:
            if _sha(row["path"]) != row["sha256"]:
                raise ValueError(f"reference changed during sharded audit: {row['path']}")
        guard_inputs()
        combined = _aggregate(states, source_hashes or {}, line_findings, roster, allow_path)
        aggregate = {"schema": 1, "scope": "complete_supplied_reference_roster",
                     "qualified": False, "status": "complete", **overview,
                     "roster_sha256": roster_hash,
                     "inputs": {"tree": str(tree), "build_path": str(build_path),
                                "allow_path": str(allow_path), "module_root": str(module_root),
                                **inputs},
                     "shard_reports": [f"shards/shard-{number:04d}.json"
                                       for number in range(1, len(groups) + 1)],
                     **combined}
        _write_json(out / "AGGREGATE.json", aggregate)
        status.update(status="complete", review_required=aggregate["review_required"])
        _write_json(out / "STATUS.json", status)
        return aggregate
    except Exception as exc:
        status["error"] = str(exc)
        _write_json(out / "STATUS.json", status)
        raise


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--plan", action="store_true", help="show file/byte shards without scanning")
    mode.add_argument("--run", action="store_true", help="run all shards and write an aggregate")
    parser.add_argument("--tree", required=True, type=Path)
    parser.add_argument("--build", required=True, type=Path)
    parser.add_argument("--ref", required=True, nargs="+", type=Path)
    parser.add_argument("--allow", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--max-ref-bytes", type=int, default=8 * 1024 * 1024)
    parser.add_argument("--max-ref-files", type=int, default=500)
    parser.add_argument("--expected-ref-count", type=int,
                        help="required with --run; prevents a partial reference directory appearing complete")
    args = parser.parse_args(argv)
    try:
        result = run(args.tree, args.build, args.ref, args.allow, args.out,
                     max_ref_bytes=args.max_ref_bytes, max_ref_files=args.max_ref_files,
                     expected_ref_count=args.expected_ref_count, plan=args.plan)
    except (OSError, ValueError, RuntimeError) as exc:
        print(f"sharded license audit error: {exc}", file=sys.stderr)
        return 2
    if args.plan:
        print(json.dumps(result, sort_keys=True))
        return 0
    print(json.dumps({"status": result["status"], "review_required": result["review_required"],
                      "shards": result["shard_count"], "out": str(args.out)}, sort_keys=True))
    return 1 if result["review_required"] else 0


if __name__ == "__main__":
    raise SystemExit(main())

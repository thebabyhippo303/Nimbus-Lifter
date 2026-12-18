# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Fail-closed similarity gate for Nimbus recompiler source and emitted C/H.

This is a review aid, not a legal determination. It reports Nimbus-side source
text only; reference-side findings contain paths and hashes, never excerpts.
"""
from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import re
import sys
from typing import Iterable

if __package__:
    from .source_paths import source_suffix
    from .workspace import SOURCE_ROOT, TOOL_ROOT
else:  # direct license_gate.py CLI invocation
    from source_paths import source_suffix
    from workspace import SOURCE_ROOT, TOOL_ROOT


_MODULE_ROOT = Path(__file__).resolve().parent
_SIMILARITY_PATH = TOOL_ROOT / "tools" / "license-sweep" / "similarity.py"
_OWN_EXTENSIONS = {".py", ".c", ".h", ".cc", ".cpp", ".hpp", ".inc"}
_TREE_EXTENSIONS = _OWN_EXTENSIONS - {".py"}
# similarity.py auto-discovers C/H/INC only. Explicit BUILD dependencies can
# also be assembly inputs; its line/token scanner accepts those paths directly.
_BUILD_CODE_EXTENSIONS = _OWN_EXTENSIONS | {".s"}
_ALLOW_CATEGORIES = {"interface", "generic"}
_LINE_SHA_RE = re.compile(r"^[0-9a-f]{64}$")
_RUN_SHA_RE = re.compile(r"^[0-9a-f]{64}$")
_K = 12
_LONG_RUN_TOKENS = 20


def _load_similarity():
    spec = importlib.util.spec_from_file_location("nimbus_license_similarity", _SIMILARITY_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load scanner helper at {_SIMILARITY_PATH}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def normalized_line_sha(line: str) -> str:
    """Hash one already-normalized line exactly as the line gate compares it."""
    normalized = " ".join(line.split())
    return _sha256(normalized.encode("utf-8"))


def _source_files(paths: Iterable[Path], extensions: set[str]) -> list[Path]:
    found = set()
    for root in paths:
        root = root.expanduser().resolve()
        if root.is_file():
            if source_suffix(root).lower() in extensions:
                found.add(root)
        elif root.is_dir():
            found.update(p.resolve() for p in root.rglob("*")
                         if p.is_file() and source_suffix(p).lower() in extensions)
    return sorted(found, key=lambda p: str(p))


def _reference_files(paths: Iterable[Path], extensions: set[str]) -> list[Path]:
    """Mirror similarity.py: explicit files are accepted; directories are source-filtered."""
    found = set()
    for root in paths:
        root = root.expanduser().resolve()
        if not root.exists():
            raise ValueError(f"reference input does not exist: {root}")
        if root.is_file():
            found.add(root)
        elif root.is_dir():
            found.update(p.resolve() for p in root.rglob("*")
                         if p.is_file() and source_suffix(p).lower() in extensions)
    return sorted(found, key=lambda p: str(p))


def _read_allowlist(path: Path) -> tuple[dict[str, dict], dict[tuple[str, str], dict]]:
    try:
        document = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise ValueError(f"cannot read allowlist {path}: {exc}") from exc
    if not isinstance(document, dict) or document.get("version") != 1:
        raise ValueError("allowlist must be an object with version: 1")
    rows = document.get("entries", [])
    run_rows = document.get("runs", [])
    if not isinstance(rows, list) or not isinstance(run_rows, list):
        raise ValueError("allowlist entries must be an array")
    result, run_result = {}, {}
    for row in rows:
        if not isinstance(row, dict):
            raise ValueError("allowlist entries must be objects")
        digest, category, reason = row.get("sha256"), row.get("category"), row.get("reason")
        if (not isinstance(digest, str) or not _LINE_SHA_RE.fullmatch(digest) or
                not isinstance(category, str) or category not in _ALLOW_CATEGORIES or
                not isinstance(reason, str) or
                not reason.strip()):
            raise ValueError("each allow entry needs line sha256, interface/generic category, and reason")
        if digest in result:
            raise ValueError(f"duplicate allowlist line hash: {digest}")
        result[digest] = {"category": category, "reason": reason.strip()}
    for row in run_rows:
        if not isinstance(row, dict):
            raise ValueError("allowlist run entries must be objects")
        kind, digest = row.get("kind"), row.get("sha256")
        category, reason = row.get("category"), row.get("reason")
        if (kind not in ("literal", "renamed") or not isinstance(digest, str) or
                not _RUN_SHA_RE.fullmatch(digest) or not isinstance(category, str) or
                category not in _ALLOW_CATEGORIES or
                not isinstance(reason, str) or not reason.strip()):
            raise ValueError("each run allow entry needs kind, exact run sha256, category, and reason")
        key = (kind, digest)
        if key in run_result:
            raise ValueError(f"duplicate allowlist run hash: {kind}:{digest}")
        run_result[key] = {"category": category, "reason": reason.strip()}
    return result, run_result


def _tree_manifest(tree: Path) -> tuple[dict, Path]:
    paths = [tree / "manifest.json", tree / "MANIFEST.json"]
    manifest_path = next((p for p in paths if p.is_file()), None)
    if manifest_path is None:
        raise ValueError(f"emitted tree has no manifest.json: {tree}")
    try:
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise ValueError(f"cannot read emitted manifest {manifest_path}: {exc}") from exc
    if not isinstance(manifest, dict):
        raise ValueError("emitted manifest must be a JSON object")
    rows = manifest.get("functions")
    count = manifest.get("function_count")
    if (not isinstance(rows, list) or not isinstance(count, int) or
            isinstance(count, bool) or count <= 0 or len(rows) != count):
        raise ValueError("emitted manifest must list a positive function_count matching functions")
    funcs_dir = tree / "funcs"
    actual = sorted(p for p in funcs_dir.glob("*.c") if p.is_file()) if funcs_dir.is_dir() else []
    if len(actual) != count:
        raise ValueError(f"emitted manifest declares {count} functions but funcs/ has {len(actual)} C files")
    actual_by_name = {p.name: p for p in actual}
    seen_symbols = set()
    for row in rows:
        if not isinstance(row, dict) or not isinstance(row.get("symbol"), str):
            raise ValueError("emitted manifest function rows need a symbol")
        symbol = row["symbol"]
        if symbol in seen_symbols:
            raise ValueError(f"duplicate emitted function symbol: {symbol}")
        seen_symbols.add(symbol)
        source = actual_by_name.get(symbol + ".c")
        expected = row.get("sha256")
        if source is None or not isinstance(expected, str) or not _LINE_SHA_RE.fullmatch(expected):
            raise ValueError(f"invalid emitted function source record: {symbol}")
        if _sha256(source.read_bytes()) != expected:
            raise ValueError(f"emitted function source hash mismatch: {source}")
    if seen_symbols != {path.stem for path in actual}:
        raise ValueError("emitted manifest function symbols do not match funcs/ sources")
    supports = manifest.get("support_sha256", {})
    if not isinstance(supports, dict):
        raise ValueError("emitted manifest support_sha256 must be an object")
    for relative, expected in supports.items():
        if (not isinstance(relative, str) or not isinstance(expected, str) or
                not _LINE_SHA_RE.fullmatch(expected)):
            raise ValueError("emitted manifest support records must map paths to SHA-256")
        path = (tree / relative).resolve()
        if not path.is_relative_to(tree) or not path.is_file():
            raise ValueError(f"emitted support source is missing or unsafe: {relative}")
        if _sha256(path.read_bytes()) != expected:
            raise ValueError(f"emitted support source hash mismatch: {path}")
    return manifest, manifest_path


def _manifest_external_sources(manifest: dict, manifest_path: Path,
                               tree: Path, module_root: Path) -> list[dict]:
    """Read explicit external C/H inputs named by the emitted manifest."""
    candidates = []

    def take(row, location):
        if isinstance(row, str):
            row = {"path": row}
        if not isinstance(row, dict):
            raise ValueError(f"{location} source records must be objects")
        values = row.get("sources", row.get("files", row.get("source", row.get("path"))))
        if values is None:
            return
        single_sha = row.get("sha256") if isinstance(values, str) else None
        if not isinstance(values, list):
            values = [values]
        for value in values:
            if isinstance(value, str):
                path, expected = value, single_sha
            elif isinstance(value, dict):
                path, expected = value.get("path"), value.get("sha256")
            else:
                raise ValueError(f"{location} source path must be a string or object")
            if not isinstance(path, str) or not path:
                raise ValueError(f"{location} source record is missing a path")
            if expected is not None and (not isinstance(expected, str) or
                                         not _LINE_SHA_RE.fullmatch(expected)):
                raise ValueError(f"{location} source has invalid sha256: {path}")
            candidates.append({"path": path, "expected_sha256": expected,
                               "manifest_entry": location})

    for key in ("external_sources", "hand_sources"):
        rows = manifest.get(key, [])
        if not isinstance(rows, list):
            raise ValueError(f"manifest {key} must be an array")
        for i, row in enumerate(rows):
            take(row, f"{key}[{i}]")
    validation = manifest.get("validation", {})
    if validation is not None:
        if not isinstance(validation, dict):
            raise ValueError("manifest validation must be an object")
        rows = validation.get("hand_units", [])
        if not isinstance(rows, list):
            raise ValueError("manifest validation.hand_units must be an array")
        for i, row in enumerate(rows):
            take(row, f"validation.hand_units[{i}]")

    result = []
    for source in candidates:
        requested = Path(source["path"]).expanduser()
        if requested.is_absolute():
            resolved = requested.resolve()
        else:
            options = (tree / requested, module_root / requested, module_root.parent / requested,
                       SOURCE_ROOT / requested)
            resolved = next((p.resolve() for p in options if p.is_file()), options[0].resolve())
        if not resolved.is_file():
            raise ValueError(f"manifest external source is missing: {source['path']}")
        if source_suffix(resolved).lower() not in _OWN_EXTENSIONS - {".inc"}:
            raise ValueError(f"manifest external source is not C/H/Python: {source['path']}")
        actual_sha = _sha256(resolved.read_bytes())
        expected = source["expected_sha256"]
        if expected is not None and actual_sha != expected:
            raise ValueError(f"manifest external source hash mismatch: {source['path']}")
        if resolved in (tree, module_root) or tree in resolved.parents or module_root in resolved.parents:
            continue
        result.append({"path": resolved, "sha256": actual_sha,
                       "manifest_entry": source["manifest_entry"],
                       "manifest_path": str(manifest_path),
                       "manifest_sha256": _sha256(manifest_path.read_bytes())})
    return result


def _build_sources(build_path: Path, manifest: dict, manifest_path: Path,
                   tree: Path) -> tuple[list[dict], dict]:
    """Validate build identity and return its code inputs for source scanning.

    BUILD.json records adapted bridge files in ``generated_support_sha256``.
    They live beside BUILD.json under ``bridge/`` and are not emitted-tree
    manifest entries, so they need their own hash and provenance checks here.
    Every dependency is hash-checked, including metadata that is not C source.
    """
    build_path = build_path.expanduser().resolve()
    if not build_path.is_file():
        raise ValueError(f"build report does not exist: {build_path}")
    try:
        build = json.loads(build_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        raise ValueError(f"cannot read build report {build_path}: {exc}") from exc
    if not isinstance(build, dict):
        raise ValueError("build report must be a JSON object")
    option_hash = manifest.get("options_hash")
    if not isinstance(option_hash, str) or not option_hash:
        raise ValueError("emitted manifest is missing options_hash required by --build")
    if build.get("options_hash") != option_hash:
        raise ValueError("BUILD.json options_hash does not match emitted manifest")

    manifest_sha = _sha256(manifest_path.read_bytes())
    if build.get("manifest_sha256") != manifest_sha:
        raise ValueError("BUILD.json manifest_sha256 does not match emitted manifest")
    build_tree = build.get("tree")
    if not isinstance(build_tree, str) or Path(build_tree).expanduser().resolve() != tree:
        raise ValueError("BUILD.json tree does not match emitted tree")
    for key in ("manifest_sha256", "tree_manifest_sha256"):
        if key in build and build[key] != manifest_sha:
            raise ValueError(f"BUILD.json {key} does not match emitted manifest")

    dependencies = build.get("dependency_sha256")
    if not isinstance(dependencies, dict):
        raise ValueError("BUILD.json is missing dependency_sha256 tree binding")
    for path, digest in dependencies.items():
        if (not isinstance(path, str) or not isinstance(digest, str) or
                not _LINE_SHA_RE.fullmatch(digest)):
            raise ValueError("BUILD.json dependency_sha256 entries must map paths to SHA-256")

    expected_tree_sources = {
        (tree / "funcs" / f"{row['symbol']}.c").resolve(): row["sha256"]
        for row in manifest["functions"]
    }
    for relative, digest in manifest.get("support_sha256", {}).items():
        path = (tree / relative).resolve()
        if not path.is_relative_to(tree):
            raise ValueError(f"emitted support path escapes tree: {relative}")
        expected_tree_sources[path] = digest
    dependency_paths = {}
    dependency_records = []
    for entry_path, expected in dependencies.items():
        requested = Path(entry_path).expanduser()
        if not requested.is_absolute():
            raise ValueError(f"BUILD.json dependency path must be absolute: {entry_path}")
        resolved = requested.resolve()
        if resolved in dependency_paths and dependency_paths[resolved] != expected:
            raise ValueError(f"BUILD.json conflicting dependency hashes: {resolved}")
        dependency_paths[resolved] = expected
        dependency_records.append((entry_path, resolved, expected))
    for path, expected in expected_tree_sources.items():
        if dependency_paths.get(path) != expected:
            raise ValueError(f"BUILD.json omits or changes emitted tree dependency: {path}")

    context = manifest.get("context", {})
    if not isinstance(context, dict):
        raise ValueError("emitted manifest context must be an object")
    bridge_inputs = context.get("bridge_inputs", {})
    if not isinstance(bridge_inputs, dict):
        raise ValueError("emitted manifest context.bridge_inputs must be an object")
    bridge_expected = {
        "nimbus_hy_rt.h", "tw_prelude.h", "hy_rt_nimbus.c",
        "bridge_fcontext_nimbus.c", "hy_fn_table_nimbus.c", "bridge_compat_nimbus.c",
        "dc_yield_reach.h",
    }
    modern_allocator_trace = "allocator_trace" in build
    if modern_allocator_trace and type(build["allocator_trace"]) is not bool:
        raise ValueError("BUILD.json allocator_trace flag must be boolean")
    if modern_allocator_trace:
        bridge_expected.add("nimbus_allocator_trace.h")
    generated = build.get("generated_support_sha256")
    if not isinstance(generated, dict):
        raise ValueError("BUILD.json generated_support_sha256 must be an object")
    if bridge_inputs and set(generated) != bridge_expected:
        raise ValueError("BUILD.json omits or adds generated bridge support entries")
    if not bridge_inputs and generated:
        raise ValueError("BUILD.json has generated bridge support absent from emitted manifest")

    rows = []
    bridge_dir = build_path.parent / "bridge"
    build_sha = _sha256(build_path.read_bytes())
    for name, expected in sorted(generated.items()):
        if (not isinstance(name, str) or Path(name).name != name or
                not isinstance(expected, str) or not _LINE_SHA_RE.fullmatch(expected)):
            raise ValueError("BUILD.json generated support entries need safe filenames and SHA-256")
        source = bridge_dir / name
        if not source.is_file():
            raise ValueError(f"BUILD.json generated bridge support is missing: {source}")
        actual = _sha256(source.read_bytes())
        if actual != expected:
            raise ValueError(f"BUILD.json generated bridge support hash mismatch: {source}")
        if dependency_paths.get(source.resolve()) != expected:
            raise ValueError(f"BUILD.json omits or changes generated bridge dependency: {source}")
        rows.append({"path": source.resolve(), "sha256": actual,
                     "build_path": str(build_path),
                     "build_sha256": build_sha,
                     "build_entry": f"generated_support_sha256.{name}"})
    generated_paths = {row["path"] for row in rows}
    added_dependencies = set()
    for entry_path, source, expected in dependency_records:
        if not source.is_file():
            raise ValueError(f"BUILD.json dependency is missing: {entry_path}")
        actual = _sha256(source.read_bytes())
        if actual != expected:
            raise ValueError(f"BUILD.json dependency hash mismatch: {entry_path}")
        if (source_suffix(source).lower() in _BUILD_CODE_EXTENSIONS and
                source not in expected_tree_sources and source not in generated_paths and
                source not in added_dependencies):
            rows.append({"path": source, "sha256": expected,
                         "build_path": str(build_path), "build_sha256": build_sha,
                         "build_entry": f"dependency_sha256.{entry_path}",
                         "build_entry_path": entry_path, "build_entry_sha256": expected})
            added_dependencies.add(source)
    return rows, {"path": str(build_path), "sha256": build_sha,
                  "options_hash": option_hash,
                  "manifest_sha256": manifest_sha,
                  "generated_support_count": len(generated_paths),
                  "build_dependency_count": len(added_dependencies)}


def _ref_index(similarity, ref_files: list[Path]):
    line_sources: dict[str, Path] = {}
    token_windows: dict[tuple[str, ...], Path] = {}
    renamed_windows: dict[tuple[str, ...], Path] = {}
    provenance = []
    for path in ref_files:
        raw = path.read_bytes()
        provenance.append({"path": str(path), "sha256": _sha256(raw)})
        for _, line in similarity.norm_lines(path):
            line_sources.setdefault(line, path)
        tokens, _ = similarity.tokens(path)
        renamed = similarity.renamed(tokens)
        for i in range(max(0, len(tokens) - _K + 1)):
            token_windows.setdefault(tuple(tokens[i:i + _K]), path)
            renamed_windows.setdefault(tuple(renamed[i:i + _K]), path)
    return line_sources, token_windows, renamed_windows, provenance


def _runs(tokens: list[str], where: list[int], window_sources: dict,
          *, threshold: int, renamed: bool = False) -> list[dict]:
    runs = []
    i = 0
    final = len(tokens) - _K + 1
    while i < final:
        first_window = tuple(tokens[i:i + _K])
        if first_window not in window_sources:
            i += 1
            continue
        j = i + 1
        while j < final and tuple(tokens[j:j + _K]) in window_sources:
            j += 1
        length = j - i + _K - 1
        if length >= threshold:
            run_tokens = tokens[i:j + _K - 1]
            runs.append({
                "kind": "renamed" if renamed else "literal",
                "tokens": length,
                "source_line_start": where[i] if where else 0,
                "source_line_end": where[min(j + _K - 2, len(where) - 1)] if where else 0,
                "reference_path": str(window_sources[first_window]),
                "run_sha256": _sha256("\0".join(run_tokens).encode("utf-8")),
            })
        i = j
    return runs


def scan(tree: Path, refs: Iterable[Path], allow_path: Path, *,
         module_root: Path = _MODULE_ROOT, build_path: Path | None = None,
         window_capture=None, long_run_tokens: int = _LONG_RUN_TOKENS) -> dict:
    """Analyze emitted tree and this module; no reference excerpts enter report."""
    if type(long_run_tokens) is not int or long_run_tokens < _K:
        raise ValueError(f'long-run threshold must be at least the {_K}-token window')
    tree = tree.expanduser().resolve()
    module_root = module_root.expanduser().resolve()
    if not tree.is_dir():
        raise ValueError(f"emitted tree is not a directory: {tree}")
    if not module_root.is_dir():
        raise ValueError(f"module source directory is not a directory: {module_root}")
    similarity = _load_similarity()
    allow_sha256 = _sha256(allow_path.read_bytes())
    line_allow, run_allow = _read_allowlist(allow_path)
    ref_files = _reference_files(refs, {ext.lower() for ext in similarity.SRC_EXT})
    if not ref_files:
        raise ValueError("no reference source files found")
    manifest, manifest_path = _tree_manifest(tree)
    external_sources = _manifest_external_sources(manifest, manifest_path, tree, module_root)
    build_sources, build_report = ([], None)
    if build_path is not None:
        build_sources, build_report = _build_sources(build_path, manifest, manifest_path, tree)
    own_files = _source_files((tree,), _TREE_EXTENSIONS)
    own_files = sorted(set(own_files) | set(_source_files((module_root,), _OWN_EXTENSIONS)) |
                       {row["path"] for row in external_sources} |
                       {row["path"] for row in build_sources},
                       key=lambda p: str(p))
    source_meta = {}
    for path in _source_files((tree,), _TREE_EXTENSIONS):
        source_meta[path] = {"role": "emitted_tree"}
    for path in _source_files((module_root,), _OWN_EXTENSIONS):
        source_meta.setdefault(path, {"role": "module_source"})
    for row in external_sources:
        source_meta.setdefault(row["path"], {
            "role": "manifest_external", "manifest_entry": row["manifest_entry"],
            "manifest_path": row["manifest_path"], "manifest_sha256": row["manifest_sha256"],
        })
    for row in build_sources:
        source_meta.setdefault(row["path"], {
            "role": "build_dependency" if "build_entry_path" in row else "build_generated_support",
            "build_path": row["build_path"], "build_sha256": row["build_sha256"],
            "build_entry": row["build_entry"],
            **({"build_entry_path": row["build_entry_path"],
                "build_entry_sha256": row["build_entry_sha256"]}
               if "build_entry_path" in row else {}),
        })
    line_sources, token_sources, renamed_sources, ref_provenance = _ref_index(similarity, ref_files)
    ref_hashes = {row["path"]: row["sha256"] for row in ref_provenance}
    used_line_allow = set()
    used_run_allow = set()
    report_files = []
    long_runs = []
    unreviewed_hits = 0

    for source in own_files:
        raw = source.read_bytes()
        line_rows = list(similarity.norm_lines(source))
        hits = []
        for line_no, text in line_rows:
            ref = line_sources.get(text)
            if ref is None:
                continue
            digest = normalized_line_sha(text)
            exception = line_allow.get(digest)
            if exception:
                used_line_allow.add(digest)
            else:
                unreviewed_hits += 1
            # The source excerpt is Nimbus-owned. Reference content is never
            # retained, printed, or written to the report.
            hits.append({
                "line": line_no, "text": text, "normalized_line_sha256": digest,
                "reference_path": str(ref),
                "reference_sha256": ref_hashes[str(ref)],
                "review": "allowed" if exception else "unreviewed",
                "category": exception["category"] if exception else None,
                "reason": exception["reason"] if exception else None,
            })

        tokens, where = similarity.tokens(source)
        renamed = similarity.renamed(tokens)
        token_window_count = max(0, len(tokens) - _K + 1)
        renamed_window_count = max(0, len(renamed) - _K + 1)
        if window_capture is None:
            token_share = (sum(tuple(tokens[i:i + _K]) in token_sources
                               for i in range(token_window_count)) / max(1, token_window_count))
            renamed_share = (sum(tuple(renamed[i:i + _K]) in renamed_sources
                                 for i in range(renamed_window_count)) /
                             max(1, renamed_window_count))
        else:
            literal_hits = bytearray(tuple(tokens[i:i + _K]) in token_sources
                                     for i in range(token_window_count))
            renamed_hits = bytearray(tuple(renamed[i:i + _K]) in renamed_sources
                                     for i in range(renamed_window_count))
            token_share = sum(literal_hits) / max(1, token_window_count)
            renamed_share = sum(renamed_hits) / max(1, renamed_window_count)
            window_capture(source, tokens, renamed, literal_hits, renamed_hits,
                           token_sources, renamed_sources)
        literal_runs = _runs(tokens, where, token_sources, threshold=long_run_tokens)
        structural_runs = _runs(renamed, where, renamed_sources,
                                threshold=long_run_tokens, renamed=True)
        for run in literal_runs + structural_runs:
            run["source_path"] = str(source)
            run["source_sha256"] = _sha256(raw)
            exception = run_allow.get((run["kind"], run["run_sha256"]))
            if exception:
                used_run_allow.add((run["kind"], run["run_sha256"]))
            run["review"] = "allowed" if exception else "unreviewed"
            run["category"] = exception["category"] if exception else None
            run["reason"] = exception["reason"] if exception else None
            long_runs.append(run)
        report_files.append({
            "path": str(source), "sha256": _sha256(raw),
            "input": source_meta.get(source, {"role": "source"}),
            "nontrivial_line_count": len(line_rows), "line_hits": hits,
            "token_window_size": _K, "token_share": token_share,
            "renamed_token_share": renamed_share,
            "longest_literal_run_tokens": similarity.longest_run(tokens, token_sources, _K)[1],
            "longest_renamed_run_tokens": similarity.longest_run(renamed, renamed_sources, _K)[1],
        })

    unused_line_allow = sorted(set(line_allow) - used_line_allow)
    unused_run_allow = sorted(set(run_allow) - used_run_allow)
    long_runs.sort(key=lambda r: (-r["tokens"], r["source_path"], r["source_line_start"], r["kind"]))
    unreviewed_runs = sum(row["review"] == "unreviewed" for row in long_runs)
    review_required = bool(unreviewed_hits or unused_line_allow or unreviewed_runs or unused_run_allow)
    if _sha256(allow_path.read_bytes()) != allow_sha256:
        raise ValueError('allowlist changed during scan')
    return {
        "schema_version": 1,
        "tool": "nimbus-recomp-license-gate-v1",
        "disclaimer": "Similarity findings are review evidence, not a legal determination.",
        "tree": str(tree.expanduser().resolve()),
        "module_root": str(module_root.expanduser().resolve()),
        "manifest": {"path": str(manifest_path), "sha256": _sha256(manifest_path.read_bytes()),
                     "function_count": manifest["function_count"]},
        "build": build_report,
        "line_normalization": "license-sweep similarity.norm_lines; comments and whitespace removed",
        "line_allow_hash": "SHA-256 of exact normalized line UTF-8 bytes",
        "run_allow_hash": "SHA-256 of NUL-separated exact literal or renamed token sequence",
        "token_window_size": _K,
        "long_run_threshold_tokens": long_run_tokens,
        "allowlist": {"path": str(allow_path.resolve()), "sha256": allow_sha256,
                      "line_entries": len(line_allow), "run_entries": len(run_allow)},
        "references": ref_provenance,
        "source_count": len(report_files),
        "unreviewed_line_hit_count": unreviewed_hits,
        "unused_allowlist_hashes": unused_line_allow,
        "unreviewed_long_run_count": unreviewed_runs,
        "unused_run_allowlist": [{"kind": kind, "sha256": digest}
                                 for kind, digest in unused_run_allow],
        "long_run_count": len(long_runs),
        "long_runs": long_runs,
        "review_required": review_required,
        "files": report_files,
    }


def validate_m1_report(report, *, manifest_sha256, build_sha256):
    """Reject stale/insufficient scan scope; this does not perform a new scan."""
    if report.get('long_run_threshold_tokens') != 20:
        raise ValueError('M1 requires the actual 20-token scan, not a historical threshold')
    allow = report.get('allowlist', {})
    if allow.get('line_entries') != 0 or allow.get('run_entries') != 0:
        raise ValueError('M1 requires empty line/run allowlists')
    if (report.get('manifest', {}).get('sha256') != manifest_sha256 or
            not isinstance(report.get('build'), dict) or report['build'].get('sha256') != build_sha256):
        raise ValueError('M1 scan does not bind the exact emitted manifest and BUILD closure')
    if (report.get('review_required') is not False or report.get('long_run_count') != 0 or
            report.get('unreviewed_long_run_count') != 0 or report.get('source_count', 0) <= 0):
        raise ValueError('M1 source-closure scan still has findings or incomplete coverage')


def _print_report(report: dict, *, out: Path, show: int = 20) -> None:
    print(f"license gate: {report['source_count']} Nimbus source files, "
          f"{len(report['references'])} reference files; "
          f"{report['unreviewed_line_hit_count']} unreviewed line hits, "
          f"{report['unreviewed_long_run_count']} unreviewed long runs")
    printed = 0
    seen = set()
    for file in report["files"]:
        for hit in file["line_hits"]:
            key = ("line", hit["normalized_line_sha256"])
            if key in seen:
                continue
            seen.add(key)
            if printed >= show:
                continue
            tag = "allowed" if hit["review"] == "allowed" else "REVIEW REQUIRED"
            excerpt = hit["text"]
            if len(excerpt) > 180:
                excerpt = excerpt[:177] + "..."
            print(f"{tag}: {file['path']}:{hit['line']}: {excerpt}  "
                  f"<- {hit['reference_path']}")
            printed += 1
    for run in report["long_runs"]:
        key = ("run", run["kind"], run["run_sha256"])
        if key in seen:
            continue
        seen.add(key)
        if printed >= show:
            continue
        tag = "allowed" if run["review"] == "allowed" else "REVIEW REQUIRED"
        print(f"{tag}: {run['source_path']}:{run['source_line_start']}-"
              f"{run['source_line_end']}: {run['kind']} shared run of {run['tokens']} tokens  "
              f"<- {run['reference_path']} [run sha256 {run['run_sha256']}]")
        printed += 1
    for digest in report["unused_allowlist_hashes"]:
        if printed >= show:
            break
        print(f"REVIEW REQUIRED: unused allowlist hash {digest}")
        printed += 1
    for row in report["unused_run_allowlist"]:
        if printed >= show:
            break
        print(f"REVIEW REQUIRED: unused run allowlist hash {row['kind']}:{row['sha256']}")
        printed += 1
    total = (len({h["normalized_line_sha256"] for f in report["files"] for h in f["line_hits"]}) +
             len({(r["kind"], r["run_sha256"]) for r in report["long_runs"]}) +
             len(report["unused_allowlist_hashes"]) + len(report["unused_run_allowlist"]))
    if total > printed:
        print(f"... {total - printed} additional unique findings are in the JSON report")
    print(f"report: {out}")


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tree", required=True, type=Path,
                        help="emitted Nimbus tree to include (C/H source files)")
    parser.add_argument("--ref", nargs="+", required=True, type=Path,
                        help="reference files or directories to compare")
    parser.add_argument("--allow", required=True, type=Path,
                        help="JSON exact normalized-line SHA allowlist")
    parser.add_argument("--build", type=Path,
                        help="BUILD.json for hybrid audits (required for full hybrid qualification); verifies dependency hashes and scans all recorded code inputs")
    parser.add_argument("--out", required=True, type=Path, help="JSON report destination")
    parser.add_argument("--show", type=int, default=20,
                        help="maximum unique findings to print (all retained in report; default 20)")
    parser.add_argument('--min-run-tokens', type=int, default=_LONG_RUN_TOKENS,
                        help='reported contiguous-run threshold (default20 for M1; use40 only to reproduce historical scans)')
    args = parser.parse_args(argv)
    if args.show < 0:
        parser.error("--show must be non-negative")
    try:
        report = scan(args.tree, args.ref, args.allow, build_path=args.build,
                      long_run_tokens=args.min_run_tokens)
    except (OSError, ValueError, RuntimeError) as exc:
        print(f"license gate error: {exc}", file=sys.stderr)
        return 2
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    _print_report(report, out=args.out, show=args.show)
    return 1 if report["review_required"] else 0


if __name__ == "__main__":
    raise SystemExit(main())

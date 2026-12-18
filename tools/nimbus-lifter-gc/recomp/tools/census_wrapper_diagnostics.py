# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Desktop-only warning census for hash-pinned Sagas replacement wrappers.

This diagnostic pass never links or changes product build flags. It uses the
raw006 hybrid tree's accepted wrapper roster and the existing bridge VFS overlay,
then runs Clang with the builder's strict C/O2/no-fastmem options and -Wall/-Wextra
without -Werror or a wrapper warning suppression. Full logs stay private; the
JSON report contains only diagnostic lines, categories, hashes and counts.
"""

from recomp.workspace import SOURCE_ROOT
import argparse
from collections import Counter, defaultdict
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

from recomp.build_core import compile_bounded, owned_first_include_flags


SAGAS = Path.home() / "sagas-gpu-test"
RUNTIME = SOURCE_ROOT / "runtime/nimbus-cpu-r2"
HAND = Path(__file__).resolve().parents[1] / "hand"
DIAGNOSTIC = re.compile(r'^.+?:\d+(?::\d+)?: (warning|error|fatal error): .+$')
CATEGORY = re.compile(r'\[(-W[^\]]+)\]\s*$')


def sha(path):
    state = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            state.update(block)
    return state.hexdigest()


def diagnostic_lines(log):
    warnings, errors = [], []
    for line in Path(log).read_text(errors="replace").splitlines():
        match = DIAGNOSTIC.match(line)
        if not match:
            continue  # Excludes source-context/code lines and caret excerpts.
        if match[1] == "warning":
            category = CATEGORY.search(line)
            warnings.append({"category": category[1] if category else "unclassified",
                             "diagnostic": line})
        else:
            errors.append({"diagnostic": line})
    return warnings, errors


def pinned_include_inputs(audit):
    records = [(Path(row["path"]), row["sha256"]) for row in audit["sources"]]
    records.extend((Path(row["target"]), row["sha256"])
                   for row in audit["mapped_interfaces"])
    return records


def verify_pinned_inputs(records):
    for path, expected in records:
        if sha(path) != expected:
            raise ValueError(f"include-audit input hash drift: {path}")


def run(tree, bridge, out, *, compiler="clang-20", jobs=12):
    if os.environ.get("NIMBUS_BUILD_HOST") != "desk":
        raise ValueError("wrapper diagnostic census is desktop only")
    if jobs < 1 or jobs > 12:
        raise ValueError("diagnostic census jobs must be between 1 and 12")
    tree, bridge, out = (Path(path).resolve() for path in (tree, bridge, out))
    if not tree.is_relative_to(SAGAS) or not bridge.is_relative_to(SAGAS) or \
            not out.is_relative_to(SAGAS) or out.exists():
        raise ValueError("tree, bridge and new output directory must be private Sagas paths")
    manifest_path = tree / "manifest.json"
    manifest_hash = sha(manifest_path)
    manifest = json.loads(manifest_path.read_text())
    if manifest.get("ir_backend") != "clang":
        raise ValueError("census requires the emitted Clang tree")
    wrappers = [row for row in manifest.get("external_sources", ()) if row.get("role") == "wrapper"]
    if len(wrappers) != 5935 or any(row.get("ownership") != "game_derived" or
                                    Path(row["path"]).suffix != ".c" for row in wrappers):
        raise ValueError("manifest differs from the 5,935 accepted C wrapper roster")
    sources = [Path(row["path"]) for row in wrappers]
    if len(set(sources)) != len(sources):
        raise ValueError("duplicate wrapper source in emitted manifest")
    for source, row in zip(sources, wrappers):
        if not source.is_absolute() or sha(source) != row["sha256"]:
            raise ValueError(f"wrapper source hash drift before census: {source}")
    overlay = bridge / "includes.json"
    overlay_hash = sha(overlay)
    include_audit_path = bridge / "include-audit.json"
    include_audit_hash = sha(include_audit_path)
    include_inputs = pinned_include_inputs(json.loads(include_audit_path.read_text()))
    verify_pinned_inputs(include_inputs)
    owned_inputs = [(path, sha(path)) for root in (RUNTIME / "include", HAND)
                    for path in root.rglob('*') if path.is_file()]
    legacy_include_dirs = manifest.get("context", {}).get("include_dirs", ())
    if not isinstance(legacy_include_dirs, list) or any(
            not isinstance(path, str) or not Path(path).is_absolute() for path in legacy_include_dirs):
        raise ValueError("manifest legacy include dirs are malformed")
    compiler_path = shutil.which(compiler)
    if compiler_path is None:
        raise ValueError(f"compiler is unavailable: {compiler}")
    compiler_path = str(Path(compiler_path).resolve())
    compiler_hash = sha(compiler_path)
    compiler_version = subprocess.check_output([compiler_path, "--version"], text=True).splitlines()[0]
    flags = ["-std=c11", "-O2", "-g1", "-fPIC", "-Wall", "-Wextra",
             "-ffp-contract=off", "-fno-fast-math", "-fno-strict-aliasing",
             "-ffunction-sections", "-fdata-sections", "-ivfsoverlay", str(overlay),
             *owned_first_include_flags(RUNTIME / "include", tree, HAND, bridge,
                                        legacy_include_dirs), "-DNIMBUS_NO_FASTMEM",
             "-fsyntax-only"]
    out.mkdir(parents=True)
    logs = out / "logs"
    logs.mkdir()

    def check(item):
        index, row = item
        source = sources[index]
        if sha(source) != row["sha256"]:
            raise ValueError(f"wrapper source hash drift during census: {source}")
        log = logs / f"wrapper_{index:05d}.log"
        command = [compiler_path, *flags, str(source)]
        with log.open("w") as stream:
            result = subprocess.run(command, stdout=stream, stderr=subprocess.STDOUT)
        if sha(source) != row["sha256"]:
            raise ValueError(f"wrapper source hash drift after census: {source}")
        warnings, errors = diagnostic_lines(log)
        if result.returncode and not errors:
            errors.append({"diagnostic": "compiler returned nonzero without a parseable error line"})
        return {"source": str(source), "source_sha256": row["sha256"],
                "command_sha256": hashlib.sha256("\0".join(command).encode()).hexdigest(),
                "log": str(log), "log_sha256": sha(log), "returncode": result.returncode,
                "warnings": warnings, "errors": errors}

    rows = compile_bounded(list(enumerate(wrappers)), check, jobs)
    if (sha(manifest_path) != manifest_hash or sha(overlay) != overlay_hash or
            sha(include_audit_path) != include_audit_hash or sha(compiler_path) != compiler_hash):
        raise ValueError("manifest, VFS audit/overlay, or compiler changed during census")
    verify_pinned_inputs(include_inputs)
    verify_pinned_inputs(owned_inputs)
    categories = Counter(warning["category"] for row in rows for warning in row["warnings"])
    affected = defaultdict(set)
    for row in rows:
        for warning in row["warnings"]:
            affected[warning["category"]].add(row["source"])
    report = {
        "schema": 1, "status": "diagnostic_census_only_not_product_build",
        "manifest": {"path": str(manifest_path), "sha256": manifest_hash},
        "overlay": {"path": str(overlay), "sha256": overlay_hash},
        "include_audit": {"path": str(include_audit_path), "sha256": include_audit_hash,
                          "pinned_input_count": len(include_inputs)},
        "compiler": {"path": compiler_path, "sha256": compiler_hash, "version": compiler_version},
        "command_template": [compiler_path, *flags, "{manifest_wrapper_path}"],
        "warning_count_by_category": dict(sorted(categories.items())),
        "source_count_by_category": {key: len(value) for key, value in sorted(affected.items())},
        "wrapper_count": len(rows),
        "compiler_error_count": sum(len(row["errors"]) for row in rows),
        "compiler_nonzero_count": sum(row["returncode"] != 0 for row in rows),
        "rows": rows,
    }
    report_path = out / "report.json"
    report_path.write_text(json.dumps(report, sort_keys=True, indent=2) + "\n")
    print(json.dumps({"report": str(report_path), "wrapper_count": report["wrapper_count"],
                      "warning_count_by_category": report["warning_count_by_category"],
                      "compiler_error_count": report["compiler_error_count"]}, sort_keys=True))
    return report


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tree", type=Path, required=True)
    parser.add_argument("--bridge", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--cc", default="clang-20")
    parser.add_argument("--jobs", type=int, default=12)
    args = parser.parse_args(argv)
    run(args.tree, args.bridge, args.out, compiler=args.cc, jobs=args.jobs)


if __name__ == "__main__":
    main()

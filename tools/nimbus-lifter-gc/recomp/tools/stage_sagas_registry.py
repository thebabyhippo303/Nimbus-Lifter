# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Stage the private Sagas registry audit from exact selection metadata.

Planning is read only. ``--run`` makes a fresh private snapshot, then runs the
exporter and include audit on the desktop through rrun. This never selects old
generated function batches, CPU sources, or a laptop generated.h for transfer.
An incomplete include audit is an ownership review queue, not an approval.
"""

import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import sqlite3
import subprocess
import sys
import tarfile
import tempfile

from recomp.tools.export_sagas_registry import _selected_sources, document
from recomp.run_remote import MIRROR, pin_compiler
from recomp.workspace import PACKAGE_ROOT, SOURCE_ROOT


HOME = Path.home()
SAGAS = HOME / "sagas-gpu-test"
CORE = SAGAS / "llvm-core-20261022"
DB = (HOME / "agentlab/luna-01-disk/workspace/dbzsagas/experiments/"
      "dolrecomp_hybrid_20261019/db")
RRUN = MIRROR / "MASTER-TOOL-MIRROR/tools/nimbus-remote/rrun.py"
STAGE_PREFIX = "nimbus-registry-audit-"


def _under(path, root):
    try:
        path.relative_to(root)
        return True
    except ValueError:
        return False


def _regular(path):
    path = Path(path)
    if not path.is_absolute() or path.resolve() != path or not path.is_file():
        raise ValueError(f"input must be an existing regular path without symlinks: {path}")
    return path


def _sha(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def _inputs(sagas_root, core_root):
    """Name only files the exporter opens; select wrappers from its metadata."""
    function_path = core_root / "FUNCTION_MANIFEST.json"
    plan_path = core_root / "PLAN.json"
    function_rows = document(function_path)["rows"]
    manifest = {int(row["address"], 16): row["replacement_index"]
                for row in function_rows if row["kind"] == "replacement"}
    if len(manifest) != 5935 or sorted(manifest.values()) != list(range(5935)):
        raise ValueError("function manifest lacks 5,935 contiguous replacement indices")
    plan = document(plan_path)
    include_dirs = plan.get("include_dirs")
    if not isinstance(include_dirs, list) or not include_dirs or any(
            not isinstance(item, str) or not Path(item).is_absolute() for item in include_dirs):
        raise ValueError("PLAN include_dirs are missing or malformed")
    selected = _selected_sources(sagas_root, core_root, manifest)
    kinds = Counter(item["kind"] for item in selected.values())
    if kinds != {"matched_c": 5930, "native": 5}:
        raise ValueError(f"unexpected selected source kinds: {dict(kinds)}")

    # Each selected body is game derived. These roots are deliberately narrow.
    source_roots = [sagas_root / area for area in (
        "hybrid-audit-20261020/source/tw",
        "matrix-stack-native-20261020/imported",
        "renderstate-native-20261020/imported",
        "native-drawmesh-20261020",
        "hybrid-refresh-20261021/imported",
        "hybrid-modular-next-20261021/imported")]
    source_roots.append(core_root / "sources/deps")
    source_paths = set()
    for address, item in selected.items():
        source = _regular(item["source"])
        if not any(_under(source, root) for root in source_roots):
            raise ValueError(f"source for 0x{address:08X} is outside approved roots: {source}")
        expected = (f"new_{address:08X}.c" if _under(source, core_root / "sources/deps")
                    else "native_drawmesh.c" if item["origin"] == "native-drawmesh/INVENTORY.json"
                    else f"tw_{address:08X}.c")
        if source.name != expected:
            raise ValueError(f"unexpected selected source name for 0x{address:08X}: {source}")
        source_paths.add(source)

    metadata = {
        function_path, plan_path,
        sagas_root / "hybrid-audit-20261020/source/selection-manifest.json",
        sagas_root / "hybrid-refresh-20261021/IMPORT.json",
        sagas_root / "hybrid-modular-next-20261021/IMPORT.json",
        sagas_root / "matrix-stack-native-20261020/imported/INVENTORY.json",
        sagas_root / "renderstate-native-20261020/imported/INVENTORY.json",
        sagas_root / "native-drawmesh-20261020/imported/INVENTORY.json",
        sagas_root / "native-drawmesh-20261020/candidate/BUILD.json",
    }
    support = {
        core_root / "c18i-ncpu/GZEE70.so",  # ELF data tables; never the old table source
        core_root / "c16-inline-overlay/bridge_fcontext_dcfix.c",
        core_root / "sources/deps/bcca2bee2049/hy_rt.c",
        core_root / "c16-inline-overlay/hy_rt_fast.h",
        core_root / "c16-inline-overlay/dc_yield_reach.h",
        core_root / "frozen/libboost_context.a",
        sagas_root / "hybrid-audit-20261020/source/tools/tweak/tw_prelude.h",
        sagas_root / "hybrid-audit-20261020/source/context_boost.cpp",
        sagas_root / "hybrid-audit-20261020/source/boost-context-copyright.txt",
    }
    reviewed_headers = {
        sagas_root / "hybrid-modular-next-20261021/native_modules.h":
            "bd7b8a14d32e60b6b9ba19b9be378f9e0f1182268f3f633c8f3637989b06665a",
        sagas_root / "hybrid-modular-next-20261021/new_declarations.h":
            "e6df6e08415c187f7ad982fe3df5520d1d3a4bfb42287314c18d593ba676c0e9",
        sagas_root / "native-mesh-submit-20261020/drawmesh_adapter.h":
            "fbde4e0aed8f43a8888bbfbd810ec30aaec4a8db235a24da6c79e31efa600699",
    }
    for path, expected in reviewed_headers.items():
        if plan["source_pins"].get(str(path)) != expected or _sha(_regular(path)) != expected:
            raise ValueError(f"reviewed include differs from original PLAN source pin: {path}")
        support.add(path)
    generated_calls = core_root / "sources/support/llvm_native_calls.h"
    if _sha(_regular(generated_calls)) != \
            "1373090c52a0555ec754e0186cff96bc6baae6dc11bd8794f3dba13457ee27d9":
        raise ValueError("reviewed generated call declarations changed")
    support.add(generated_calls)
    # PLAN also names historical CPU/generated jobs. Only these four support
    # outputs may enter the payload; pin their expected owned/permissive paths.
    support_jobs = {
        "objects/runtime.o": ("native", "source", core_root / "sources/deps/bcca2bee2049/hy_rt.c"),
        "objects/bridge_fcontext.o": ("native", "source", core_root / "sources/deps/92238f76c2f6/bridge_fcontext.c"),
        "objects/context_boost.o": ("native", "source", core_root / "sources/deps/ae544a58ea01/context_boost.cpp"),
        "objects/libboost_context.a": ("assembly_archive", "frozen", core_root / "frozen/libboost_context.a"),
    }
    found_support = set()
    for job in plan["jobs"]:
        output = job.get("output")
        if output not in support_jobs:
            continue
        if output in found_support:
            raise ValueError(f"duplicate PLAN support job: {output}")
        kind, field, pinned = support_jobs[output]
        if job.get("kind") != kind or job.get(field) != str(pinned):
            raise ValueError(f"PLAN support job changed from approved path: {output}")
        found_support.add(output)
        support.add(pinned)
    if found_support != support_jobs.keys():
        raise ValueError(f"PLAN support jobs missing: {sorted(support_jobs.keys() - found_support)}")
    files = source_paths | metadata | support
    for path in files:
        _regular(path)
        if not (_under(path, sagas_root) or _under(path, HOME / "agentlab/luna-01-disk")):
            raise ValueError(f"input outside mirrored private trees: {path}")
    return files, source_paths, include_dirs


def _backup_tweaked(db_root, dest):
    source = _regular(db_root / "tweaked.sqlite")
    dest.parent.mkdir(parents=True, exist_ok=True)
    if dest.exists():
        raise ValueError(f"snapshot already exists: {dest}")
    with sqlite3.connect(source.as_uri() + "?mode=ro", uri=True) as db:
        with sqlite3.connect(dest) as snapshot:
            db.backup(snapshot)  # online backup includes a consistent WAL view


def _write_payload(stage, files, source_paths, include_dirs):
    manifest = []
    archive = stage / "selected-inputs.tar"
    with tarfile.open(archive, "w") as tar:
        for path in sorted(files):
            relative = path.relative_to(HOME)
            data_hash = _sha(path)
            info = tar.gettarinfo(str(path), arcname=str(relative))
            if not info.isfile():
                raise ValueError(f"non-file payload member: {path}")
            with path.open("rb") as stream:
                tar.addfile(info, stream)
            manifest.append({"path": str(path), "sha256": data_hash,
                             "role": "selected_wrapper" if path in source_paths else "export_input"})
    (stage / "INPUTS.json").write_text(json.dumps({
        "schema": 1, "files": manifest, "plan_include_dirs_ordered": include_dirs,
        "snapshot": str(stage / "snapshot/db/tweaked.sqlite"),
        "generated_header_policy": "desktop only; never transferred from laptop",
    }, sort_keys=True, indent=2) + "\n")


def _install_payload(stage):
    records = document(stage / "INPUTS.json")["files"]
    expected = {str(Path(row["path"]).relative_to(HOME)): row["sha256"] for row in records}
    with tarfile.open(stage / "selected-inputs.tar", "r") as tar:
        members = tar.getmembers()
        if {member.name for member in members} != set(expected) or len(members) != len(expected):
            raise ValueError("staged archive does not match INPUTS.json")
        for member in members:
            if not member.isfile() or member.name.startswith("/") or ".." in Path(member.name).parts:
                raise ValueError(f"unsafe payload member: {member.name}")
            dest = HOME / member.name
            if not (_under(dest, SAGAS) or _under(dest, HOME / "agentlab/luna-01-disk")):
                raise ValueError(f"payload destination outside private mirror: {dest}")
            dest.parent.mkdir(parents=True, exist_ok=True)
            if dest.is_symlink() or dest.parent.resolve() != dest.parent:
                raise ValueError(f"symlink in payload destination: {dest}")
            if dest.is_file() and _sha(dest) == expected[member.name]:
                continue
            with tempfile.NamedTemporaryFile(dir=dest.parent, prefix=".nimbus-stage-", delete=False) as tmp:
                temporary = Path(tmp.name)
                digest = hashlib.sha256()
                with tar.extractfile(member) as stream:
                    for block in iter(lambda: stream.read(1024 * 1024), b""):
                        digest.update(block)
                        tmp.write(block)
            if digest.hexdigest() != expected[member.name]:
                temporary.unlink()
                raise ValueError(f"payload hash mismatch: {member.name}")
            os.replace(temporary, dest)


def _generated_header_path(generated_header):
    if (not generated_header.is_absolute() or generated_header.name != "generated.h"
            or not _under(generated_header, SAGAS)):
        raise ValueError("generated header must be an absolute private Sagas generated.h path")


def _remote(stage, generated_header):
    if not stage.name.startswith(STAGE_PREFIX) or not _under(stage, SAGAS):
        raise ValueError("remote stage must be a fresh private Sagas audit directory")
    _generated_header_path(generated_header)
    _regular(generated_header)
    emission = document(_regular(generated_header.parent / "manifest.json"))
    if emission.get("ir_backend") != "clang":
        raise ValueError("desktop emission manifest must declare ir_backend=clang")
    support_hashes = emission.get("support_sha256")
    expected_hash = support_hashes.get("generated.h") if isinstance(support_hashes, dict) else None
    if not isinstance(expected_hash, str) or expected_hash != _sha(generated_header):
        raise ValueError("desktop generated.h differs from emitted manifest support_sha256")
    _install_payload(stage)
    export_cmd = [sys.executable, "-m", "recomp.tools.export_sagas_registry",
                  "--sagas-root", str(SAGAS), "--core-root", str(CORE),
                  "--db-root", str(stage / "snapshot/db"),
                  "--output", str(stage / "registry.json")]
    audit_cmd = [sys.executable, "-m", "recomp.tools.audit_replacement_includes",
                 "--registry", str(stage / "registry.json"),
                 "--stage-dir", str(stage / "support"),
                 "--generated-header", str(generated_header),
                 "--missing", str(stage / "unapproved-includes.json"),
                 "--overlay", str(stage / "include-overlay.json"),
                 "--audit", str(stage / "include-audit.json")]
    subprocess.run(export_cmd, check=True, cwd=HOME / "nimbus")
    return subprocess.run(audit_cmd, cwd=HOME / "nimbus").returncode


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--plan", action="store_true", help="print-only metadata plan")
    mode.add_argument("--run", action="store_true", help="create snapshot and run on desktop")
    mode.add_argument("--remote-stage", type=Path, help=argparse.SUPPRESS)
    parser.add_argument("--sagas-root", type=Path, default=SAGAS)
    parser.add_argument("--core-root", type=Path, default=CORE)
    parser.add_argument("--db-root", type=Path, default=DB)
    parser.add_argument("--generated-header", type=Path,
                        help="absolute private Sagas desktop emitted generated.h; never read or synced locally")
    args = parser.parse_args(argv)
    if args.generated_header is not None:
        _generated_header_path(args.generated_header)
    if args.remote_stage:
        if args.generated_header is None:
            parser.error("--remote-stage requires --generated-header")
        return _remote(args.remote_stage, args.generated_header)
    sagas_root, core_root, db_root = (path.absolute() for path in
                                       (args.sagas_root, args.core_root, args.db_root))
    if (sagas_root, core_root) != (SAGAS, CORE):
        parser.error("private Sagas roots must retain the exporter's pinned absolute paths")
    files, source_paths, include_dirs = _inputs(sagas_root, core_root)
    _regular(db_root / "tweaked.sqlite")
    summary = {"selected_sources": len(source_paths), "matched_c": 5930,
               "native": 5, "payload_files": len(files),
               "selected_source_roots": dict(sorted(Counter(
                   str(path.parent) for path in source_paths).items())),
               "plan_include_dirs_ordered": include_dirs,
               "sync_scope": ["fresh private audit directory", str(PACKAGE_ROOT)],
               "desktop_only_generated_header": str(args.generated_header) if args.generated_header else None,
               "closure_policy": "report unapproved paths; no automatic ownership acceptance"}
    if args.plan:
        print(json.dumps(summary, sort_keys=True, indent=2))
        return 0
    if args.generated_header is None:
        parser.error("--run requires an absolute desktop --generated-header")
    stage = Path(tempfile.mkdtemp(prefix=STAGE_PREFIX, dir=sagas_root))
    _backup_tweaked(db_root, stage / "snapshot/db/tweaked.sqlite")
    _write_payload(stage, files, source_paths, include_dirs)
    (stage / "PLAN-STAGE.json").write_text(json.dumps(summary, sort_keys=True, indent=2) + "\n")
    compiler = pin_compiler()
    cmd = [sys.executable, str(RRUN), "--sync", str(stage), "--sync", str(compiler),
           "--pull", str(stage), "--", "env", f"PYTHONPATH={compiler / 'tools'}",
           f"NIMBUS_SOURCE_ROOT={SOURCE_ROOT}", "python3", "-m",
           "recomp.tools.stage_sagas_registry", "--remote-stage", str(stage),
           "--generated-header", str(args.generated_header)]
    env = dict(os.environ, NIMBUS_BUILD_HOST="desk")
    print(json.dumps({"stage": str(stage), "command": cmd,
                      "snapshot_sha256": _sha(stage / "snapshot/db/tweaked.sqlite")},
                     sort_keys=True), flush=True)
    return subprocess.run(cmd, env=env, cwd=SOURCE_ROOT).returncode


if __name__ == "__main__":
    raise SystemExit(main())

# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Pinned identity and layout checks for the two owned Nimbus CPU runtimes."""
import hashlib
import os
from pathlib import Path
import re


from .workspace import SOURCE_ROOT as ROOT
R2_RUNTIME = ROOT / "runtime/nimbus-cpu-r2"
# Historical Python API name only; production selection never opens r1.
LEGACY_RUNTIME = R2_RUNTIME
R2_MANIFEST_SHA256 = "3a439872bff40969ade955bb7a728c26ee719df17d1b7c89cc012785663d6ff8"
# Separate immutable snapshot for the standalone kit. All 17 contents are
# verified before and after compilation. The normal product pin stays intact.
KIT_R2_MANIFEST_SHA256 = "70b9864b151954a5bd1dc07e9ba782fc1459d02f8f26003ba162d53a22fe36fe"
R2_FILE_COUNT = 17
# Owner-published metadata addition (TO-EMITTER-AGENT, 2026-10-26).
# It is not a compiled runtime input; effects.py separately binds its contents.
R2_EFFECTS_SHA256 = "5726aec1148240fad90d7b5d7682c5316200b19d81950576389b8787cf0738c0"
_SHA256 = re.compile(r"[0-9a-f]{64}\Z")


def select_runtime(manifest, requested=None):
    """Keep historical output reproducible and require r2 for canonical output."""
    namespace = manifest.get('cpu_namespace')
    if namespace not in (None, 'nimbus-r2'):
        raise ValueError('unsupported emitted CPU namespace')
    root, kind = runtime_kind(requested or R2_RUNTIME)
    if namespace == 'nimbus-r2' and kind != 'nimbus-cpu-r2':
        raise ValueError('canonical Nimbus output requires the published r2 CPU runtime')
    return root, kind


def sha256(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def runtime_kind(runtime_root):
    root = Path(runtime_root).expanduser().resolve(strict=True)
    if root == R2_RUNTIME.resolve():
        return root, "nimbus-cpu-r2"
    if root == LEGACY_RUNTIME.resolve():
        return root, "nimbus-cpu"
    raise ValueError("runtime root must be the owned nimbus-cpu or published nimbus-cpu-r2 tree")


def _parse_manifest(data):
    entries = {}
    for line_number, line in enumerate(data.decode("ascii").splitlines(), 1):
        parts = line.split("  ", 1)
        if len(parts) != 2 or not _SHA256.fullmatch(parts[0]):
            raise ValueError(f"malformed r2 manifest line {line_number}")
        relative = Path(parts[1])
        if relative.is_absolute() or not relative.parts or ".." in relative.parts or \
                relative.as_posix() == "MANIFEST.sha256":
            raise ValueError(f"unsafe r2 manifest path on line {line_number}")
        name = relative.as_posix()
        if name in entries:
            raise ValueError(f"duplicate r2 manifest path: {name}")
        entries[name] = parts[0]
    if len(entries) != R2_FILE_COUNT:
        raise ValueError(f"r2 manifest must list exactly {R2_FILE_COUNT} files")
    return entries


def runtime_snapshot(runtime_root):
    """Hash the complete published r2 tree, or the legacy runtime interfaces."""
    root, kind = runtime_kind(runtime_root)
    if kind == "nimbus-cpu":
        paths = {
            "source": root / "src/nimbus_cpu.c",
            "primary_cpu_header": root / "include/cpu/cpu.h",
            "estimates": root / "src/nimbus_estimates.inc",
        }
        if not all(path.is_file() for path in paths.values()):
            raise ValueError("owned legacy CPU runtime source/header/estimates are incomplete")
        return {
            "runtime_root": str(root), "runtime_kind": kind,
            "manifest_sha256": None, "manifest_file_count": None, "files": None,
            "interfaces": {name: {"path": str(path.resolve()), "sha256": sha256(path)}
                           for name, path in paths.items()},
        }

    manifest_path = root / "MANIFEST.sha256"
    manifest_data = manifest_path.read_bytes()
    manifest_hash = hashlib.sha256(manifest_data).hexdigest()
    expected_manifest = (KIT_R2_MANIFEST_SHA256 if os.environ.get("NIMBUS_LIFT_KIT") == "1"
                         else R2_MANIFEST_SHA256)
    if manifest_hash != expected_manifest:
        raise ValueError("published r2 MANIFEST.sha256 identity differs")
    entries = _parse_manifest(manifest_data)
    if any(path.is_symlink() for path in root.rglob("*")):
        raise ValueError("published r2 runtime contains a symlink")
    actual = {path.relative_to(root).as_posix() for path in root.rglob("*")
              if path.is_file() and path != manifest_path}
    if 'effects.json' in actual and 'effects.json' not in entries:
        if sha256(root/'effects.json') != R2_EFFECTS_SHA256:
            raise ValueError('published r2 effects metadata identity differs')
        actual.remove('effects.json')
    if actual != entries.keys():
        missing = sorted(entries.keys() - actual)
        extra = sorted(actual - entries.keys())
        raise ValueError(f"r2 tree file roster differs from its manifest (missing={missing}, extra={extra})")
    file_hashes = {}
    for relative, expected in sorted(entries.items()):
        path = root / relative
        resolved = path.resolve(strict=True)
        parents = path.parents
        has_linked_parent = any(parent != root and parent.is_symlink() for parent in parents
                                if parent.is_relative_to(root))
        if path.is_symlink() or has_linked_parent or not resolved.is_relative_to(root):
            raise ValueError(f"r2 manifest file is a symlink or escapes its tree: {relative}")
        actual_hash = sha256(path)
        if actual_hash != expected:
            raise ValueError(f"published r2 file hash differs from manifest: {relative}")
        file_hashes[relative] = actual_hash
    if manifest_path.read_bytes() != manifest_data:
        raise ValueError("published r2 manifest changed during identity snapshot")

    interface_paths = {
        "source": "src/nimbus_cpu.c",
        "primary_cpu_header": "include/nimbus_cpu.h",
        "primary_types_header": "include/nimbus_types.h",
        "prelude_header": "include/nimbus_prelude.h",
        "legacy_cpu_shim": "include/cpu/cpu.h",
        "legacy_types_shim": "include/cpu/nimbus_types.h",
        "estimates": "src/nimbus_estimates.inc",
    }
    if any(relative not in file_hashes for relative in interface_paths.values()):
        raise ValueError("published r2 manifest omits a required CPU interface")
    return {
        "runtime_root": str(root), "runtime_kind": kind,
        "manifest_sha256": manifest_hash, "manifest_file_count": len(entries),
        "files": file_hashes,
        "interfaces": {name: {"path": str(root / relative),
                              "sha256": file_hashes[relative]}
                       for name, relative in interface_paths.items()},
    }

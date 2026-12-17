# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Preflight selected C includes and map legacy interface paths without opening them.

Quoted includes search beside the including file before -I. A Clang VFS overlay
maps those exact virtual paths to staged Nimbus headers. Every other local
include must have an explicit path, SHA-256, and ownership record before its
contents are inspected. The resulting include audit belongs in the build
manifest; compiler -MMD dependencies must then be checked against it.
"""

from recomp.workspace import PACKAGE_ROOT
from dataclasses import dataclass
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
from types import MappingProxyType

from ..runtime_identity import LEGACY_RUNTIME, runtime_kind
from ..source_paths import source_suffix


_DIRECTIVE = re.compile(r'^\s*#\s*(include|include_next)\b(.*)$')
_LITERAL = re.compile(r'^\s*([<"])([^>"\n]+)[>"]\s*(?://.*|/\*.*\*/\s*)?$')
_SHA = re.compile(r'[0-9a-f]{64}\Z')
_SYSTEM = frozenset((
    "assert.h", "ctype.h", "errno.h", "float.h", "inttypes.h", "limits.h",
    "math.h", "setjmp.h", "signal.h", "stdarg.h", "stdbool.h", "stddef.h",
    "stdint.h", "stdio.h", "stdlib.h", "string.h", "time.h", "unistd.h",
    "sys/stat.h", "stdatomic.h", "cstddef",
))
_FORBIDDEN_NAMES = frozenset(("replacements.c", "fntable.c", "cpu.c"))


def _absolute(path):
    return Path(os.path.abspath(os.path.normpath(os.fspath(path))))


def _digest(path):
    state = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            state.update(block)
    return state.hexdigest()


def _interface(name):
    """Return a narrowly recognized legacy interface, never a code body."""
    normalized = name.replace("\\", "/")
    parts = tuple(part for part in normalized.split("/") if part not in ("", "."))
    if not parts:
        return None
    last = parts[-1]
    if last == "cpu.h" and (len(parts) == 1 or parts[-2] == "cpu" or
                             normalized.startswith("/")):
        return "cpu"
    if last == "types.h" and len(parts) >= 2 and parts[-2] in ("cpu", "core", "common"):
        return "types"
    if last == "nimbus_types.h" and len(parts) >= 2 and parts[-2] == "cpu":
        return "types"
    if last == "generated.h":
        return "generated"
    if last == "hy_rt.h":
        return "runtime"
    if last == "tw_prelude.h":
        return "prelude"
    if normalized == "native_mesh_api.h":
        return "mesh"
    return None


def _vfs_tree(mappings):
    roots = {}
    for virtual, target in sorted(mappings.items()):
        parent = str(Path(virtual).parent)
        roots.setdefault(parent, {})[Path(virtual).name] = str(target)
    return {"version": 0, "case-sensitive": True, "use-external-names": False,
            "roots": [{"type": "directory", "name": parent,
                       "contents": [{"type": "file", "name": name,
                                     "external-contents": target}
                                    for name, target in sorted(children.items())]}
                      for parent, children in sorted(roots.items())]}


@dataclass(frozen=True)
class IncludePlan:
    overlay: dict
    audit: dict

    def overlay_json(self):
        return json.dumps(self.overlay, sort_keys=True, indent=2) + "\n"

    def audit_json(self):
        return json.dumps(self.audit, sort_keys=True, indent=2) + "\n"


class UnapprovedIncludes(ValueError):
    """All directly discovered unapproved paths; approve, then rescan deeper."""

    def __init__(self, paths):
        self.paths = tuple(sorted(paths))
        super().__init__(f"{len(self.paths)} unapproved local include(s): " +
                         ", ".join(self.paths[:8]))


def preflight(sources, *, include_dirs, approved_sources, interfaces):
    """Resolve includes without reading any unapproved local file.

    sources and approved_sources contain `{path, sha256, ownership}` records.
    interfaces maps cpu/types/generated/runtime/prelude and, when used, mesh
    to owned Nimbus paths.
    The caller verifies the output artifacts and passes `-ivfsoverlay <json>` to
    Clang for *every* selected source, including nested include translation units.
    """
    approved = {}
    for record in approved_sources:
        path = _absolute(record["path"])
        sha = record["sha256"]
        ownership = record["ownership"]
        if not isinstance(sha, str) or not _SHA.fullmatch(sha) or \
                ownership not in ("owner", "game_derived", "permissive"):
            raise ValueError(f"include source lacks SHA-256 or ownership: {path}")
        if path in approved and approved[path][0] != sha:
            raise ValueError(f"conflicting include source hashes: {path}")
        approved[path] = (sha, ownership)
    staged = {}
    required = ("cpu", "types", "generated", "runtime", "prelude")
    interface_names = required + (("mesh",) if "mesh" in interfaces else ())
    for name in interface_names:
        if name not in interfaces:
            raise ValueError(f"missing staged Nimbus interface: {name}")
        target = _absolute(interfaces[name])
        if not target.is_file():
            raise ValueError(f"missing staged Nimbus interface file: {target}")
        staged[name] = (target, _digest(target))
    directories = tuple(_absolute(path) for path in include_dirs)
    mappings = {}
    visited = {}
    edges = []
    missing = set()

    def inspect(path):
        path = _absolute(path)
        if path in visited:
            return
        if path not in approved:
            raise ValueError(f"unapproved local include: {path}")
        if not path.is_file():
            raise ValueError(f"missing approved include source: {path}")
        expected, ownership = approved[path]
        actual = _digest(path)
        if actual != expected:
            raise ValueError(f"include source SHA-256 mismatch: {path}")
        visited[path] = {"path": str(path), "sha256": actual, "ownership": ownership}
        for line_number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            directive = _DIRECTIVE.match(line)
            if not directive:
                continue
            if directive.group(1) == "include_next":
                raise ValueError(f"include_next needs separate audit: {path}:{line_number}")
            include = _LITERAL.match(directive.group(2))
            if not include:
                raise ValueError(f"nonliteral include needs separate audit: {path}:{line_number}")
            quoted = include.group(1) == '"'
            spelling = include.group(2)
            if Path(spelling).name in _FORBIDDEN_NAMES:
                raise ValueError(f"forbidden legacy implementation include: {path}:{line_number}")
            if Path(spelling).is_absolute():
                candidates = (_absolute(spelling),)
            else:
                candidates = ((path.parent / spelling,) if quoted else ()) + \
                             tuple(directory / spelling for directory in directories)
                candidates = tuple(_absolute(candidate) for candidate in candidates)
            interface = _interface(spelling)
            if interface:
                if interface not in staged:
                    raise ValueError(f"missing staged Nimbus interface: {interface}")
                if not candidates:
                    raise ValueError(f"no search path for legacy interface: {path}:{line_number}")
                # Install at the *first* compiler search location, including the
                # source's own directory, so an existing legacy file cannot win.
                virtual = candidates[0]
                target, target_sha = staged[interface]
                previous = mappings.setdefault(str(virtual), str(target))
                if previous != str(target):
                    raise ValueError(f"conflicting virtual include mapping: {virtual}")
                edges.append({"from": str(path), "line": line_number, "include": spelling,
                              "resolved": str(virtual), "mapped_to": str(target),
                              "mapped_sha256": target_sha})
                continue
            selected = next((candidate for candidate in candidates if candidate.is_file()), None)
            if selected is None:
                if Path(spelling).is_absolute():
                    missing.add(str(candidates[0]))
                    edges.append({"from": str(path), "line": line_number,
                                  "include": spelling, "missing": str(candidates[0])})
                    continue
                if not quoted and (spelling in _SYSTEM or spelling.startswith("boost/")):
                    edges.append({"from": str(path), "line": line_number,
                                  "include": spelling, "system": True})
                    continue
                raise ValueError(f"unresolved local include: {path}:{line_number}: {spelling}")
            if selected not in approved:
                missing.add(str(selected))
                edges.append({"from": str(path), "line": line_number,
                              "include": spelling, "unapproved": str(selected)})
                continue
            edges.append({"from": str(path), "line": line_number,
                          "include": spelling, "resolved": str(selected)})
            inspect(selected)

    for source in sources:
        inspect(source["path"])
    if missing:
        raise UnapprovedIncludes(missing)
    overlay = _vfs_tree(mappings)
    audit = {"schema": 1, "sources": [visited[key] for key in sorted(visited)],
             "mapped_interfaces": [{"virtual": virtual, "target": target,
                                    "sha256": _digest(Path(target))}
                                   for virtual, target in sorted(mappings.items())],
             "includes": edges}
    return IncludePlan(overlay, audit)


def preflight_registry(registry, *, stage_dir, generated_header, include_dirs=(),
                       runtime_root=LEGACY_RUNTIME):
    """Prepare an include overlay for every externally compiled source record."""
    stage = _absolute(stage_dir)
    generated = _absolute(generated_header)
    runtime, _ = runtime_kind(runtime_root)
    own_types = runtime / "include/cpu/nimbus_types.h"
    interfaces = {"cpu": generated, "types": own_types, "generated": generated,
                  "runtime": stage / "nimbus_hy_rt.h", "prelude": stage / "tw_prelude.h",
                  "mesh": PACKAGE_ROOT /
                          "runtime/nimbus_native_mesh_api.h"}
    records = [vars(source) for source in registry.external_sources]
    wrappers = [record for record in records if record["role"] == "wrapper"]
    if registry.legacy_count and not wrappers:
        raise ValueError("legacy replacement registry has no wrapper source records")
    # Raw hand sources are included once by the owned generated function, not
    # externally compiled. Its depfile pins the unit and owned hand headers;
    # compatibility-provider include overlays must not scan it as another TU.
    raw_hand_sources = {path for entry in getattr(registry, "raw_hands", ()) for path in entry.sources}
    translation_units = [record for record in records
                         if record["path"] not in raw_hand_sources and
                         record["role"] not in ("header", "include") and
                         source_suffix(record["path"]) in (".c", ".cpp", ".S", ".s")]
    return preflight(translation_units, include_dirs=(stage, *include_dirs),
                     approved_sources=records, interfaces=interfaces)


@dataclass(frozen=True)
class _PinnedDependency:
    path: Path
    resolved: Path
    sha256: str


@dataclass(frozen=True)
class PreparedDepfileVerifier:
    """Read-only approved maps; observed dependency bytes are checked each time."""
    mapped: object
    approved: object

    def verify(self, depfile):
        content = Path(depfile).read_text()
        logical = content.replace("\\\n", " ")
        if ":" not in logical:
            raise ValueError(f"invalid dependency file: {depfile}")
        _, names = logical.split(":", 1)
        observed = {_absolute(name) for name in shlex.split(names)}
        for path in observed:
            if path in self.mapped:
                pinned = self.mapped[path]
                if (not pinned.path.is_file() or
                        pinned.path.resolve() != pinned.resolved or
                        _digest(pinned.path) != pinned.sha256):
                    raise ValueError(f"mapped compiler dependency SHA-256 mismatch or target changed: {pinned.path}")
                continue
            pinned = self.approved.get(path)
            if pinned is None:
                raise ValueError(f"compiler reached unapproved include: {path}")
            if (not path.is_file() or path.resolve() != pinned.resolved or
                    _digest(path) != pinned.sha256):
                raise ValueError(f"compiler dependency SHA-256 mismatch or target changed: {path}")
        return tuple(sorted(str(path) for path in observed))


def prepare_depfile_verifier(plan, extra_sources=()):
    """Canonicalize approved metadata once before parallel compiler workers.

    Compile with -MMD and -MF. Extra sources are hash-pinned owned/generated
    inputs. Virtual VFS paths map to their approved physical targets. The maps
    are immutable; each observed path is still resolved and hashed per depfile.
    """
    mapped = {}
    approved = {}
    for row in plan.audit["mapped_interfaces"]:
        virtual, target, expected = _absolute(row["virtual"]), _absolute(row["target"]), row["sha256"]
        if not isinstance(expected, str) or not _SHA.fullmatch(expected):
            raise ValueError(f"mapped dependency lacks SHA-256: {virtual}")
        pinned = _PinnedDependency(target, target.resolve(strict=True), expected)
        if virtual in mapped and mapped[virtual] != pinned:
            raise ValueError(f"conflicting mapped compiler dependency: {virtual}")
        mapped[virtual] = pinned
    for row in (*plan.audit["sources"], *extra_sources):
        path, expected = _absolute(row["path"]), row["sha256"]
        if not isinstance(expected, str) or not _SHA.fullmatch(expected):
            raise ValueError(f"extra dependency lacks SHA-256: {path}")
        pinned = _PinnedDependency(path, path.resolve(strict=True), expected)
        if path in approved and approved[path] != pinned:
            raise ValueError(f"conflicting approved compiler dependency: {path}")
        approved[path] = pinned
    return PreparedDepfileVerifier(MappingProxyType(mapped), MappingProxyType(approved))


def verify_depfile(depfile, plan, extra_sources=()):
    """Compatibility API for callers that verify one depfile at a time."""
    return prepare_depfile_verifier(plan, extra_sources).verify(depfile)

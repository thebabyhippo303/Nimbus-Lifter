# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Conservative library-function fingerprints built from MAP ranges and DOL bytes.

This is Nimbus's own versioned signature format.  The fingerprint retains every
instruction word except the displacement of a relative branch that targets
outside its function.  A separate exact-byte digest is always retained for
hand-unit authorization; a fingerprint match alone is never byte identity.
"""
from __future__ import annotations

from dataclasses import dataclass, field
import hashlib
import json
import re
import struct
import argparse
from pathlib import Path
from typing import Iterable

from . import dol, ranges
from .dol import Image
from .ranges import FunctionRange


SCHEME = "nimbus-ppc-words-v1"
SCHEMA_VERSION = 1
_AUTO_NAME = re.compile(r"^func_[0-9a-fA-F]{8}$")
_BRANCH_I = 18
_BRANCH_B = 16
_I_DISP_MASK = 0x03FFFFFC
_B_DISP_MASK = 0x0000FFFC


@dataclass(frozen=True)
class Signature:
    name: str
    size: int
    fingerprint: str
    exact_sha256: str
    address: int
    provenance: str


@dataclass(frozen=True)
class Database:
    entries: tuple[Signature, ...]
    scheme: str = SCHEME
    schema_version: int = SCHEMA_VERSION
    _by_exact: dict = field(init=False, repr=False, compare=False)
    _by_fingerprint: dict = field(init=False, repr=False, compare=False)

    def __post_init__(self):
        exact, fingerprints = {}, {}
        for entry in self.entries:
            exact.setdefault((entry.size, entry.exact_sha256), []).append(entry)
            fingerprints.setdefault((entry.size, entry.fingerprint), []).append(entry)
        object.__setattr__(self, "_by_exact", {
            key: tuple(rows) for key, rows in exact.items()
        })
        object.__setattr__(self, "_by_fingerprint", {
            key: tuple(rows) for key, rows in fingerprints.items()
        })

    def to_json(self) -> str:
        """Return canonical JSON so the same inputs produce byte-identical files."""
        data = {
            "schema_version": self.schema_version,
            "scheme": self.scheme,
            "entries": [
                {"name": e.name, "size": e.size, "fingerprint": e.fingerprint,
                 "exact_sha256": e.exact_sha256, "address": e.address,
                 "provenance": e.provenance}
                for e in sorted(self.entries, key=_entry_key)
            ],
        }
        return json.dumps(data, sort_keys=True, separators=(",", ":")) + "\n"

    @classmethod
    def from_json(cls, text: str) -> "Database":
        raw = json.loads(text)
        if (not isinstance(raw, dict) or raw.get("schema_version") != SCHEMA_VERSION or
                raw.get("scheme") != SCHEME):
            raise ValueError("unsupported signature database schema or scheme")
        rows = raw.get("entries")
        if not isinstance(rows, list) or any(not isinstance(row, dict) for row in rows):
            raise ValueError("signature database entries must be an array of objects")
        try:
            entries = tuple(Signature(
                name=row["name"], size=row["size"], fingerprint=row["fingerprint"],
                exact_sha256=row["exact_sha256"], address=row["address"],
                provenance=row["provenance"],
            ) for row in rows)
        except KeyError as exc:
            raise ValueError(f"signature database entry missing {exc.args[0]}") from exc
        if any(not _valid_entry(e) for e in entries):
            raise ValueError("invalid signature database entry")
        return cls(tuple(sorted(entries, key=_entry_key)))


@dataclass(frozen=True)
class Match:
    status: str  # "match", "normalized", "ambiguous", or "no_match"
    name: str | None = None
    candidates: tuple[str, ...] = ()


def _entry_key(e: Signature):
    return (e.name, e.size, e.fingerprint, e.exact_sha256, e.address, e.provenance)


def _valid_entry(e: Signature) -> bool:
    return (isinstance(e.name, str) and bool(e.name.strip()) and
            isinstance(e.size, int) and not isinstance(e.size, bool) and
            e.size > 0 and e.size % 4 == 0 and
            isinstance(e.fingerprint, str) and
            re.fullmatch(r"[0-9a-f]{64}", e.fingerprint) is not None and
            isinstance(e.exact_sha256, str) and
            re.fullmatch(r"[0-9a-f]{64}", e.exact_sha256) is not None and
            isinstance(e.address, int) and not isinstance(e.address, bool) and
            0 <= e.address <= 0xFFFFFFFF and e.address % 4 == 0 and
            e.address + e.size <= 1 << 32 and
            isinstance(e.provenance, str) and bool(e.provenance.strip()))


def eligible_name(function: FunctionRange) -> bool:
    """True only for named MAP symbols, never gap or generated function labels."""
    name = function.name.strip()
    return (function.kind == "map" and bool(name) and
            _AUTO_NAME.fullmatch(name) is None and name.lower() != "gap")


def fingerprint(code: bytes, address: int) -> str:
    """Hash instruction words with only safe, external relative branch fields masked.

    For a relative b/bc whose computed target is inside this function, the
    displacement is retained (therefore the local instruction offset is part of
    the fingerprint).  For an external relative target it is cleared, while
    opcode, condition/BO/BI fields and AA/LK remain.  Absolute branches and all
    non-branch instructions are retained verbatim.  This intentionally does
    not attempt lis/addi or other address-materialization analysis.
    """
    if (not code or len(code) % 4 or address & 3 or address < 0 or
            address + len(code) > 1 << 32):
        raise ValueError("function bytes must be nonempty whole aligned instructions")
    end = address + len(code)
    canonical = bytearray(SCHEME.encode("ascii") + b"\0" + struct.pack(">I", len(code)))
    for offset in range(0, len(code), 4):
        pc = address + offset
        word, = struct.unpack_from(">I", code, offset)
        primary = word >> 26
        if primary in (_BRANCH_I, _BRANCH_B) and not word & 2:
            mask = _I_DISP_MASK if primary == _BRANCH_I else _B_DISP_MASK
            displacement = word & mask
            sign_bit = 1 << (25 if primary == _BRANCH_I else 15)
            displacement = (displacement & (sign_bit - 1)) - (displacement & sign_bit)
            target = (pc + displacement) & 0xFFFFFFFF
            if address <= target < end:
                # Internal branches keep their encoded displacement, which is
                # equivalent to retaining their exact target offset.
                canonical.extend(b"W" + struct.pack(">I", word))
            else:
                word &= ~mask
                # The marker prevents a masked external branch from colliding
                # with an internal branch to this same PC (encoded as b + 0).
                canonical.extend(b"E" + struct.pack(">I", word))
        else:
            canonical.extend(b"W" + struct.pack(">I", word))
    return hashlib.sha256(canonical).hexdigest()


def _sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def exact_sha256(code: bytes) -> str:
    return _sha256(code)


def build_database(image: Image, functions: Iterable[FunctionRange], *,
                   provenance: str) -> Database:
    """Create signatures from named MAP functions in one game image."""
    if not provenance.strip():
        raise ValueError("provenance must identify the MAP and DOL source")
    entries = []
    for function in functions:
        if not eligible_name(function):
            continue
        size = function.end - function.start
        if size <= 0 or size % 4:
            raise ValueError(f"invalid function size for {function.name}")
        code = image.read(function.start, size)
        entries.append(Signature(function.name.strip(), size,
                                 fingerprint(code, function.start),
                                 exact_sha256(code), function.start,
                                 provenance.strip()))
    return Database(tuple(sorted(entries, key=_entry_key)))


def identify(database: Database, code: bytes, address: int, *,
             allow_normalized: bool = False) -> Match:
    """Identify exact bytes, optionally allowing explicitly labeled fingerprints.

    Exact-byte matches are always tried first. A normalized match is a weaker
    candidate and is available only by explicit opt-in; it must not by itself
    authorize a hand unit or be reported as exact identity.
    """
    fp = fingerprint(code, address)
    size = len(code)
    exact_digest = exact_sha256(code)
    exact_entries = database._by_exact.get((size, exact_digest), ())
    exact_names = tuple(sorted({entry.name for entry in exact_entries}))
    if exact_names:
        normalized_names = {entry.name for entry in
                            database._by_fingerprint.get((size, fp), ())}
        candidates = tuple(sorted(set(exact_names) | normalized_names))
        if len(candidates) != 1:
            return Match("ambiguous", candidates=candidates)
        return Match("match", name=candidates[0], candidates=candidates)
    if not allow_normalized:
        return Match("no_match")
    normalized_names = tuple(sorted({entry.name for entry in
                                     database._by_fingerprint.get((size, fp), ())}))
    if not normalized_names:
        return Match("no_match")
    if len(normalized_names) != 1:
        return Match("ambiguous", candidates=normalized_names)
    return Match("normalized", name=normalized_names[0], candidates=normalized_names)


def exact_bytes_match(database: Database, name: str, code: bytes) -> bool:
    """Check exact bytes before attaching a hand unit to a signature name."""
    digest = exact_sha256(code)
    size = len(code)
    return any(e.name == name for e in database._by_exact.get((size, digest), ()))


def score(database: Database, cases: Iterable[tuple[str, bytes, int]], *,
          allow_normalized: bool = False) -> dict:
    """Report measured precision/recall and ambiguity/no-match counts.

    Each case is (truth_name, bytes, virtual_address); an empty truth name is a
    negative example. Precision counts every accepted prediction, and recall
    counts correct accepted predictions among positive examples.
    """
    tp = fp = fn = ambiguous = no_match = normalized = 0
    positives = 0
    for truth, code, address in cases:
        result = identify(database, code, address, allow_normalized=allow_normalized)
        if result.status == "ambiguous":
            ambiguous += 1
            if truth:
                positives += 1
                fn += 1
            continue
        if result.status == "no_match":
            no_match += 1
            if truth:
                positives += 1
                fn += 1
            continue
        if result.status == "normalized":
            normalized += 1
        if truth:
            positives += 1
        if truth and result.name == truth:
            tp += 1
        else:
            fp += 1
            if truth:
                fn += 1
    predictions = tp + fp
    return {
        "true_positive": tp, "false_positive": fp, "false_negative": fn,
        "ambiguous": ambiguous, "no_match": no_match, "normalized": normalized,
        "positive_cases": positives, "precision": tp / predictions if predictions else None,
        "recall": tp / positives if positives else None,
    }


def _source_functions(image: Image, text: str, *,
                      ranges_path: Path | None) -> tuple[FunctionRange, ...]:
    symbols = ranges.read_ranges(text) if ranges_path else ranges.read_map(text)
    in_text = [function for function in symbols
               if any(section.address <= function.start < function.end <= section.end
                      for section in image.text)]
    return tuple(function for function in ranges.validate(in_text, image)
                 if eligible_name(function))


def _inputs(args):
    dol_path = args.dol.expanduser().resolve()
    map_path = args.ranges.expanduser().resolve() if args.ranges else args.map.expanduser().resolve()
    dol_bytes = dol_path.read_bytes()
    map_bytes = map_path.read_bytes()
    image = dol.load(dol_bytes)
    functions = _source_functions(image, map_bytes.decode("utf-8"), ranges_path=args.ranges)
    return image, functions, dol_path, map_path, _sha256(dol_bytes), _sha256(map_bytes)


def _provenance(dol_path: Path, map_path: Path, dol_hash: str, map_hash: str) -> str:
    return (f"DOL path={dol_path} dol_sha256={dol_hash}; "
            f"MAP path={map_path} map_sha256={map_hash}")


def _fresh_write(path: Path, content: str) -> None:
    path = path.expanduser().resolve()
    if path.exists():
        raise ValueError(f"output already exists: {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")


def _build_command(args) -> dict:
    image, functions, dol_path, map_path, dol_hash, map_hash = _inputs(args)
    provenance = _provenance(dol_path, map_path, dol_hash, map_hash)
    new_db = build_database(image, functions, provenance=provenance)
    entries = list(new_db.entries)
    if args.append:
        existing_path = args.append.expanduser().resolve()
        existing = Database.from_json(existing_path.read_text(encoding="utf-8"))
        entries.extend(existing.entries)
    database = Database(tuple(sorted(entries, key=_entry_key)))
    if not database.entries:
        raise ValueError("no named MAP functions in executable text; signature database would be empty")
    _fresh_write(args.out, database.to_json())
    return {"entries": len(database.entries), "database": str(args.out.expanduser().resolve()),
            "dol_sha256": dol_hash, "map_sha256": map_hash}


def _score_command(args) -> dict:
    database_path = args.database.expanduser().resolve()
    database_bytes = database_path.read_bytes()
    database = Database.from_json(database_bytes.decode("utf-8"))
    if not database.entries:
        raise ValueError("signature database is empty")
    image, functions, dol_path, map_path, dol_hash, map_hash = _inputs(args)
    tp = predictions = ambiguous_count = no_match_count = normalized_count = 0
    per_case = []
    unmatched, ambiguous, mismatches = [], [], []
    for function in functions:
        truth, address = function.name.strip(), function.start
        code = image.read(function.start, function.end - function.start)
        result = identify(database, code, address,
                          allow_normalized=args.allow_normalized)
        if result.status in ("match", "normalized"):
            predictions += 1
            if result.name == truth:
                tp += 1
        if result.status == "ambiguous":
            ambiguous_count += 1
        elif result.status == "no_match":
            no_match_count += 1
        elif result.status == "normalized":
            normalized_count += 1
        row = {"address": address, "truth_name": truth, "status": result.status,
               "predicted_name": result.name}
        per_case.append(row)
        if result.status == "no_match":
            unmatched.append(address)
        elif result.status == "ambiguous":
            ambiguous.append({"address": address, "candidates": list(result.candidates)})
        elif result.name != truth:
            mismatches.append({"address": address, "truth_name": truth,
                               "predicted_name": result.name})

    training_overlap = any(f"dol_sha256={dol_hash}" in entry.provenance.lower()
                          for entry in database.entries)
    positive_count = len(functions)
    report = {
        "mode": "exact_then_normalized" if args.allow_normalized else "exact",
        "truth_positive_count": positive_count,
        "truth_status": "named_map_functions" if positive_count else "no_named_map_functions",
        "truth_note": (None if positive_count else
                       "No named MAP functions were eligible; recall is not evaluable."),
        "predictions": predictions,
        "true_positive": tp,
        "false_positive": predictions - tp,
        "false_negative": positive_count - tp,
        "precision": tp / predictions if predictions else None,
        "recall": tp / positive_count if positive_count else None,
        "ambiguous": ambiguous_count,
        "no_match": no_match_count,
        "normalized": normalized_count,
        "database_sha256": _sha256(database_bytes),
        "database_path": str(database_path),
        "dol_path": str(dol_path), "dol_sha256": dol_hash,
        "map_path": str(map_path), "map_sha256": map_hash,
        "comparison": "training_image_overlap" if training_overlap else "held_out_image",
        "unmatched_addresses": unmatched,
        "ambiguous_addresses": ambiguous,
        "mismatch_addresses": mismatches,
        "cases": per_case,
        "out": str(args.out.expanduser().resolve()),
    }
    _fresh_write(args.out, json.dumps(report, indent=2, sort_keys=True) + "\n")
    return report


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description="Build or score Nimbus's independent library signatures")
    subparsers = parser.add_subparsers(dest="command", required=True)
    build_parser = subparsers.add_parser("build", help="build a signature database from MAP names and DOL code")
    score_parser = subparsers.add_parser("score", help="measure signature naming against a MAP")
    for command_parser in (build_parser, score_parser):
        command_parser.add_argument("--dol", required=True, type=Path)
        map_group = command_parser.add_mutually_exclusive_group(required=True)
        map_group.add_argument("--map", type=Path)
        map_group.add_argument("--ranges", type=Path)
        command_parser.add_argument("--out", required=True, type=Path)
    build_parser.add_argument("--append", type=Path,
                              help="existing Nimbus JSON database to append to")
    score_parser.add_argument("--database", required=True, type=Path)
    score_parser.add_argument("--allow-normalized", action="store_true",
                              help="report relocation-tolerant candidates separately from exact matches")
    args = parser.parse_args(argv)
    try:
        result = _build_command(args) if args.command == "build" else _score_command(args)
    except (OSError, UnicodeError, ValueError, json.JSONDecodeError) as exc:
        parser.exit(2, f"signature {args.command} error: {exc}\n")
    if args.command == "build":
        print(json.dumps(result, sort_keys=True))
    else:
        print(json.dumps({key: result[key] for key in (
            "mode", "comparison", "truth_positive_count", "predictions",
            "precision", "recall", "ambiguous", "no_match", "database_sha256",
            "dol_sha256", "map_sha256", "out") if key in result}, sort_keys=True))
    return 0

# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compare raw emitted function bodies between two Nimbus trees.

This checks only function source bytes after removing the emitter's known
first-line Nimbus identity comment. It says nothing about dispatch,
replacements, headers, or other generated files.
"""

import argparse
import hashlib
import json
from pathlib import Path
import re
import sys


_SHA256 = re.compile(r"[0-9a-f]{64}\Z")
_SYMBOL = re.compile(r"func_[0-9A-F]{8}\Z")
_IDENTITY = re.compile(
    rb"/\* Nimbus ([^;\r\n]+); options ([0-9a-f]{64})\. "
    rb"Independently emitted from guest instructions\. \*/\r?\n"
)


def _sha256(data):
    return hashlib.sha256(data).hexdigest()


def _load_tree(root):
    root = Path(root).resolve()
    manifest_path = root / "manifest.json"
    manifest_bytes = manifest_path.read_bytes()
    manifest = json.loads(manifest_bytes)
    errors = []
    if not isinstance(manifest, dict):
        raise ValueError(f"manifest must be a JSON object: {manifest_path}")

    rows = manifest.get("functions")
    count = manifest.get("function_count")
    if (not isinstance(rows, list) or not isinstance(count, int) or
            isinstance(count, bool) or count <= 0 or count != len(rows)):
        errors.append("manifest function_count must be positive and match functions")
    if not isinstance(rows, list):
        rows = []

    actual_paths = sorted((root / "funcs").glob("*.c"))
    actual_symbols = {path.stem for path in actual_paths if path.is_file()}
    if len(actual_symbols) != len(actual_paths):
        errors.append("funcs/ contains duplicate function filenames")
    records = {}
    intervals = []
    for row in rows:
        if not isinstance(row, dict):
            errors.append("manifest function rows must be objects")
            continue
        symbol = row.get("symbol")
        if not isinstance(symbol, str) or not symbol:
            errors.append("manifest function row is missing a symbol")
            continue
        if symbol in records:
            errors.append(f"duplicate manifest function symbol: {symbol}")
            continue
        records[symbol] = {**row, "_body": b"", "_identity": None}
        if not _SYMBOL.fullmatch(symbol):
            errors.append(f"invalid emitted function symbol: {symbol}")
            continue
        start, end = row.get("start"), row.get("end")
        if (not isinstance(start, int) or isinstance(start, bool) or
                not isinstance(end, int) or isinstance(end, bool) or
                start < 0 or end <= start):
            errors.append(f"invalid manifest range for {symbol}")
        else:
            intervals.append((start, end, symbol))
            if symbol != f"func_{start:08X}":
                errors.append(f"function symbol does not match range start: {symbol}")

        path = root / "funcs" / f"{symbol}.c"
        expected = row.get("sha256")
        if (not isinstance(expected, str) or not _SHA256.fullmatch(expected) or
                not path.is_file()):
            errors.append(f"invalid or missing function source record: {symbol}")
            continue
        source = path.read_bytes()
        if _sha256(source) != expected:
            errors.append(f"function source SHA-256 mismatch: {symbol}")
        match = _IDENTITY.match(source)
        body = source[match.end():] if match else source
        identity = None if not match else {
            "version": match.group(1).decode("ascii"),
            "options_hash": match.group(2).decode("ascii"),
        }
        records[symbol] = {**row, "_body": body, "_identity": identity}

    if set(records) != actual_symbols:
        errors.append("manifest function symbols do not match funcs/ source coverage")
    if not isinstance(count, int) or isinstance(count, bool) or len(actual_paths) != count:
        errors.append("manifest function_count does not match funcs/ source coverage")

    intervals.sort()
    for previous, current in zip(intervals, intervals[1:]):
        if current[0] < previous[1]:
            errors.append(f"overlapping manifest ranges: {previous[2]} and {current[2]}")

    options = manifest.get("options")
    option_ranges = options.get("ranges") if isinstance(options, dict) else None
    expected_ranges = [[row["start"], row["end"]] for row in rows
                       if isinstance(row, dict) and
                       isinstance(row.get("start"), int) and not isinstance(row.get("start"), bool) and
                       isinstance(row.get("end"), int) and not isinstance(row.get("end"), bool)]
    if option_ranges != expected_ranges:
        errors.append("manifest options.ranges do not match function range coverage")

    return {
        "root": str(root),
        "manifest_sha256": _sha256(manifest_bytes),
        "options_hash": manifest.get("options_hash"),
        "function_count": count,
        "functions": records,
        "errors": errors,
    }


def _aggregate(rows):
    digest = hashlib.sha256()
    for symbol in sorted(rows):
        digest.update(symbol.encode("utf-8"))
        digest.update(b"\0")
        digest.update(hashlib.sha256(rows[symbol]["_body"]).digest())
    return digest.hexdigest()


def compare_trees(reference, candidate):
    """Return a JSON-serializable raw function body parity receipt."""
    reference = _load_tree(reference)
    candidate = _load_tree(candidate)
    ref_functions, cand_functions = reference["functions"], candidate["functions"]
    ref_symbols, cand_symbols = set(ref_functions), set(cand_functions)
    common = ref_symbols & cand_symbols
    changed = sorted(symbol for symbol in common
                     if ref_functions[symbol]["_body"] != cand_functions[symbol]["_body"])
    ranges_changed = sorted(symbol for symbol in common
                            if (ref_functions[symbol]['start'], ref_functions[symbol]['end']) !=
                               (cand_functions[symbol]['start'], cand_functions[symbol]['end']))

    def identities(tree):
        found = sorted({json.dumps(row["_identity"], sort_keys=True)
                        for row in tree["functions"].values() if row.get("_identity")})
        return [json.loads(value) for value in found]

    problems = [f"reference: {error}" for error in reference["errors"]]
    problems.extend(f"candidate: {error}" for error in candidate["errors"])
    return {
        "schema": 1,
        "scope": "raw function C bodies after removing only the known first-line Nimbus identity comment",
        "claim_limit": "Does not establish dispatch, replacement, header, or whole-tree equivalence.",
        "reference": {
            "root": reference["root"],
            "manifest_sha256": reference["manifest_sha256"],
            "options_hash": reference["options_hash"],
            "function_count": reference["function_count"],
            "identity_comments": identities(reference),
            "raw_body_sha256_aggregate": _aggregate(ref_functions),
        },
        "candidate": {
            "root": candidate["root"],
            "manifest_sha256": candidate["manifest_sha256"],
            "options_hash": candidate["options_hash"],
            "function_count": candidate["function_count"],
            "identity_comments": identities(candidate),
            "raw_body_sha256_aggregate": _aggregate(cand_functions),
        },
        "changed_functions": [
            {"symbol": symbol,
             "reference_body_sha256": _sha256(ref_functions[symbol]["_body"]),
             "candidate_body_sha256": _sha256(cand_functions[symbol]["_body"])}
            for symbol in changed
        ],
        "missing_functions": sorted(ref_symbols - cand_symbols),
        "extra_functions": sorted(cand_symbols - ref_symbols),
        "changed_ranges": ranges_changed,
        "validation_errors": problems,
        "pass": not problems and not changed and not ranges_changed and ref_symbols == cand_symbols,
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", required=True, help="our raw004 emitted tree")
    parser.add_argument("--candidate", required=True, help="our raw005 emitted tree")
    parser.add_argument("--out", required=True, help="receipt JSON output path")
    args = parser.parse_args(argv)
    try:
        receipt = compare_trees(args.reference, args.candidate)
    except (OSError, ValueError, json.JSONDecodeError) as exc:
        receipt = {"schema": 1, "pass": False, "fatal_error": str(exc),
                   "scope": "raw function C body parity only",
                   "claim_limit": "Does not establish dispatch, replacement, header, or whole-tree equivalence."}
    output = Path(args.out)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(receipt, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({"pass": receipt["pass"], "out": str(output)}))
    return 0 if receipt["pass"] else 1


if __name__ == "__main__":
    sys.exit(main())

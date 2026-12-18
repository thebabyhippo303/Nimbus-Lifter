# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compare private audit evidence without printing source or reference excerpts."""
import argparse
import json
from pathlib import Path
import sys

_LINE_KEY = ("source_path", "line", "normalized_line_sha256")
_RUN_KEY = ("kind", "source_path", "source_line_start", "source_line_end", "tokens", "run_sha256")
_FILE_VALUES = ("sha256", "token_window_size", "token_share", "renamed_token_share",
                "longest_literal_run_tokens", "longest_renamed_run_tokens")
_REVIEW_VALUES = ("review", "category", "reason", "source_sha256")
_COUNT_VALUES = ("source_count", "reference_count", "unreviewed_line_hit_count",
                 "unreviewed_long_run_count", "review_required",
                 "unused_allowlist_hashes", "unused_run_allowlist")


def _rows(rows, keys):
    result = {}
    for row in rows:
        key = tuple(row[field] for field in keys)
        if key in result:
            raise ValueError("duplicate finding identity in aggregate")
        references = sorted((ref["path"], ref["sha256"]) for ref in row["references"])
        result[key] = (tuple(row.get(field) for field in _REVIEW_VALUES), references)
    return result


def compare(expected, actual):
    """Return differing evidence categories; metadata extensions are permitted."""
    errors = []
    for name, report in (("expected", expected), ("actual", actual)):
        if report.get("status") != "complete" or report.get("qualified") is not False:
            errors.append(name + " must be complete and unqualified")
    for field in _COUNT_VALUES:
        if expected[field] != actual[field]:
            errors.append(field)
    for field, keys in (("line_findings", _LINE_KEY), ("long_runs", _RUN_KEY)):
        if _rows(expected[field], keys) != _rows(actual[field], keys):
            errors.append(field + " identities, hashes, review or reference attribution")
    files = []
    for report in (expected, actual):
        rows = {row["path"]: tuple(row[field] for field in _FILE_VALUES) for row in report["files"]}
        if len(rows) != len(report["files"]):
            raise ValueError("duplicate source path in aggregate")
        files.append(rows)
    if files[0] != files[1]:
        errors.append("source paths, hashes, token shares or longest runs")
    return errors


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--expected", required=True, type=Path)
    parser.add_argument("--actual", required=True, type=Path)
    args = parser.parse_args(argv)
    try:
        expected = json.loads(args.expected.read_text())
        actual = json.loads(args.actual.read_text())
        errors = compare(expected, actual)
    except (OSError, ValueError, KeyError, TypeError) as exc:
        print(f"audit evidence comparison error: {type(exc).__name__}", file=sys.stderr)
        return 2
    if errors:
        print(json.dumps({"equivalent": False, "differences": errors}, sort_keys=True))
        return 1
    print(json.dumps({"equivalent": True, "sources": actual["source_count"],
                      "line_findings": len(actual["line_findings"]),
                      "long_runs": len(actual["long_runs"]), "qualified": False}, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

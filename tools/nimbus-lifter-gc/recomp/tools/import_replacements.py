# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Validate an external replacement metadata export and stage a private registry.

The input is a JSON document using recomp.replacements schema 1. Its rows name
wrapper symbols and declare has-calls, cycle rules, provenance, and source paths.
The tool hashes source files but never opens them as text or copies their bodies.
Run this only against an export produced by the private store selection process;
do not derive metadata by scraping generated replacement C or GPL templates.

Example (run on the desktop, with private output outside the module source):
  python3 -m recomp.tools.import_replacements --metadata selection.json \
      --source-root /private/build --output /private/build/nimbus-replacements.json \
      --expected-legacy 5935 --expected-matched 5930
"""

import argparse
import json
from pathlib import Path

from recomp import VERSION
from recomp.replacements import parse


def import_metadata(metadata, source_root, output, expected_matched=None,
                    expected_legacy=None,
                    emitter_version=VERSION):
    """Return the validated registry; write only to the requested new output."""
    metadata = Path(metadata)
    output = Path(output)
    if output.exists():
        raise ValueError(f"registry output already exists: {output}")
    document = json.loads(metadata.read_text())
    registry = parse(document, emitter_version)
    if expected_matched is not None and registry.matched_count != expected_matched:
        raise ValueError(f"expected {expected_matched} matched C rows, got {registry.matched_count}")
    if expected_legacy is not None and registry.legacy_count != expected_legacy:
        raise ValueError(f"expected {expected_legacy} legacy rows, got {registry.legacy_count}")
    if registry.matched_count and not any(s.role == "wrapper" for s in registry.external_sources):
        raise ValueError("matched C rows need an external wrapper source")
    registry.verify_external_sources(source_root)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(document, sort_keys=True, indent=2) + "\n")
    return registry


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--metadata", required=True, type=Path)
    parser.add_argument("--source-root", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--expected-matched", type=int)
    parser.add_argument("--expected-legacy", type=int)
    parser.add_argument("--emitter-version", default=VERSION)
    args = parser.parse_args(argv)
    registry = import_metadata(args.metadata, args.source_root, args.output,
                               args.expected_matched, args.expected_legacy,
                               args.emitter_version)
    print(json.dumps({"matched": registry.matched_count,
                      "legacy": registry.legacy_count,
                      "total": len(registry.entries),
                      "external_sources": len(registry.external_sources),
                      "output": str(args.output)}))


if __name__ == "__main__":
    main()

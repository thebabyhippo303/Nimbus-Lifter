# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Inventory the selected wrapper include closure without reading unknown files.

Run on the desktop after private bridge support files and generated.h are staged.
An incomplete result lists paths for ownership review; it never hashes or opens
those unknown files. Approved paths enter external_sources with exact SHA-256,
role header/include, ownership, and the evidence used for that classification.
"""

import argparse
import json
from pathlib import Path
import sys

from recomp import VERSION
from recomp.backend.bridge_adapter import emit_support_from_registry
from recomp.backend.include_overlay import UnapprovedIncludes, preflight_registry
from recomp.replacements import load


def _ownership_hint(path):
    name = Path(path).name
    if name == "native_modules.h":
        return ("Runtime context redacted map: core/native_modules.h is green; "
                "verify this cached variant against its original PLAN source hash")
    if name == "tw_prelude.h":
        return ("Runtime context redacted map: core/tw_prelude.h is green; "
                "verify any cached include rewrite before approval")
    if name in ("new_declarations.h", "native_declarations.h"):
        return ("PLAN records original header hashes; review that this cached file "
                "contains declarations only and record its ownership basis")
    if name == "llvm_native_calls.h":
        return ("core source/support helper includes native_modules.h; review its exact "
                "source and ownership, then traverse its transitive closure")
    if name.endswith("included.c") or name == "included.c":
        return ("nested C input: review this exact source and its PLAN/store provenance; "
                "record role=include so it is not compiled twice")
    return "no ownership classification found; review the exact path"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--registry", required=True, type=Path)
    parser.add_argument("--stage-dir", required=True, type=Path)
    parser.add_argument("--generated-header", required=True, type=Path)
    parser.add_argument("--include-dir", action="append", default=[], type=Path)
    parser.add_argument("--missing", required=True, type=Path)
    parser.add_argument("--overlay", required=True, type=Path)
    parser.add_argument("--audit", required=True, type=Path)
    args = parser.parse_args(argv)
    registry = load(args.registry, VERSION)
    include_dirs = args.include_dir or registry.context.get("include_dirs", [])
    if not isinstance(include_dirs, list) or any(
            not isinstance(path, (str, Path)) for path in include_dirs):
        raise ValueError("registry include_dirs must be a list of paths")
    args.stage_dir.mkdir(parents=True, exist_ok=True)
    for name, contents in emit_support_from_registry(registry, args.registry.parent).items():
        (args.stage_dir / name).write_text(contents)
    try:
        plan = preflight_registry(registry, stage_dir=args.stage_dir,
                                  generated_header=args.generated_header,
                                  include_dirs=include_dirs)
    except UnapprovedIncludes as exc:
        args.missing.parent.mkdir(parents=True, exist_ok=True)
        args.missing.write_text(json.dumps({"schema": 1, "status": "incomplete",
                                            "count": len(exc.paths),
                                            "unapproved_paths": [
                                                {"path": path, "classification": "pending",
                                                 "present": Path(path).is_file(),
                                                 "ownership_hint": _ownership_hint(path)}
                                                for path in exc.paths]},
                                           sort_keys=True, indent=2) + "\n")
        print(f"include closure incomplete: {len(exc.paths)} paths need ownership evidence; "
              f"see {args.missing}", file=sys.stderr)
        return 2
    args.overlay.parent.mkdir(parents=True, exist_ok=True)
    args.audit.parent.mkdir(parents=True, exist_ok=True)
    args.overlay.write_text(plan.overlay_json())
    args.audit.write_text(plan.audit_json())
    print(f"include closure complete: {len(plan.audit['sources'])} approved files, "
          f"{len(plan.audit['mapped_interfaces'])} interface mappings")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

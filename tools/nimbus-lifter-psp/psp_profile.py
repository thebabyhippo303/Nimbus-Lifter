# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Data contract for building an Allegrex image outside the registered catalog."""
import json
import re
from pathlib import Path


def _word(value):
    if isinstance(value, str):
        value = int(value, 0)
    if type(value) is not int or not 0 <= value < 2**32:
        raise ValueError("expected unsigned 32-bit value")
    return value


def parse(data):
    if not isinstance(data, dict):
        raise ValueError("expected a JSON object")
    allowed = {"id", "overlay_region", "pack_extent", "overlay_format",
               "overlay_bank_bytes", "overlay_members", "fpu_policy"}
    unknown = data.keys() - allowed
    if unknown:
        raise ValueError("unknown PSP profile fields: " + ", ".join(sorted(unknown)))
    gid = data.get("id")
    if not isinstance(gid, str) or not re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_.-]{0,62}", gid):
        raise ValueError("invalid profile id")
    policy = data.get("fpu_policy", "native")
    if policy not in ("native", "fcr31"):
        raise ValueError("invalid scalar FPU policy")
    result = dict(id=gid, fpu_policy=policy, overlay_region=None, pack_extent=None, prx_base=None)
    region = data.get("overlay_region")
    if region is None:
        if set(data) - {"id", "fpu_policy", "overlay_region"}:
            raise ValueError("overlay metadata requires overlay_region")
        return result
    if not isinstance(region, list) or len(region) != 2:
        raise ValueError("overlay_region must be [begin, end]")
    lo, hi = map(_word, region)
    if (lo | hi) & 3 or hi <= lo:
        raise ValueError("unaligned or empty overlay region")
    fmt = data.get("overlay_format", "pack")
    result.update(overlay_region=(lo, hi), overlay_format=fmt)
    if fmt == "mwo3":
        if "pack_extent" in data:
            raise ValueError("MWo3 takes a distinct archive, not a pack extent")
        size = _word(data.get("overlay_bank_bytes"))
        count = _word(data.get("overlay_members"))
        if not count or not size or size & 3 or (hi - lo) % size:
            raise ValueError("invalid MWo3 bank dimensions")
        result.update(overlay_bank_bytes=size, overlay_members=count)
    elif fmt == "pack":
        if "overlay_bank_bytes" in data or "overlay_members" in data:
            raise ValueError("bank metadata is specific to MWo3")
        result.update(pack_extent=_word(data.get("pack_extent")))
    else:
        raise ValueError("unsupported overlay format")
    return result


def load(path):
    try:
        return parse(json.loads(Path(path).read_text(encoding="utf-8")))
    except (ValueError, OSError) as exc:
        raise SystemExit(f"invalid PSP profile: {exc}") from exc

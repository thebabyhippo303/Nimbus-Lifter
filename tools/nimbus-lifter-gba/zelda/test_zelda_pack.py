#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""load_pack_keys reads both a NIMHDP2 pack.bin and a NAGBMAP1 source map to the same key arrays.
Run: python3 tools/agb/zelda/test_zelda_pack.py"""
import os
import struct
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from zelda_pack import load_pack_keys  # noqa: E402

PLAIN = [0x30, 0x10, 0x20]
CTX = [0x99, 0x77]


def nimhdp2(path, scale=4):
    with open(path, "wb") as f:
        f.write(struct.pack("<8s4I", b"NIMHDP2\x00", scale, len(PLAIN), len(CTX), 0))
        for i, k in enumerate(PLAIN):
            f.write(struct.pack("<QIB3x", k, i, 0))
        for i, k in enumerate(CTX):
            f.write(struct.pack("<QIB3x", k, i, 0))
        f.write(bytes(8 * scale * 8 * scale * 4 * 2))  # two tiles of pixels


def nagbmap1(path, scale=4):
    with open(path, "wb") as f:
        f.write(struct.pack("<8s4I", b"NAGBMAP1", scale, len(PLAIN), len(CTX), 2))
        for i, k in enumerate(PLAIN):
            f.write(struct.pack("<QQIHHBB6x", k, 0, i, 0, 0, 0, i % 2))
        for i, k in enumerate(CTX):
            f.write(struct.pack("<QQIHHBB6x", 0x5555, k, i, 0, 0, 0, 0))
        for p in (b"a/x.png", b"b/y.png"):
            f.write(struct.pack("<I", len(p)) + p)


def main():
    with tempfile.TemporaryDirectory() as d:
        a, b = os.path.join(d, "pack.bin"), os.path.join(d, "map.nagbmap")
        nimhdp2(a)
        nagbmap1(b)
        pa, pb = load_pack_keys(a), load_pack_keys(b)
        for p in (pa, pb):
            assert list(p["plain_sorted"]) == sorted(PLAIN), p["plain_sorted"]
            assert list(p["context_sorted"]) == sorted(CTX), p["context_sorted"]
            assert p["plain_count"] == 3 and p["context_count"] == 2 and p["scale"] == 4
            assert p["pack_tiles"] == 2
        assert pb["format"] == "NAGBMAP1" and "format" not in pa
    print("test_zelda_pack: PASS")


if __name__ == "__main__":
    main()

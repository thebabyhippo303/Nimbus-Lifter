#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Check every LAYOUT.tsv row of render sets (Marrow/OPUSB): the key must equal FNV-1a 64 of the PNG's 8x8 RGBA crop (transparent pixels
zeroed), the identity agb_assets_build.py keys, and the block must lie inside the image: the runtime rejects one that does not
(agb_assets.cpp:171 'mapped tile is outside image'; Vellum gba #980), so such rows are counted as invalid too.

  verify_layout.py SET...
"""
import os, sys
from PIL import Image
# every LAYOUT.tsv row's key = FNV-1a 64 of the PNG's 8x8 RGBA block with transparent pixels zeroed (agb_assets_build.py identity)
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
def fnv(b):
    h = OFF
    for x in b: h = ((h ^ x) * PR) & MASK
    return h or 1
for d in sys.argv[1:]:
    rows = bad = edge = 0; pngs = set()
    for root, _, files in os.walk(d):
        if 'LAYOUT.tsv' not in files: continue
        cache = {}
        for l in open(os.path.join(root, 'LAYOUT.tsv')):
            if l.startswith('#'): continue
            name, x, y, key = l.rstrip('\n').split('\t'); x, y = int(x), int(y)
            if name not in cache: cache[name] = Image.open(os.path.join(root, name)).convert('RGBA')
            if x < 0 or y < 0 or x + 8 > cache[name].width or y + 8 > cache[name].height:
                rows += 1; bad += 1; edge += 1; continue
            blk = bytearray(cache[name].crop((x, y, x + 8, y + 8)).tobytes())
            for i in range(0, len(blk), 4):
                if blk[i + 3] == 0: blk[i:i + 4] = bytes(4)
            rows += 1; bad += fnv(bytes(blk)) != int(key, 16)
        pngs |= set(cache)
    print('%s layout rows %d invalid %d (outside the image %d)' % (d, rows, bad, edge))

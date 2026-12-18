#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Strict coverage (Vellum gba #832), any cart (Marrow/OPUSB): distinct non-uniform inventory tiles whose bytes were drawn into an
emitted image. Used for the A7KE01 and B8KE01 finals.

  coverage_a7k.py [--laid] TILES.tsv DRAWN_DIR...      TILES.tsv: (kind, tile hex) rows (a7k_gfx.py / kirby_tally.py); DRAWN_DIR/drawn_tiles.txt

--laid counts a tile only when some emitted LAYOUT row keys it (Vellum gba #980): a set's laid_tiles.txt (OAM frames: the piece cells
an image shows as that piece's own tile, plus the occluded pieces drawn alone); a set without one (BG layers, one tile per 8x8 cell, every
full block a row) counts its drawn_tiles.txt.
"""
import sys, os, collections
LAID = '--laid' in sys.argv
if LAID:
    sys.argv.remove('--laid')
# A7KE01 strict coverage (Vellum #832): TILES.tsv (a7k_gfx.py: kind, tile hex) against DRAWN_DIR/drawn_tiles.txt ...
kinds = collections.defaultdict(set)
for l in open(sys.argv[1]):
    if l.startswith('#'): continue
    k, h = l.split(); kinds[k].add(bytes.fromhex(h))
uni = lambda t: len(set(t)) == 1 if len(t) == 64 else len({b & 15 for b in t} | {b >> 4 for b in t}) == 1   # 8bpp: one byte value
allt = set().union(*kinds.values()); nonuni = {t for t in allt if not uni(t)}
drawn = set()
for d in sys.argv[2:]:
    f = 'laid_tiles.txt' if LAID and os.path.exists(os.path.join(d, 'laid_tiles.txt')) else 'drawn_tiles.txt'
    for l in open(os.path.join(d, f)): drawn.add(bytes.fromhex(l.strip()))
hit = nonuni & drawn
print('inventory distinct tiles', len(allt), 'uniform (not keyed)', len(allt) - len(nonuni), 'non-uniform', len(nonuni))
print('%s: %d of %d = %.2f%%' % ('keyed by an emitted LAYOUT row' if LAID else 'drawn into emitted images', len(hit), len(nonuni),
                                 100.0 * len(hit) / len(nonuni)))
for k, v in sorted(kinds.items(), key=lambda kv: -len((kv[1] - drawn) & nonuni)):
    print('  %-20s missing %6d of %6d' % (k, len((v - drawn) & nonuni), len(v & nonuni)))

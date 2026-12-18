#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Objects ranked by strict-missing tiles, each missing tile counted once at its first owner (Marrow/OPUSB).

  a7kgap.py ROM OBJECTS.tsv DRAWN_DIR...      OBJECTS.tsv as a7k_gfx.py writes it
"""
import sys, os, struct, collections
# A7KE01: objects ranked by strict-missing tiles (ROM OBJECTS.tsv DRAWN_DIR...)
rom = open(sys.argv[1], 'rb').read(); B = 0x08000000
def lz77(at):
    if rom[at - B] != 0x10: return None
    at -= B; n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; o = bytearray(); ip = at + 4
    while len(o) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(o) >= n: break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                if d > len(o): return None
                for _ in range((b0 >> 4) + 3): o.append(o[-d])
            else: o.append(rom[ip]); ip += 1
    return bytes(o[:n])
def stream(a, size):
    p = a; out = bytearray()
    while p + 2 <= a + size:
        s = struct.unpack_from('<H', rom, p - B)[0]
        if s == 0xFFFF: break
        out += rom[p + 2 - B:p + 2 + s - B]; p += 2 + s
    return bytes(out)
drawn = set()
for d in sys.argv[3:]:
    for l in open(os.path.join(d, 'drawn_tiles.txt')): drawn.add(bytes.fromhex(l.strip()))
uni = lambda t: len({b & 15 for b in t} | {b >> 4 for b in t}) == 1
rows = []; seen = set(); bykind = collections.Counter()
for l in open(sys.argv[2]):
    if l.startswith('#'): continue
    f = l.rstrip('\n').split('\t'); a, size, kind, ev = int(f[0], 16), int(f[1]), f[2], f[7]
    if kind in ('lz-tiles', 'lz-obj-tiles'): t = lz77(a)
    elif kind == 'tile-stream': t = stream(a, size)
    elif kind in ('raw-tiles', 'raw-obj-tiles', 'bg-anim-frame'): t = rom[a - B:a - B + size]
    else: continue
    if not t: continue
    m = 0
    for k in range(0, len(t) - 31, 32):
        x = t[k:k + 32]
        if x in drawn or uni(x) or x in seen: continue
        seen.add(x); m += 1
    if m: rows.append((m, a, kind, ev)); bykind[kind] += m
rows.sort(reverse=True)
print('missing by kind (first owner):', dict(bykind), 'total', sum(bykind.values()))
acc = 0
for m, a, kind, ev in rows[:45]:
    acc += m; print('%5d (cum %5d) %08x %-12s %s' % (m, acc, a, kind, ev[:110]))

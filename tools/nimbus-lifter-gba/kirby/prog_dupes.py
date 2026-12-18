#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import sys, struct, json, os
# A7KE01: are the LZ77 streams inside the single-pak programs copies of graphics the main-ROM inventory already counts?
sys.argv_rom = sys.argv[1]; W = sys.argv[2]
r = open(sys.argv[1], 'rb').read(); B = 0x08000000
def lzd(buf, at):
    n = buf[at+1] | buf[at+2] << 8 | buf[at+3] << 16; out = bytearray(); ip = at + 4
    while len(out) < n:
        fl = buf[ip]; ip += 1
        for b in range(8):
            if len(out) >= n: break
            if fl & (0x80 >> b):
                b0, b1 = buf[ip], buf[ip+1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                for _ in range((b0 >> 4) + 3): out.append(out[-d])
            else: out.append(buf[ip]); ip += 1
    return bytes(out[:n]), ip - at
# main-ROM tiles and decoded blobs, from the inventory's objects
main_tiles = set(); main_blobs = set()
for line in open(os.path.join(W, 'gfx', 'objects.tsv')):
    if line.startswith('#'): continue
    f = line.split('\t'); a = int(f[0], 16); kind = f[2]
    if kind in ('lz-tiles', 'lz-obj-tiles', 'lz-map'):
        d = lzd(r, a - B)[0]; main_blobs.add(d)
        if kind != 'lz-map': main_tiles.update(d[i:i+32] for i in range(0, len(d) - 31, 32))
    elif kind in ('tile-stream', 'raw-tiles', 'bg-anim-frame'):
        pass
for a, n, nm in ((0x0876B1FC, 17556, 'client'), (0x0876F690, 155184, 'quick_draw'), (0x087954C0, 177548, 'bomb_rally'), (0x087C0A4C, 135948, 'air_grind')):
    img = r[a-B:a-B+n]; p = 0; res = []
    while p < n - 4:
        if img[p] == 0x10:
            try:
                d, ln = lzd(img, p)
                if ln >= 24 and len(d) >= 32:
                    units = [d[i:i+32] for i in range(0, len(d) - 31, 32)]
                    same = d in main_blobs; frac = sum(1 for u in units if u in main_tiles) / max(1, len(units))
                    res.append((p, ln, len(d), same, frac)); p += (ln + 3) & ~3; continue
            except IndexError:
                pass
        p += 4
    print(nm, len(res), 'streams;', sum(1 for x in res if x[3]), 'identical to a main-ROM stream;',
          'tiles found in main ROM per stream:', ['%.0f%%' % (100 * x[4]) for x in res])
# raw side: every 32-byte block of each program (4-aligned) against all main-ROM tiles (LZ, tile streams, raw, anim) and palettes
def tstream(a):
    p = a; out = bytearray()
    while True:
        s = struct.unpack_from('<H', r, p - B)[0]
        if s == 0xFFFF or s == 0 or s > 0x4000: break
        out += r[p + 2 - B:p + 2 + s - B]; p += 2 + s
    return bytes(out)
allmain = set(main_tiles); pals = set()
for line in open(os.path.join(W, 'gfx', 'objects.tsv')):
    if line.startswith('#'): continue
    f = line.split('\t'); a = int(f[0], 16); kind = f[2]; sz = int(f[1])
    if kind == 'tile-stream': d = tstream(a)
    elif kind in ('raw-tiles',): d = r[a - B:a - B + sz]
    elif kind == 'bg-anim-frame': d = r[a + 4 - B:a + sz - B]
    elif kind.startswith('palette'): pals.add(r[a - B:a - B + 32]); continue
    else: continue
    allmain.update(d[i:i+32] for i in range(0, len(d) - 31, 32))
for a, n, nm in ((0x0876B1FC, 17556, 'client'), (0x0876F690, 155184, 'quick_draw'), (0x087954C0, 177548, 'bomb_rally'), (0x087C0A4C, 135948, 'air_grind')):
    img = r[a-B:a-B+n]
    blocks = [img[o:o+32] for o in range(0, n - 31, 4)]
    nz = [b for b in blocks if b.count(0) < 32]
    m = sum(1 for b in nz if b in allmain); mp = sum(1 for b in nz if b in pals)
    print(nm, 'non-blank 32-byte windows', len(nz), 'equal a main-ROM tile', m, 'equal a main-ROM palette', mp)

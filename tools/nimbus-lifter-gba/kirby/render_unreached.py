#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: render the BG tileset tiles no map draws as tile sheets, the way Taiketsu rendered its unreached regions (Marrow/OPUSB).

  render_unreached.py ROM REFS/katam_labels.tsv OUTDIR DRAWN_DIR...

Taiketsu (BDBE70 static-decode/render_unreached.py:2-4, 18-37): tiles no decoded frame names are drawn as 4bpp sheets, 16 tiles wide,
index 0 transparent, in the palette of every owner whose tile base can address them, one image per distinct palette. Here a tile is
'unreached' when its source bytes are in no DRAWN_DIR/drawn_tiles.txt (render_bound/render_raw/render_subgames), and its owners are:
  foreground tilesets  gForegroundInfo[pix]->tileset (LZ77 to 0x06008000, level.c:108): every room whose gRoomProps pixelDataIdx is pix,
                       in each palette bank that room's foreground map uses: banks 0-5 from the area palette (gForegroundPalettes, 0xC0
                       bytes at colour 0) and 6-13 from the room BG palette (0x100 bytes at 0x60) (palette_effects.c:986-990), bank 15
                       from sHudPalettes[0..17] (hud.c:66-72; ROM 0834bb20) as render_bound draws it.
  BG table entries     gUnk_082D7850 / gRoomTiledBGs: the entry's own palette load (paletteOffset, size) - every bank it fills; a tile is
                       drawn under a partly filled bank only when every colour it uses was loaded.
Tiles with no owner (a tileset no room uses, an entry with no palette) are listed in OUTDIR/outside.tsv, not drawn.
Output form as render_bound.py: OUTDIR/unreached/<sha1-16>.png + LAYOUT.tsv, index.tsv, outside.tsv, drawn_tiles.txt.
"""
import collections, hashlib, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[3]
labels = {}
for line in open(sys.argv[2]):
    a, n = line.split(); labels[n] = int(a, 16)
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
HUDPAL = 0x0834BB20
drawn_before = set()
for d in sys.argv[4:]:
    for line in open(os.path.join(d, 'drawn_tiles.txt')):
        drawn_before.add(bytes.fromhex(line.strip()))


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


def lz77(at):
    if not (B <= at < B + len(rom)) or rom[at - B] != 0x10:
        return b''
    at -= B; n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; o = bytearray(); ip = at + 4
    while len(o) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(o) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                if d > len(o):
                    return b''
                for _ in range((b0 >> 4) + 3):
                    o.append(o[-d])
            else:
                o.append(rom[ip]); ip += 1
    return bytes(o[:n])


def uniform(t):
    return len({b & 15 for b in t} | {b >> 4 for b in t}) == 1


def used(t):
    return ({b & 15 for b in t} | {b >> 4 for b in t}) - {0}


layouts = []; index = []; outside = []; drawn = set(); done = set()
def sheet(tiles, bank16, owner, palname):
    """tiles: list of 32-byte 4bpp tiles; bank16: 16 RGBA colours."""
    key = (tuple(tiles), tuple(bank16))
    if key in done:
        return
    done.add(key)
    n = len(tiles); w = min(16, n); h = (n + w - 1) // w
    idx = np.zeros((8 * h, 8 * w), np.uint8)
    for k, t in enumerate(tiles):
        d = np.frombuffer(t, np.uint8)
        idx[8 * (k // w):8 * (k // w) + 8, 8 * (k % w):8 * (k % w) + 8] = np.stack([d & 15, d >> 4], -1).reshape(8, 8)
    img = np.array(bank16, np.uint8)[idx]; img[idx == 0] = 0
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'unreached'); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        for y in range(0, img.shape[0], 8):
            for x in range(0, img.shape[1], 8):
                blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
                if len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(blk.tobytes())))
    drawn.update(tiles)
    index.append(('unreached', owner, '%d tiles' % n, palname, 'unreached/' + name))


def unreached(tileset):
    """the tileset's non-uniform tiles no renderer drew, in tile order, each once"""
    out = []; seen = set()
    for i in range(len(tileset) // 32):
        t = bytes(tileset[32 * i:32 * i + 32])
        if t in drawn_before or t in seen or uniform(t):
            continue
        seen.add(t); out.append(t)
    return out


# ---------------------------------------------------------------- foreground tilesets
RP, FGI, FGP, FGT, RTB = (labels[k] for k in ('gRoomProps', 'gForegroundInfo', 'gForegroundPalettes', 'gForegroundTilemaps', 'gRoomTiledBGs'))
rooms_of = collections.defaultdict(list)
for r in range(0x9998 // 0x28):
    e = RP + 0x28 * r; pix, pal_i, map_i, bg_i = u16(e + 0x14), u16(e + 0x16), u16(e + 0x18), u16(e + 0x1e)
    if pix < 34 and pal_i < 42 and map_i < 287:
        rooms_of[pix].append((r, pal_i, map_i, bg_i))
for pix in range(34):
    ts = u32(u32(FGI + 4 * pix)); todo = unreached(lz77(ts))
    if not todo:
        continue
    if not rooms_of[pix]:
        outside.append(('gForegroundInfo[%d]' % pix, '%08x' % ts, len(todo), 'no room loads this tileset')); continue
    for r, pal_i, map_i, bg_i in rooms_of[pix]:
        pal_p = u32(u32(FGP + 4 * pal_i)); bgpal = u32(u32(RTB + 4 * bg_i) + 0x10) if bg_i < 36 else 0
        te = u32(FGT + 4 * map_i); w, h, mp = u16(te), u16(te + 2), u32(te + 0x18)
        md = lz77(mp)[:2 * w * h]
        banks = sorted({struct.unpack_from('<H', md, i)[0] >> 12 for i in range(0, len(md), 2)})
        for bank in banks:
            if bank < 6:
                sheet(todo, [rgba(u16(pal_p + 32 * bank + 2 * k), k) for k in range(16)], 'gForegroundInfo[%d] room %d bank %d' % (pix, r, bank),
                      '%08x:16 (area palette bank %d)' % (pal_p + 32 * bank, bank))
            elif bank < 14 and B <= bgpal < B + len(rom):
                a = bgpal + 32 * (bank - 6)
                sheet(todo, [rgba(u16(a + 2 * k), k) for k in range(16)], 'gForegroundInfo[%d] room %d bank %d' % (pix, r, bank),
                      '%08x:16 (room BG palette, bank %d)' % (a, bank))
            elif bank == 15:
                for col in range(18):
                    a = HUDPAL + 32 * col
                    sheet(todo, [rgba(u16(a + 2 * k), k) for k in range(16)], 'gForegroundInfo[%d] room %d bank 15' % (pix, r),
                          '%08x:16 (sHudPalettes[%d], hud.c:71)' % (a, col))
# ---------------------------------------------------------------- BG table entries
for table, count in (('gUnk_082D7850', 783), ('gRoomTiledBGs', 36)):
    t = labels[table]
    for i in range(count):
        if table == 'gRoomTiledBGs' and i == 32:
            continue                                              # room 918's affine 8bpp layer: drawn whole by render_bound
        e = u32(t + 4 * i)
        ts, pal_p, poff, psz = u32(e + 8), u32(e + 0x10), u16(e + 0x14), u16(e + 0x16)
        todo = unreached(lz77(ts)) if B <= ts < B + len(rom) else []
        if not todo:
            continue
        if not (B <= pal_p < B + len(rom)) or not psz:
            outside.append(('%s[%d]' % (table, i), '%08x' % ts, len(todo), 'the entry loads no palette')); continue
        left = set(todo)
        for bank in range(poff // 16, min(16, (poff + psz + 15) // 16)):
            have = {c for c in range(16) if poff <= 16 * bank + c < poff + psz}
            sel = [x for x in todo if used(x) <= have]
            if not sel:
                continue
            left -= set(sel)
            pal = [rgba(u16(pal_p + 2 * (16 * bank + c - poff)), c) if c in have else (0, 0, 0, 0) for c in range(16)]
            sheet(sel, pal, '%s[%d] bank %d' % (table, i, bank), '%08x:%d@%d' % (pal_p, psz, poff))
        if left:
            outside.append(('%s[%d]' % (table, i), '%08x' % ts, len(left), 'tiles use colours no loaded bank of the entry holds'))
# ---------------------------------------------------------------- outputs
os.makedirs(os.path.join(OUT, 'unreached'), exist_ok=True)
with open(os.path.join(OUT, 'unreached', 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for r in layouts:
        f.write('%s\t%d\t%d\t%016x\n' % r)
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as f:
    for t in sorted(drawn):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\towner\ttiles\tpalette\tfile\n')
    for r in index:
        f.write('\t'.join(r) + '\n')
with open(os.path.join(OUT, 'outside.tsv'), 'w') as f:
    f.write('# owner\ttileset\tunreached tiles\treason (not drawn)\n')
    for r in outside:
        f.write('%s\t%s\t%d\t%s\n' % r)
print('sheets', len(index), 'images', len({r[-1] for r in index}), 'tiles drawn', len(drawn), 'outside rows', len(outside),
      'outside tiles', sum(r[2] for r in outside))

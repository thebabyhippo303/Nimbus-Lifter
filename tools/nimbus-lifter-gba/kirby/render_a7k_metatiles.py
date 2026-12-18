#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01: draw the room metatiles that no room map places, as whole 16x16 blocks (Marrow/OPUSB; ruling Vellum gba #953).

  render_a7k_metatiles.py ROM OUTDIR

A room's main layer (render_a7k.py rooms) is bg2Tiles at BG 0x4000, bg2Palette {u16 bytes; colours} from bank 2, and metatileTiles:
gMetatileTiles, 4 u16 map entries {tile, hflip, vflip, bank} per 16x16 metatile, top-left, top-right, bottom-left, bottom-right
(room_enter_exit.c:100/249/374, camera_draw_bg_map.c:354-395). The room map places some of them; destructible and switch blocks put
others in at run time (Vellum #953). For every distinct (bg2Tiles, bg2Palette, metatileTiles) of the rooms reached from gRoomTable
(0x087E1D58, as render_a7k.py), the metatiles no room of that set places are drawn here, each as its true 2x2-cell block with its
flips and banks, in metatile order, 16 to a row (a cell gap between blocks is left transparent). A metatile is drawn only when its 4
cells lie in bg2Tiles and every colour it uses is in bg2Palette; otherwise it is listed in skipped.tsv.
Output form as render_a7k.py: OUTDIR/metatiles/<sha1-16>.png + LAYOUT.tsv, index.tsv, skipped.tsv, drawn_tiles.txt.
"""
import collections, hashlib, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]; N = len(rom)
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + N
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


def lz77(at):
    if rom[at - B] != 0x10:
        return None
    at -= B; n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; o = bytearray(); ip = at + 4
    while len(o) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(o) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                if d > len(o):
                    return None
                for _ in range((b0 >> 4) + 3):
                    o.append(o[-d])
            else:
                o.append(rom[ip]); ip += 1
    return bytes(o[:n])


cache = {}
def dec(a):
    if a not in cache:
        cache[a] = lz77(a)
    return cache[a]


rooms = set()
for a in range(0x087E1D58, 0x087E1D58 + 72 * 4, 4):
    lst = u32(a)
    if not isrom(lst):
        continue
    j = 0
    while isrom(u32(lst + 4 * j)):
        rooms.add(u32(lst + 4 * j)); j += 1
placed = collections.defaultdict(set); users = collections.defaultdict(list)
for r in sorted(rooms):
    comp, w, h = rom[r + 5 - B], u16(r + 0x14), u16(r + 0x16)
    p2, t2, mt, mm = u32(r + 0x18), u32(r + 0x1C), u32(r + 0x20), u32(r + 0x08)
    if not (isrom(t2) and isrom(p2) and isrom(mt) and isrom(mm)):
        continue
    cells = dec(mm) if comp else rom[mm - B:mm - B + 4 * w * h]
    if not cells or len(cells) < 4 * w * h:
        continue
    key = (t2, p2, mt); users[key].append(r)
    for c in range(0, 4 * w * h, 4):
        placed[key].add(cells[c] | cells[c + 1] << 8)

layouts = []; index = []; skipped = []; drawn = set()
for (t2, p2, mt), rs in sorted(users.items()):
    tiles, defs = dec(t2), dec(mt)
    if not tiles or not defs:
        skipped.append(('metatiles', '%08x' % t2, 'bg2Tiles or metatileTiles do not decode')); continue
    nt = len(tiles) // 32; dv = struct.unpack('<%dH' % (len(defs) // 2), defs[:len(defs) // 2 * 2]); nm = len(dv) // 4
    pal = {32 + k: rgba(u16(p2 + 2 + 2 * k), k) for k in range(min(224, u16(p2) // 2))}
    todo = []
    for m in range(nm):
        if m in placed[(t2, p2, mt)]:
            continue
        ents = dv[4 * m:4 * m + 4]
        if any((e & 0x3ff) >= nt for e in ents):
            skipped.append(('metatile', '%08x:%d' % (mt, m), 'a cell names a tile past bg2Tiles')); continue
        blk = np.zeros((16, 16), np.int16); src = []
        for q, e in enumerate(ents):
            tb = tiles[32 * (e & 0x3ff):32 * (e & 0x3ff) + 32]; src.append(tb)
            d = np.frombuffer(tb, np.uint8); c = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
            if e & 0x400: c = c[:, ::-1]
            if e & 0x800: c = c[::-1, :]
            blk[8 * (q // 2):8 * (q // 2) + 8, 8 * (q % 2):8 * (q % 2) + 8] = np.where(c > 0, c + 16 * (e >> 12), 0)
        used = {u for u in np.unique(blk).tolist() if u % 16}
        if any(u not in pal for u in used):
            skipped.append(('metatile', '%08x:%d' % (mt, m), 'uses a colour bg2Palette (bank 2 on) does not hold')); continue
        if not used:
            continue                                          # all transparent: nothing to draw
        todo.append((m, blk, src))
    if not todo:
        continue
    cols = min(16, len(todo)); rows = (len(todo) + cols - 1) // cols
    idx = np.zeros((rows * 24 - 8, cols * 24 - 8), np.int16)
    for k, (m, blk, src) in enumerate(todo):
        y, x = 24 * (k // cols), 24 * (k % cols)
        idx[y:y + 16, x:x + 16] = blk
    lut = np.zeros((256, 4), np.uint8)
    for k, v in pal.items():
        lut[k] = v
    img = lut[idx]; img[idx % 16 == 0] = 0
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'metatiles'); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        for y in range(0, img.shape[0], 8):
            for x in range(0, img.shape[1], 8):
                b8 = img[y:y + 8, x:x + 8].copy(); b8[b8[..., 3] == 0] = 0
                if len({tuple(q) for q in b8.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(b8.tobytes())))
    for m, blk, src in todo:
        drawn.update(src)
    index.append(('metatiles', 'rooms %s' % ','.join('%08x' % r for r in rs[:8]) + (' +%d' % (len(rs) - 8) if len(rs) > 8 else ''),
                  '%08x' % t2, '%08x:%d@32' % (p2 + 2, u16(p2)), 'defs %08x: %d of %d metatiles unplaced, ids %s' % (
                      mt, len(todo), nm, ','.join(str(m) for m, _, _ in todo)), 'metatiles/' + name))
os.makedirs(os.path.join(OUT, 'metatiles'), exist_ok=True)
with open(os.path.join(OUT, 'metatiles', 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for row in layouts:
        f.write('%s\t%d\t%d\t%016x\n' % row)
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as f:
    for t in sorted(drawn):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\trooms\ttiles\tpalette\tmetatiles\tfile\n')
    for row in index:
        f.write('\t'.join(row) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as f:
    f.write('# kind\titem\treason\n')
    for row in skipped:
        f.write('\t'.join(row) + '\n')
print('sets', len(index), 'metatiles drawn', sum(int(r[4].split(': ')[1].split()[0]) for r in index), 'skipped', len(skipped),
      dict(collections.Counter(r[2] for r in skipped)), 'tiles drawn', len(drawn))

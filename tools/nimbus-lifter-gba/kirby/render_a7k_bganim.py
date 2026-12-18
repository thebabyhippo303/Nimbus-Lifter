#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01: render every BG animation frame in the rooms that show it (Marrow/OPUSB).

  render_a7k_bganim.py ROM OUTDIR

LoadRoomBgAnims loads gRoomBgAnimScripts[RoomDef.bgAnimSet (+0x40)] (knidl src/camera_bg_anims.c:15-18, 186-195; table at 087E1F20,
NULL-ended script lists); op 0 (BgAnimCopyTiles, :227, :262) copies a frame {u16 tileIndex, u16 size, tiles} to BG_VRAM + 0x4000 +
tileIndex * 32, i.e. over the room's main-layer tileset (bg2Tiles at BG 0x4000, as render_a7k.py draws the room). Each frame is swapped
in the same way over the decompressed tileset (the other scripts' tiles as loaded) and the room's main layer (metatile cells -> 2x2
definitions, render_a7k.py) is drawn over the box of cells naming a tile the frame writes, in bg2Palette (colours from 32, bank 2 on).
A frame is drawn only when every tile and colour the box uses exists. Output form as render_bound.py: OUTDIR/bg-anim/<sha1-16>.png +
LAYOUT.tsv, index.tsv, skipped.tsv, drawn_tiles.txt.
"""
import hashlib, os, struct, sys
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


def rgba(c):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 255)


cache = {}
def lz77(at):
    if at in cache:
        return cache[at]
    res = None
    if isrom(at) and rom[at - B] == 0x10:
        n = rom[at + 1 - B] | rom[at + 2 - B] << 8 | rom[at + 3 - B] << 16; out = bytearray(); ip = at + 4 - B; ok = True
        while len(out) < n and ok:
            fl = rom[ip]; ip += 1
            for b in range(8):
                if len(out) >= n:
                    break
                if fl & (0x80 >> b):
                    b0, b1 = rom[ip], rom[ip + 1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                    if d > len(out):
                        ok = False; break
                    for _ in range((b0 >> 4) + 3):
                        out.append(out[-d])
                else:
                    out.append(rom[ip]); ip += 1
        res = bytes(out[:n]) if ok else None
    cache[at] = res
    return res


layouts = []; index = []; skipped = []; drawn = set(); done = set()
def save(img):
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'bg-anim'); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        for y in range(0, img.shape[0], 8):
            for x in range(0, img.shape[1], 8):
                blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
                if len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(blk.tobytes())))
    return name


rooms = set()
for a in range(0x087E1D58, 0x087E1D58 + 72 * 4, 4):        # gRoomTable lists, as render_a7k.py
    lst = u32(a)
    if not isrom(lst):
        continue
    j = 0
    while isrom(u32(lst + 4 * j)):
        rooms.add(u32(lst + 4 * j)); j += 1


def scripts_of(s):
    lst = u32(0x087E1F20 + 4 * s) if s < 14 else 0
    out = []; j = 0
    while isrom(lst) and isrom(u32(lst + 4 * j)):
        out.append(u32(lst + 4 * j)); j += 1
    return out


def frames_of(script):
    fr = []; c = script
    for _ in range(4096):
        op, ptr = u16(c), u32(c + 4)
        if op == 0 and isrom(ptr):
            fr.append(ptr)
        if op == 3 or op == 4 or op >= 7:
            break
        c += 8
    return fr


for r in sorted(rooms):
    comp, w, h, s = rom[r + 5 - B], u16(r + 0x14), u16(r + 0x16), u16(r + 0x40)
    p2, t2, mt, mm = u32(r + 0x18), u32(r + 0x1C), u32(r + 0x20), u32(r + 0x08)
    scripts = scripts_of(s)
    if not scripts or not (isrom(t2) and isrom(p2) and isrom(mt) and isrom(mm)):
        continue
    tiles, defs = lz77(t2), lz77(mt)
    cells = lz77(mm) if comp else rom[mm - B:mm - B + 4 * w * h]
    if not tiles or not defs or not cells or len(cells) < 4 * w * h:
        skipped.append(('%08x' % r, '-', 'tiles, metatile defs or map do not decode')); continue
    dv = np.frombuffer(defs[:len(defs) // 2 * 2], '<u2')
    ents = np.zeros((2 * h, 2 * w), np.int64)
    for ty in range(2 * h):
        for tx in range(2 * w):
            c = 4 * ((ty // 2) * w + tx // 2); m = cells[c] | cells[c + 1] << 8; q = 4 * m + (tx & 1) + 2 * (ty & 1)
            ents[ty, tx] = int(dv[q]) if q < len(dv) else -1
    ncol = min(224, u16(p2) // 2)
    lut = np.zeros((256, 4), np.uint8); have = np.zeros(256, bool)
    for k in range(ncol):
        lut[32 + k] = rgba(u16(p2 + 2 + 2 * k)); have[32 + k] = True
    for sc in scripts:
        for f in frames_of(sc):
            ti, size = u16(f), u16(f + 2)
            if not size:
                continue
            vram = bytearray(tiles); end = 32 * ti + size
            if end > len(vram):
                vram += bytes(end - len(vram))
            vram[32 * ti:end] = rom[f + 4 - B:f + 4 + size - B]
            slots = set(range(ti, (end + 31) // 32))
            hit = np.isin(ents & 0x3ff, sorted(slots)) & (ents >= 0)
            if not hit.any():
                skipped.append(('%08x' % r, '%08x' % f, 'the room map names no tile this frame writes')); continue
            ys, xs = np.nonzero(hit); y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
            key = (t2, p2, mt, mm, f)
            if key in done:
                continue
            done.add(key)
            box = ents[y0:y1, x0:x1]; nt = len(vram) // 32
            idx = np.zeros((8 * (y1 - y0), 8 * (x1 - x0)), np.int16); pend = []; bad = ''
            for ty in range(y1 - y0):
                for tx in range(x1 - x0):
                    e = int(box[ty, tx]); tn = e & 0x3ff
                    if e < 0 or tn >= nt:
                        bad = 'map names tile %d of %d' % (tn, nt); break
                    t = bytes(vram[32 * tn:32 * tn + 32]); pend.append(t)
                    d = np.frombuffer(t, np.uint8); blk = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
                    if e & 0x400: blk = blk[:, ::-1]
                    if e & 0x800: blk = blk[::-1, :]
                    idx[8 * ty:8 * ty + 8, 8 * tx:8 * tx + 8] = np.where(blk > 0, blk + 16 * (e >> 12), 0)
                if bad:
                    break
            if not bad:
                used = [u for u in np.unique(idx).tolist() if u % 16]
                if not all(have[u] for u in used):
                    bad = 'map uses a colour bg2Palette does not hold'
            if bad:
                skipped.append(('%08x' % r, '%08x' % f, bad)); continue
            img = lut[idx]; img[idx % 16 == 0] = 0
            name = save(img); drawn.update(pend)
            index.append(('bg-anim', 'RoomDef %08x set %d script %08x frame %08x tiles %d+%d box %d,%d %dx%d' % (r, s, sc, f, ti, size // 32, x0, y0,
                          x1 - x0, y1 - y0), '%08x' % t2, '%08x:%d@32' % (p2 + 2, u16(p2)), 'bg-anim/' + name))
os.makedirs(os.path.join(OUT, 'bg-anim'), exist_ok=True)
with open(os.path.join(OUT, 'bg-anim', 'LAYOUT.tsv'), 'w') as fo:
    fo.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for row in layouts:
        fo.write('%s\t%d\t%d\t%016x\n' % row)
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as fo:
    for t in sorted(drawn):
        fo.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as fo:
    fo.write('# kind\titem\ttiles\tpalette\tfile\n')
    for row in index:
        fo.write('\t'.join(row) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as fo:
    fo.write('# room\tframe\treason\n')
    for row in skipped:
        fo.write('\t'.join(row) + '\n')
print('frames drawn', len(index), 'images', len({row[-1] for row in index}), 'skipped', len(skipped), 'tiles drawn', len(drawn))

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: render every frame of the animated room-foreground tiles, in the rooms that show them (Marrow/OPUSB).

  render_fganim.py ROM REFS/katam_labels.tsv OUTDIR

The engine (src/code_080023A4.c:1202-1219): gForegroundInfo[pix] = {tileset, pool unk4, animations unk8, count unkC} (include/data.h:801-821);
animation k = {dest unk0, chunk bytes unk4, stride unk8, frames unkC, frame count unk10, chunk count unk12}, frame f = {pool offset, duration};
showing frame f copies chunk j (j < unk12) of unk4 bytes from pool + frames[f].unk0 + j*unk8 to 0x06008000 + unk0 + j*unk8, over the room's
tileset. Here each frame is swapped in the same way (the other animations stay at frame 0, as after level.c's load) and the room's
foreground map (gForegroundTilemaps, LZ77) is drawn over the box of cells that name a tile the animation writes, in the room's palette:
area palette 0xC0 bytes at colour 0, room BG palette 0x100 bytes at 0x60 (palette_effects.c:986-990), bank 15 = sHudPalettes[0] (hud.c:71)
as in render_bound.py. Same precedent as Quill's SA animated stage tiles (mirror 07f8a6e). Output form as render_bound.py: OUTDIR/fg-anim/
<sha1-16>.png + LAYOUT.tsv, index.tsv, skipped.tsv, drawn_tiles.txt.
"""
import hashlib, os, struct, sys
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


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


def lz77(at):
    at -= B; n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; o = bytearray(); ip = at + 4
    while len(o) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(o) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                for _ in range((b0 >> 4) + 3):
                    o.append(o[-d])
            else:
                o.append(rom[ip]); ip += 1
    return bytes(o[:n])


layouts = []; index = []; skipped = []; drawn = set()
def save(img):
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'fg-anim'); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        for y in range(0, img.shape[0], 8):
            for x in range(0, img.shape[1], 8):
                blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
                if len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(blk.tobytes())))
    return name


RP, FGI, FGP, FGT, RTB = (labels[k] for k in ('gRoomProps', 'gForegroundInfo', 'gForegroundPalettes', 'gForegroundTilemaps', 'gRoomTiledBGs'))
seen = set(); tilecache = {}
for r in range(0x9998 // 0x28):
    e = RP + 0x28 * r
    pix, pal_i, map_i, bg_i = u16(e + 0x14), u16(e + 0x16), u16(e + 0x18), u16(e + 0x1e)
    if pix >= 34 or pal_i >= 42 or map_i >= 287:
        continue
    fi = u32(FGI + 4 * pix); ts, pool, anims, nanim = u32(fi), u32(fi + 4), u32(fi + 8), u16(fi + 0xc)
    if not nanim:
        continue
    pal_p = u32(u32(FGP + 4 * pal_i)); bgpal = u32(u32(RTB + 4 * bg_i) + 0x10) if bg_i < 36 else 0
    key = (pix, pal_p, map_i, bgpal)
    if key in seen:
        continue
    seen.add(key)
    if ts not in tilecache:
        tilecache[ts] = lz77(ts)
    base = bytearray(tilecache[ts])
    te = u32(FGT + 4 * map_i); width, height, mp = u16(te), u16(te + 2), u32(te + 0x18)
    ents = np.frombuffer(lz77(mp)[:2 * width * height], '<u2').reshape(height, width)
    lut = np.zeros((256, 4), np.uint8); have = np.zeros(256, bool)
    for k in range(96):
        lut[k] = rgba(u16(pal_p + 2 * k), k % 16); have[k] = True
    if B <= bgpal < B + len(rom):
        for k in range(128):
            lut[0x60 + k] = rgba(u16(bgpal + 2 * k), k % 16); have[0x60 + k] = True
    for k in range(16):
        lut[0xF0 + k] = rgba(u16(HUDPAL + 2 * k), k); have[0xF0 + k] = True
    recs = [anims + 0x14 * k for k in range(nanim)]
    for a in recs:                                              # the load leaves every animation at frame 0
        dst, csz, step, frames, nchunk = u32(a), u32(a + 4), u32(a + 8), u32(a + 0xc), u16(a + 0x12)
        src = pool + u32(frames)
        for j in range(nchunk):
            base[dst + j * step:dst + j * step + csz] = rom[src + j * step - B:src + j * step - B + csz]
    for k, a in enumerate(recs):
        dst, csz, step, frames, nfr, nchunk = u32(a), u32(a + 4), u32(a + 8), u32(a + 0xc), u16(a + 0x10), u16(a + 0x12)
        slots = set()
        for j in range(nchunk):
            slots.update(range((dst + j * step) // 32, (dst + j * step + csz + 31) // 32))
        tn = ents & 0x3ff
        hit = np.isin(tn, sorted(slots))
        if not hit.any():
            skipped.append(('room %d' % r, 'gForegroundInfo[%d] animation %d' % (pix, k), 'the room map names no tile this animation writes'))
            continue
        ys, xs = np.nonzero(hit); y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        box = ents[y0:y1, x0:x1]
        for f in range(nfr):
            vram = bytearray(base); src = pool + u32(frames + 8 * f)
            for j in range(nchunk):
                vram[dst + j * step:dst + j * step + csz] = rom[src + j * step - B:src + j * step - B + csz]
            nt = len(vram) // 32
            idx = np.zeros((8 * (y1 - y0), 8 * (x1 - x0)), np.int16); bad = ''; pend = []
            for ty in range(y1 - y0):
                for tx in range(x1 - x0):
                    ent = int(box[ty, tx]); t, bank = ent & 0x3ff, ent >> 12
                    if t >= nt:
                        bad = 'map reaches tile %d of %d' % (t, nt); break
                    tb = bytes(vram[32 * t:32 * t + 32]); pend.append(tb)
                    d = np.frombuffer(tb, np.uint8); blk = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
                    if ent & 0x400: blk = blk[:, ::-1]
                    if ent & 0x800: blk = blk[::-1, :]
                    idx[8 * ty:8 * ty + 8, 8 * tx:8 * tx + 8] = np.where(blk > 0, blk + 16 * bank, 0)
                if bad:
                    break
            if not bad and not have[np.unique(idx)].all():
                bad = 'map uses a colour the room never loads'
            if bad:
                skipped.append(('room %d' % r, 'gForegroundInfo[%d] animation %d frame %d' % (pix, k, f), bad)); continue
            img = lut[idx]; img[idx % 16 == 0] = 0
            name = save(img); drawn.update(pend)
            index.append(('fg-anim', 'gRoomProps[%d] map %d gForegroundInfo[%d] animation %d frame %d box %d,%d %dx%d' % (r, map_i, pix, k, f, x0, y0,
                          x1 - x0, y1 - y0), '%08x;pool %08x+%x' % (ts, pool, u32(frames + 8 * f)), '%08x:96@0;%08x:128@96' % (pal_p, bgpal),
                          'fg-anim/' + name))
os.makedirs(os.path.join(OUT, 'fg-anim'), exist_ok=True)
with open(os.path.join(OUT, 'fg-anim', 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for row in layouts:
        f.write('%s\t%d\t%d\t%016x\n' % row)
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as f:
    for t in sorted(drawn):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\titem\ttiles\tpalette\tfile\n')
    for row in index:
        f.write('\t'.join(row) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as f:
    f.write('# room\tanimation\treason\n')
    for row in skipped:
        f.write('\t'.join(row) + '\n')
print('frames drawn', len(index), 'images', len({row[-1] for row in index}), 'skipped', len(skipped), 'tiles drawn', len(drawn))

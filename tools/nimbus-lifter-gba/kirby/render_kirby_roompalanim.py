#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: room foregrounds under their palette animations (Marrow/OPUSB; the B8KE01 BG3 gap of Tally gba #1399, Vellum #1434).

  render_kirby_roompalanim.py ROM REFS/katam_labels.tsv OUTDIR [OBSERVED.tsv]

OBSERVED.tsv (optional; lines 'room<TAB>map entry hex'): map entries the room shows that its gForegroundTilemaps map does not hold (objects
write them at run time), each seen in a recorded state whose tile bytes equal the room tileset's (sweep-bind precedent: kirby_sweep_bind.py).
They are drawn as one sheet (16 per row) per bank under each palette variant of that bank; banks without an animation under the room palette
as loaded and brightened.

Palette animations come with the room palette: gForegroundPalettes (42 entries) holds records {u32 area palette, u32 animation list,
u16 count, u16 id}; each animation {u32 frame list, u16 frames, u16 first colour, u32 colours} plays frames {u32 colours, u32 duration}
into the BG palette (the hub's twinkling stars: banks 0, 2, 3 colours 12-15). 19 records animate, and every room whose paletteDataIdx
(gRoomProps +0x16) names one plays it: 157 rooms (the id is only the record's first room; v1 drew that one room per record and missed the
rest), 55 of them with foreground cells in the animated banks (19 using an animated colour), the rest none. The game shows only the frames, never the area palette's own values at those colours, which render_bound.py drew. The four
112-colour animations at colour 112 (boss rooms 910-916) cycle the tiled BG layer (gRoomTiledBGs, colours 96-223), drawn too.

For each such room, drawn as render_bound.py draws room foregrounds (gRoomProps -> gForegroundInfo tileset, gForegroundPalettes palette,
gForegroundTilemaps map; area palette at colour 0, room BG palette at 0x60), and for each animation and frame: only the cells of the
animation's banks, with the frame's colours at its colours. Twice: as loaded, and as a brighten at rest leaves it (katam palette_effects.c
:37-46/274-279, +1 per channel clamp 31, gba #1301) on every colour except the animated ones, which the animation writes after the effect
(live stage-2p: banks 0/3 colours 1-11 +1, 12-15 = frame, gba #1330). Output as render_bound.py: OUTDIR/rooms-palanim/<sha1-16>.png +
LAYOUT.tsv (FNV RGBA, transparent zeroed, < 2 colours skipped), index.tsv, drawn_tiles.txt, laid_tiles.txt. OUTDIR outside the tree.
"""
import hashlib, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); N = len(rom); OUT = sys.argv[3]
OBS = {}
if len(sys.argv) > 4:
    for l in open(sys.argv[4]):
        if l[0] != '#' and l.strip():
            r_, e_ = l.split(); OBS.setdefault(int(r_), []).append(int(e_, 16))
labels = {}
for line in open(sys.argv[2]):
    a, n = line.split(); labels[n] = int(a, 16)
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + N - 16


def lz77(at):
    if not isrom(at) or rom[at - B] != 0x10:
        return None
    n = rom[at + 1 - B] | rom[at + 2 - B] << 8 | rom[at + 3 - B] << 16; out = bytearray(); ip = at + 4 - B
    while len(out) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(out) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                if d > len(out):
                    return None
                for _ in range((b0 >> 4) + 3):
                    out.append(out[-d])
            else:
                out.append(rom[ip]); ip += 1
    return bytes(out[:n])


def fnv(b):
    h = 0xCBF29CE484222325
    for x in b:
        h = ((h ^ x) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


def b1(c):
    return min(31, (c & 31) + 1) | min(31, ((c >> 5) & 31) + 1) << 5 | min(31, ((c >> 10) & 31) + 1) << 10


# the records: gForegroundPalettes (42 entries) -> {u32 area palette, u32 animation list, u16 count, u16 id}. A room's paletteDataIdx
# (gRoomProps +0x16) picks the record, so every room naming an animated record plays it; the id is only the record's first room
# (record 0886e574, id 115, is the palette of 19 rooms). Animations of 112 colours at 112 (records 990-993, rooms 910-916) cycle the
# room's tiled BG layer (gRoomTiledBGs, colours 96-223), drawn here too when an animation reaches colour 96 or above.
RP = labels['gRoomProps']; FGI, FGP, FGT, RTB = labels['gForegroundInfo'], labels['gForegroundPalettes'], labels['gForegroundTilemaps'], labels['gRoomTiledBGs']
recs = {}
for i in range(42):
    ra = u32(FGP + 4 * i); n = u16(ra + 8); anims = []
    for k in range(n):
        d = u32(u32(ra + 4) + 4 * k); fl, nf, first, nc = u32(d), u16(d + 4), u16(d + 6), u32(d + 8)
        assert isrom(d) and isrom(fl) and nf and nc and first + nc <= 256, 'record %08x animation %d' % (ra, k)
        anims.append((d, first, [[u16(u32(u32(fl + 4 * j)) + 2 * c) for c in range(nc)] for j in range(nf)]))
    if anims:
        recs[i] = (ra, u16(ra + 10), u32(ra), anims)
os.makedirs(os.path.join(OUT, 'rooms-palanim'), exist_ok=True)
index, layout, skipped, drawn, laid, done = [], [], [], set(), set(), set()
FNV_P = np.uint64(0x100000001B3)


def fnv_blocks(blks):
    """FNV-1a 64 of each (8, 8, 4) uint8 block, as fnv()"""
    flat = blks.reshape(len(blks), -1); h = np.full(len(blks), 0xCBF29CE484222325, np.uint64)
    with np.errstate(over='ignore'):
        for j in range(flat.shape[1]):
            h = (h ^ flat[:, j].astype(np.uint64)) * FNV_P
    return [int(x) or 1 for x in h]


def index_image(tiles, ents):
    """per cell: colour index per pixel (16 * bank + pixel, 0 = transparent), bank, tile number, tile exists"""
    nt = len(tiles) // 32; tp = np.frombuffer(tiles[:32 * nt], np.uint8).reshape(nt, 8, 4)
    px = np.stack([tp & 15, tp >> 4], -1).reshape(nt, 8, 8).astype(np.int16)
    tn = (ents & 0x3ff).astype(np.int64); ok = tn < nt; t = px[np.where(ok, tn, 0)]
    t = np.where(((ents & 0x400) != 0)[..., None, None], t[..., :, ::-1], t)
    t = np.where(((ents & 0x800) != 0)[..., None, None], t[..., ::-1, :], t)
    bank = (ents >> 12).astype(np.int16)
    return np.where(t > 0, t + 16 * bank[..., None, None], 0), bank, tn, ok


def emit(kind, what, tiles, cells, pal, sel, tsdesc, srcdesc):
    """one picture of the selected cells (cells = index_image(); sel = bool per cell) under pal {colour: BGR555}"""
    idx, bank, tn, ok = cells
    lut = np.zeros((256, 4), np.uint8); have = np.zeros(256, bool); have[0] = True
    for k, c in pal.items():
        lut[k] = rgba(c, k % 16); have[k] = True
    lut[::16] = 0                                        # index 0 of a bank is transparent: all four bytes zero, as the keys
    sel =sel & ok & np.all(have[idx], axis=(2, 3)) & np.any(idx > 0, axis=(2, 3))
    if not sel.any():
        return
    h, w = sel.shape; blocks = np.where(sel[..., None, None, None], lut[idx], 0).astype(np.uint8)
    img = blocks.transpose(0, 2, 1, 3, 4).reshape(h * 8, w * 8, 4)
    name = hashlib.sha1(img.tobytes() + bytes(str((img.shape[1], img.shape[0])), 'ascii')).hexdigest()[:16] + '.png'
    if name in done:                                     # the same picture from another room, frame or state
        return
    done.add(name); p = os.path.join(OUT, 'rooms-palanim', name)
    if not os.path.exists(p):
        Image.fromarray(img, 'RGBA').save(p)
    ys, xs = np.nonzero(sel); bl = blocks[ys, xs]
    multi = np.array([len(np.unique(b.reshape(-1, 4), axis=0)) >= 2 for b in bl])
    keys = iter(fnv_blocks(bl[multi]) if multi.any() else [])
    for y, x, m in zip(ys, xs, multi):
        t = bytes(tiles[32 * int(tn[y, x]):32 * int(tn[y, x]) + 32]); drawn.add(t)
        if m:
            layout.append((name, 8 * int(x), 8 * int(y), next(keys))); laid.add(t)
    index.append((kind, what, tsdesc, srcdesc, 'rooms-palanim/' + name))


rooms = {}
for room in range(0x9998 // 0x28):                       # gRoomProps: 983 x 0x28 (render_bound.py)
    e = RP + 0x28 * room
    pix, pal_i, map_i = u16(e + 0x14), u16(e + 0x16), u16(e + 0x18)
    if pal_i not in recs or pix >= 34 or map_i >= 287:
        continue
    rooms[room] = (pix, pal_i, map_i, u16(e + 0x1e))
for room, (pix, pal_i, map_i, bg_i) in sorted(rooms.items()):
    ra, rid, pal_p, anims = recs[pal_i]
    ts = u32(u32(FGI + 4 * pix)); te = u32(FGT + 4 * map_i)
    width, height, mp = u16(te), u16(te + 2), u32(te + 0x18)
    bge = u32(RTB + 4 * bg_i) if bg_i < 36 else 0; bgpal = u32(bge + 0x10) if bge else 0
    tiles, mdata = lz77(ts), lz77(mp)
    if not tiles or not mdata or len(mdata) < 2 * width * height:
        skipped.append((room, 'tileset or map does not decode')); continue
    # the load leaves every tile animation at frame 0 (code_080023A4.c:1202-1219, as render_fganim.py): the tileset as the game holds it,
    # then one tile state per animation frame (the others at frame 0), drawn over the cells naming the slots that frame writes
    fi = u32(FGI + 4 * pix); pool, tanims, ntan = u32(fi + 4), u32(fi + 8), u16(fi + 0xc)
    trecs = [tanims + 0x14 * k for k in range(ntan)] if ntan and isrom(tanims) else []
    def overlay(buf, a, fr):
        dst, csz, step, frames, nchunk = u32(a), u32(a + 4), u32(a + 8), u32(a + 0xc), u16(a + 0x12)
        src = pool + u32(frames + 8 * fr); slots = set()
        for j in range(nchunk):
            buf[dst + j * step:dst + j * step + csz] = rom[src + j * step - B:src + j * step - B + csz]
            slots.update(range((dst + j * step) // 32, (dst + j * step + csz + 31) // 32))
        return slots
    tbase = bytearray(tiles)
    for a in trecs:
        overlay(tbase, a, 0)
    ents = np.frombuffer(mdata[:2 * width * height], '<u2').reshape(height, width).astype(np.int64)
    states = [(bytes(tbase), None, 'tile animations at frame 0')]
    for k, a in enumerate(trecs):
        for fr in range(1, u16(a + 0x10)):
            buf = bytearray(tbase); sl = overlay(buf, a, fr); states.append((bytes(buf), sl, 'tile animation %d frame %d' % (k, fr)))
    layers = [('fg', 'map %d' % map_i, '%08x' % ts, [(t, index_image(t, ents), sl, d) for t, sl, d in states])]
    if any(first + len(fr_[0]) > 96 for _, first, fr_ in anims) and bge and bg_i != 32:
        bts, bw, bh, bmp = lz77(u32(bge + 8)), u16(bge), u16(bge + 2), u32(bge + 0x18)   # raw map (render_bound.py bgs)
        if bts and isrom(bmp):
            bents = np.array(struct.unpack_from('<%dH' % (bw * bh), rom, bmp - B), np.int64).reshape(bh, bw)
            layers.append(('tiled-bg', 'gRoomTiledBGs[%d]' % bg_i, '%08x' % u32(bge + 8), [(bts, index_image(bts, bents), None, 'tiled BG layer')]))
    base = {k: u16(pal_p + 2 * k) for k in range(96)}
    if isrom(bgpal):
        base.update({0x60 + k: u16(bgpal + 2 * k) for k in range(128)})
    animated = {first + c for _, first, fr_ in anims for c in range(len(fr_[0]))}
    for d, first, frames in anims:
        banks = sorted({(first + c) // 16 for c in range(len(frames[0]))})
        for lname, ldesc, tsdesc, lstates in layers:
            for t, cells, slots, tdesc in lstates:
                sel = np.isin(cells[1], banks)
                if slots is not None:
                    sel &= np.isin(cells[2], sorted(slots))
                if not sel.any():
                    continue
                for fi_, fc in enumerate(frames):
                    for brighten in (0, 1):
                        pal = {k: (b1(c) if brighten and k not in animated else c) for k, c in base.items()}
                        for c, v in enumerate(fc):
                            pal[first + c] = v
                        emit('room-palanim', 'gRoomProps[%d] %s %s banks %s, record %d (id %d) animation %08x frame %d%s; %s' % (
                             room, lname, ldesc, ','.join(map(str, banks)), pal_i, rid, d, fi_, ', brightened' if brighten else '', tdesc),
                             t, cells, pal, sel, tsdesc, 'record %08x: %08x:96@0;%08x:128@96, frame colours at %d' % (ra, pal_p, bgpal, first))

def draw_sheet(room, map_i, ts, tiles, pal, entries, what, srcdesc):
    entries = [x for x in entries]; nt = len(tiles) // 32; w16 = min(16, len(entries)); hh = (len(entries) + w16 - 1) // w16
    img = np.zeros((8 * hh, 8 * w16, 4), np.uint8); used = []
    for k, ent in enumerate(entries):
        tn, bank = ent & 0x3ff, ent >> 12
        if tn >= nt:
            continue
        t = tiles[32 * tn:32 * tn + 32]; px = np.array([(t[i // 2] >> ((i & 1) * 4)) & 15 for i in range(64)]).reshape(8, 8)
        if ent & 0x400: px = px[:, ::-1]
        if ent & 0x800: px = px[::-1, :]
        if any(16 * bank + v not in pal for v in set(np.unique(px).tolist()) - {0}):
            continue
        blk = np.zeros((8, 8, 4), np.uint8)
        for v in set(np.unique(px).tolist()) - {0}:
            blk[px == v] = rgba(pal[16 * bank + v], v)
        y, x = 8 * (k // w16), 8 * (k % w16); img[y:y + 8, x:x + 8] = blk; used.append((x, y, bytes(t)))
    if not used:
        return
    name = hashlib.sha1(img.tobytes() + bytes(str((img.shape[1], img.shape[0])), 'ascii')).hexdigest()[:16] + '.png'
    pth = os.path.join(OUT, 'rooms-palanim', name)
    if not os.path.exists(pth):
        Image.fromarray(img, 'RGBA').save(pth)
        for x, y, t in used:
            blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
            if len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                layout.append((name, x, y, fnv(blk.tobytes()))); laid.add(t)
            drawn.add(t)
    index.append(('room-palanim-observed', 'gRoomProps[%d] map %d, %s' % (room, map_i, what), '%08x' % ts, srcdesc, 'rooms-palanim/' + name))


for room, ents_obs in sorted(OBS.items()):
    if room not in rooms:
        skipped.append((room, 'observed entries for a room with no palette animation record')); continue
    pix, pal_i, map_i, _ = rooms[room]; ra, _, rpal, anims = recs[pal_i]; e = RP + 0x28 * room
    ts = u32(u32(FGI + 4 * pix)); bg_i = u16(e + 0x1e); bgpal = u32(u32(RTB + 4 * bg_i) + 0x10) if bg_i < 36 else 0
    tiles = lz77(ts); base = {k: u16(rpal + 2 * k) for k in range(96)}
    if isrom(bgpal):
        base.update({0x60 + k: u16(bgpal + 2 * k) for k in range(128)})
    animated = {a[1] + c for a in anims for c in range(len(a[2][0]))}
    src_d = 'record %08x: %08x:96@0;%08x:128@96; entries from %s' % (ra, rpal, bgpal, os.path.basename(sys.argv[4]))
    for bank in sorted({x >> 12 for x in ents_obs}):
        sel = [x for x in ents_obs if x >> 12 == bank]
        banim = [a for a in anims if bank in {(a[1] + c) // 16 for c in range(len(a[2][0]))}]
        variants = [(None, None)] if not banim else [(a, fi) for a in banim for fi in range(len(a[2]))]
        for a, fi in variants:
            for brighten in (0, 1):
                pal = {k: (b1(c) if brighten and k not in animated else c) for k, c in base.items()}
                if a is not None:
                    for c, v in enumerate(a[2][fi]):
                        pal[a[1] + c] = v
                draw_sheet(room, map_i, ts, tiles, pal, sel, 'observed entries bank %d%s%s' % (bank, '' if a is None else ', animation %08x frame %d' % (a[0], fi), ', brightened' if brighten else ''), src_d)
with open(os.path.join(OUT, 'rooms-palanim', 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for r in layout:
        f.write('%s\t%d\t%d\t%016x\n' % r)
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\titem\ttiles\tpalette\tfile\n')
    for r in index:
        f.write('\t'.join(r) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as f:
    f.write('# room\treason\n')
    for r in skipped:
        f.write('%d\t%s\n' % r)
for fn, s in (('drawn_tiles.txt', drawn), ('laid_tiles.txt', laid)):
    with open(os.path.join(OUT, fn), 'w') as f:
        for t in sorted(s):
            f.write(t.hex() + '\n')
print('%d records, %d animated rooms, %d pictures, %d LAYOUT rows, %d skipped' % (len(recs), len(rooms), len(index), len(layout), len(skipped)), file=sys.stderr)

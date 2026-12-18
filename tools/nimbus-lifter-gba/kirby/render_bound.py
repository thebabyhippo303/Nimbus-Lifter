#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: render the inventory's BOUND graphics to original images, straight from the ROM, for the pack builder (Marrow/OPUSB).

  render_bound.py ROM REFS/katam_labels.tsv OUTDIR

The Taiketsu form (static-decode/render_frames.py:1-11, 38-66, 119-121): index 0 transparent, BGR555 -> 8 bit as (c << 3) | (c >> 2),
PNGs named by content hash (sha1 of pixels + size, 16 hex), LAYOUT.tsv per set (name, x, y, tile_key = FNV-1a 64 over the 8x8 RGBA block
with transparent pixels zeroed; blocks of fewer than two colours are skipped), and an index TSV mapping every rendered item to its file.
Pictures are game data: OUTDIR must be outside the tree.

  sprites  every animation script is replayed in order (handler table 0x08d6081c): -1 loads the object's tiles (pool T + 32*idx), -2 loads
           colours into the object's 16-colour slot (P + 32*idx, u16 count at +8, u8 offset at +0xa), a frame entry draws frame record
           B[anim] + 12*id {first & 0x3fff, count, w, h, ox, oy} with its OAM pieces C[anim] + 6*k (attr0/1/2: y, shape, 8bpp; x, flips, size;
           tile). A frame is drawn only when its script has loaded tiles and every colour index it uses (index 0 aside) - BOUND rows only.
  bgs      gUnk_082D7850 (783 screen/UI BGs) and gRoomTiledBGs: tileset (LZ77) at the char base, palette at paletteOffset, raw map of
           width x height entries {tile, hflip, vflip, bank}; drawn when every tile exists and every used colour was loaded.
Not drawn (listed in skipped.tsv with the reason): 8bpp sprite loads, frames of scripts with no palette (CANDIDATES/unbound in objects.tsv),
frames whose colours the script never loads, BG entries whose maps reach tiles or colours they do not load, the room foreground layer
(metatile-built rooms: a later step), and the raw/stream tile sets with no bound palette.
"""
import collections, hashlib, os, struct, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oam_layout import piece_cells, piece_image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[3]
labels = {}
for line in open(sys.argv[2]):
    a, n = line.split(); labels[n] = int(a, 16)
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
s32 = lambda a: struct.unpack_from('<i', rom, a - B)[0]
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
SHAPE = {(0, 0): (1, 1), (0, 1): (2, 2), (0, 2): (4, 4), (0, 3): (8, 8), (1, 0): (2, 1), (1, 1): (4, 1), (1, 2): (4, 2), (1, 3): (8, 4),
         (2, 0): (1, 2), (2, 1): (1, 4), (2, 2): (2, 4), (2, 3): (4, 8)}      # (shape, size) -> tiles (w, h)


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


pend = []; drawn = set(); laid = set()   # laid: tiles some emitted LAYOUT row keys (laid_tiles.txt, Vellum gba #980)
piece_files = []
def tile4(data, off):
    pend.append(bytes(data[off:off + 32]))
    d = np.frombuffer(data[off:off + 32], np.uint8)
    return np.stack([d & 15, d >> 4], -1).reshape(8, 8)


def save(st, idx, pal, items, parts=None):
    name = _save(st, idx, pal, items, parts)
    if name is not None:
        drawn.update(pend)
        if parts is None:
            laid.update(pend)                                # a BG layer: one tile per 8x8 cell, every full block a row
    pend.clear()
    return name


def _save(st, idx, pal, items, parts=None):
    """idx: HxW colour indices (-1 = nothing drawn); pal: dict index -> RGBA. Returns the file name, or None if a used colour is missing.
    parts (OAM frames): [(X0, Y0, blk, raws)] per piece: LAYOUT rows then go only at the piece cells the image shows as that piece's own
    tile, and a piece with a hidden cell is also saved alone in pieces/ (oam_layout.py, Vellum gba #980)."""
    piece_files.clear()
    used = set(np.unique(idx).tolist()) - {-1, 0}
    if any(u not in pal for u in used):
        return None
    lut = np.zeros((max(256, int(idx.max()) + 1), 4), np.uint8)
    for k, v in pal.items():
        if k < len(lut):
            lut[k] = v
    def rgba_of(b):
        o = lut[np.clip(b, 0, len(lut) - 1)]; o[b <= 0] = 0
        return o
    img = rgba_of(idx)
    if parts is None:
        return _emit(st, img, None)
    cells, occluded, lt = piece_cells(img, parts, rgba_of); laid.update(lt)
    name = _emit(st, img, cells)
    for n in occluded:
        pimg, pc, lt = piece_image(parts[n][2], parts[n][3], rgba_of); laid.update(lt)
        piece_files.append('pieces/' + _emit('pieces', pimg, pc))
    return name


def _emit(st, img, cells):
    """save img once (content-hash name) with LAYOUT rows at cells, or at every full 8x8 block when cells is None"""
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, st); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        lay = layouts.setdefault(st, [])
        if cells is None:
            cells = [(x, y) for y in range(0, img.shape[0] - 7, 8) for x in range(0, img.shape[1] - 7, 8)]
        for x, y in cells:
            blk = img[y:y + 8, x:x + 8].copy()
            blk[blk[..., 3] == 0] = 0
            if blk.shape[:2] != (8, 8) or len({tuple(q) for q in blk.reshape(-1, 4)}) < 2:
                continue
            lay.append((name, x, y, identity(blk.tobytes())))
    return name


layouts = {}; index = []; skipped = []
# ---------------------------------------------------------------- sprites
HDR = 0x083b909c; A, Bt, C, P, T, S = (u32(HDR + 4 * i) for i in range(6)); N = (u32(Bt) - A) // 4
LEN = {-1: 3, -2: 3, -5: 2, -6: 3, -7: 2, -8: 3, -10: 4, -11: 2, -12: 2}
done = set(); nspr = 0
vstarts = sorted({u32(A + 4 * k) for k in range(N)})
for anim in range(N):
    va = u32(A + 4 * anim); x = va
    vend = next((q for q in vstarts if q > va), A)   # the array ends at the next animation's array (or the A table)
    while x < vend:
        v = u32(x)
        if not (0x083b90b4 <= v < A and v % 4 == 0):
            break
        x += 4
        c = v; load = None; pal = {}; palsrc = []
        for _ in range(4096):
            op = s32(c)
            if op >= 0:
                fid = u32(c + 4); c += 8
                if fid == 0xffffffff:
                    continue
                if load is None:
                    skipped.append(('sprite', anim, '%08x' % v, fid, 'no tile load before the frame')); continue
                if load[0] < 0:
                    skipped.append(('sprite', anim, '%08x' % v, fid, '8bpp load (not drawn yet)')); continue
                if not pal:
                    skipped.append(('sprite', anim, '%08x' % v, fid, 'no palette in this script (objects.tsv: candidates/unbound)')); continue
                pend.clear()
                key = (anim, fid, load, tuple(sorted(pal.items())))
                if key in done:
                    continue
                done.add(key)
                fr = u32(Bt + 4 * anim) + 12 * fid; first, cnt = u16(fr) & 0x3fff, u16(fr + 2)
                pieces = []
                for k in range(cnt):
                    pa = u32(C + 4 * anim) + 6 * (first + k); a0, a1, a2 = u16(pa), u16(pa + 2), u16(pa + 4)
                    w, h = SHAPE.get((a0 >> 14, a1 >> 14), (0, 0))
                    if not w:
                        continue
                    px, py = a1 & 0x1ff, a0 & 0xff
                    px -= 512 if px >= 256 else 0; py -= 256 if py >= 128 else 0
                    pieces.append((px, py, w, h, a1 & 0x1000, a1 & 0x2000, a2 & 0x3ff, a0 & 0x2000, a2 >> 12))
                if not pieces:
                    continue
                x0 = min(p[0] for p in pieces); y0 = min(p[1] for p in pieces)
                x1 = max(p[0] + 8 * p[2] for p in pieces); y1 = max(p[1] + 8 * p[3] for p in pieces)
                idx = np.full((y1 - y0, x1 - x0), -1, np.int16); bad = False; parts = []
                for px, py, w, h, hf, vf, t0, b8, pbank in pieces:
                    if b8:
                        bad = True; break
                    blk = np.zeros((8 * h, 8 * w), np.int16); raws = {}
                    for k in range(w * h):
                        t = t0 + k
                        if t >= load[1]:
                            bad = True; break
                        blk[(k // w) * 8:(k // w) * 8 + 8, (k % w) * 8:(k % w) * 8 + 8] = tile4(rom, T - B + 32 * (load[0] + t))
                        cx, cy = k % w, k // w                    # the cell this tile lands in after the flips
                        raws[(8 * (w - 1 - cx if hf else cx), 8 * (h - 1 - cy if vf else cy))] = pend[-1]
                    if bad:
                        break
                    if hf: blk = blk[:, ::-1]
                    if vf: blk = blk[::-1, :]
                    # the piece's bank is the sprite's palId plus its attr2 bank (sprite.c:1645): colours of a load at insertOffset 16+
                    # (sprite.c:886-894) are reached through attr2 bank 1+
                    blk = np.where(blk > 0, blk + 16 * pbank, 0); parts.append((px - x0, py - y0, blk, raws))
                    sub = idx[py - y0:py - y0 + 8 * h, px - x0:px - x0 + 8 * w]
                    # a lower OAM index is drawn on top: an earlier piece keeps its opaque pixels
                    idx[py - y0:py - y0 + 8 * h, px - x0:px - x0 + 8 * w] = np.where(sub > 0, sub, blk)
                if bad:
                    skipped.append(('sprite', anim, '%08x' % v, fid, 'piece uses 8bpp or tiles beyond the load')); continue
                name = save('sprites', idx, pal, None, parts)
                if name is None:
                    skipped.append(('sprite', anim, '%08x' % v, fid, 'uses a colour the script never loads')); continue
                what = ('anim %d script %08x frame %d' % (anim, v, fid), '%08x+%d' % (T + 32 * load[0], 32 * load[1]), ';'.join(palsrc))
                index.append(('sprite',) + what + ('sprites/' + name,)); nspr += 1
                for pf in dict.fromkeys(piece_files):
                    index.append(('piece',) + what + (pf,))
                continue
            if op in (-3, -4, -9) or op not in LEN:
                break
            if op == -1:
                load = (s32(c + 4), u32(c + 8) & (0x7ff if s32(c + 4) >= 0 else 0x3ff))   # 11-bit count for 4bpp (handler 0x08155370)
            elif op == -2:
                pi, n, off = u32(c + 4), u16(c + 8), rom[c + 10 - B]
                src = P + 32 * pi
                for k in range(n):
                    if off + k < 256:                   # an insertOffset of 16+ fills the next bank(s) (sprite.c:886-894)
                        pal[off + k] = rgba(u16(src + 2 * k), (off + k) % 16)
                palsrc.append('%08x:%d@%d' % (src, n, off))
            c += 4 * LEN[op]
# ---------------------------------------------------------------- BG tables
def lz77(at):
    if rom[at - B] != 0x10:
        return None
    n = rom[at + 1 - B] | rom[at + 2 - B] << 8 | rom[at + 3 - B] << 16; out = bytearray(); ip = at + 4 - B
    while len(out) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(out) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                for _ in range((b0 >> 4) + 3):
                    out.append(out[-d])
            else:
                out.append(rom[ip]); ip += 1
    return bytes(out)
nbg = 0
for table, count in (('gUnk_082D7850', 783), ('gRoomTiledBGs', 36)):
    t = labels[table]
    for i in range(count):
        pend.clear()
        e = u32(t + 4 * i)
        width, height = u16(e), u16(e + 2)
        ts, pal_p, poff, psz, mp = u32(e + 8), u32(e + 0x10), u16(e + 0x14), u16(e + 0x16), u32(e + 0x18)
        if not (B <= ts < B + len(rom)) or not (B <= mp < B + len(rom)) or not (B <= pal_p < B + len(rom)) or not width or not height:
            skipped.append(('bg', table, i, '', 'no tileset, map or palette in the entry')); continue
        tiles = lz77(ts)
        if not tiles:
            skipped.append(('bg', table, i, '', 'tileset not LZ77 (empty or palette-only entry)')); continue
        pal = {}
        for k in range(psz):
            if poff + k < 256:
                pal[poff + k] = rgba(u16(pal_p + 2 * k), (poff + k) % 16)
        if table == 'gRoomTiledBGs' and i == 32:
            # room 918's affine layer (code_080023A4.c:1757-1765; bg.c:74-79): one-byte map entries over 8bpp tiles, colours from the
            # full BG palette: room 918's area palette (96 colours at 0, palette_effects.c:986) + this entry's 128 at 96
            rp = labels['gRoomProps'] + 0x28 * 918
            ap = u32(u32(labels['gForegroundPalettes'] + 4 * u16(rp + 0x16)))
            full = {k: rgba(u16(ap + 2 * k), k) for k in range(96)}
            full.update({poff + k: rgba(u16(pal_p + 2 * k), poff + k) for k in range(psz) if poff + k < 256})   # 8bpp: only index 0 is transparent
            # the gameplay HUD's banks under it: 14 = sAbilityIconPalettes[ability] (hud.c:64, 1069-1071), 15 = sHudPalettes[colour]
            # (hud.c:71); drawn in the level-start state, KIRBY_ABILITY_NORMAL (constants/kirby.h:4, palette 083145a0) and colour 0
            full.update({0xE0 + k: rgba(u16(0x083145A0 + 2 * k), 0xE0 + k) for k in range(16)})
            full.update({0xF0 + k: rgba(u16(0x0834BB20 + 2 * k), 0xF0 + k) for k in range(16)})
            nt8 = len(tiles) // 64
            idx = np.full((height * 8, width * 8), -1, np.int16); bad = ''
            for ty in range(height):
                for tx in range(width):
                    tn = rom[mp - B + ty * width + tx]
                    if tn >= nt8:
                        bad = 'affine map reaches tile %d of %d' % (tn, nt8); break
                    pend.extend((bytes(tiles[64 * tn:64 * tn + 32]), bytes(tiles[64 * tn + 32:64 * tn + 64])))
                    blk = np.frombuffer(tiles[64 * tn:64 * tn + 64], np.uint8).reshape(8, 8).astype(np.int16)
                    idx[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8] = blk
                if bad:
                    break
            if bad:
                skipped.append(('bg', table, i, '', bad)); continue
            name = save('bgs', idx, full, None)
            if name is None:
                skipped.append(('bg', table, i, '', 'affine 8bpp map uses a colour neither palette loads')); continue
            index.append(('bg', '%s[%d] (affine 8bpp)' % (table, i), '%08x' % ts, '%08x:96@0;%08x:%d@%d;083145a0:16@224;0834bb20:16@240' % (ap, pal_p, psz, poff),
                          'bgs/' + name)); nbg += 1
            continue
        nt = len(tiles) // 32
        idx = np.full((height * 8, width * 8), -1, np.int16); bad = ''
        for ty in range(height):
            for tx in range(width):
                ent = u16(mp + 2 * (ty * width + tx)); tn, bank = ent & 0x3ff, ent >> 12
                if tn >= nt:
                    bad = 'map reaches tile %d of a %d-tile set (another load fills the rest)' % (tn, nt); break
                blk = tile4(tiles, 32 * tn).astype(np.int16)
                if ent & 0x400: blk = blk[:, ::-1]
                if ent & 0x800: blk = blk[::-1, :]
                idx[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8] = np.where(blk > 0, blk + 16 * bank, 0)
            if bad:
                break
        if bad:
            skipped.append(('bg', table, i, '', bad)); continue
        name = save('bgs', idx, pal, None)
        if name is None:
            skipped.append(('bg', table, i, '', 'map uses a colour the entry never loads')); continue
        index.append(('bg', '%s[%d]' % (table, i), '%08x' % ts, '%08x:%d@%d' % (pal_p, psz, poff), 'bgs/' + name)); nbg += 1
# ---------------------------------------------------------------- room foregrounds
# gRoomProps (983 x 0x28, include/data.h:430-453): pixelDataIdx +0x14 -> gForegroundInfo[i]->tileset (LZ77 to 0x06008000, level.c:108),
# paletteDataIdx +0x16 -> gForegroundPalettes[i]->palette (level.c:111, taken from BG palette bank 0), mapDataIdx +0x18 ->
# gForegroundTilemaps[i] (RoomTiledBG: width, height; tilemap LZ77, level.c:354). One render per distinct (map, tileset, palette).
import bisect
la = sorted(labels.values())
def extent(a):
    i = bisect.bisect_right(la, a); return (la[i] if i < len(la) else B + len(rom)) - a
RP = labels['gRoomProps']; FGI, FGP, FGT = labels['gForegroundInfo'], labels['gForegroundPalettes'], labels['gForegroundTilemaps']
tilecache = {}; nroom = 0; seen_rooms = set(); unused_rooms = 0; RTB = labels['gRoomTiledBGs']
for r in range(0x9998 // 0x28):
    pend.clear()
    e = RP + 0x28 * r
    pix, pal_i, map_i = u16(e + 0x14), u16(e + 0x16), u16(e + 0x18)
    if pix == 0xffff and pal_i == 0xffff and map_i == 0xffff:
        unused_rooms += 1; continue                       # an unused slot: every field 0xFFFF
    if pix >= 34 or pal_i >= 42 or map_i >= 287:
        skipped.append(('room', r, '', '', 'room indices outside the tables (pix %d pal %d map %d)' % (pix, pal_i, map_i))); continue
    ts = u32(u32(FGI + 4 * pix)); pal_p = u32(u32(FGP + 4 * pal_i)); te = u32(FGT + 4 * map_i)
    width, height, mp = u16(te), u16(te + 2), u32(te + 0x18)
    bg_i = u16(e + 0x1e); bgpal = u32(u32(RTB + 4 * bg_i) + 0x10) if bg_i < 36 else 0
    key = (ts, pal_p, mp, bgpal)
    if key in seen_rooms:
        continue
    seen_rooms.add(key)
    if ts not in tilecache:
        tilecache[ts] = lz77(ts)
    tiles = tilecache[ts]; mdata = lz77(mp)
    if not tiles or not mdata or not width or not height or len(mdata) < 2 * width * height:
        skipped.append(('room', r, '%08x' % mp, '', 'tileset or map does not decode to width x height')); continue
    # LoadLevelPaletteEffectSourcePalettes (palette_effects.c:986-990): the area palette 0xC0 bytes at colour 0, the room BG palette
    # 0x100 bytes at colour 0x60
    pal = {k: rgba(u16(pal_p + 2 * k), k % 16) for k in range(96)}
    if B <= bgpal < B + len(rom):
        pal.update({0x60 + k: rgba(u16(bgpal + 2 * k), k % 16) for k in range(128)})
    npal = 96
    nt = len(tiles) // 32
    idx = np.full((height * 8, width * 8), -1, np.int16); bad = ''
    ents = np.frombuffer(mdata[:2 * width * height], '<u2').reshape(height, width)
    for ty in range(height):
        for tx in range(width):
            ent = int(ents[ty, tx]); tn, bank = ent & 0x3ff, ent >> 12
            if tn >= nt:
                bad = 'map reaches tile %d of the %d-tile area set' % (tn, nt); break
            blk = tile4(tiles, 32 * tn).astype(np.int16)
            if ent & 0x400: blk = blk[:, ::-1]
            if ent & 0x800: blk = blk[::-1, :]
            idx[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8] = np.where(blk > 0, blk + 16 * bank, 0)
        if bad:
            break
    if bad:
        skipped.append(('room', r, '%08x' % mp, '', bad)); continue
    room_tiles = list(pend)                                # save() clears pend; the bank-15 retry below needs the room's tiles again
    name = save('rooms', idx, pal, None)
    hud15 = ''
    if name is None and (idx >= 0xF0).any():
        # bank 15 holds the HUD palette the game loads by the local Kirby's colour (sHudPalettes[color] at 0xF0, hud.c:66-72; table
        # at 0834bb20): draw the room with colour 0, and its bank-15 tiles under each of the other 17 colours as one sheet per colour
        HUDPAL = 0x0834BB20
        pal0 = dict(pal); pal0.update({0xF0 + k: rgba(u16(HUDPAL + 2 * k), k) for k in range(16)})
        pend[:] = room_tiles
        name = save('rooms', idx, pal0, None); hud15 = ';%08x:16@240 (sHudPalettes[0])' % HUDPAL
        if name is not None:
            cells = set()
            for ty in range(height):
                for tx in range(width):
                    ent = int(ents[ty, tx])
                    if ent >> 12 == 15:
                        cells.add(ent & 0xfff)
            cl = sorted(cells); w16 = min(16, len(cl)); h16 = (len(cl) + w16 - 1) // w16
            for col in range(1, 18):
                pend.clear()
                sidx = np.full((8 * h16, 8 * w16), -1, np.int16)
                for k, ent in enumerate(cl):
                    blk = tile4(tiles, 32 * (ent & 0x3ff)).astype(np.int16)
                    if ent & 0x400: blk = blk[:, ::-1]
                    if ent & 0x800: blk = blk[::-1, :]
                    sidx[8 * (k // w16):8 * (k // w16) + 8, 8 * (k % w16):8 * (k % w16) + 8] = np.where(blk > 0, blk + 0xF0, 0)
                cp = {0xF0 + k: rgba(u16(HUDPAL + 32 * col + 2 * k), k) for k in range(16)}
                sn = save('rooms-hud15', sidx, cp, None)
                if sn:
                    index.append(('room-hud15', 'gRoomProps[%d] map %d bank-15 tiles, colour %d' % (r, map_i, col), '%08x' % ts,
                                  '%08x:16@240 (sHudPalettes[%d])' % (HUDPAL + 32 * col, col), 'rooms-hud15/' + sn))
    if name is None:
        why = 'map uses a colour the area palette does not hold'
        skipped.append(('room', r, '%08x' % mp, '', why)); continue
    index.append(('room', 'gRoomProps[%d] map %d' % (r, map_i), '%08x' % ts, '%08x:96@0;%08x:128@96' % (pal_p, bgpal) + hud15, 'rooms/' + name)); nroom += 1
print('room foregrounds drawn', nroom, 'unused room slots', unused_rooms)
# ---------------------------------------------------------------- outputs
for st, items in layouts.items():
    with open(os.path.join(OUT, st, 'LAYOUT.tsv'), 'w') as f:
        f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
        for name, x, y, key in items:
            f.write('%s\t%d\t%d\t%016x\n' % (name, x, y, key))
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as f:      # source bytes of every tile drawn into an emitted image
    for t in sorted(drawn):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'laid_tiles.txt'), 'w') as f:       # tiles some emitted LAYOUT row keys (Vellum gba #980)
    for t in sorted(laid):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\titem\ttiles (ROM)\tpalette (ROM:colours@offset)\tfile\n')
    for r in index:
        f.write('\t'.join(map(str, r)) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as f:
    f.write('# kind\towner\tscript/entry\tframe\treason (not drawn: not bound, or a later step)\n')
    for r in skipped:
        f.write('\t'.join(map(str, r)) + '\n')
files = {st: len({n for n, *_ in items}) for st, items in layouts.items()}
print('sprite frames drawn', nspr, 'bg entries drawn', nbg, 'files', files, 'skipped', len(skipped),
      dict(collections.Counter(r[-1].split(' (')[0] for r in skipped).most_common(8)))

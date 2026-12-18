#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01: render the inventory's BOUND sprite frames to original images, straight from the ROM (Marrow/OPUSB). Taiketsu form as
render_bound.py (index 0 transparent, (c << 3) | (c >> 2), content-hash PNGs, LAYOUT.tsv with FNV RGBA tile keys, index.tsv, skipped.tsv).

  render_a7k.py ROM knidl_objs.json gfx/objects.tsv OUTDIR [KNIDL/src/data/frame_tables.c]

Frames drawn here are the self-contained TaskGfx records {oamTemplate, palette, tiles} and the tagged ones {oam|1, palette, tiles,
nextBankPalette, upperTiles} (census_sprites.py:12-34), each read from the ROM:
  tiles      TaskLoadFrameTiles / PlayerLoadFrameTilesAndPalette (task_frame_tiles.c:82-107, player_helpers.c:479-541): the stream's
             chunks {u16 size; data} go to base + 0x400*k by RequestCopy mode 3, which writes 0x200-byte rows every 0x400 bytes
             (main_copy_queue.c:144-170); upper tiles go to base + 0x800 the same way. The game uses 2D OBJ mapping (no DISPCNT bit 6
             is ever set), so VRAM is modelled as rows of 32 tiles and a piece's cell (cx, cy) is tile attr2 + 32*cy + cx.
  palette    {u16 byteCount; colours} from the task's bank on (64 bytes fill it and the next); nextBankPalette into bank + 1 (a NULL one keeps the previous bank: such
             pieces are not drawn).
  template   BuildOam (main_build_oam.c:55-100): 8-byte entries {attr0, attr1, attr1_flipped, attr2} up to attr0 bit 12; y = attr0 bits
             0-7, x = attr1 bits 0-8 (signed), shape/size, flips from attr1, tile = attr2 bits 0-9, palette bank = attr2 bits 12-15
             relative to the task's bank (0 = palette, 1 = nextBankPalette).
OAM templates that draw from a preloaded sheet (enemy and boss frame tables over a GfxHeader sheet) are a later step and listed.
"""
import collections, hashlib, json, os, struct, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oam_layout import piece_cells, piece_image, raws_of

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); N = len(rom); objs = json.load(open(sys.argv[2])); OUT = sys.argv[4]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + N
kinds = {}
for line in open(sys.argv[3]):
    if not line.startswith('#'):
        f = line.split('\t'); kinds[int(f[0], 16)] = (f[2], int(f[1]))
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
SHAPE = {(0, 0): (1, 1), (0, 1): (2, 2), (0, 2): (4, 4), (0, 3): (8, 8), (1, 0): (2, 1), (1, 1): (4, 1), (1, 2): (4, 2), (1, 3): (8, 4),
         (2, 0): (1, 2), (2, 1): (1, 4), (2, 2): (2, 4), (2, 3): (4, 8)}


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i % 16 == 0 else 255)


def vram_write(vram, stream, dst):
    """mode-3 upload of a tile stream: chunk k at dst + 0x400*k, each chunk in 0x200-byte rows every 0x400 bytes"""
    p = stream; k = 0
    while u16(p) != 0xFFFF:
        n = u16(p); d = dst + 0x400 * k; src = p + 2; done = 0
        while done < n:
            m = min(0x200, n - done)
            vram[d:d + m] = rom[src + done - B:src + done + m - B]; done += m; d += 0x400
        p += 2 + n; k += 1
        if k > 64:
            return False
    return True


def oam_entries(a):
    out = []
    for _ in range(128):
        a0, a1, a1f, a2 = u16(a), u16(a + 2), u16(a + 4), u16(a + 6)
        out.append((a0, a1, a2)); a += 8
        if a0 & 0x1000:
            return out
    return None


layouts = collections.defaultdict(list); index = []; skipped = []; done = {}
pend = []; drawn = set(); laid = set()   # laid: the tiles some emitted LAYOUT row keys (laid_tiles.txt)     # source bytes of the tiles the current item reads; committed when its image is emitted (gba #832)
piece_files = []             # standalone images of occluded pieces saved for the current item ('pieces/<name>')
def save(st, idx, pal, parts=None):
    name = _save(st, idx, pal, parts)
    if name is not None:
        drawn.update(pend)
    pend.clear()
    return name


def _lut(pal):
    lut = np.zeros((256, 4), np.uint8)
    for k, v in pal.items():
        lut[k] = v
    return lut


def _save(st, idx, pal, parts=None):
    """parts (OAM frames): [(X0, Y0, blk)] per piece; LAYOUT rows then go only at the piece cells the image shows as that piece's own
    tile, and every piece with a hidden cell is also saved alone (oam_layout.py, Vellum gba #980). Without parts (BG layers, 8-aligned)
    every full 8x8 block is a row."""
    piece_files.clear()
    used = set(np.unique(idx).tolist()) - {-1}
    used = {u for u in used if u % 16}
    if any(u not in pal for u in used):
        return None
    lut = _lut(pal)
    def rgba_of(b):
        o = lut[np.clip(b, 0, 255)]; o[(b <= 0) | (b % 16 == 0)] = 0
        return o
    img = rgba_of(idx)
    if parts is None:
        laid.update(pend)                                    # a BG layer: one tile per 8x8 cell, every full block a row
        return _emit(st, img, None)
    cells, occluded, lt = piece_cells(img, parts, rgba_of); laid.update(lt)
    name = _emit(st, img, cells)
    for n in occluded:
        pimg, pc, lt = piece_image(parts[n][2], parts[n][3], rgba_of); laid.update(lt)
        piece_files.append('pieces/' + _emit('pieces', pimg, pc))
    return name


def _emit(st, img, cells):
    """save img (content-hash name) once with its LAYOUT rows: at cells, or at every full 8x8 block when cells is None"""
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, st); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        if cells is None:
            cells = [(x, y) for y in range(0, img.shape[0] - 7, 8) for x in range(0, img.shape[1] - 7, 8)]
        for x, y in cells:
            blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
            if blk.shape[:2] == (8, 8) and len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                layouts[st].append((name, x, y, identity(blk.tobytes())))
    return name


# Carried palettes (optional 5th argument: knidl src/data/frame_tables.c). A NULL palette / nextBankPalette skips the load, so the bank
# keeps the one the task loaded last (player_helpers.c:497-517, task_frame_tiles.c): a task plays the records of its frame table
# (frameTable[frame], player_helpers.c:497). When every frame table holding a record loads one and only one distinct palette into that
# bank, that palette is the bank's content and the record is drawn with it (marked in index.tsv); otherwise it stays skipped.
# Banks 14-15 in gameplay (same argument): LoadGfxSet(0) (mode_hub_stage_init.c:153/214/243, cutscene_main.c:32) loads gfx set 0's
# palette 080D0788 (TransferNode 087309c8, 64 B -> OBJ banks 14-15), and no record of the tables below loads into them. Their tasks run
# on a task bank t of 2i (player i: tileWord (i << 13) | (i << 7), task.h:161-167), 14 (water shot: parent | 0xE006,
# player_object_laser_beam.c:51) or 0 (Fountain Kirby: tileWord 0x800, cutscene_fountain_kirby_king_dedede.c:24), and BuildOam adds t
# to a piece's bank only when the sum does not wrap (main_build_oam.c:85-88): a piece of bank 14 or 15 stays in bank 14 or 15. Such
# pieces of these tables' records draw with 080D0788 (marked in index.tsv).
COMMON_TABLES = ('gPlayerFrames', 'gPlayerObjectWaterShotFrames', 'gCutsceneFountainKirbyFrames'); COMMON = set()
# Fixed palettes per player frame index (same argument). After the frame's own loads, sub_0803db74 (player_helpers.c:735-797; called
# after PlayerLoadFrameTilesAndPalette, :585 and :864) queues, for player 0 in the main game (gMetaKnightmareMode 0, gCreditsDemoSet 0):
# frames 655-873 and 4369-4392: 32 bytes of gUnk_081BC050 into bank + 1; frames 874-882: gUnk_081BE6BC[0..31] into the bank;
# frames 3821-3949 and 4525-4530: gUnk_080DCA28[0..31] into the bank (the unk37 2/3 states blend colours and are not drawn here).
# A record played at such an index is drawn once more with that load (marked in index.tsv); its plain image is kept only when it is
# also played at an index outside these ranges.
PLAYER_AT = collections.defaultdict(set)
PLAYER_FIXED = (((655, 873), 1, 0x081BC050), ((4369, 4392), 1, 0x081BC050), ((874, 882), 0, 0x081BE6BC), ((3821, 3949), 0, 0x080DCA28),
                ((4525, 4530), 0, 0x080DCA28))
CARRY = {0: {}, 1: {}}
if len(sys.argv) > 5:
    import re as _re
    _src = open(sys.argv[5]).read()
    _cnt = {m.group(1): len([x for x in m.group(2).split(',') if x.strip()]) for m in _re.finditer(r'u32 (\w+)\[\] FRAME_TABLE = \{(.*?)\};', _src, _re.S)}
    _tables = []
    for m in _re.finditer(r'/\*(?:(?!\*/).)*?\*/\s*u32 (\w+)\[\] FRAME_TABLE', _src, _re.S):
        c_ = _re.sub(r'\s*\n\s*\*\s*', ' ', m.group(0))
        e_ = _re.search(r'pointer_tables 0x([0-9A-Fa-f]{8})', c_) or _re.match(r'gUnk_([0-9A-Fa-f]{8})$', m.group(1))
        if e_:
            _tables.append((int(e_.group(1), 16), _cnt[m.group(1)], m.group(1)))
    _of = collections.defaultdict(list); _loads = []
    for ta, tn, tname in _tables:
        recs = [u32(ta + 4 * k) for k in range(tn)]
        recs = [x for x in recs if isrom(x)]
        if tname in COMMON_TABLES:
            COMMON.update(recs)
        if tname == 'gPlayerFrames':
            for k in range(tn):
                PLAYER_AT[u32(ta + 4 * k)].add(k)
        l0 = {u32(x + 4) for x in recs if isrom(u32(x + 4)) and kinds.get(u32(x + 4), ('',))[0] in ('palette-block', 'palette')}
        l1 = {u32(x + 12) for x in recs if u32(x) & 1 and isrom(u32(x + 12))}
        _loads.append((l0, l1))
        for x in recs:
            _of[x].append(len(_loads) - 1)
    for x, ts in _of.items():
        for bank in (0, 1):
            u = set().union(*(_loads[t][bank] for t in ts))
            if len(u) == 1:
                CARRY[bank][x] = u.pop()
n_drawn = 0
for o in objs:
    if not o['addr'] or not o['words'] or o['size'] < 12:
        continue
    a = o['addr']
    for r in range(a, a + o['size'] - 11, 4):
        w0, w1, w2 = u32(r), u32(r + 4), u32(r + 8)
        oam = w0 & ~1
        if not (isrom(oam) and kinds.get(oam, ('',))[0] == 'oam-stream' and isrom(w2) and kinds.get(w2, ('',))[0] == 'tile-stream'):
            continue
        tagged = bool(w0 & 1) and r + 20 <= a + o['size']
        pal2, upper = (u32(r + 12), u32(r + 16)) if tagged else (0, 0)
        key = (oam, w1, w2, pal2, upper)
        if key in done:
            continue
        done[key] = r
        ents = oam_entries(oam)
        if not ents:
            skipped.append(('frame', '%08x' % r, 'OAM template does not end')); continue
        carried = ''
        if not isrom(w1) or kinds.get(w1, ('',))[0] not in ('palette-block', 'palette'):
            if r in COMMON and r not in CARRY[0]:
                w1 = 0
            elif r not in CARRY[0]:
                skipped.append(('frame', '%08x' % r, 'record has no palette (bank keeps an earlier palette): not bound')); continue
            else:
                w1 = CARRY[0][r]; carried += ' bank 0 carried %08x (the only palette its frame tables load there)' % w1
        if not isrom(pal2) and r in CARRY[1]:
            pal2 = CARRY[1][r]; carried += ' bank 1 carried %08x (the only palette its frame tables load there)' % pal2
        pal = {}
        for bank, pp in ((0, w1), (1, pal2)):       # a counted block fills byteCount/2 colours from its bank on: a 64-byte palette
            if isrom(pp):                            # is the bank and the next (RequestCopy(2, palette + 1, bank, *palette),
                n = u16(pp)                          # player_helpers.c:534-536); nextBankPalette, queued later, overwrites bank + 1
                for k in range(min(256 - 16 * bank, n // 2)):
                    pal[16 * bank + k] = rgba(u16(pp + 2 + 2 * k), k % 16)
        if r in COMMON and any((p >> 12) >= 14 and 16 * (p >> 12) + 1 not in pal for _, _, p in ents):
            for k in range(32):
                pal.setdefault(224 + k, rgba(u16(0x080D0788 + 2 * k), k % 16))
            carried += ' banks 14-15 gameplay 080d0788'
        vram = bytearray(0x8000)
        if not vram_write(vram, w2, 0) or (isrom(upper) and not vram_write(vram, upper, 0x800)):
            skipped.append(('frame', '%08x' % r, 'tile stream does not end')); continue
        pieces = []
        for a0, a1, a2 in ents:
            w, h = SHAPE.get((a0 >> 14, a1 >> 14), (0, 0))
            if not w or a0 & 0x2000 or a0 & 0x100 or (a0 & 0x300) == 0x200:   # 8bpp, affine or hidden entries are not drawn here
                continue
            x, y = a1 & 0x1ff, a0 & 0xff
            x -= 512 if x >= 256 else 0; y -= 256 if y >= 128 else 0
            pieces.append((x, y, w, h, a1 & 0x1000, a1 & 0x2000, a2 & 0x3ff, (a2 >> 12) & 15))
        if not pieces:
            skipped.append(('frame', '%08x' % r, 'no drawable pieces (8bpp, hidden or affine entries)')); continue
        x0 = min(p[0] for p in pieces); y0 = min(p[1] for p in pieces)
        x1 = max(p[0] + 8 * p[2] for p in pieces); y1 = max(p[1] + 8 * p[3] for p in pieces)
        idx = np.full((y1 - y0, x1 - x0), -1, np.int16); pend.clear(); parts = []
        for px, py, w, h, hf, vf, t0, bank in pieces:
            blk = np.zeros((8 * h, 8 * w), np.int16); tg = [[None] * w for _ in range(h)]
            for cy in range(h):
                for cx in range(w):
                    t = t0 + 32 * cy + cx; pend.append(bytes(vram[32 * t:32 * t + 32])); tg[cy][cx] = bytes(vram[32 * t:32 * t + 32])
                    d = np.frombuffer(bytes(vram[32 * t:32 * t + 32]), np.uint8)
                    blk[8 * cy:8 * cy + 8, 8 * cx:8 * cx + 8] = np.stack([d & 15, d >> 4], -1).reshape(8, 8)
            if hf: blk = blk[:, ::-1]
            if vf: blk = blk[::-1, :]
            blkc = np.where(blk > 0, blk + 16 * bank, 0); parts.append((px - x0, py - y0, blkc, raws_of(tg, w, h, hf, vf)))
            sub = idx[py - y0:py - y0 + 8 * h, px - x0:px - x0 + 8 * w]
            opaque = (sub > 0) & (sub % 16 != 0)            # an earlier (lower OAM index) piece is drawn on top
            idx[py - y0:py - y0 + 8 * h, px - x0:px - x0 + 8 * w] = np.where(opaque, sub, np.where(blkc > 0, blkc, np.maximum(sub, 0)))
        variants = []
        ks = PLAYER_AT.get(r, set())
        fixed = {(bank, src) for (lo, hi), bank, src in PLAYER_FIXED if any(lo <= k <= hi for k in ks)}
        if not ks or any(not any(lo <= k <= hi for (lo, hi), _, _ in PLAYER_FIXED) for k in ks):
            variants.append((pal, carried))
        for bank, src in sorted(fixed):
            pv = dict(pal)
            for k in range(16):
                pv[16 * bank + k] = rgba(u16(src + 2 * k), k)
            variants.append((pv, carried + ' bank +%d %08x by sub_0803db74 (frames %s)' % (bank, src, ','.join(
                '%d-%d' % (lo, hi) for (lo, hi), b, sr in PLAYER_FIXED if (b, sr) == (bank, src) and any(lo <= k <= hi for k in ks)))))
        tiles_read = list(pend)
        for pv, note in variants:
            pend[:] = tiles_read
            name = save('sprites', idx, pv, parts)
            if name is None:
                skipped.append(('frame', '%08x' % r, 'a piece uses a colour its palettes do not hold (e.g. nextBankPalette NULL)')); continue
            row = ('%08x' % r, '%08x' % w2 + (';%08x' % upper if isrom(upper) else ''), '%08x' % w1 + (';%08x' % pal2 if isrom(pal2) else '')
                   + (' (%s)' % note.strip() if note else ''), '%08x' % oam)
            index.append(('frame',) + row + ('sprites/' + name,)); n_drawn += 1
            for pf in dict.fromkeys(piece_files):
                index.append(('piece',) + row + (pf,))
# ---------------------------------------------------------------- rooms (room_camera_init.c:300-306, camera_draw_bg_map.c:354-395)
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
                    return None             # a back-reference before the start: not an LZ77 stream (e.g. a raw BgMap)
                for _ in range((b0 >> 4) + 3):
                    out.append(out[-d])
            else:
                out.append(rom[ip]); ip += 1
    return bytes(out[:n])
def draw_map(ents, w, h, tiles, banks_ok, past_ok=0):
    """past_ok: up to this many cells may name a tile past the set (VRAM after the set holds no tile data of this layer); they are
    left empty and counted in draw_map.past"""
    nt = len(tiles) // 32; pend.clear(); draw_map.past = 0
    past = sum(1 for ty in range(h) for tx in range(w) if (ents[ty * w + tx] & 0x3ff) >= nt)
    if past and past > past_ok:
        e = next(ents[ty * w + tx] for ty in range(h) for tx in range(w) if (ents[ty * w + tx] & 0x3ff) >= nt)
        return None, 'map reaches tile %d of a %d-tile set (another load fills the rest)' % (e & 0x3ff, nt)
    draw_map.past = past
    idx = np.full((h * 8, w * 8), -1, np.int16)
    for ty in range(h):
        for tx in range(w):
            e = ents[ty * w + tx]; tn, bank = e & 0x3ff, e >> 12
            if tn >= nt:
                continue
            pend.append(bytes(tiles[32 * tn:32 * tn + 32])); d = np.frombuffer(tiles[32 * tn:32 * tn + 32], np.uint8)
            blk = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
            if e & 0x400: blk = blk[:, ::-1]
            if e & 0x800: blk = blk[::-1, :]
            idx[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8] = np.where(blk > 0, blk + 16 * bank, 0)
    return idx, ''
rooms = set()
for a in range(0x087E1D58, 0x087E1D58 + 72 * 4, 4):
    lst = u32(a)
    if not isrom(lst):
        continue
    j = 0
    while isrom(u32(lst + 4 * j)):
        rooms.add(u32(lst + 4 * j)); j += 1
n_rooms = 0; seen_layers = set(); cache = {}
def dec(a):
    if a not in cache:
        cache[a] = lz77(a)
    return cache[a]
for r in sorted(rooms):
    comp, w, h = rom[r + 5 - B], u16(r + 0x14), u16(r + 0x16)
    # main layer: bg2Tiles at BG 0x4000, bg2Palette {u16 bytes; colours} at bank 2 (gBgPaletteBank2), metatile map cells {u16 metatile, ..}
    p2, t2, mt, mm = u32(r + 0x18), u32(r + 0x1C), u32(r + 0x20), u32(r + 0x08)
    key = ('main', t2, p2, mt, mm)
    if key not in seen_layers and isrom(t2) and isrom(p2) and isrom(mt) and isrom(mm):
        seen_layers.add(key)
        tiles, defs = dec(t2), dec(mt)
        cells = dec(mm) if comp else rom[mm - B:mm - B + 4 * w * h]
        if not tiles or not defs or not cells or len(cells) < 4 * w * h:
            skipped.append(('room-main', '%08x' % r, 'tiles, metatile defs or map do not decode'))
        else:
            dv = np.frombuffer(defs[:len(defs) // 2 * 2], '<u2'); ents = []
            ok = True
            for ty in range(2 * h):
                for tx in range(2 * w):
                    c = 4 * ((ty // 2) * w + tx // 2); m = cells[c] | cells[c + 1] << 8; q = 4 * m + (tx & 1) + 2 * (ty & 1)
                    if q >= len(dv):
                        ok = False; break
                    ents.append(int(dv[q]))
                if not ok:
                    break
            if not ok:
                skipped.append(('room-main', '%08x' % r, 'a cell names a metatile beyond the definitions'))
            else:
                pal = {32 + k: rgba(u16(p2 + 2 + 2 * k), k) for k in range(min(224, u16(p2) // 2))}
                idx, why = draw_map(ents, 2 * w, 2 * h, tiles, None)
                name = save('rooms', idx, pal) if idx is not None else None
                if name:
                    index.append(('room-main', '%08x' % r, '%08x' % t2, '%08x:%d@32' % (p2 + 2, u16(p2)), 'defs %08x map %08x' % (mt, mm), 'rooms/' + name)); n_rooms += 1
                else:
                    skipped.append(('room-main', '%08x' % r, why or 'map uses a colour bg2Palette (bank 2 on) does not hold'))
    # back layer: bg3Tiles at BG 0x8000, bg3Palette at the top of BG palette RAM (gObjPalette - n), BgMap {size, w, h, flag} + LZ77 at +8 or raw at +6
    p3, t3, bm = u32(r + 0x28), u32(r + 0x2C), u32(r + 0x30)
    key = ('bg3', t3, p3, bm)
    if key not in seen_layers and isrom(t3) and isrom(p3) and isrom(bm):
        seen_layers.add(key)
        size, mw, mh = u16(bm), u16(bm + 2), u16(bm + 4)
        mdat = lz77(bm + 8); screen = bool(mdat and len(mdat) == size)
        if not screen:
            mdat = rom[bm + 6 - B:bm + 6 + 2 * mw * mh - B] if size == 2 * mw * mh else None
        tiles = dec(t3)
        if not mdat or not tiles or not mw or not mh:
            skipped.append(('room-bg3', '%08x' % r, 'tiles or BgMap do not decode'))
        else:
            v = np.frombuffer(mdat[:len(mdat) // 2 * 2], '<u2')
            if screen:
                # LoadBg3Map puts the LZ77 BgMap in VRAM as a 64-wide text screen: two 32x32 screen blocks, entry (x, y) at
                # (x // 32) * 1024 + 32 * y + x % 32; width x height is the part the room shows
                mw, mh = min(mw, 64), min(mh, len(v) // 64)
                ents = [int(v[(x // 32) * 1024 + 32 * y + x % 32]) for y in range(mh) for x in range(mw)]
            else:
                ents = [int(e) for e in v[:mw * mh]]      # DrawBg3Tile: raw row-major map at +6 (camera_draw_bg_map.c:375)
            n = u16(p3) // 2
            pal = {256 - n + k: rgba(u16(p3 + 2 + 2 * k), 256 - n + k) for k in range(n)}
            idx, why = draw_map(ents, mw, mh, tiles, None, 16)    # a few cells past the set (3 rooms: 5, 10, 2 cells) are left empty
            name = save('rooms', idx, pal) if idx is not None else None
            if name:
                index.append(('room-bg3', '%08x' % r, '%08x' % t3, '%08x:%d@%d' % (p3 + 2, u16(p3), 256 - n),
                              'bgmap %08x' % bm + (' (%d cells past the set left empty)' % draw_map.past if draw_map.past else ''),
                              'rooms/' + name)); n_rooms += 1
            else:
                skipped.append(('room-bg3', '%08x' % r, why or 'map uses a colour bg3Palette (top of BG palette) does not hold'))
print('room layers drawn', n_rooms)
# ---------------------------------------------------------------- pictures (mode_gfx_loaders.c:104-121)
n_pic = 0
def picture(kind, i, palp, ncol, palat, tl, mp):
    global n_pic
    tiles, md = dec(tl), dec(mp)
    if not tiles or not md:
        skipped.append((kind, '%d' % i, 'tiles or map do not decode')); return
    v = np.frombuffer(md[:len(md) // 2 * 2], '<u2'); h = len(v) // 32       # a 32-wide text screen
    pal = {palat + k: rgba(u16(palp + 2 * k), palat + k) for k in range(ncol)}
    idx, why = draw_map([int(e) for e in v[:32 * h]], 32, h, tiles, None)
    name = save('pictures', idx, pal) if idx is not None else None
    if name:
        index.append((kind, '%d' % i, '%08x' % tl, '%08x:%d@%d' % (palp, 2 * ncol, palat), 'map %08x' % mp, 'pictures/' + name)); n_pic += 1
    else:
        skipped.append((kind, '%d' % i, why or 'map uses a colour the picture palette does not hold'))
for i in range(8):     # CutsceneLoadBgGraphics: palette 64 B at colour 0, tiles at BG 0x0000, map at 0x1000 (row 7: a second map, gUnk_085CCB58)
    row = 0x087319C8 + 12 * i
    picture('cutscene-picture', i, u32(row), 32, 0, u32(row + 4), u32(row + 8))
row = 0x087319C8 + 12 * 7     # row 7's second map gUnk_085CCB58 at 0x1800 over the same tiles and palette (mode_gfx_loaders.c:111-112)
picture('cutscene-picture-7-map2', 7, u32(row), 32, 0, u32(row + 4), 0x085CCB58)
for i in range(8):     # ExtraModeTitleLoadPicture: palette sizes[i]*32 B at bank 8, tiles at BG 0x8000, map at 0x3000
    row = 0x08731A28 + 12 * i
    picture('extra-mode-picture', i, u32(row), 16 * rom[0x08731A88 + i - B], 128, u32(row + 4), u32(row + 8))
print('pictures drawn', n_pic)
for st, items in layouts.items():
    with open(os.path.join(OUT, st, 'LAYOUT.tsv'), 'w') as f:
        f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
        for name, x, y, key in items:
            f.write('%s\t%d\t%d\t%016x\n' % (name, x, y, key))
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as f:      # source bytes of every tile drawn into an emitted image
    for t in sorted(drawn):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'laid_tiles.txt'), 'w') as f:      # tiles some emitted LAYOUT row keys (Vellum gba #980)
    for t in sorted(laid):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\trecord\ttiles (stream[;upper])\tpalette[;nextBank]\toam template\tfile\n')
    for r in index:
        f.write('\t'.join(r) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as f:
    f.write('# kind\trecord\treason\n')
    for r in skipped:
        f.write('\t'.join(r) + '\n')
print('frames drawn', n_drawn, 'files', len({r[-1] for r in index}), 'skipped', len(skipped),
      dict(collections.Counter(r[2].split(' (')[0] for r in skipped)))

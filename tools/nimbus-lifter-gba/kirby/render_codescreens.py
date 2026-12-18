#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: render the BG screens that code assembles from fixed symbols (not gUnk_082D7850 entries), as the source loads them (Marrow/OPUSB).

  render_codescreens.py ROM OUTDIR

Each screen is VRAM and palette RAM built exactly as its loader does; a map is drawn when every tile it names was loaded and every
colour it uses was loaded (else skipped.tsv). Static symbols are located by their neighbours and checked against the source's bytes.
  corrupted save   init.c:80-90: BG0 char 0 / screen 4 (= VRAM + 0x2000); palette gUnk_082D848C (5 colours at 0, init.c:61; ROM 082d848c);
                   tileset 082d8498 LZ77 at VRAM 0, then 082d8768 LZ77 at VRAM + 0x2000 = the BG0 screen: it is the tilemap (32 x 20).
  world map dots   pause_world_map.c:1061-1077, 1118, 1176: BG2 char 0 / screen 24, 4bpp; sWorldMapDotsPalette 32 colours at 0 (08359e84),
                   sWorldMapDotsTileset LZ77 at VRAM 0 (08359ec4), sWorldMapAllUnlockedTilemap raw 32 x 20 (0835a3cc); the UNUSED
                   tilemap that follows (0835a8cc, :797) is drawn the same way and labelled unused.
  map UI           pause_area_map.c:2615-2626, 2831-2832, 2850-2862: BG1 char 2 / screen 23, 4bpp; sMapUIPalette 16 colours at 0x70
                   (08361df4), sMapUITileset LZ77 at char 2 + 0x1000 (08362104); area map: gAreaMapUIAreaTitleTilesets[area - 1] LZ77 at
                   char 2 + 0x2800 and sAreaMapUITilemap (08361e14, LZ77); world map: sWorldMapUITilemap (08361fa8, LZ77).
  area map rooms   pause_area_map.c:3032-3044, 3160-3189: BG2 affine 8bpp (BGCNT_256COLOR, :3085), one-byte entries, 128 x 128; palette
                   gAreaMapRoomsPalette[0] 64 colours at 0 (0835adcc), gAreaMapMapRoomPalette[area] 5 at 0x40, gAreaMapShardPalette 10
                   at 0x50; gAreaMapRoomsTileset 0x4000 B at VRAM 0 (0835aecc), gAreaMapMapRoomTileset 0x400 B at + 0x2000,
                   gAreaMapShardTileset[0] 0x100 B at + 0x2400; map RL at gAreaMapRoomsTilemaps (0835eef8) + offsets[area] (0835eecc).
                   The three other shard frames (:3290-3301) are drawn over the box of cells that name a shard tile.
Output form as render_bound.py: OUTDIR/screens/<sha1-16>.png + LAYOUT.tsv, index.tsv, skipped.tsv, drawn_tiles.txt.
"""
import hashlib, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
# symbols (katam_labels.tsv for the extern ones; statics by position, checked below)
CORRUPT_PAL, CORRUPT_TS, CORRUPT_MAP = 0x082D848C, 0x082D8498, 0x082D8768
DOTS_PAL, DOTS_TS, DOTS_MAP, DOTS_MAP_UNUSED = 0x08359E84, 0x08359EC4, 0x0835A3CC, 0x0835A8CC
UI_PAL, UI_AREA_MAP, UI_WORLD_MAP, UI_TS = 0x08361DF4, 0x08361E14, 0x08361FA8, 0x08362104
TITLE_TS = 0x08D61248                       # gAreaMapUIAreaTitleTilesets[9]
ROOMS_PAL, ROOMS_TS, ROOMS_OFFS, ROOMS_MAPS = 0x0835ADCC, 0x0835AECC, 0x0835EECC, 0x0835EEF8
MAPROOM_PAL, SHARD_PAL, SHARD_TS, MAPROOM_TS = 0x08D61280, 0x08D6126C, 0x08D612E4, 0x08D616E4
NUM_AREA_IDS = 11                           # include/pause_area_map.h:13-24
assert u16(UI_PAL) == 10 | 20 << 5          # sMapUIPalette[0] = RGB(10, 20, 0), pause_area_map.c:2166
assert u16(DOTS_PAL) == 1 | 18 << 5 | 20 << 10   # sWorldMapDotsPalette[0] = RGB(1, 18, 20), pause_world_map.c:786
assert u16(ROOMS_PAL) == 18 << 5 | 20 << 10      # gAreaMapRoomsPalette[0][0] = RGB(0, 18, 20), areamap_rooms.c:5
assert u32(ROOMS_OFFS) == 0 and ROOMS_MAPS + u32(ROOMS_OFFS + 4 * 10) == 0x08360ED8   # Dimension Mirror's map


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


def rl(at):
    at -= B; n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; o = bytearray(); ip = at + 4
    while len(o) < n:
        f = rom[ip]; ip += 1
        if f & 0x80:
            o += bytes([rom[ip]]) * ((f & 0x7f) + 3); ip += 1
        else:
            k = (f & 0x7f) + 1; o += rom[ip:ip + k]; ip += k
    return bytes(o[:n])


class Screen:
    """64 KB of BG VRAM and 256 colours of BG palette RAM, filled as a loader fills them"""
    def __init__(self):
        self.vram = bytearray(0x10000); self.loaded = bytearray(0x10000); self.pal = {}

    def tiles(self, data, at):
        self.vram[at:at + len(data)] = data; self.loaded[at:at + len(data)] = b'\1' * len(data)

    def colours(self, src, off, n):
        for k in range(n):
            self.pal[off + k] = rgba(u16(src + 2 * k), (off + k) % 16)


layouts = []; index = []; skipped = []; drawn = set()
def save(img):
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'screens'); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        for y in range(0, img.shape[0], 8):
            for x in range(0, img.shape[1], 8):
                blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
                if len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(blk.tobytes())))
    return name


def finish(item, scr, idx, pend, src, palsrc, transparent0=True):
    used = set(np.unique(idx).tolist()) - {0}
    if any(u not in scr.pal for u in used):
        skipped.append((item, 'map uses colours the screen never loads: %s' % sorted(u for u in used if u not in scr.pal)[:8])); return
    lut = np.zeros((256, 4), np.uint8)
    for k, v in scr.pal.items():
        lut[k] = v
    img = lut[idx]; img[idx == 0] = 0
    if transparent0:
        img[idx % 16 == 0] = 0
    name = save(img); drawn.update(pend)
    index.append(('screen', item, src, palsrc, 'screens/' + name))


def text_map(item, scr, charbase, md, w, h, src, palsrc):
    """4bpp text BG: u16 entries {tile, hflip, vflip, bank}, tile relative to the char base"""
    ents = np.frombuffer(md[:2 * w * h], '<u2').reshape(h, w)
    idx = np.zeros((8 * h, 8 * w), np.int16); pend = []
    for ty in range(h):
        for tx in range(w):
            e = int(ents[ty, tx]); a = charbase + 32 * (e & 0x3ff)
            if a + 32 > 0x10000 or not all(scr.loaded[a:a + 32]):
                skipped.append((item, 'map names tile %d (VRAM %05x) the screen never loads' % (e & 0x3ff, a))); return
            t = bytes(scr.vram[a:a + 32]); pend.append(t)
            d = np.frombuffer(t, np.uint8); blk = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
            if e & 0x400: blk = blk[:, ::-1]
            if e & 0x800: blk = blk[::-1, :]
            idx[8 * ty:8 * ty + 8, 8 * tx:8 * tx + 8] = np.where(blk > 0, blk + 16 * (e >> 12), 0)
    finish(item, scr, idx, pend, src, palsrc)


def affine_map(item, scr, charbase, md, w, h, src, palsrc, cells=None):
    """8bpp affine BG: one-byte entries; cells = optional (y0, y1, x0, x1) box"""
    ents = np.frombuffer(md[:w * h], np.uint8).reshape(h, w)
    if cells:
        y0, y1, x0, x1 = cells; ents = ents[y0:y1, x0:x1]
    hh, ww = ents.shape
    idx = np.zeros((8 * hh, 8 * ww), np.int16); pend = []
    for ty in range(hh):
        for tx in range(ww):
            a = charbase + 64 * int(ents[ty, tx])
            if not all(scr.loaded[a:a + 64]):
                skipped.append((item, 'map names 8bpp tile %d the screen never loads' % ents[ty, tx])); return
            t = bytes(scr.vram[a:a + 64]); pend += [t[:32], t[32:]]
            idx[8 * ty:8 * ty + 8, 8 * tx:8 * tx + 8] = np.frombuffer(t, np.uint8).reshape(8, 8)
    finish(item, scr, idx, pend, src, palsrc, transparent0=False)


# corrupted save (init.c:80-90)
s = Screen(); s.colours(CORRUPT_PAL, 0, 5); s.tiles(lz77(CORRUPT_TS), 0)
text_map('corrupted save BG0 (init.c:80-90)', s, 0, lz77(CORRUPT_MAP), 32, 20, '%08x@0 map %08x' % (CORRUPT_TS, CORRUPT_MAP), '%08x:5@0' % CORRUPT_PAL)
# world map dots (pause_world_map.c)
for m, lab in ((DOTS_MAP, 'sWorldMapAllUnlockedTilemap'), (DOTS_MAP_UNUSED, 'sWorldMapUnusedTilemap (UNUSED, :797)')):
    s = Screen(); s.colours(DOTS_PAL, 0, 32); s.tiles(lz77(DOTS_TS), 0)
    text_map('world map dots BG2 %s' % lab, s, 0, rom[m - B:m - B + 1280], 32, 20, '%08x@0 map %08x' % (DOTS_TS, m), '%08x:32@0' % DOTS_PAL)
# map UI (pause_area_map.c)
for area in range(1, 10):
    s = Screen(); s.colours(UI_PAL, 0x70, 16); s.tiles(lz77(UI_TS), 0x8000 + 0x1000); tt = u32(TITLE_TS + 4 * (area - 1))
    s.tiles(lz77(tt), 0x8000 + 0x2800)
    text_map('area map UI BG1 area %d' % area, s, 0x8000, lz77(UI_AREA_MAP), 32, 20, '%08x@1000;%08x@2800 map %08x' % (UI_TS, tt, UI_AREA_MAP),
             '%08x:16@112' % UI_PAL)
s = Screen(); s.colours(UI_PAL, 0x70, 16); s.tiles(lz77(UI_TS), 0x8000 + 0x1000)
text_map('world map UI BG1', s, 0x8000, lz77(UI_WORLD_MAP), 32, 20, '%08x@1000 map %08x' % (UI_TS, UI_WORLD_MAP), '%08x:16@112' % UI_PAL)
# area map rooms (pause_area_map.c:3032-3044, 3160-3189)
for area in range(NUM_AREA_IDS):
    s = Screen(); s.colours(ROOMS_PAL, 0, 64)
    if area < NUM_AREA_IDS - 1:
        s.colours(MAPROOM_PAL + 10 * area, 0x40, 5)
    s.colours(SHARD_PAL, 0x50, 10)
    s.tiles(rom[ROOMS_TS - B:ROOMS_TS - B + 0x4000], 0); s.tiles(rom[MAPROOM_TS - B:MAPROOM_TS - B + 0x400], 0x2000)
    s.tiles(rom[SHARD_TS - B:SHARD_TS - B + 0x100], 0x2400)
    ma = ROOMS_MAPS + u32(ROOMS_OFFS + 4 * area); md = rl(ma)
    pal = '%08x:64@0;%08x:5@64;%08x:10@80' % (ROOMS_PAL, MAPROOM_PAL + 10 * area, SHARD_PAL)
    affine_map('area map rooms BG2 area %d' % area, s, 0, md, 128, 128, '%08x;%08x@2000;%08x@2400 map %08x' % (ROOMS_TS, MAPROOM_TS, SHARD_TS, ma), pal)
    ents = np.frombuffer(md[:128 * 128], np.uint8).reshape(128, 128)
    hit = (ents >= 0x2400 // 64) & (ents < (0x2400 + 0x100) // 64)
    if hit.any():
        ys, xs = np.nonzero(hit)
        for k in range(1, 4):
            s.tiles(rom[SHARD_TS + 0x100 * k - B:SHARD_TS + 0x100 * k - B + 0x100], 0x2400)
            affine_map('area map rooms BG2 area %d shard frame %d' % (area, k), s, 0, md, 128, 128,
                       '%08x;%08x@2000;%08x@2400 map %08x' % (ROOMS_TS, MAPROOM_TS, SHARD_TS + 0x100 * k, ma), pal,
                       (ys.min(), ys.max() + 1, xs.min(), xs.max() + 1))
os.makedirs(os.path.join(OUT, 'screens'), exist_ok=True)
with open(os.path.join(OUT, 'screens', 'LAYOUT.tsv'), 'w') as f:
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
    f.write('# item\treason\n')
    for row in skipped:
        f.write('\t'.join(row) + '\n')
print('screens drawn', len(index), 'images', len({row[-1] for row in index}), 'skipped', len(skipped), 'tiles drawn', len(drawn))
for row in skipped:
    print('  skipped', *row)

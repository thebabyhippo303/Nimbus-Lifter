#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01: one row per graphics object, each tile object bound to its palette and layout where the game's own records bind them
(Marrow/OPUSB; the B8KE01 objects.tsv form, Quill #743). ROM offsets only, no bytes.

  a7k_objects.py ROM knidl_objs.json gfx/objects.tsv OUT.tsv

Bindings, all read from our cartridge (formats: census_sprites.py:12-34, census_sheets.py:83-85, include/room.h:57-96):
  TaskGfx records {oam, palette, tiles} and tagged ones {oam|1, palette, tiles, palette2, tiles2} -> tiles <-> palette block, OAM stream
  GfxHeader-shaped records {u16 banks, u16 tileCount, u32, palette, tiles, trailer}       -> tiles <-> palette (banks*32 bytes)
  picture rows gUnk_087319C8 [pal, tiles, map] and gExtraModeTitlePictures [pal, tiles, map] -> tiles <-> palette, map
  RoomDef: bg2Tiles <-> bg2Palette (+ its metatile defs and map), bg3Tiles/bg3Map <-> bg3Palette
  BG animation frames -> the bg2Palette of every room whose bgAnimSet runs the script
Palette blocks are written as ROM:bytes (a block {u16 byteCount; colours} is given at its colour start). Unbound tile rows say so.
"""
import collections, json, struct, sys

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); N = len(rom)
objs = json.load(open(sys.argv[2])); OUT = sys.argv[4]
u8 = lambda a: rom[a - B]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + N
gfx = {}
for line in open(sys.argv[3]):
    if line.startswith('#'):
        continue
    f = line.rstrip('\n').split('\t')
    gfx[int(f[0], 16)] = {'bytes': int(f[1]), 'kind': f[2], 'tiles': int(f[3]), 'palettes': int(f[4]), 'maps': int(f[5]), 'oam': int(f[6]), 'why': f[7]}
pal_of = collections.defaultdict(set); layout_of = collections.defaultdict(set); map_of = collections.defaultdict(set)
def palstr(p):
    if p not in gfx:
        return '%08x' % p
    g = gfx[p]
    if g['kind'] == 'palette-block':
        return '%08x:%d' % (p + 2, u16(p))
    return '%08x:%d' % (p, g['bytes'])
# 1. TaskGfx and tagged records: every object whose bytes are pointer words, read from the ROM (not the symbol names)
for o in objs:
    if not o['addr'] or not o['words'] or o['size'] < 12:
        continue
    a = o['addr']; n = o['size'] // 4
    for k in range(0, n):
        r = a + 4 * k
        if r + 12 > a + o['size']:
            break
        w0, w1, w2 = u32(r), u32(r + 4), u32(r + 8)
        oam = w0 & ~1
        if isrom(oam) and gfx.get(oam, {}).get('kind') == 'oam-stream' and isrom(w2) and w2 in gfx and gfx[w2]['tiles']:
            if isrom(w1) and w1 in gfx: pal_of[w2].add(palstr(w1))
            layout_of[w2].add('OAM %08x (record %08x)' % (oam, r))
            if w0 & 1 and r + 20 <= a + o['size']:
                p2, t2 = u32(r + 12), u32(r + 16)
                if isrom(t2) and t2 in gfx:
                    if isrom(p2) and p2 in gfx: pal_of[t2].add(palstr(p2))
                    layout_of[t2].add('OAM %08x (tagged record %08x, second bank)' % (oam, r))
# 2. GfxHeader-shaped records (20 bytes)
for o in objs:
    if o['addr'] and o['size'] == 20 and isrom(u32(o['addr'] + 12)):
        h = o['addr']; t = u32(h + 12); p = u32(h + 8)
        if t in gfx and isrom(p) and u16(h):
            pal_of[t].add('%08x:%d' % (p, u16(h) * 32))
# 3. picture rows
names = {o['name']: o['addr'] for o in objs if o['addr']}
labels = sorted(names.values())
import bisect
def next_label(a):
    i = bisect.bisect_right(labels, a); return labels[i] if i < len(labels) else B + N
for t in (0x087319C8, names.get('gExtraModeTitlePictures')):
    if not t:
        continue
    for a in range(t, next_label(t) - 11, 12):
        p, ti, m = u32(a), u32(a + 4), u32(a + 8)
        if isrom(ti):
            if isrom(p): pal_of[ti].add(palstr(p))
            if isrom(m): map_of[ti].add('%08x' % m)
# 4. rooms
anim_sets = collections.defaultdict(set)
for a in range(0x087E1D58, 0x087E1D58 + 72 * 4, 4):
    lst = u32(a)
    if not isrom(lst):
        continue
    j = 0
    while isrom(u32(lst + 4 * j)):
        r = u32(lst + 4 * j); j += 1
        bg2p, bg2t, mt, bg3p, bg3t, bg3m = u32(r + 0x18), u32(r + 0x1C), u32(r + 0x20), u32(r + 0x28), u32(r + 0x2C), u32(r + 0x30)
        for t, p in ((bg2t, bg2p), (bg3t, bg3p)):          # metatileTiles (mt) is a u16 map-entry table over bg2Tiles, not pixels
            if isrom(t) and isrom(p):
                pal_of[t].add('%08x:%d' % (p + 2, u16(p)))
        if isrom(bg3t) and isrom(bg3m): map_of[bg3t].add('%08x' % bg3m)
        if isrom(bg2t) and isrom(mt): map_of[bg2t].add('metatile defs %08x, metatile map %08x (room %08x)' % (mt, u32(r + 0x08), r))
        if isrom(bg2p): anim_sets[u16(r + 0x40)].add('%08x:%d' % (bg2p + 2, u16(bg2p)))
# 5. BG animation frames: the scripts of each set -> frame objects -> that set's rooms' bg2 palettes
for i in range(14):
    lst = u32(0x087E1F20 + 4 * i)
    if not isrom(lst):
        continue
    j = 0
    while isrom(u32(lst + 4 * j)):
        c = u32(lst + 4 * j); j += 1
        for _ in range(4096):
            op, ptr = u16(c), u32(c + 4)
            if op == 0 and ptr in gfx:
                pal_of[ptr].update(anim_sets.get(i, set()))
            if op in (3, 4) or op >= 7:
                break
            c += 8
# 6. TransferNode lists (LoadGfxSet, src/mode_gfx_loaders.c:67; RequestCopyList src/main_copy_queue.c:110-210): tiles a list copies
#    (mode 1 or 8) are bound to the palettes the same list copies (mode 2/5)
SETS = 0x0873185C
for lst in sorted({u32(a) for a in range(SETS, next_label(SETS), 4) if isrom(u32(a))}):
    a = lst; pals = []; tls = []
    while u32(a):
        cmd, src = u32(a), u32(a + 4); mode, size = cmd & 0xF, cmd >> 8
        if isrom(src):
            if mode in (2, 5): pals.append('%08x:%d' % (src, size))
            elif mode in (1, 8): tls.append(src)
        a += 12
    for t in tls:
        if t in gfx and pals and not pal_of.get(t):
            pal_of[t].update(pals); layout_of[t].add('TransferNode list %08x' % lst)
# 7. gAbilityPictures rows {palette, raw tiles}: RequestCopy(2, row[0] + 2, &gBgPalette[1], 30) and RequestCopy(1, row[1], BG+0x400, 0x3E0)
#    in the same loader (src/mode_gfx_loaders.c:137-138) -> the row's tiles take the row's palette
reason = {}
t = names.get('gAbilityPictures')
if t:
    for a in range(t, next_label(t) - 7, 8):
        p, ti = u32(a), u32(a + 4)
        if isrom(p) and isrom(ti) and ti in gfx:
            pal_of[ti].add('%08x:30 (row palette +2, mode_gfx_loaders.c:137)' % p)
# 8. reasons for what stays unbound
#    gUnk_08731BA0 Huffman sets: PauseScreenLoadGraphics loads gUnk_0857111C (256 B, BG banks 8-15) and gAbilityPictures[a0][0] (bank 10)
#    in the same call (mode_gfx_loaders.c:178-198); the screen maps choose the bank, so these are candidates only
t = names.get('gUnk_08731BA0'); cand = names.get('gUnk_0857111C')
if t:
    for a in range(t, next_label(t), 4):
        v = u32(a)
        if isrom(v):
            reason[v] = 'CANDIDATES: %s:256 and gAbilityPictures[a0][0], loaded by the same PauseScreenLoadGraphics call; the map picks the bank (unproven)' % ('%08x' % cand if cand else 'gUnk_0857111C')
TILE_KINDS = ('tile-stream', 'lz-tiles', 'lz-obj-tiles', 'huff-lz-tiles', 'raw-tiles', 'bg-anim-frame')
rows = 0; unbound = collections.Counter()
with open(OUT, 'w') as f:
    f.write('# A7KE01 graphics objects (ROM offsets only). class\trom\trom_bytes\tkind\ttiles\tpalette (ROM:bytes; ; separated)\tlayout/map\tevidence\n')
    for a in sorted(gfx):
        g = gfx[a]
        if g['kind'] in ('pointer-record', 'sprite-record', 'demo-input', 'room-data', 'gfx-header', 'lz-no-consumer'):
            continue
        pal = ';'.join(sorted(pal_of.get(a, ()))) if g['kind'] in TILE_KINDS else ''
        lay = ';'.join(sorted(layout_of.get(a, set()) | map_of.get(a, set())))[:300]
        if g['kind'] in TILE_KINDS and not pal:
            pal = 'unbound'; unbound[g['kind']] += 1
            if a in reason:
                lay = (reason[a] + '; ' + lay)[:300]
            elif 'UpperTiles' in g['why']:
                lay = ('upper tiles: OBJ bank (prio>>12)+1, whose palette the record leaves NULL, so the bank keeps the previously loaded palette '
                       '(PlayerLoadFrameTilesAndPalette, player_helpers.c:479-541); ' + lay)[:300]
        cls = 'tiles' if g['kind'] in TILE_KINDS else ('palette' if 'palette' in g['kind'] else ('map' if 'map' in g['kind'] else g['kind']))
        f.write('%s\t%08x\t%d\t%s\t%d\t%s\t%s\t%s\n' % (cls, a, g['bytes'], g['kind'], g['tiles'], pal, lay, g['why'][:200]))
        rows += 1
print('rows', rows, 'unbound tile rows', dict(unbound), 'bound', sum(1 for a in gfx if gfx[a]['kind'] in TILE_KINDS and pal_of.get(a)))

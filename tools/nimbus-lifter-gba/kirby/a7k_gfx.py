#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01 (Kirby: Nightmare in Dream Land, USA) graphics inventory, static, from the cartridge (Marrow/OPUSB, count audit Vellum #556).

  a7k_gfx.py ROM knidl_objs.json OUTDIR [refs.tsv [screen_roles.tsv]]

Object boundaries: the knidl reference split (same cart, sha1 37a47656): every data label with its exact .incbin extent
(knidl_objs.py). Formats and consumers from knidl's census docstrings (tools/census_sprites.py:12-34, census_sheets.py:66-140,
census_rooms.py:17-40, include/room.h:57-96); every format is re-checked here against our bytes:
  tile stream   {u16 size; size bytes}... ended by u16 0xFFFF (TaskLoadFrameTiles)          -> tiles = data/32
  palette block {u16 byteCount; byteCount bytes} (RequestCopy(2, pal + 1, .., *pal))        -> palette banks = bytes/32
  OAM stream    8-byte {attr0, attr1, attr1f, attr2} to the one with attr0 bit 12 (BuildOam) -> sprite layout, no pixels
  LZ77 / RL     BIOS streams that end exactly at the object's end
Consumers that give an LZ77 stream its meaning (tiles or map) or give raw blocks their size: the picture table gUnk_087319C8 [pal, tiles,
map], gUnk_08731980 (OBJ LZ77), the stage GfxHeaders gUnk_08731F78 (+12 tiles, +2 tileCount), the TransferNode lists gUnk_0873185C
(mode 8 = LZ77 to VRAM; modes 1-5 raw copies), the direct LZ77 loads and the consumer-sized blocks (census_sheets.py:90-140), every
RoomDef reached from gRoomTable[9][8] (metatileTiles, bg2/bg3 tiles, bg3Map, palettes), the BG animation scripts (tile frames
{u16 tile, u16 byteSize, tiles}, palette fades). Output: objects.tsv (every graphics object), ranges.tsv (--regions form), summary.json.
"""
import bisect, collections, json, os, struct, sys

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); N = len(rom)
objs = [o for o in json.load(open(sys.argv[2])) if o['addr'] is not None and o['size'] > 0]
outdir = sys.argv[3]; os.makedirs(outdir, exist_ok=True)
u8 = lambda a: rom[a - B]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + N
starts = sorted({o['addr'] for o in objs}); byaddr = {}
for o in objs:
    byaddr.setdefault(o['addr'], o)
def next_label(a):
    i = bisect.bisect_right(starts, a); return starts[i] if i < len(starts) else B + N


def lz77(at, limit=None):
    if u8(at) != 0x10:
        return None
    n = u8(at + 1) | u8(at + 2) << 8 | u8(at + 3) << 16; out = bytearray(); ip = at
    ip += 4
    try:
        while len(out) < n:
            fl = rom[ip - B]; ip += 1
            for b in range(8):
                if len(out) >= n:
                    break
                if fl & (0x80 >> b):
                    b0, b1 = rom[ip - B], rom[ip + 1 - B]; ip += 2
                    ln = (b0 >> 4) + 3; d = (((b0 & 15) << 8) | b1) + 1
                    if d > len(out):
                        return None
                    for _ in range(ln):
                        out.append(out[-d])
                else:
                    out.append(rom[ip - B]); ip += 1
    except IndexError:
        return None
    return bytes(out[:n]), ip - at


def rl(at):
    if u8(at) != 0x30:
        return None
    n = u8(at + 1) | u8(at + 2) << 8 | u8(at + 3) << 16; out = bytearray(); ip = at + 4
    try:
        while len(out) < n:
            f = rom[ip - B]; ip += 1
            if f & 0x80:
                out += bytes([rom[ip - B]]) * ((f & 0x7f) + 3); ip += 1
            else:
                k = (f & 0x7f) + 1; out += rom[ip - B:ip - B + k]; ip += k
    except IndexError:
        return None
    return bytes(out[:n]), ip - at


def huff(at):
    """BIOS HuffUnComp (SWI 0x13): header 0x2N | size<<8, tree size byte T, tree of (T+1)*2 bytes from +4, root at +5, then 32-bit words
    read MSB first; node: offset bits 0-5, bit 7 = left child is a leaf, bit 6 = right child is a leaf; child = (node & ~1) + 2*off + 2."""
    if u8(at) not in (0x24, 0x28):
        return None
    bits = u8(at) & 0xF; n = u8(at + 1) | u8(at + 2) << 8 | u8(at + 3) << 16
    tree = at + 4; ts = (u8(tree) + 1) * 2; ip = tree + ts; root = tree + 1
    out = bytearray(); acc = 0; nacc = 0; node = root
    try:
        while len(out) < n:
            word = u32(ip); ip += 4
            for k in range(31, -1, -1):
                bit = (word >> k) & 1; v = u8(node); nxt = (node & ~1) + ((v & 0x3F) << 1) + 2 + bit
                if v & (0x80 >> bit):
                    acc |= u8(nxt) << nacc; nacc += bits; node = root
                    if nacc == 8:
                        out.append(acc & 0xFF); acc = 0; nacc = 0
                        if len(out) >= n:
                            break
                else:
                    node = nxt
    except (IndexError, struct.error):
        return None
    return bytes(out[:n]), ip - at


def fits(length, size):
    return size - 3 <= length <= size        # the object may carry up to 3 bytes of alignment after the stream


def tile_stream(a, size):
    p = a; data = bytearray(); chunks = 0
    while p + 2 <= a + size:
        s = u16(p)
        if s == 0xFFFF:
            return (bytes(data), chunks) if fits(p + 2 - a, size) else None
        if s == 0 or s % 32 or p + 2 + s > a + size:
            return None
        data += rom[p + 2 - B:p + 2 + s - B]; p += 2 + s; chunks += 1
    return None


def pal_block(a, size):
    n = u16(a)
    return n if n and n % 2 == 0 and n <= 512 and fits(2 + n, size) else None


def oam_stream(a, size):
    p = a; k = 0
    while p + 8 <= a + size:
        k += 1
        if u16(p) & 0x1000:
            return k if fits(p + 8 - a, size) else None
        p += 8
    return None


gfx = {}      # addr -> dict(kind, size, tiles(bytes or None), palettes, maps, oam, why)
def put(a, kind, size, why, tiles=None, palettes=0, maps=0, oam=0, force=False):
    if a in gfx and not force:
        return
    gfx[a] = {'kind': kind, 'size': size, 'why': why, 'tiles': tiles, 'palettes': palettes, 'maps': maps, 'oam': oam}

# ---- consumer tables ------------------------------------------------------------------------------------------------
lz_meaning = {}   # LZ77/RL stream addr -> ('tiles'|'map'|'obj-tiles', why)
PIC = 0x087319C8
for i, a in enumerate(range(PIC, next_label(PIC) - 11, 12)):
    p, t, m = u32(a), u32(a + 4), u32(a + 8)
    if isrom(p): put(p, 'palette', 64, 'gUnk_087319C8[%d][0] picture palette, 64 B (sub_08008d98 mode_gfx_loaders.c:109)' % i, palettes=2)
    if isrom(t): lz_meaning[t] = ('tiles', 'gUnk_087319C8[%d][1] picture tiles' % i)
    if isrom(m): lz_meaning[m] = ('map', 'gUnk_087319C8[%d][2] picture map' % i)
OBJLZ = 0x08731980
for k, a in enumerate(range(OBJLZ, next_label(OBJLZ), 4)):
    v = u32(a)
    if isrom(v): lz_meaning.setdefault(v, ('obj-tiles', 'gUnk_08731980[%d] LZ77UnCompWram (sub_08008d10)' % k))
STAGE = 0x08731F78
for i, a in enumerate(range(STAGE, next_label(STAGE), 4)):
    h = u32(a)
    if not isrom(h):
        continue
    pal, tiles = u32(h + 8), u32(h + 12)
    if isrom(tiles): lz_meaning.setdefault(tiles, ('obj-tiles', 'gUnk_08731F78[%d]->tiles GfxHeader %08x (sub_080102c0)' % (i, h)))
    if isrom(pal): put(pal, 'palette', u16(h + 6) * 32 if u16(h + 6) else 32, 'gUnk_08731F78[%d]->palette' % i, palettes=max(1, u16(h + 6)))
SETS = 0x0873185C
transfer_raw = {}
for lst in sorted({u32(a) for a in range(SETS, next_label(SETS), 4) if isrom(u32(a))}):
    a = lst
    while u32(a):
        cmd, src, dst = u32(a), u32(a + 4), u32(a + 8)
        mode, size = cmd & 0xF, cmd >> 8
        if isrom(src):
            if mode == 8:
                lz_meaning.setdefault(src, ('map' if 0x0600E000 <= dst < 0x06010000 and False else ('obj-tiles' if dst >= 0x06010000 else 'tiles'),
                                            'TransferNode %08x mode 8 -> %08x' % (a, dst)))
            elif mode in (1, 2, 5, 3, 4) and size:
                # RequestCopyList (src/main_copy_queue.c:110-180): 1/2/5 copy, 3/4 copy 0x200-byte rows to every other screen block
                if mode in (2, 5) or 0x05000000 <= dst < 0x05000400:
                    # mode 2/5 copy palettes into the palette buffers (0x030012B0.., RequestCopy(2, pal, ..)) or palette RAM
                    put(src, 'palette', size, 'TransferNode %08x mode %d palette %d B -> %08x' % (a, mode, size, dst), palettes=max(1, size // 32))
                elif mode in (3, 4):
                    put(src, 'map-raw', size, 'TransferNode %08x mode %d rows -> %08x (screen blocks)' % (a, mode, dst), maps=1)
                elif 0x06000000 <= dst < 0x06018000:
                    transfer_raw[src] = (mode, size, dst, a)
        a += 12
# gUnk_085CCB58 goes to 0x06001800, a screen block next to the picture map at 0x1000: CutsceneLoadBgGraphics row 7's second map
# (mode_gfx_loaders.c:111-112; its u16 entries index row 7's tiles, Vellum #814)
lz_meaning[0x085CCB58] = ('map', 'LZ77UnCompVram(gUnk_085CCB58, 0x06001800): cutscene picture 7 second map, mode_gfx_loaders.c:112')
for v, why in ((0x085E0090, 'ending_star_rod_return.c:90'),
               (0x085E2CE0, 'game_over_screen.c:260'), (0x085E4064, 'game_over_screen.c:262'), (0x085E5BC4, 'game_over_screen.c:265')):
    lz_meaning.setdefault(v, ('tiles', why))
for a, sz, kind, why in ((0x085E0070, 32, 'palette', 'ending_star_rod_return.c:89'), (0x085E2920, 256, 'palette', 'BlendColors ending_star_rod_return.c:428'),
                         (0x085E2A20, 256, 'palette', 'ending_star_rod_return.c:440'), (0x085E2B20, 256, 'palette', 'ending_star_rod_return.c:428'),
                         (0x085E2C20, 192, 'palette', 'game_over_screen.c:258'), (0x081BE6BC, 512, 'palette', 'player_get_ability.c:742'),
                         (0x081F1AE0, 512, 'raw-tiles', 'player_ability_tiles.c:91'), (0x081CC328, 1024, 'raw-tiles', 'player_ability_tiles.c:51'),
                         (0x081AC358, 32, 'palette', 'cutscene_director_duel.c:248'), (0x081AC378, 512, 'raw-tiles', 'cutscene_director_duel.c:244'),
                         (0x08334480, 64, 'palette', 'enemy_kracko_cloud_lightning.c:565'), (0x083344C0, 64, 'palette', 'enemy_kracko_cloud_lightning.c:569'),
                         (0x0826A668, 32, 'palette', 'enemy_bonkers.c:128')):
    put(a, kind, sz, 'consumer-sized: ' + why, tiles=rom[a - B:a - B + sz] if kind == 'raw-tiles' else None, palettes=sz // 32 if kind == 'palette' else 0)
for h, palsz in ((0x0824A9E4, 'banks'), (0x082FEFF4, 'banks'), (0x082FFDF0, 32), (0x08334DC0, None)):
    banks, tc, pal, tl = u16(h), u16(h + 2), u32(h + 8), u32(h + 12)
    put(h, 'gfx-header', 20, 'raw-tiles sheet header (census_sheets.py:167-181)')
    if isrom(tl):
        put(tl, 'raw-tiles', tc * 32, 'raw-tiles sheet %08x: %d tiles' % (h, tc), tiles=rom[tl - B:tl - B + tc * 32])
    if isrom(pal) and palsz:
        n = banks * 32 if palsz == 'banks' else palsz
        put(pal, 'palette', n, 'raw-tiles sheet %08x palette' % h, palettes=max(1, n // 32))
# Huffman -> LZ77 -> VRAM chains and the picture tables (src/mode_gfx_loaders.c:118-193, menu_file_select_tasks.c:317)
def huff_lz(a):
    h = huff(a)
    if not h:
        return None
    hb = h[0]
    if hb[:1] != b'\x10':
        return None
    n = hb[1] | hb[2] << 8 | hb[3] << 16; out = bytearray(); ip = 4
    while len(out) < n and ip < len(hb):
        fl = hb[ip]; ip += 1
        for bb in range(8):
            if len(out) >= n or ip >= len(hb):
                break
            if fl & (0x80 >> bb):
                b0, b1 = hb[ip], hb[ip + 1]; ip += 2
                d = (((b0 & 15) << 8) | b1) + 1
                for _ in range((b0 >> 4) + 3):
                    out.append(out[-d])
            else:
                out.append(hb[ip]); ip += 1
    return bytes(out[:n]), h[1]
huff_meaning = {}
named = {o['name']: o['addr'] for o in objs}
for nm, mean, why in (('gUnk_0856F308', 'tiles', 'HuffUnComp -> LZ77UnCompVram BG+0x8800 mode_gfx_loaders.c:159'),
                      ('gUnk_085707D4', 'tiles', 'HuffUnComp -> LZ77UnCompVram BG+0x8000 :163'), ('gUnk_08570B28', 'tiles', 'Huff -> LZ77 BG+0x8000 :176'),
                      ('gUnk_08571248', 'tiles', 'Huff -> LZ77 BG+0x9600 :191')):
    if nm in named: huff_meaning[named[nm]] = (mean, why)
for nm, why in (('gUnk_0857014C', 'BG+0xF000 :166'), ('gUnk_085708A8', 'BG+0xF800 :167'), ('gUnk_085704CC', 'BG+0xF000 :169'), ('gUnk_085709EC', 'BG+0xF800 :170'),
                ('gUnk_08570F1C', 'BG+0xF800 :175'), ('gUnk_0857172C', 'BG+0xE800 :181'), ('gUnk_08571838', 'BG+0xF000 :183'), ('gUnk_08571BE0', 'BG+0xF800 :184'),
                ('gUnk_08571D74', 'BG+0xF000 :186'), ('gUnk_08572164', 'BG+0xF800 :187')):
    if nm in named: lz_meaning[named[nm]] = ('map', 'LZ77UnCompVram -> ' + why + ' (screen block)')
for nm, mean, why in (('gUnk_085E6FE4', 'obj-tiles', 'LZ77UnCompWram -> RequestCopy(4, .., OBJ_VRAM0 + 0x3000) cutscene_nightmare_power_orb_escape.c:206-207'),
                      ('gUnk_085E72D4', 'obj-tiles', 'LZ77UnCompWram -> RequestCopy(4, .., OBJ_VRAM0 + 0x4000) :208-209'),
                      ('gUnk_085A49E8', 'tiles', 'RequestCopy(8) -> gUnk_02020000 -> RequestCopy(1, .., BG_VRAM + 0x7800) HudLoadLevelName mode_gfx_loaders.c:126-127')):
    if nm in named: lz_meaning[named[nm]] = (mean, why)
# GfxHeader-shaped records anywhere in the graphics zones (the stage headers' layout, census_sheets.py:83-85): {u16 banks, u16 tileCount,
# u32, palette, tiles, trailer}; +12 an LZ77 stream decoding to at least tileCount*32 bytes -> a tile sheet, +8 its palette (banks*32)
for o in objs:
    if o['size'] != 20 or not isrom(u32(o['addr'] + 12)):
        continue
    h = o['addr']; tl = u32(h + 12); tc = u16(h + 2)
    if u8(tl) == 0x10 and tc:
        d = lz77(tl)
        if d and len(d[0]) >= tc * 32:
            lz_meaning.setdefault(tl, ('obj-tiles', 'GfxHeader-shaped record %s (%08x) .tiles, %d tiles' % (o['name'], h, tc)))
            pal = u32(h + 8)
            if isrom(pal) and u16(h):
                put(pal, 'palette', u16(h) * 32, 'GfxHeader-shaped record %s .palette, %d banks' % (o['name'], u16(h)), palettes=u16(h))
            put(h, 'gfx-header', 20, o['name'] + ' (GfxHeader-shaped record)')
if 'gUnk_085A3CB8' in named: lz_meaning[named['gUnk_085A3CB8']] = ('obj-tiles', 'LZ77 -> EWRAM -> OBJ VRAM 0x7800.. (LoadMuseumAbilitySignGfx :147)')
for nm, cols, kinds in (('gUnk_08731BA0', 2, ('huff-tiles', 'huff-tiles')), ('gExtraModeTitlePictures', 3, ('pal', 'tiles', 'map')),
                        ('gUnk_08731E34', 1, ('tiles',)), ('gAbilityPictures', 2, ('pal32', 'raw3e0'))):
    if nm not in named:
        continue
    t = named[nm]
    for i, a in enumerate(range(t, next_label(t), 4 * cols)):
        for j in range(cols):
            v = u32(a + 4 * j)
            if not isrom(v):
                continue
            k = kinds[j]; why = '%s[%d][%d]' % (nm, i, j)
            if k == 'huff-tiles': huff_meaning[v] = ('tiles', why + ' HuffUnComp -> LZ77UnCompVram (mode_gfx_loaders.c:189-194)')
            elif k == 'tiles': lz_meaning[v] = ('tiles', why + ' LZ77 tiles')
            elif k == 'map': lz_meaning[v] = ('map', why + ' LZ77 -> BG+0x3000 (mode_gfx_loaders.c:120)')
            elif k == 'pal': put(v, 'palette', 32, why + ' palette (size by gExtraModeTitlePaletteSizes)', palettes=1)
            elif k == 'pal32': put(v, 'palette', 32, why + ' palette (mode_gfx_loaders.c:137)', palettes=1)
            elif k == 'raw3e0': put(v, 'raw-tiles', 0x3E0, why + ' RequestCopy(1, .., 0x3E0) (mode_gfx_loaders.c:138)', tiles=rom[v - B:v - B + 0x3E0])
# rooms: gRoomTable[9][8] -> NULL-ended RoomDef lists
rooms = set()
for a in range(0x087E1D58, 0x087E1D58 + 72 * 4, 4):
    lst = u32(a)
    if not isrom(lst):
        continue
    j = 0
    while isrom(u32(lst + 4 * j)):
        rooms.add(u32(lst + 4 * j)); j += 1
for r in sorted(rooms):
    comp = u8(r + 5)
    for off, nm in ((0x1C, 'bg2Tiles'), (0x2C, 'bg3Tiles')):
        v = u32(r + off)
        if isrom(v): lz_meaning.setdefault(v, ('tiles', 'RoomDef %08x .%s' % (r, nm)))
    # metatileTiles decompress into gMetatileTiles, a RAM table of u16 map entries (4 per 16x16 metatile) over bg2Tiles
    # (room_enter_exit.c:100/249/374, camera_draw_bg_map.c:354-395): map data, not pixels
    v = u32(r + 0x20)
    if isrom(v): lz_meaning.setdefault(v, ('metatile-defs', 'RoomDef %08x .metatileTiles (gMetatileTiles: u16 map entries)' % r))
    for off, nm in ((0x18, 'bg2Palette'), (0x28, 'bg3Palette')):
        v = u32(r + off)
        if isrom(v):
            n = u16(v)
            if n and n <= 512 and n % 2 == 0:
                put(v, 'palette', 2 + n, 'RoomDef %08x .%s (length-prefixed)' % (r, nm), palettes=max(1, n // 32))
    for off, nm in ((0x08, 'metatileMap'), (0x0C, 'blockLayer')):
        v = u32(r + off)
        if isrom(v): lz_meaning.setdefault(v, ('room-map', 'RoomDef %08x .%s (mapsCompressed %d)' % (r, nm, comp)))
    v = u32(r + 0x30)
    if isrom(v):
        lz_meaning.setdefault(v, ('map', 'RoomDef %08x .bg3Map' % r))
# BG animation scripts (census_rooms.py:17-40): gRoomBgAnimScripts[14] at 087E1F20 -> NULL-ended script lists -> 8-byte commands
anim_frames = anim_fades = 0
scripts = set()
for i in range(14):
    lst = u32(0x087E1F20 + 4 * i)
    if not isrom(lst):
        continue
    j = 0
    while isrom(u32(lst + 4 * j)):
        scripts.add(u32(lst + 4 * j)); j += 1
for s in sorted(scripts):
    c = s
    for _ in range(4096):
        op, arg, ptr = u16(c), u16(c + 2), u32(c + 4)
        if op == 0 and isrom(ptr):
            n = u16(ptr + 2); anim_frames += 1
            put(ptr, 'bg-anim-frame', 4 + n, 'BG anim script %08x op 0 frame (sub_0802d25c)' % s, tiles=rom[ptr + 4 - B:ptr + 4 + n - B])
        elif op == 1 and isrom(ptr):
            frm, to, cnt = u32(ptr), u32(ptr + 4), u16(ptr + 10); anim_fades += 1
            for p in (frm, to):
                if isrom(p): put(p, 'palette', 2 * cnt, 'BG anim fade %08x (sub_0802d294) %d colours' % (ptr, cnt), palettes=max(1, (2 * cnt + 31) // 32))
        if op == 3 or op == 4 or op >= 7:
            break
        c += 8
# ---- screen loads the hardware reads as BG maps (optional 5th argument: a7k_screen_roles.py output) -------------------------------
# A TransferNode / direct load lands in VRAM and is a map or tiles only by what the BG reading it makes of it. a7k_screen_roles.py
# replays the screen loaders (SCREENS.tsv: LoadBgLayout BGCNTs + LoadGfxSet nodes) and names, per load, the BGs that read its bytes
# as map entries (their screen blocks) or as pixels (the tiles those entries name). A load read only as a map is counted as a map;
# one read both ways (a BG whose map sits in its own char block) stays tiles.
SCREEN_MAPS = {}
if len(sys.argv) > 5:
    for line in open(sys.argv[5]):
        if not line.startswith('#'):
            f = line.rstrip('\n').split('\t')
            if f[1] == 'map':
                SCREEN_MAPS[int(f[0], 16)] = f[4]
    for a_ in SCREEN_MAPS:
        if a_ in lz_meaning and lz_meaning[a_][0] in ('tiles', 'obj-tiles'):
            lz_meaning[a_] = ('map', lz_meaning[a_][1] + ', read as a BG map: ' + SCREEN_MAPS[a_])
# ---- every knidl object in the graphics zones: format fit -------------------------------------------------------------
ZONES = ('sprite_sheets', 'sprite_sheets_2', 'compressed_graphics', 'room_metatiles', 'room_bg3_maps', 'player_frame_records',
         'room_bg_anims', 'room_data', 'credits_demos')
counts = collections.Counter(); unfit = []
for o in objs:
    a, sz, nm = o['addr'], o['size'], o['name']
    if o['seg'] not in ZONES and a not in lz_meaning and a not in gfx:
        continue
    if a in gfx and gfx[a]['kind'] != 'palette':
        continue
    if o['words'] and all(not w.startswith('0x') for w in o['words']) and 4 * len(o['words']) >= sz - 3:
        counts['pointer-record'] += 1
        put(a, 'pointer-record', sz, nm + ' (record of symbolic pointer words: frame records, sheet tables)'); continue
    if u8(a) in (0x24, 0x28):
        hl = huff_lz(a)
        if hl and fits(hl[1], sz):
            mean, why = huff_meaning.get(a, (None, nm))
            if mean == 'tiles':
                put(a, 'huff-lz-tiles', sz, why, tiles=hl[0], force=True); continue
            put(a, 'huff-no-consumer', sz, nm + ' (Huffman -> LZ77 decodes exactly; no consumer named it)', force=True); continue
    ts = tile_stream(a, sz)
    if ts:
        put(a, 'tile-stream', sz, nm, tiles=ts[0], force=True); continue
    if a in lz_meaning or u8(a) in (0x10, 0x30):
        d = lz77(a) if u8(a) == 0x10 else rl(a)
        if d and fits(d[1], sz):
            mean, why = lz_meaning.get(a, (None, nm))
            if mean in ('tiles', 'obj-tiles'):
                put(a, 'lz-' + mean if u8(a) == 0x10 else 'rl-' + mean, sz, why, tiles=d[0], force=True)
            elif mean == 'metatile-defs':
                put(a, 'lz-metatile-defs', sz, why, maps=1, force=True)
            elif mean in ('map', 'room-map'):
                put(a, ('lz-' if u8(a) == 0x10 else 'rl-') + mean, sz, why, maps=1, force=True)
            elif 'Tiles' in nm:
                put(a, ('lz-' if u8(a) == 0x10 else 'rl-') + 'tiles', sz, nm + ' (owner named by knidl, docs/naming.md:345)', tiles=d[0], force=True)
            elif nm.endswith('Map') or 'TextPage' in nm:
                put(a, ('lz-' if u8(a) == 0x10 else 'rl-') + 'map', sz, nm + ' (owner named by knidl)', maps=1, force=True)
            elif 'Recording' in nm:
                put(a, 'demo-input', sz, nm + ' (credits input demo, segments.txt:1485)', force=True)
            else:
                put(a, ('lz-' if u8(a) == 0x10 else 'rl-') + 'no-consumer', sz, nm + ' (decodes exactly; no consumer named it)', force=True)
            continue
    pb = pal_block(a, sz)
    if pb and (nm.endswith('Palette') or o['seg'] in ('sprite_sheets', 'sprite_sheets_2', 'player_frame_records')):
        put(a, 'palette-block', sz, nm, palettes=max(1, pb // 32), force=a not in gfx); continue
    k = oam_stream(a, sz)
    if k:
        put(a, 'oam-stream', sz, nm, oam=k); continue
    if a in gfx:
        continue
    if o['seg'] == 'player_frame_records' or (o['words'] and o['seg'] in ('sprite_sheets', 'sprite_sheets_2')):
        put(a, 'sprite-record', sz, nm + ' (records of pointers: {oam, palette, tiles[, palette2, tiles2]}, census_sprites.py:26-31)'); continue
    if o['seg'].startswith('room_data'):
        put(a, 'room-data', sz, nm + ' (RoomDef field target, level layout)'); continue
    if 'Recording' in nm:
        put(a, 'demo-input', sz, nm + ' (credits input demo)'); continue
    if nm.startswith('gCutsceneSheet') and sz == 20:
        put(a, 'gfx-header', sz, nm + ' (struct GfxHeader)'); continue
    if u16(a) == 0x1000 and 0 < u16(a + 2) <= 256 and 0 < u16(a + 4) <= 256 and 6 + 2 * u16(a + 2) * u16(a + 4) <= sz + 3:
        put(a, 'bgmap-raw', sz, nm + ' (BG3-header map {0x1000, width %d, height %d}, census_rooms "BG3-header form")' % (u16(a + 2), u16(a + 4)), maps=1); continue
    if ('OamTemplate' in nm or 'Frame' in nm) and o['seg'] in ('sprite_sheets', 'sprite_sheets_2'):
        p = a; k = 0
        while k < 128 and p + 8 <= B + N:
            k += 1; p += 8
            if u16(p - 8) & 0x1000:
                break
        if u16(p - 8) & 0x1000:
            put(a, 'oam-stream', sz, nm + ' (OAM stream of %d entries running past the next label: a shared tail)' % k, oam=k); continue
    if (nm.endswith('Map') or o['seg'] == 'room_bg3_maps') and sz >= 6 and u16(a + 2) and u16(a + 4) and 6 + 2 * u16(a + 2) * u16(a + 4) <= sz + 3:
        put(a, 'bgmap-raw', sz, nm + ' (struct BgMap {u16, width %d, height %d} + raw map, include/room.h:15-21)' % (u16(a + 2), u16(a + 4)), maps=1); continue
    if 'Palette' in nm:
        put(a, 'palette-raw', sz, nm + ' (raw palette, owner named by knidl)', palettes=max(1, sz // 32)); continue
    if 'Tiles' in nm:
        put(a, 'raw-tiles', sz, nm + ' (raw tiles, owner named by knidl)', tiles=rom[a - B:a - B + sz - sz % 32]); continue
    if nm.endswith('Map'):
        put(a, 'map-raw', sz, nm + ' (raw map, owner named by knidl)', maps=1); continue
    unfit.append((a, sz, nm, o['seg']))
if len(sys.argv) > 4:      # objects classified by their referrer (a source line or a record field), from the reference-scan step
    for line in open(sys.argv[4]):
        if line.startswith('#'):
            continue
        a, sz, cls, why, nt, npal = line.rstrip('\n').split('\t'); a = int(a, 16); sz = int(sz)
        kind = {'gfx-palette-ref': 'palette', 'gfx-raw-tiles-ref': 'raw-tiles', 'gfx-oam-ref': 'oam-stream', 'gfx-map-ref': 'map-raw'}[cls]
        put(a, kind, sz, why, tiles=rom[a - B:a - B + sz - sz % 32] if kind == 'raw-tiles' else None, palettes=int(npal), force=True)
        unfit[:] = [u for u in unfit if u[0] != a]
for src, (mode, size, dst, a) in transfer_raw.items():
    if src in SCREEN_MAPS and (src not in gfx or gfx[src]['kind'] == 'raw-tiles'):
        put(src, 'map-raw', size, 'TransferNode %08x mode %d %d B -> %08x, read as a BG map: %s' % (a, mode, size, dst, SCREEN_MAPS[src]),
            maps=1, force=True)
        unfit[:] = [u for u in unfit if u[0] != src]; continue
    if src in gfx:
        continue
    nm = byaddr[src]['name'] if src in byaddr else ''
    if nm.endswith('Map') or 'Tilemap' in nm:
        put(src, 'map-raw', size, 'TransferNode %08x mode %d %d B -> %08x (%s)' % (a, mode, size, dst, nm), maps=1)
    else:
        put(src, 'raw-tiles' if dst < 0x06010000 else 'raw-obj-tiles', size, 'TransferNode %08x mode %d %d B -> %08x %s' % (a, mode, size, dst, nm),
            tiles=rom[src - B:src - B + size - size % 32])
    unfit[:] = [u for u in unfit if u[0] != src]
# ---- outputs ---------------------------------------------------------------------------------------------------------
by = collections.defaultdict(lambda: {'objects': 0, 'bytes': 0, 'tiles': 0, 'distinct': set(), 'palettes': 0, 'maps': 0, 'oam_entries': 0})
allt = set()
with open(os.path.join(outdir, 'objects.tsv'), 'w') as f, open(os.path.join(outdir, 'ranges.tsv'), 'w') as fr:
    f.write('# rom\tbytes\tkind\ttiles\tpalettes\tmaps\toam_entries\tevidence\n')
    for a in sorted(gfx):
        g = gfx[a]; t = g['tiles']
        tl = [t[i:i + 32] for i in range(0, len(t) - 31, 32)] if t else []
        r = by[g['kind']]; r['objects'] += 1; r['bytes'] += g['size']; r['tiles'] += len(tl); r['distinct'].update(tl); allt.update(tl)
        r['palettes'] += g['palettes']; r['maps'] += g['maps']; r['oam_entries'] += g['oam']
        f.write('%08x\t%d\t%s\t%d\t%d\t%d\t%d\t%s\n' % (a, g['size'], g['kind'], len(tl), g['palettes'], g['maps'], g['oam'], g['why']))
        fr.write('%08x\t%d\tgfx-%s\n' % (a, g['size'], g['kind']))
with open(os.path.join(outdir, 'unfit.tsv'), 'w') as f:
    f.write('# rom\tbytes\tlabel\tsegment (graphics-zone objects no format or consumer explains)\n')
    for u in unfit:
        f.write('%08x\t%d\t%s\t%s\n' % u)
with open(os.path.join(outdir, 'tiles.tsv'), 'w') as f:      # every distinct 32-byte tile unit by kind: the strict-coverage denominator (gba #832)
    f.write('# kind\ttile (hex)\n')
    for k in sorted(by):
        for t in sorted(by[k]['distinct']):
            f.write('%s\t%s\n' % (k, t.hex()))
out = {k: dict(v, distinct=len(v['distinct'])) for k, v in by.items()}
out['TOTAL'] = {'objects': len(gfx), 'tiles': sum(v['tiles'] for v in out.values()), 'distinct_tiles_all': len(allt),
                'palettes': sum(v['palettes'] for v in out.values()), 'maps': sum(v['maps'] for v in out.values()),
                'oam_entries': sum(v['oam_entries'] for v in out.values()), 'rooms': len(rooms), 'bg_anim_scripts': len(scripts),
                'bg_anim_frames': anim_frames, 'bg_anim_fades': anim_fades, 'pointer_records': counts['pointer-record'],
                'unfit_objects': len(unfit), 'unfit_bytes': sum(u[1] for u in unfit)}
json.dump(out, open(os.path.join(outdir, 'summary.json'), 'w'), indent=1)
print(json.dumps(out, indent=1))

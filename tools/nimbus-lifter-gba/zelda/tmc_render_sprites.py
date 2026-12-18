#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""BZME01 (The Minish Cap, USA): draw sprite frames from the ROM in the palettes the game pairs with them (Marrow/OPUSB).

  tmc_render_sprites.py ROM BINDINGS.tsv OUTDIR [--anims | --anims-all]

--anims: BINDINGS has the columns anim_kind / anim_values (animations: indices into gSpritePtrs[s].animations; frames: frame indices);
only those frames are drawn, and bindings whose animations cannot be determined statically are left out (review set).
--anims-all: only the rows the survey left as 'all' (frames derived at run time, e.g. the sword's frameIndex from Link's), every frame
drawn in the row's palette. In every mode a frame drawing the placeholder colour 0x7C1F is dropped.
--tail DRAWN_DIR... (after the mode; --any-frames: over every frame the sprite's OAM table or any of its animations names, 0xFF = none,
not only the binding's animations): owner-tail sheets (gba #1079): per binding, the tiles its selected frames upload (or its fixed block)
that no DRAWN_DIR keys (laid_tiles.txt), 16 per row in the binding's own palette bank, OUTDIR/tail/ (reported side by side with the bound-only figure). Mode tiles ('ADDR@N'): tiles code
copies into a frame's cells (the HUD / menu ammo digits), each drawn alone in the row's palette.

Reference zeldaret/tmc beaf1ade (tmc.sha1 = this cart), read as text. A sprite s has gSpritePtrs[s] (080029B4, 16 bytes {animations,
frames, tiles, pad}, include/structures.h:12-17); frame f's tiles are frames[f] = {u8 numTiles, u8, u16 firstTile} (structures.h:6-10)
read from tiles + 32 * firstTile, uploaded to the entity's slot each frame (numTiles 0 = none), and its OAM list is
gFrameObjLists (082F3D74) [s] -> [f] (two levels of u32 offsets from the table start; asm/src/intr.s:1550-1565): u8 count, then
5-byte pieces {s8 x, s8 y, b2, b3, b4} (walker asm/src/intr.s:1566-1650): b2 bits 6-7 shape, 4-5 size, bit 2 hflip, bit 3 vflip;
tile = slot base + b3 + (b4 << 8) (b4 bits 0-1 tile, 2-3 priority, 4-7 palette added to the entity's, or with b2 bit 0 set the
absolute OBJ palette slot: 'tst r3, #1; bicne r0, r0, #0xf000' clears the entity's palette before b4 << 8 is added). Unflipped, a
piece's top-left is (x, y) (adjust table ROM 080B2BE8: [0, 0, w, h] with no flip). OBJ mapping is 1D (DISPCNT OBJ_1D, src/common.c:
504-516), so a w x h piece reads tiles t .. t + w*h - 1.
Palettes (LoadObjPaletteAtIndex, src/color.c:239-256): id >= 0x16: w = gUnk_08133368[id - 0x16] (08133368), colours gGlobalGfxAndPalettes
(085A2E80) + (w & 0xFFFFFF), (w >> 24) & 0xF palettes; ids 0-5 (fixed slots), 6-0x14 (a copy of BG palette id-6) and 0x15 (a fill) depend
on run-time state and are not drawn here (listed in skipped.tsv), except a BINDINGS palette 'room:A:R:N' (an object the room entity
list of area A room R places, ids 6-0x14 = a copy of BG palette N): that room's palette after its chains; N = -1: OBJ slot 5, the
room's BG palette 3 when LoadRoomTileSet copies it.
BINDINGS.tsv: rows (source, entity, sprite_index, gfx_mode, gfx_value, palette_id, file_line, ...) of the pairings the game makes
(definition tables, extra-sprite lists, Link); every (sprite, palette id) pairing of a swap- or per-frame-tile sprite is drawn, one
image per frame, LAYOUT rows at the true piece cells and occluded pieces drawn alone (tools/agb/kirby/oam_layout.py). A piece that adds
b4 >> 4 to the entity's slot is drawn only if the palette id loads that many banks; an absolute piece (b2 bit 0) only for slots 0-5:
0-4 gPalette_0..4 (palette group 11 at game init), 5 the room's BG palette 3 (LoadRoomTileSet copies it after the tileset and tiles
chains, src/playerUtils.c:3825-3831): the frame is drawn with the commonest of the rooms' palettes and each slot-5 piece is drawn alone
again in every other one (pieces drawing the placeholder 0x7C1F left out); other slots are set at run time (frame skipped). Mode figurine (value n): gFigurines[n]'s gfx and its 9 palette banks (palette id column ignored).
Output (Kirby form): OUTDIR/sprites/, pieces/ (+ LAYOUT.tsv each), index.tsv, skipped.tsv, drawn_tiles.txt,
laid_tiles.txt.
"""
import collections, hashlib, os, struct, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'kirby'))
from oam_layout import piece_cells, piece_image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[3]; N = len(rom)
u8 = lambda a: rom[a - B]
s8 = lambda a: struct.unpack_from('<b', rom, a - B)[0]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + N
SPRITEPTRS, MORE, FOL, OBJPAL, GFXPAL = 0x080029B4, 0x08003DD4, 0x082F3D74, 0x08133368, 0x085A2E80
FIXED, GFXGROUPS = 0x08132B30, 0x08100AA8   # gFixedTypeGfxData (data/gfx/fixed_type_gfx.s:9); gGfxGroups (Tally gba #1007)
FIGURINES, PALGROUPS = 0x081281A8, 0x080FF850  # gPaletteGroups (Tally 5c5c577); gFigurines (data/gfx/figurines.s:11), 137 x {pal, gfx, s32 size, 0}; [0] repeats [1]
SHAPE = {(0, 0): (1, 1), (0, 1): (2, 2), (0, 2): (4, 4), (0, 3): (8, 8), (1, 0): (2, 1), (1, 1): (4, 1), (1, 2): (4, 2), (1, 3): (8, 4),
         (2, 0): (1, 2), (2, 1): (1, 4), (2, 2): (2, 4), (2, 3): (4, 8)}
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
NSPRITES = (0x08003E44 - SPRITEPTRS) // 16   # gSpritePtrs runs on into gMoreSpritePtrs (08003DD4, sprites 322-328) up to gUnk_08003E44 (sprite_ptrs.s:1620-1656)
L1 = [u32(FOL + 4 * k) for k in range(512)]
STARTS = sorted(set(x for x in L1 if x))


def nonuniform(t):
    """the coverage rule (tools/agb/kirby/coverage_a7k.py:21): an 8bpp tile is uniform when all its bytes are equal, a 4bpp tile when
    all its pixels (nibbles) are"""
    return len(set(t)) > 1 if len(t) == 64 else len({b & 15 for b in t} | {b >> 4 for b in t}) > 1


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


def obj_palette(pid):
    """the colours LoadObjPaletteAtIndex loads for palette id pid (>= 0x16), as a list of 16-colour banks"""
    w = u32(OBJPAL + 4 * (pid - 0x16)); a = GFXPAL + (w & 0xFFFFFF); n = (w >> 24) & 0xF or 1
    return [[u16(a + 32 * b + 2 * k) for k in range(16)] for b in range(n)]


FRAMEPTRS = sorted({u32(SPRITEPTRS + 16 * k + 4) for k in range((0x08003E44 - SPRITEPTRS) // 16) if isrom(u32(SPRITEPTRS + 16 * k + 4))} |
                   {FIXED})


TILEPTRS = sorted({u32(SPRITEPTRS + 16 * k + 8) for k in range((0x08003E44 - SPRITEPTRS) // 16) if isrom(u32(SPRITEPTRS + 16 * k + 8))} |
                  {FOL, FIXED, GFXPAL, OBJPAL, 0x08324AE4})   # sheet ends: the next sheet or the next known table (gFrameObjLists follows the last)


def frames_len(s):
    """entries code can index: the sprite's frames table runs to the next sprite's (gFixedTypeGfxData 08132B30 ends the last), its OAM
    offsets to the frame data (gFrameObjLists + 0xBC08); a frameIndex set by code (Link's followers, the gust jar) is read unchecked
    (gba #1102)"""
    f = u32(SPRITEPTRS + 16 * s + 4)
    if s >= NSPRITES or not isrom(f) or not L1[s]:
        return nframes(s)
    return max(nframes(s), min((min(x for x in FRAMEPTRS if x > f) - f) // 4, (0xBC08 - L1[s]) // 4))


def nframes(s):
    """entries of sprite s's frame-offset table: up to the next sprite's table or the first frame data an entry points at"""
    if not L1[s]:
        return 0
    nxt = [x for x in STARTS if x > L1[s]]
    lim = nxt[0] if nxt else 1 << 32; k = 0
    while L1[s] + 4 * k < lim and FOL + L1[s] + 4 * k < B + N:
        v = u32(FOL + L1[s] + 4 * k)
        if v > L1[s]:
            lim = min(lim, v)
        k += 1
    return k


def objlist(s, f):
    return FOL + u32(FOL + L1[s] + 4 * f)


layouts = collections.defaultdict(list); index = []; skipped = []; drawn = set(); laid = set(); seen = set()
def emit(st, img, cells):
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, st); os.makedirs(d, exist_ok=True)
    if (st, name) not in seen:
        seen.add((st, name)); im.save(os.path.join(d, name))
        for x, y in cells:
            blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
            if blk.shape[:2] == (8, 8) and len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                layouts[st].append((name, x, y, identity(blk.tobytes())))
    return name


def fixed_block(i):
    """gFixedTypeGfxData[i] (08132B30): count = (d & 0x7F000000) >> 24 16-tile slots from gGlobalGfxAndPalettes + (d & 0xFFFFFC), LZ77
    when d & 1 (LoadFixedGFX / sub_080ADDD8, src/vram.c:68-80, 155-216)"""
    d = u32(FIXED + 4 * i); a = GFXPAL + (d & 0xFFFFFC)
    if d & 1:
        return lz77(a)
    return bytes(rom[a - B:a - B + 32 * 16 * ((d & 0x7F000000) >> 24)])


def common_vram(groups=(16, 23)):
    """OBJ VRAM after LoadGfxGroup(16) and LoadGfxGroup(23) (LoadGfxGroups, src/gameUtils.c:801-809; LoadGfxGroup src/common.c:268-327,
    English: ctrl 7 / 0xF / 1 load), the 'common' graphics enemies (gfx & 0x8000) and objects (gfx_type 2) point into; or after the
    groups given (mode objvram)"""
    vram, ok = bytearray(0x8000), bytearray(0x8000)
    for g in groups:
        p = u32(GFXGROUPS + 4 * g)
        for _ in range(64):
            w0, dest, size = u32(p), u32(p + 4), struct.unpack_from('<i', rom, p + 8 - B)[0]; ctrl = (w0 >> 24) & 0xF
            if ctrl == 0xD:
                break
            if ctrl in (7, 0xF, 1) and 0x06010000 <= dest < 0x06018000:
                src = GFXPAL + (w0 & 0xFFFFFF)
                data = lz77(src) if size < 0 else bytes(rom[src - B:src - B + size])
                if data:
                    o = dest - 0x06010000; n = min(len(data), 0x8000 - o); vram[o:o + n] = data[:n]; ok[o:o + n] = b'\1' * n
            if not (w0 >> 24) & 0x80:
                break
            p += 12
    return bytes(vram), ok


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


def figurine_menu_slots():
    """OBJ palette slots in the figurine viewer: palette groups 11 (game init, src/gameUtils.c:811), 0xB5 (figurineMenu.c:560) and the
    row-8 group of gUnk_08128AD8 (figurineMenu.c:618) replayed from gPaletteGroups (080FF850 {u16 id, u8 dest, u8 count | more << 7})"""
    slots = {}
    for g in (11, 0xB5, u8(0x08128AD8 + 8 * 8)):
        p = u32(PALGROUPS + 4 * g)
        for _ in range(64):
            pid, dest, cnt = u16(p), u8(p + 2), u8(p + 3)
            for j in range((cnt & 0xF) or 16):
                if 16 <= dest + j < 32:
                    slots[dest + j - 16] = [u16(GFXPAL + 32 * (pid + j) + 2 * c) for c in range(16)]
            if not cnt & 0x80:
                break
            p += 4
    return slots


def pal_group(pal, g):
    """LoadPaletteGroup(g) into a 512-colour list"""
    p = u32(PALGROUPS + 4 * g)
    for _ in range(64 if isrom(p) else 0):
        pid, dest, cnt = u16(p), u8(p + 2), u8(p + 3)
        for k in range(16 * ((cnt & 0xF) or 16)):
            if 16 * dest + k < 512:
                pal[16 * dest + k] = u16(GFXPAL + 32 * pid + 2 * k)
        if not cnt & 0x80:
            break
        p += 4


ROOMPAL = {}
def room_palettes(a, r):
    """(palette after the room's tileset + tiles chains, when LoadRoomTileSet copies BG 3 to OBJ slot 5; palette after the map chain too,
    when the room's objects copy BG palettes for ids 6-0x14): palette groups 11, 12, then the chains' palette records"""
    if (a, r) not in ROOMPAL:
        h = u32(0x0811E214 + 4 * a) + 10 * r; tsid = u16(h + 8)
        chains = (u32(u32(0x0810246C + 4 * a) + 4 * tsid), u32(0x0810309C + 4 * a), u32(u32(0x08107988 + 4 * a) + 4 * r))
        pal = [0] * 512; pal_group(pal, 11); pal_group(pal, 12); snaps = []
        for d in chains:
            for _ in range(64 if isrom(d) else 0):
                if not u32(d + 4):
                    pal_group(pal, u32(d) & 0xFFFF)
                if not u32(d) & 0x80000000:
                    break
                d += 12
            snaps.append(list(pal))
        ROOMPAL[(a, r)] = (snaps[1], snaps[2])
    return ROOMPAL[(a, r)]


def obj_slots_after(groups, bg=False):
    """{OBJ slot (or BG bank, bg=True): 16 colours} after LoadPaletteGroup of each group in order"""
    pal = [None] * 512
    for g in groups:
        p = u32(PALGROUPS + 4 * g)
        for _ in range(64 if isrom(p) else 0):
            pid_, dest, cnt = u16(p), u8(p + 2), u8(p + 3)
            for k in range(16 * ((cnt & 0xF) or 16)):
                if 16 * dest + k < 512:
                    pal[16 * dest + k] = u16(GFXPAL + 32 * pid_ + 2 * k)
            if not cnt & 0x80:
                break
            p += 4
    o = 0 if bg else 256
    return {k: pal[o + 16 * k:o + 16 * k + 16] for k in range(16) if pal[o + 16 * k] is not None}


def pidtext(pid):
    if isinstance(pid, tuple) and pid[0] in ('pg', 'bgpg'):
        return '%s %d after palette groups %s' % ('OBJ slot' if pid[0] == 'pg' else 'BG bank', pid[2], ','.join('0x%X' % g for g in pid[1]))
    if isinstance(pid, tuple):
        return ('OBJ slot 5 (BG palette 3 at LoadRoomTileSet)' if pid[3] < 0 else 'BG palette %d' % pid[3]) + ' of area %02x room %d' % pid[1:3]
    return 'palette id 0x%x' % pid


def room_bg3_palettes():
    """BG palette 3 of every room when LoadRoomTileSet copies it to OBJ slot 5 (palette groups 11, 12, then the palette records of the
    tileset and tiles MapDataDefinition chains; tmc_render_rooms.py), commonest first: [(16 colours, 'area a room r'), ...]"""
    group = pal_group
    seen = collections.Counter(); first = {}
    for a in range(0x90):
        hp = u32(0x0811E214 + 4 * a)
        if not isrom(hp):
            continue
        for r in range(64):
            if u16(hp + 10 * r) == 0xFFFF:
                break
            tsid = u16(hp + 10 * r + 8)
            if tsid == 0xFFFF:
                continue
            ts, tl = u32(u32(0x0810246C + 4 * a) + 4 * tsid), u32(0x0810309C + 4 * a)
            if not (isrom(ts) and isrom(tl)):
                continue
            pal = [0] * 512; group(pal, 11); group(pal, 12)
            for d in (ts, tl):
                for _ in range(64):
                    if not u32(d + 4):
                        group(pal, u32(d) & 0xFFFF)
                    if not u32(d) & 0x80000000:
                        break
                    d += 12
            k = tuple(pal[48:64]); seen[k] += 1; first.setdefault(k, 'area %02x room %d' % (a, r))
    return [(list(k), first[k]) for k, _ in seen.most_common()]


SLOT5 = room_bg3_palettes()
COMMON = None
def anim_frames(s, anims):
    """frame indices of animations anims of sprite s: gSpritePtrs[s].animations[a] -> Frame records {index, duration, flags, end}
    ended by byte 3 bit 7 (include/sprite.h:6-25)"""
    if s >= NSPRITES or not isrom(u32(SPRITEPTRS + 16 * s)):
        return None
    tab = u32(SPRITEPTRS + 16 * s); out = set()
    for a in anims:
        p = u32(tab + 4 * a)
        if not isrom(p):
            return None
        for k in range(256):
            out.add(u8(p + 4 * k))
            if u8(p + 4 * k + 3) & 0x80:
                break
    return out


def draw_sprite(s, pid, what, mode, value, only=None):
    """mode swap / link: each frame's own tiles (gSpritePtrs[s].frames, uploaded to the slot); fixed: the gFixedTypeGfxData[value] block
    at the slot base for every frame; common: OBJ VRAM from tile value (gfx & 0x3FF) on"""
    global COMMON
    if mode in ('swap', 'link'):
        if s >= NSPRITES:
            skipped.append((what, 'sprite index outside gSpritePtrs (%d entries)' % NSPRITES)); return
        a = SPRITEPTRS + 16 * s; frames, tiles = u32(a + 4), u32(a + 8)
        if not (isrom(frames) and isrom(tiles)):
            skipped.append((what, 'sprite %d has no per-frame tiles in gSpritePtrs' % s)); return
        sheet_end = min([x for x in TILEPTRS if x > tiles] + [B + N])
        def src_of(f):
            nt, first = u8(frames + 4 * f), u16(frames + 4 * f + 2)
            if not nt or tiles + 32 * (first + nt) > sheet_end:   # a frame past the sprite's sheet (read beyond its real frames): not drawn
                return None
            return (bytes(rom[tiles + 32 * first - B:tiles + 32 * (first + nt) - B]), None, '%08x+%d' % (tiles + 32 * first, 32 * nt))
    elif mode == 'fixed':
        blk = fixed_block(value)
        if not blk:
            skipped.append((what, 'gFixedTypeGfxData[%d] does not decode' % value)); return
        def src_of(f, blk=blk):
            return (blk, None, 'gFixedTypeGfxData[%d]' % value)
    elif mode == 'common':
        if COMMON is None:
            COMMON = common_vram()
        vram, ok = COMMON; base = 32 * (value & 0x3FF)
        def src_of(f, vram=vram, ok=ok, base=base):
            return (vram[base:], ok[base:], 'OBJ VRAM tile %d on (gfx groups 16, 23)' % (value & 0x3FF))
    elif mode == 'objvram':                                   # 'G1,G2,..@T': OBJ VRAM after those gfx groups, from tile T (menu / screen draws)
        groups, t0 = value.split('@'); vram, ok = common_vram(tuple(int(g, 0) for g in groups.split(','))); base = 32 * int(t0, 0)
        def src_of(f, vram=vram, ok=ok, base=base):
            return (vram[base:], ok[base:], 'OBJ VRAM tile %s on (gfx groups %s)' % (t0, groups))
    elif mode == 'figurine':                                  # figurineMenu.c:375-388: gfx (LZ77 when size < 0) to OBJ tile 0x200, the
        fpal, fgfx, fsize = u32(FIGURINES + 16 * value), u32(FIGURINES + 16 * value + 4), struct.unpack_from('<i', rom, FIGURINES + 16 * value + 8 - B)[0]
        blk = lz77(fgfx) if fsize < 0 else bytes(rom[fgfx - B:fgfx - B + fsize])
        if not blk:
            skipped.append((what, 'figurine %d graphics do not decode' % value)); return
        def src_of(f, blk=blk):                               # slot base of DrawDirect's attr 0xd4 << 7 (tile 0x200, palette 6)
            return (blk, None, 'gFigurines[%d] gfx %08x' % (value, fgfx))
    elif mode != 'tiles':
        skipped.append((what, 'graphics mode %s not drawn here' % mode)); return
    absolute = {k: [u16(GFXPAL + 32 * k + 2 * c) for c in range(16)] for k in range(5)}
    absolute[5] = SLOT5[0][0]
    if isinstance(pid, tuple) and pid[0] in ('pg', 'bgpg'):   # 'pg:G1,G2:N': OBJ slot N after those palette groups (a menu's state);
        slots = obj_slots_after(pid[1], pid[0] == 'bgpg')     # 'bgpg:..:N' BG bank N (tiles mode: code-copied BG tiles)
        if pid[2] not in slots:
            skipped.append((what, 'OBJ slot %d is not loaded by palette groups %s' % (pid[2], pid[1]))); return
        banks = []
        for k in range(pid[2], 16):
            if k not in slots:
                break
            banks.append(slots[k])                            # relative +n reads slot N + n
        absolute = dict(slots)
    elif isinstance(pid, tuple):                              # 'room:A:R:N': ids 6-0x14 copy BG palette N of the room the object is in
        tiles_pal, room_pal = room_palettes(pid[1], pid[2])
        banks = [tiles_pal[48:64] if pid[3] < 0 else room_pal[16 * pid[3]:16 * pid[3] + 16]]; absolute[5] = tiles_pal[48:64]
    elif mode == 'figurine':                                    # LoadPalettes(fig->pal, 0x16, 9): 9 banks at OBJ palette 6, the base
        banks = [[u16(fpal + 32 * k + 2 * c) for c in range(16)] for k in range(9)]
        absolute = figurine_menu_slots()
        absolute.update({6 + k: b for k, b in enumerate(banks)})
    elif pid >= 0x16:
        banks = obj_palette(pid)
    elif 0 <= pid <= 4:                                       # OBJ slots 0-4: gPalette_0..4 from palette group 11 at game init
        banks = [[u16(GFXPAL + 32 * k + 2 * c) for c in range(16)] for k in range(pid, 5)]
    else:
        skipped.append((what, 'palette id 0x%x is a run-time slot (5 = a copy of BG palette 3, 6-0x14 BG copies, 0x15 fill)' % pid)); return
    if mode == 'tiles':                                       # 'ADDR@N': N tiles copied into a frame's cells by code (digits), each drawn
        addr, n = value.split('@'); addr, n = int(addr, 0), int(n, 0)  # alone in bank 0 of the palette (one LAYOUT row each)
        cols = banks[0]; lut1 = np.zeros((16, 4), np.uint8)
        for k, c in enumerate(cols):
            lut1[k] = rgba(c, k)
        for t in range(n):
            tb = bytes(rom[addr + 32 * t - B:addr + 32 * t + 32 - B]); d = np.frombuffer(tb, np.uint8)
            blk = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
            if any(cols[v] == 0x7C1F for v in np.unique(blk).tolist() if v):
                skipped.append((what + ' tile %d' % t, 'draws the placeholder colour 0x7C1F')); continue
            def rgba1(b, lut1=lut1):
                o = lut1[np.clip(b, 0, 15)]; o[b <= 0] = 0
                return o
            pimg, pc, lt = piece_image(blk, {(0, 0): tb}, rgba1); laid.update(lt); drawn.add(tb)
            index.append(('piece', what + ' tile %d' % t, '%08x+%d' % (addr, 32 * t), pidtext(pid), 'pieces/' + emit('pieces', pimg, pc)))
        return
    lut = np.zeros((512, 4), np.uint8)                       # banks 0-15 the entity's (relative), 16-31 OBJ slots 0-15 (absolute)
    for b, cols in list(enumerate(banks[:16])) + [(16 + k, v) for k, v in absolute.items()]:
        for k, c in enumerate(cols):
            lut[16 * b + k] = rgba(c, k)
    def rgba_of(blk):
        o = lut[np.clip(blk, 0, 511)]; o[(blk <= 0) | (blk % 16 == 0)] = 0
        return o
    done = set(); tail = {}
    nf = max(nframes(s), max(only) + 1) if only else frames_len(s)   # frame f is read at the table start + 4f, unchecked
    for f in range(nf):
        if only is not None and f not in only:
            continue                                         # a frame this entity's animations never show
        got = src_of(f)
        if not got:
            continue
        buf, okb, label = got; nt = len(buf) // 32
        if TAIL:                                              # owner-tail: the tiles this bound frame uploads that no set drew
            if mode in ('swap', 'link', 'fixed', 'figurine'):
                for k in range(nt):
                    t = bytes(buf[32 * k:32 * k + 32])
                    if t not in DRAWN_BEFORE and nonuniform(t):
                        tail.setdefault(t, None)
            continue
        ol = objlist(s, f)
        if not isrom(ol):
            continue
        cnt = u8(ol)
        key = (ol, label)
        if key in done or cnt == 0:
            continue
        done.add(key)
        pieces = []; bad = ''
        for k in range(cnt):
            p = ol + 1 + 5 * k
            x, y, b2, b3, b4 = s8(p), s8(p + 1), u8(p + 2), u8(p + 3), u8(p + 4)
            w, h = SHAPE.get(((b2 >> 6) & 3, (b2 >> 4) & 3), (0, 0))
            if not w:
                bad = 'piece %d shape %d' % (k, b2 >> 6); break
            bank = b4 >> 4
            if b2 & 1:
                if bank not in absolute:
                    bad = 'piece %d uses absolute OBJ palette slot %d, set at run time' % (k, bank); break
                bank += 16
            elif bank >= len(banks):
                bad = 'piece %d uses palette +%d the binding does not load' % (k, bank); break
            t0 = b3 + ((b4 & 3) << 8)
            if t0 + w * h > nt or (okb is not None and not all(okb[32 * t0:32 * (t0 + w * h)])):
                bad = 'piece %d reads tiles %d..%d, outside the %d tiles its graphics give' % (k, t0, t0 + w * h - 1, nt); break
            pieces.append((x, y, w, h, b2 & 4, b2 & 8, t0, bank))
        if bad:
            skipped.append((what + ' frame %d' % f, bad)); continue
        x0 = min(p[0] for p in pieces); y0 = min(p[1] for p in pieces)
        x1 = max(p[0] + 8 * p[2] for p in pieces); y1 = max(p[1] + 8 * p[3] for p in pieces)
        idx = np.zeros((y1 - y0, x1 - x0), np.int16); parts = []; pend = []
        for x, y, w, h, hf, vf, t0, bank in pieces:
            blk = np.zeros((8 * h, 8 * w), np.int16); raws = {}
            for k in range(w * h):
                tb = buf[32 * (t0 + k):32 * (t0 + k) + 32]; pend.append(tb)
                d = np.frombuffer(tb, np.uint8); cx, cy = k % w, k // w
                blk[8 * cy:8 * cy + 8, 8 * cx:8 * cx + 8] = np.stack([d & 15, d >> 4], -1).reshape(8, 8)
                raws[(8 * (w - 1 - cx if hf else cx), 8 * (h - 1 - cy if vf else cy))] = tb
            if hf: blk = blk[:, ::-1]
            if vf: blk = blk[::-1, :]
            blk = np.where(blk > 0, blk + 16 * bank, 0); parts.append((x - x0, y - y0, blk, raws))
            sub = idx[y - y0:y - y0 + 8 * h, x - x0:x - x0 + 8 * w]
            idx[y - y0:y - y0 + 8 * h, x - x0:x - x0 + 8 * w] = np.where(sub > 0, sub, blk)   # an earlier piece is on top
        img = rgba_of(idx)
        if ((img[..., 3] > 0) & (img[..., 0] == 255) & (img[..., 1] == 0) & (img[..., 2] == 255)).any():
            skipped.append((what + ' frame %d' % f, 'draws the placeholder colour 0x7C1F (not a palette this frame is shown in)')); continue
        cells, occluded, lt = piece_cells(img, parts, rgba_of); laid.update(lt); drawn.update(pend)
        name = emit('sprites', img, cells)
        row = (what + ' frame %d' % f, 'sprite %d %s' % (s, label), pidtext(pid))
        index.append(('sprite',) + row + ('sprites/' + name,))
        for n in occluded:
            pimg, pc, lt = piece_image(parts[n][2], parts[n][3], rgba_of); laid.update(lt)
            index.append(('piece',) + row + ('pieces/' + emit('pieces', pimg, pc),))
        if mode != 'figurine' and not isinstance(pid, tuple):  # a room row has its own slot 5
            for n, pc5 in enumerate(pieces):
                if pc5[7] != 16 + 5:
                    continue
                used = set(int(v) % 16 for v in np.unique(parts[n][2]) if v > 0)
                for cols, room in SLOT5[1:]:
                    if any(cols[u] == 0x7C1F for u in used):
                        continue
                    lut5 = lut.copy()
                    for k, c in enumerate(cols):
                        lut5[16 * 21 + k] = rgba(c, k)
                    def rgba5(blk, lut5=lut5):
                        o = lut5[np.clip(blk, 0, 511)]; o[(blk <= 0) | (blk % 16 == 0)] = 0
                        return o
                    pimg, pc, lt = piece_image(parts[n][2], parts[n][3], rgba5); laid.update(lt)
                    index.append(('piece', row[0], row[1], row[2] + ', slot 5 = BG palette 3 of ' + room, 'pieces/' + emit('pieces', pimg, pc)))
    if TAIL and tail:                                         # 16 per row in the binding's own bank (bank 0 of its palette)
        keep = []
        for t in tail:
            d = np.frombuffer(t, np.uint8); v = set(np.stack([d & 15, d >> 4], -1).reshape(-1).tolist()) - {0}
            if banks and all(banks[0][c] != 0x7C1F for c in v):
                keep.append(t)
        if keep:
            rows_ = (len(keep) + 15) // 16; cols_ = min(16, len(keep))
            idx = np.zeros((8 * rows_, 8 * cols_), np.int16); cells = []
            for n, t in enumerate(keep):
                d = np.frombuffer(t, np.uint8); x, y = 8 * (n % 16), 8 * (n // 16)
                idx[y:y + 8, x:x + 8] = np.stack([d & 15, d >> 4], -1).reshape(8, 8); cells.append((x, y))
                laid.add(t); drawn.add(t)
            name = emit('tail', rgba_of(idx), cells)
            index.append(('tail', what, '%d uploaded tiles no set drew' % len(keep), pidtext(pid), 'tail/' + name))


TAIL = '--tail' in sys.argv
ANYF = '--any-frames' in sys.argv                          # tail over every frame the sprite's OAM table or any animation names                                 # owner-tail (gba #1079): DRAWN_DIRs follow --tail
DRAWN_BEFORE = set()
if TAIL:
    for d_ in sys.argv[sys.argv.index('--tail') + 1:]:
        for line in open(os.path.join(d_, 'laid_tiles.txt')):          # tiles some set already keys
            DRAWN_BEFORE.add(bytes.fromhex(line.strip()))
if ANYF:
    sys.argv.remove('--any-frames')
ANIMS = len(sys.argv) > 4 and sys.argv[4] in ('--anims', '--anims-all')   # BINDINGS carries the survey's anim_kind / anim_values columns
ALL_ONLY = len(sys.argv) > 4 and sys.argv[4] == '--anims-all'             # only the rows the survey left as 'all': every frame drawn
pairs = collections.OrderedDict()
for l in open(sys.argv[2]):
    if l.startswith('#') or l.startswith('source\t'):
        continue
    f = l.rstrip('\n').split('\t')
    if len(f) < 7:
        continue
    try:
        s = int(f[2], 0)
        if f[5].startswith('room:'):
            pid = ('room',) + tuple(int(x, 0) for x in f[5].split(':')[1:])
        elif f[5].startswith('pg:') or f[5].startswith('bgpg:'):
            kind, gs, n = f[5].split(':'); pid = (kind, tuple(int(g, 0) for g in gs.split(',')), int(n, 0))
        else:
            pid = int(f[5], 0)
        value = f[4] if f[3] in ('objvram', 'tiles') else int(f[4], 0) if f[3] in ('fixed', 'common', 'figurine') else 0
    except ValueError:
        continue
    if f[3] == 'none':
        continue                                                # the definition loads no graphics (gfx 0 / type 0)
    akind, avals = (f[9], f[10]) if len(f) > 10 else ('', '')   # survey columns anim_kind, anim_values (bindings_*_anims.tsv)
    mode = f[3] if f[3] in ('fixed', 'common', 'figurine', 'objvram', 'tiles') else 'swap'      # swap, link, parent: the sprite's own per-frame tiles (vram.c:219-238,
                                                                # physics.c:635-647 multi-part sub-sprites)
    if ALL_ONLY:
        if akind != 'all':
            continue
        akind, avals = '', ''                                   # every frame of the sprite, in this binding's palette
    elif ANIMS and akind not in ('animations', 'frames'):
        continue                                                # animations unknown statically: left to the review set
    akey = (akind, avals) if ANIMS else ('', '')
    pairs.setdefault((s, pid, mode, value, akey), []).append('%s %s (%s)' % (f[0], f[1], f[6]))
for (s, pid, mode, value, (akind, avals)), who in pairs.items():
    what = 'sprite %d %s %s %s%s [%s%s]' % (s, pidtext(pid), mode, value, ' %s %s' % (akind, avals) if akind else '', who[0],
                                                    ' +%d more' % (len(who) - 1) if len(who) > 1 else '')
    if not 0 <= s < 512:
        skipped.append((what, 'sprite index outside gFrameObjLists (512 entries)')); continue
    only = None
    if akind:
        vals = [int(v) for v in avals.split(',') if v.strip()]
        only = set(vals) if akind == 'frames' else anim_frames(s, vals)
        if only is None:
            skipped.append((what, 'animation table of sprite %d not in gSpritePtrs' % s)); continue
    if ANYF and TAIL and s < NSPRITES and s != 322:          # gba #1114: sprite 322's shared UI/item tiles stay out of the any-frame tail
        tab = u32(SPRITEPTRS + 16 * s); named = set(range(frames_len(s)))
        for a_ in range(256 if isrom(tab) else 0):
            p_ = u32(tab + 4 * a_)
            if not isrom(p_):
                break
            for k_ in range(64):
                if u8(p_ + 4 * k_) != 0xFF:
                    named.add(u8(p_ + 4 * k_))
                if u8(p_ + 4 * k_ + 3) & 0x80:
                    break
        if s == 322:                                          # button-text frames of the other languages (gUnk_080C9044: English 146 ->
            named -= set(range(131, 147)) | set(range(163, 242))   # 147-162, ui.c:783-787): foreign, not drawn (gba #1079)
        only = named
    draw_sprite(s, pid, what, mode, value, only)
for st, rows in layouts.items():
    with open(os.path.join(OUT, st, 'LAYOUT.tsv'), 'w') as fo:
        fo.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
        for r in rows:
            fo.write('%s\t%d\t%d\t%016x\n' % r)
os.makedirs(OUT, exist_ok=True)
for fn, ts in (('drawn_tiles.txt', drawn), ('laid_tiles.txt', laid)):
    with open(os.path.join(OUT, fn), 'w') as fo:
        for t in sorted(ts):
            fo.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as fo:
    fo.write('# kind\titem\ttiles\tpalette\tfile\n')
    for r in index:
        fo.write('\t'.join(r) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as fo:
    fo.write('# item\treason\n')
    for r in skipped:
        fo.write('\t'.join(r) + '\n')
print('pairings', len(pairs), 'frames drawn', sum(1 for r in index if r[0] == 'sprite'), 'images', len(seen), 'skipped', len(skipped),
      'tiles drawn', len(drawn), 'laid', len(laid))
print(collections.Counter(r[1].split(' (')[0][:50] for r in skipped).most_common(8))

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""BZME01 (The Minish Cap, USA): draw every room's background layers from the ROM, as the room loader builds them (Marrow/OPUSB).

  tmc_render_rooms.py ROM OUTDIR [--bganim | --metatiles | --tilesets | --unreached DRAWN_DIR...]

Reference: zeldaret/tmc beaf1ade (tmc.sha1 b4bd50e4 = this cart), read as text. Per area a (0..0x8F) and room r of gAreaRoomHeaders[a]
(0811E214; 10-byte RoomHeader {map_x, map_y, pixel_width, pixel_height, tileSet_id}, ended by map_x 0xFFFF, tileSet_id 0xFFFF skipped;
include/area.h:85-92, src/gameUtils.c:548-570) the room's resources are tileSet = gAreaTileSets[a][tileSet_id] (0810246C), tiles =
gAreaTiles[a] (0810309C), map = gAreaRoomMaps[a][r] (08107988). Each is a chain of 12-byte MapDataDefinitions {src (bit 31 = another
follows), dest, size (bit 31 = LZ77)} over gMapData 08324AE4; a NULL dest is LoadPaletteGroup(src & 0xFFFF) then sub_080533CC (BG colours
32-36 = OBJ colours 288-292) (LoadMapData, src/beanstalkSubtask.c:140-163; src/gameUtils.c:823-832). A room is replayed into a fresh
memory model in the game's order: palette groups 11 and 12 (LoadGfxGroups, src/gameUtils.c:801-814), the tileset chain, the tiles chain
(LoadRoomTileSet, src/playerUtils.c:3810-3836), the map chain (LoadRoomGfx :3858-3880). LoadPaletteGroup (src/common.c:226-240): entries
{u16 paletteId, u8 dest, u8 count (& 0xF, 0 = 16; bit 7 = another follows)} from gPaletteGroups (080FF850: [0] = 0, [11] = the
pal_0 x2 group of data/gfx/palette_groups.s:3501-3503, [28] = pal_354; 207 entries), colours from
gGlobalGfxAndPalettes (085A2E80) + paletteId * 32.
Layers (SetBGDefaults / gUnk_080B77C0, src/beanstalkSubtask.c:132-137, src/backgroundAnimations.c:2523): bottom = BG2 char base 0
(06000000), top = BG1 char base 1 (06004000), 4bpp; AREA_MINISH_HOUSE_INTERIORS (0x20) and AREA_TOWN_MINISH_HOLES (0x2D): bottom 8bpp, top
off (src/playerUtils.c:3926-3933). MapLayer (include/map.h:43-78): mapData +0x4, subTiles +0x7004; gMapBottom 02025EB0, gMapTop 0200B650
(linker.ld). A metatile map (bottom mapData[0] != 0xFFFF) holds (width/16) x (height/16) u16 metatile numbers; metatile v draws
subTiles[4v..4v+3] as TL, TR, BL, BR (RenderMapLayerToSubTileMap, src/beanstalkSubtask.c:1015-1093); values >= 0x4000 are run-time special
tiles (not drawn, counted). Otherwise (bitmap rooms, :3872-3879) the layer is the GBA screen entries of gMapDataBottomSpecial (02019EE0) /
gMapDataTopSpecial (02002F00) in 32x32 blocks, each drawn as its own image.
A layer is drawn only when every tile its cells name and every colour they use was loaded (else skipped.tsv). Output (Kirby form):
OUTDIR/rooms/<sha1-16>.png + LAYOUT.tsv (every full 8x8 block, FNV-1a 64 of RGBA, transparent zeroed), index.tsv, skipped.tsv,
drawn_tiles.txt / laid_tiles.txt (tile bytes as hex: 32 bytes 4bpp, 64 bytes 8bpp, the inventory's tiles.tsv keys).
--bganim: background animations instead of rooms. LoadBgAnimations(gArea.pCurrentRoomInfo->bg_anim) (src/playerUtils.c:3834) runs the
list gUnk_080B755C[area] (080B755C, u16 indices ending 0xFFFF; src/gameUtils.c:564) of gUnk_080B7278 (080B7278) frame lists {gfx, timer}
(NULL gfx ends) of BgAnimationGfx records {u16 vramOffset, u8 gfxSize, u8 flags, u32 gfxOffset} (include/backgroundAnimations.h:12-17)
that LoadBgAnimationGfx (src/backgroundAnimations.c:2420-2438) copies, gGlobalGfxAndPalettes + gfxOffset, to VRAM 06000000 +
vramOffset (gfxSize tiles) or, flag 0x10, as gfxSize palettes at vramOffset >> 5; a negative record word means another follows. Per
area and tileset, after the room's loads and every animation's frame 0, each frame k of animation A is applied and a sheet of the
metatiles (placed or not) whose sub-tiles read A's VRAM range or use its palettes is drawn, OUTDIR/bganim/ (+ LAYOUT.tsv), once per
distinct room palette state; left out: a metatile drawing the placeholder colour 0x7C1F, using a BG bank the room's chains (or the
animation) never write, or an empty definition (0, 0, 0, 0); sheets at a 24-pixel stride (gba #1045).
--metatiles: instead, every metatile definition each tileset loads (placed in a room or not; gba #953), per area, tileset and room
palette state, 256 to a sheet, OUTDIR/metatiles/.
--tilesets: the rooms whose tileset manager (Hyrule Town / Festival Town, Minish Village) swaps tile chunks by screen region: for every
scroll position (8 px steps) the group each slot's first on-screen region selects (CheckRegionsOnScreen; positions where a slot has
none are not used), and per group combination the room layers over the metatile cells visible from those positions only,
OUTDIR/tilesets/. Those rooms are left out of the other modes.
--unreached: owner-tail sheets (gba #1079, Taiketsu render_unreached): per area, tileset and room palette state, the BG tiles its chains
load, and the tiles its area's BG animations copy in, that no DRAWN_DIR/drawn_tiles.txt lists, 16 per row, in each BG bank the room's chains write, OUTDIR/unreached/ (reported side by
side with the bound-only figure).
"""
import collections, hashlib, itertools, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]; N = len(rom)
u8 = lambda a: rom[a - B]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + N
MAPDATA, GFXPAL, PALGROUPS = 0x08324AE4, 0x085A2E80, 0x080FF850
TILESETS, TILES, ROOMMAPS, ROOMHDRS = 0x0810246C, 0x0810309C, 0x08107988, 0x0811E214
MAP_BOTTOM, MAP_TOP, SPECIAL_BOTTOM, SPECIAL_TOP = 0x02025EB0, 0x0200B650, 0x02019EE0, 0x02002F00
BITMAP_8BPP = {0x20, 0x2D}
BGANIM_AREAS, BGANIM_LISTS = 0x080B755C, 0x080B7278
BGANIM = len(sys.argv) > 3 and sys.argv[3] == '--bganim'
METATILES = len(sys.argv) > 3 and sys.argv[3] == '--metatiles'
TILE_VARIANTS = len(sys.argv) > 3 and sys.argv[3] == '--tilesets'
UNREACHED = len(sys.argv) > 3 and sys.argv[3] == '--unreached'    # owner-tail sheets (gba #1079): DRAWN_DIRS follow
DRAWN_BEFORE = set()
if UNREACHED:
    for d_ in sys.argv[4:]:
        for line in open(os.path.join(d_, 'drawn_tiles.txt')):
            DRAWN_BEFORE.add(bytes.fromhex(line.strip()))
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1


def nonuniform(t):
    """the coverage rule (tools/agb/kirby/coverage_a7k.py:21): an 8bpp tile is uniform when all its bytes are equal, a 4bpp tile when
    all its pixels (nibbles) are"""
    return len(set(t)) > 1 if len(t) == 64 else len({b & 15 for b in t} | {b >> 4 for b in t}) > 1


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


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


class Mem:
    """BG VRAM (06000000, 0x10000), EWRAM (02000000, 0x40000) and the 512-colour palette buffer, with a 'loaded' flag per byte/colour"""
    def __init__(self):
        self.vram, self.vok = bytearray(0x10000), bytearray(0x10000)
        self.ew, self.eok = bytearray(0x40000), bytearray(0x40000)
        self.pal, self.pok = [0] * 512, [False] * 512
        self.cbanks = set()                                     # BG banks a MapDataDefinition chain's palette group wrote

    def write(self, dest, data):
        if 0x06000000 <= dest < 0x06010000:
            o = dest - 0x06000000; n = min(len(data), 0x10000 - o); self.vram[o:o + n] = data[:n]; self.vok[o:o + n] = b'\1' * n
        elif 0x02000000 <= dest < 0x02040000:
            o = dest - 0x02000000; n = min(len(data), 0x40000 - o); self.ew[o:o + n] = data[:n]; self.eok[o:o + n] = b'\1' * n

    def u16s(self, addr, n):
        o = addr - 0x02000000
        return struct.unpack_from('<%dH' % n, self.ew, o), all(self.eok[o:o + 2 * n])

    def palette_group(self, g):
        p = u32(PALGROUPS + 4 * g)
        for _ in range(64):
            pid, dest, cnt = u16(p), u8(p + 2), u8(p + 3)
            n = (cnt & 0xF) or 16
            for k in range(16 * n):
                if 16 * dest + k < 512:
                    self.pal[16 * dest + k] = u16(GFXPAL + 32 * pid + 2 * k); self.pok[16 * dest + k] = True
            if not cnt & 0x80:
                break
            p += 4

    def chain(self, d):
        """LoadMapData: returns a list of problems (undecodable streams), empty if the chain loads cleanly"""
        bad = []
        for _ in range(64):
            src, dest, size = u32(d), u32(d + 4), u32(d + 8)
            if dest:
                a = MAPDATA + (src & 0x7FFFFFFF)
                if size & 0x80000000:
                    data = lz77(a) if isrom(a) else None
                    if data is None:
                        bad.append('stream at %08x does not decode' % a)
                    else:
                        self.write(dest, data)
                else:
                    self.write(dest, rom[a - B:a - B + size])
            else:
                self.palette_group(src & 0xFFFF); self.cbanks |= group_banks(src & 0xFFFF)
                for k in range(5):                              # sub_080533CC
                    self.pal[32 + k] = self.pal[288 + k]; self.pok[32 + k] = self.pok[288 + k]
            if not src & 0x80000000:
                break
            d += 12
        return bad


def rgba(c):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 255)


layouts = []; index = []; skipped = []; drawn = set(); seen = set()
def draw_entries(mem, ents, w, h, cb, bpp8):
    """ents: h x w GBA screen entries; returns (idx image, tiles read, problem)"""
    idx = np.zeros((8 * h, 8 * w), np.int16); tiles = set()
    for ty in range(h):
        for tx in range(w):
            e = ents[ty * w + tx]
            if e is None:
                continue                                        # a cell outside the drawn region
            tn = e & 0x3FF
            sz = 64 if bpp8 else 32; a = cb + sz * tn
            if a + sz > 0x10000 or not all(mem.vok[a:a + sz]):
                return None, None, 'cell %d,%d names tile %d (VRAM %05x) the room never loads' % (tx, ty, tn, a)
            t = bytes(mem.vram[a:a + sz]); tiles.add(t)
            if bpp8:
                blk = np.frombuffer(t, np.uint8).reshape(8, 8).astype(np.int16)
            else:
                d = np.frombuffer(t, np.uint8); blk = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
                blk = np.where(blk > 0, blk + 16 * (e >> 12), 0)
            if e & 0x400: blk = blk[:, ::-1]
            if e & 0x800: blk = blk[::-1, :]
            idx[8 * ty:8 * ty + 8, 8 * tx:8 * tx + 8] = blk
    return idx, tiles, ''


def emit(mem, idx, tiles, what, src, sub='rooms'):
    used = set(np.unique(idx).tolist()) - {0}
    miss = sorted(u for u in used if not mem.pok[u])
    if miss:
        skipped.append((what, 'uses colours the room never loads: %s' % miss[:8])); return
    lut = np.array([rgba(mem.pal[i]) for i in range(256)], np.uint8)
    img = lut[idx]; img[idx == 0] = 0
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, sub); os.makedirs(d, exist_ok=True)
    if name not in seen:
        seen.add(name); im.save(os.path.join(d, name))
        for y in range(0, img.shape[0] - 7, 8):
            for x in range(0, img.shape[1] - 7, 8):
                blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
                if len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(blk.tobytes())))
    drawn.update(tiles)
    index.append(('room-layer' if sub == 'rooms' else sub, what, src, sub + '/' + name))


def anim_frames(i):
    """gUnk_080B7278[i]: a list of frames, each a list of (vramOffset, gfxSize, is_palette, src address)"""
    f = u32(BGANIM_LISTS + 4 * i); out = []
    for _ in range(64):
        g = u32(f)
        if not g:
            break
        recs = []
        for _ in range(16):
            w = u32(g); recs.append((w & 0xFFFF, (w >> 16) & 0xFF, bool(w >> 28 & 1), GFXPAL + u32(g + 4)))
            if not w >> 31:
                break
            g += 8
        out.append(recs); f += 8
    return out


def apply_frame(mem, recs):
    for off, size, is_pal, src in recs:
        if is_pal:
            for k in range(16 * size):
                if off // 2 + k < 512:
                    mem.pal[off // 2 + k] = u16(src + 2 * k); mem.pok[off // 2 + k] = True
        else:
            mem.write(0x06000000 + off, rom[src - B:src - B + 32 * size])


def hits(addr, ranges):
    return any(s0 < addr + 32 and addr < e1 for s0, e1 in ranges)


def clone(mem):
    m = Mem(); m.vram, m.vok, m.ew, m.eok = bytearray(mem.vram), bytearray(mem.vok), bytearray(mem.ew), bytearray(mem.eok)
    m.pal, m.pok = list(mem.pal), list(mem.pok); m.cbanks = set(mem.cbanks)
    return m


def bganim(mem, a, what, src):
    lst = u32(BGANIM_AREAS + 4 * a)
    ids = []
    while lst and len(ids) < 16 and u16(lst + 2 * len(ids)) != 0xFFFF:
        ids.append(u16(lst + 2 * len(ids)))
    if not ids:
        return
    anims = {i: anim_frames(i) for i in ids}
    base = clone(mem)
    for i in ids:
        if anims[i]:
            apply_frame(base, anims[i][0])
    for i in ids:
        tiles_hit, pals_hit = [], set()
        for recs in anims[i]:
            for off, size, is_pal, _ in recs:
                if is_pal:
                    pals_hit.update(range(off // 32, off // 32 + size))
                else:
                    tiles_hit.append((off, off + 32 * size))
        for lname, layer, cb in (('bottom', MAP_BOTTOM, 0x0000), ('top', MAP_TOP, 0x4000)):
            st, _ = mem.u16s(layer + 0x7004, 0x2000); lo = layer + 0x7004 - 0x02000000
            sel = []
            for v in range(0x800):
                if not all(mem.eok[lo + 8 * v:lo + 8 * v + 8]):
                    continue
                es = st[4 * v:4 * v + 4]
                if v and not any(es):
                    continue                                    # an empty definition (gba #1045)
                if any(hits(cb + 32 * (e & 0x3FF), tiles_hit) or (e >> 12) in pals_hit for e in es):
                    sel.append(v)
            if not sel:
                continue
            for k, recs in enumerate(anims[i]):
                m = clone(base); apply_frame(m, recs)
                sheet(m, st, sel, cb, '%s %s bg anim %d frame %d' % (what, lname, i, k), src, 'bganim', base.cbanks | pals_hit)


def group_banks(g):
    """the BG banks (0-15) LoadPaletteGroup(g) writes"""
    p = u32(PALGROUPS + 4 * g); out = set()
    for _ in range(64 if isrom(p) else 0):
        dest, cnt = u8(p + 2), u8(p + 3)
        out |= {b for b in range(dest, dest + ((cnt & 0xF) or 16)) if b < 16}
        if not cnt & 0x80:
            break
        p += 4
    return out


def sheet(m, st, sel, cb, what, src, sub, allowed):
    """draw metatiles sel (16 per row at a 24-pixel stride: an 8-pixel transparent gap between unrelated blocks, gba #1045) from
    definitions st; left out: a metatile naming a tile never loaded, drawing the placeholder colour 0x7C1F (e.g. gPalette_3's 8), or using
    a BG bank outside allowed (the banks the room's own chains, or the animation, write; not the init UI banks of palette group 11)"""
    cols = min(16, len(sel)); rows = (len(sel) + cols - 1) // cols
    idx = np.zeros((24 * rows - 8, 24 * cols - 8), np.int16); tiles = set(); nbad = nph = nbank = 0
    for n, v in enumerate(sel):
        es = st[4 * v:4 * v + 4]
        if any((e >> 12) not in allowed for e in es):
            nbad += 1; nbank += 1; continue
        part, t, why = draw_entries(m, es, 2, 2, cb, False)
        if why:
            nbad += 1; continue
        if any(m.pal[c] == 0x7C1F for c in np.unique(part).tolist() if c):
            nbad += 1; nph += 1; continue
        tiles |= t; idx[24 * (n // cols):24 * (n // cols) + 16, 24 * (n % cols):24 * (n % cols) + 16] = part
    if nbad:
        skipped.append((what, '%d of %d metatiles left out: %d use a bank the room never writes, %d draw 0x7C1F, %d name a tile never loaded'
                        % (nbad, len(sel), nbank, nph, nbad - nbank - nph)))
    if nbad < len(sel):
        emit(m, idx, tiles, what + ' (%d metatiles)' % (len(sel) - nbad), src, sub)


def unreached(mem, a, what, src, bpp8, only=None):
    """Taiketsu render_unreached (BDBE70 static-decode/render_unreached.py:2-4, 18-37; tools/agb/kirby/render_unreached.py:6-18): the BG
    tiles this room state's chains load (character VRAM 06000000-0600BFFF) that no drawn image used, 16 to a row, in every BG bank the
    room's own chains write (4bpp; a tile is left out of a bank where it would use an unloaded or placeholder colour), or the whole BG
    palette (8bpp areas)"""
    sz = 64 if bpp8 else 32; tiles = []; seen_t = set()
    srcs = [bytes(mem.vram[o:o + sz]) for o in range(0, 0xC000, sz) if all(mem.vok[o:o + sz])] if only is None else list(only)
    lst = u32(BGANIM_AREAS + 4 * a) if not bpp8 else 0            # + the tiles the area's BG animations copy in (LoadBgAnimationGfx)
    for n in range(16 if lst else 0):
        i = u16(lst + 2 * n)
        if i == 0xFFFF:
            break
        for recs in anim_frames(i):
            for off, size, is_pal, at in recs:
                if not is_pal:
                    srcs += [bytes(rom[at + 32 * k - B:at + 32 * k + 32 - B]) for k in range(size)]
    for t in srcs:
        if t not in DRAWN_BEFORE and t not in seen_t and nonuniform(t):
            seen_t.add(t); tiles.append(t)
    if not tiles:
        return
    for bank in ([None] if bpp8 else sorted(mem.cbanks)):
        keep = []
        for t in tiles:
            d = np.frombuffer(t, np.uint8)
            px = d.astype(np.int16) if bpp8 else np.stack([d & 15, d >> 4], -1).reshape(-1).astype(np.int16) + 16 * bank
            used = set(px.tolist()) - ({0} if bpp8 else {16 * bank})
            if all(mem.pok[c] and mem.pal[c] != 0x7C1F for c in used if c % 16 or bpp8):
                keep.append(t)
        if not keep:
            continue
        rows = (len(keep) + 15) // 16; cols = min(16, len(keep))
        idx = np.zeros((8 * rows, 8 * cols), np.int16)
        for n, t in enumerate(keep):
            d = np.frombuffer(t, np.uint8)
            blk = d.reshape(8, 8).astype(np.int16) if bpp8 else np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
            if not bpp8:
                blk = np.where(blk > 0, blk + 16 * bank, 0)
            idx[8 * (n // 16):8 * (n // 16) + 8, 8 * (n % 16):8 * (n % 16) + 8] = blk
        emit(mem, idx, set(keep), '%s unreached tiles bank %s (%d tiles)' % (what, 'all (8bpp)' if bpp8 else bank, len(keep)), src, 'unreached')


def all_metatiles(mem, what, src, sub='metatiles'):
    """every metatile definition the tileset loads (placed in a room or not, gba #953), both layers"""
    for lname, layer, cb in (('bottom', MAP_BOTTOM, 0x0000), ('top', MAP_TOP, 0x4000)):
        st, _ = mem.u16s(layer + 0x7004, 0x2000); lo = layer + 0x7004 - 0x02000000
        sel = [v for v in range(0x800) if all(mem.eok[lo + 8 * v:lo + 8 * v + 8]) and (v == 0 or any(st[4 * v:4 * v + 4]))]   # not empty
        for c in range(0, len(sel), 256):                    # 256 metatiles (256 x 256 px) per sheet
            sheet(mem, st, sel[c:c + 256], cb, '%s %s metatiles %d-%d' % (what, lname, sel[c], sel[min(c + 255, len(sel) - 1)]), src, sub, mem.cbanks)


done_bganim = set()


def draw_room(mem, what, src, pw, ph, bpp8, sub='rooms', mask=None):
    """the room's layers as the loader builds them (placed metatiles, or a bitmap room's screen entries); returns special cells"""
    nspec = 0
    first, ok = mem.u16s(MAP_BOTTOM + 4, 1)
    layers = [('bottom', MAP_BOTTOM, SPECIAL_BOTTOM, 0x0000)] + ([] if bpp8 else [('top', MAP_TOP, SPECIAL_TOP, 0x4000)])
    if ok and first[0] != 0xFFFF:                            # metatile room: every layer a metatile map
        mt_layers, bm_layers = layers, []
    else:                                                    # bitmap room, but a layer whose own map data is loaded is a metatile map
        mt_layers = [L for L in layers if mem.u16s(L[1] + 4, 1)[1] and mem.u16s(L[1] + 4, 1)[0][0] != 0xFFFF]   # (Gyorg arena top)
        bm_layers = [L for L in layers if L not in mt_layers]
    if mt_layers:
        w16, h16 = pw // 16, ph // 16
        for lname, layer, _, cb in mt_layers:
            m, mok = mem.u16s(layer + 4, w16 * h16); st, sok = mem.u16s(layer + 0x7004, 0x2000)
            if not mok:
                skipped.append((what + ' ' + lname, 'map not loaded')); continue
            ents = [0] * (4 * w16 * h16); spec = 0
            for ty in range(h16):
                for tx in range(w16):
                    v = m[ty * w16 + tx]
                    if mask is not None and (tx, ty) not in mask:
                        for k in range(4):
                            ents[(2 * ty + k // 2) * 2 * w16 + 2 * tx + k % 2] = None
                        continue
                    if v >= 0x4000:
                        spec += 1; continue                  # a run-time special tile
                    q = 4 * v
                    if not all(mem.eok[layer + 0x7004 - 0x02000000 + 2 * q:layer + 0x7004 - 0x02000000 + 2 * q + 8]):
                        spec = -1; break
                    for k in range(4):
                        ents[(2 * ty + k // 2) * 2 * w16 + 2 * tx + k % 2] = st[q + k]
                if spec < 0:
                    break
            if spec < 0:
                skipped.append((what + ' ' + lname, 'a metatile beyond the loaded definitions')); continue
            nspec += spec
            idx, tiles, why = draw_entries(mem, ents, 2 * w16, 2 * h16, cb, False)
            if why:
                skipped.append((what + ' ' + lname, why)); continue
            if mask is not None:                                 # a masked (tileset-variant) layer: blank metatile cells drawing 0x7C1F
                ph_idx = [c for c in range(1, 256) if mem.pal[c] == 0x7C1F]
                hit = np.isin(idx, ph_idx) if ph_idx else np.zeros(idx.shape, bool)
                cells = {(x // 16, y // 16) for y, x in zip(*np.nonzero(hit))}
                for cx, cy in cells:
                    idx[16 * cy:16 * cy + 16, 16 * cx:16 * cx + 16] = 0
                if cells:
                    skipped.append((what + ' ' + lname, '%d metatile cells draw the placeholder colour 0x7C1F: left empty' % len(cells)))
            emit(mem, idx, tiles, what + ' ' + lname + ' (%dx%d px%s)' % (pw, ph, ', %d special cells left empty' % spec if spec else ''), src, sub)
    if bm_layers:                                            # bitmap room: screen entries in 32x32 blocks
        for lname, _, special, cb in bm_layers:
            for blk in range(4):
                ents, eok = mem.u16s(special + 0x800 * blk, 0x400)
                if not eok or not any(ents):
                    continue
                idx, tiles, why = draw_entries(mem, ents, 32, 32, cb, bpp8 and lname == 'bottom')
                if why:
                    skipped.append((what + ' %s block %d' % (lname, blk), why)); continue
                emit(mem, idx, tiles, what + ' %s special block %d%s' % (lname, blk, ' (8bpp)' if bpp8 else ''), src, sub)
    return nspec


TOWN = {0x02: (0x086D4460, ((0x8000, 0x06000000, 0xE000, 0x06008000), (0xB000, 0x06000000, 0x11000, 0x06008000),
                            (0x9000, 0x06001000, 0xF000, 0x06009000), (0xC000, 0x06001000, 0x12000, 0x06009000),
                            (0xA000, 0x06002000, 0x10000, 0x0600A000), (0xD000, 0x06002000, 0x13000, 0x0600A000))),
        0x15: (0x086E8460, ((0x800, 0x06000000, 0x6800, 0x06008000), (0x3800, 0x06000000, 0x9800, 0x06008000),
                            (0x1800, 0x06001000, 0x7800, 0x06009000), (0x4800, 0x06001000, 0xA800, 0x06009000),
                            (0x2800, 0x06002000, 0x8800, 0x0600A000), (0x5800, 0x06002000, 0xB800, 0x0600A000)))}
# per slot: (group, x, y, w, h) regions in order, CheckRegionsOnScreen picks the first on screen (src/main.c:268-291)
REGIONS = {0x02: [[(0, 0, 0, 0x3F0, 0x200), (1, 0, 0x280, 0x3F0, 0x140)],                  # hyruleTownTileSetManager.c:22-35
                  [(2, 0, 0, 0x180, 0x3C0), (3, 0x280, 0, 0x170, 0x3C0)],
                  [(5, 0x130, 0x1B0, 0x190, 0x140), (4, 0, 0, 0x3F0, 0x3C0)]],
           0x15: [[(0, 0, 0, 0x190, 0x1D0), (1, 0, 0x2A0, 0x190, 0x120)], [],                # :36-48 (festival slot 1 unused)
                  [(5, 0, 0x1B0, 0x190, 0x140), (4, 0, 0, 0x190, 0x3C0)]],
           0x01: [[(0, 0, 0x20, 0xE0, 0xE0), (1, 0, 0x1D0, 0x80, 0x60), (2, 0x170, 0x278, 0xF8, 0xA0), (3, 0x310, 0x178, 0xC0, 0x150),
                   (3, 0x340, 0x2C8, 0x60, 0x90), (4, 0x1D0, 0, 0x200, 0xE0), (1, 0x108, 0x188, 0xD0, 0x80), (2, 0x1E8, 0x338, 0x50, 0xC0)]]}
MANAGED = {(0x01, 0), (0x02, 0), (0x02, 1), (0x15, 0), (0x01, 1)}   # rooms placing manager 7 / 0x12 (room entity lists 080DC280, 080EEADC,
                                                                   # 080EEC4C) and the Minish Village side house (sub_unk2, below)
MAP_VARIANTS = {(0x71, 0): (0x080D1A94, 0x080D1AAC, 0x080D1AC4, 0x080D1ADC)}   # gGyorgMapping0-3 (src/enemy/gyorgFemale.c:231-240, 296-314):
                                                                            # LoadMapData(gyorgMappings[animationState >> 6]) as the arena turns
SIDE_HOUSE = (0x01, 1)    # sub_unk2_MinishVillage_SideHouse (src/roomInit.c:1830-1834): 086D4460 LO -> 06000000, HI -> 06008000 (0x4000 each),
                          # LoadPaletteGroup(0x19); the whole room


def oracle_house(mem, pw, built):
    """HyruleTownTileSetManager_BuildSecondOracleHouse (src/manager/hyruleTownTileSetManager.c:135-170), run when slot 1 loads group 2:
    TATEKAKE_HOUSE: SetTileByIndex rows at TILE_LOCAL(0x28 + 16i, 0x188 + 16l) (metatile cells (2 + i, 24 + l); include/entity.h:568) and
    LoadResourceAsync(086E8460, BG_SCREEN_ADDR(3), 0x800); TATEKAKE_TOCHU (in progress): other rows, no tiles"""
    w16 = pw // 16
    def put(layer, tx, ty, v):
        o = layer + 4 + 2 * (ty * w16 + tx) - 0x02000000
        mem.ew[o:o + 2] = struct.pack('<H', v); mem.eok[o:o + 2] = b'\1\1'
    if built:
        for l in range(4):
            for i in range(4):
                put(MAP_BOTTOM, 2 + i, 24 + l, 1195 + 16 * l + i)
        for l in range(3):
            for i in range(4):
                put(MAP_TOP, 2 + i, 24 + l, 1088 + 16 * l + i)
        put(MAP_TOP, 2, 23, 214); put(MAP_TOP, 3, 23, 215)
        mem.write(0x06001800, rom[0x086E8460 - B:0x086E8460 - B + 0x800])
    else:
        for l in range(5):
            for i in range(4):
                put(MAP_BOTTOM, 2 + i, 24 + l, 1190 + 16 * l + i)
        put(MAP_TOP, 2, 24, 1092); put(MAP_TOP, 5, 24, 1093); put(MAP_TOP, 2, 25, 1108); put(MAP_TOP, 5, 25, 1109)


def on_screen(x0, y0, w, h, sx, sy):
    """CheckRegionOnScreen (src/main.c:268-279), u32 arithmetic, sx / sy = scroll - origin"""
    return (sx - x0 + 240) % (1 << 32) < w + 240 and (sy - y0 + 160) % (1 << 32) < h + 160


def region_combos(a, pw, ph):
    """{(group per slot): set of 16-px metatile cells visible from a scroll position that selects it}; positions where a slot has no
    region on screen (it keeps whatever it last loaded, which depends on history) are not used"""
    out = collections.defaultdict(set)
    xs = sorted(set(range(0, max(pw - 240, 0) + 1, 8)) | {max(pw - 240, 0)})
    ys = sorted(set(range(0, max(ph - 160, 0) + 1, 8)) | {max(ph - 160, 0)})
    for sx in xs:
        for sy in ys:
            picks = []
            for regs in REGIONS[a]:
                if not regs:
                    picks.append((None,)); continue
                g = next((g for g, x0, y0, w, h in regs if on_screen(x0, y0, w, h, sx, sy)), None)
                picks.append((g,) if g is not None else ())          # no region on screen: the group is the last one loaded (history)
            cells = {(tx, ty) for tx in range(sx // 16, (sx + 239) // 16 + 1) for ty in range(sy // 16, (sy + 159) // 16 + 1)}
            for combo in itertools.product(*picks):
                out[combo] |= cells
    return out


def variant_writes(a, combo):
    """the chunk writes (and palette group) of HyruleTownTileSetManager_LoadGfxGroup (src/manager/hyruleTownTileSetManager.c:65-81,
    182-193) / MinishVillageTileSetManager (src/manager/minishVillageTileSetManager.c:44-99, palette {0x16, 0x17, 0x17, 0x18, 0x18}[g])"""
    if a == 0x01:
        g = combo[0]
        return [(d, rom[0x086AAEE0 + 0x1580 + g * 0x8000 + k * 0x1000 - B:0x086AAEE0 + 0x1580 + g * 0x8000 + (k + 1) * 0x1000 - B])
                for k, d in enumerate((0x06000000, 0x06001000, 0x06002000, 0x06003000, 0x06008000, 0x06009000, 0x0600A000, 0x0600B000))], \
            (0x16, 0x17, 0x17, 0x18, 0x18)[g]
    base, info = TOWN[a]; w = []
    for g in combo:
        if g is None:
            continue
        g1, d1, g2, d2 = info[g]
        w += [(d1, rom[base + g1 - B:base + g1 - B + 0x1000]), (d2, rom[base + g2 - B:base + g2 - B + 0x1000])]
    return w, None


n_rooms = special_cells = 0
for a in range(0x90):
    hp = u32(ROOMHDRS + 4 * a)
    if not isrom(hp):
        continue
    for r in range(64):
        h = hp + 10 * r
        if u16(h) == 0xFFFF:
            break
        pw, ph, tsid = u16(h + 4), u16(h + 6), u16(h + 8)
        if tsid == 0xFFFF:
            continue
        ts = u32(u32(TILESETS + 4 * a) + 4 * tsid); tl = u32(TILES + 4 * a); mp = u32(u32(ROOMMAPS + 4 * a) + 4 * r)
        what = 'area %02x room %d' % (a, r)
        if not (isrom(ts) and isrom(tl) and isrom(mp)):
            skipped.append((what, 'tileset, tiles or map pointer outside the ROM')); continue
        mem = Mem(); mem.palette_group(11); mem.palette_group(12)
        bad = mem.chain(ts) + mem.chain(tl) + mem.chain(mp)
        if bad:
            skipped.append((what, '; '.join(bad))); continue
        n_rooms += 1
        bpp8 = a in BITMAP_8BPP
        src = 'tileset %08x tiles %08x map %08x' % (ts, tl, mp)
        if BGANIM:
            if (a, ts, tl, tuple(mem.pal)) not in done_bganim and not bpp8:   # per distinct room palette state
                done_bganim.add((a, ts, tl, tuple(mem.pal))); bganim(mem, a, 'area %02x tileset %d' % (a, tsid), 'tileset %08x tiles %08x' % (ts, tl))
            continue
        if UNREACHED:
            if (a, r) in MANAGED:                                # managed rooms: only the chunk tiles their managers copy in
                chunks = []
                if (a, r) == SIDE_HOUSE:
                    chunks = [rom[0x086D4460 + 32 * k - B:0x086D4460 + 32 * k + 32 - B] for k in range(0x8000 // 32)]
                    pgs = (0x19,)
                elif a == 0x01:
                    chunks = [rom[0x086AC460 + 32 * k - B:0x086AC460 + 32 * k + 32 - B] for k in range(0x28000 // 32)]
                    pgs = (0x16, 0x17, 0x18)
                elif a in TOWN:
                    base_, info = TOWN[a]
                    chunks = [rom[base_ + g + 32 * k - B:base_ + g + 32 * k + 32 - B] for e in info for g in (e[0], e[2]) for k in range(0x1000 // 32)]
                    pgs = (None,)
                for pg in pgs:
                    m = clone(mem)
                    if pg is not None:
                        m.palette_group(pg); m.cbanks |= group_banks(pg)
                    if (a, r, pg, tuple(m.pal)) not in done_bganim:
                        done_bganim.add((a, r, pg, tuple(m.pal)))
                        unreached(m, a, 'area %02x room %d manager chunks%s' % (a, r, '' if pg is None else ' palette group 0x%X' % pg), src, False, chunks)
            elif (a, ts, tl, tuple(mem.pal)) not in done_bganim:
                done_bganim.add((a, ts, tl, tuple(mem.pal))); unreached(mem, a, 'area %02x tileset %d' % (a, tsid), 'tileset %08x tiles %08x' % (ts, tl), bpp8)
            continue
        if TILE_VARIANTS:
            if (a, r) == SIDE_HOUSE:
                m = clone(mem)
                m.write(0x06000000, rom[0x086D4460 - B:0x086D4460 - B + 0x4000]); m.write(0x06008000, rom[0x086D8460 - B:0x086D8460 - B + 0x4000])
                m.palette_group(0x19)
                draw_room(m, what + ' side house tiles', src, pw, ph, bpp8, 'tilesets')
            elif (a, r) in MANAGED:
                for combo, cells in region_combos(a, pw, ph).items():
                    writes, pg = variant_writes(a, combo)
                    m = clone(mem)
                    for dest, data in writes:
                        m.write(dest, data)
                    if pg is not None:
                        m.palette_group(pg)
                    label = 'groups %s' % ','.join('-' if g is None else str(g) for g in combo)
                    draw_room(m, what + ' ' + label + ' (%d metatile cells on screen)' % len(cells), src, pw, ph, bpp8, 'tilesets', cells)
                    if a == 0x02 and combo[1] == 2:
                        for built in (True, False):
                            m2 = clone(m); oracle_house(m2, pw, built)
                            draw_room(m2, what + ' ' + label + (' oracle house built' if built else ' oracle house in progress'), src, pw, ph,
                                      bpp8, 'tilesets', cells)
            continue
        if (a, r) in MANAGED:
            skipped.append((what, 'a tileset manager swaps its tiles by screen region: drawn by --tilesets only')); continue
        if METATILES:
            if (a, ts, tl, tuple(mem.pal)) not in done_bganim and not bpp8:
                done_bganim.add((a, ts, tl, tuple(mem.pal))); all_metatiles(mem, 'area %02x tileset %d' % (a, tsid), 'tileset %08x tiles %08x' % (ts, tl))
            continue
        special_cells += draw_room(mem, what, src, pw, ph, bpp8)
        for k, chain in enumerate(MAP_VARIANTS.get((a, r), ())):     # map chains code loads over the room (e.g. the Gyorg arena)
            m = clone(mem); bad = m.chain(chain)
            if bad:
                skipped.append((what + ' map variant %d' % k, '; '.join(bad))); continue
            draw_room(m, what + ' map variant %d (chain %08x)' % (k, chain), src, pw, ph, bpp8)
SUB = 'unreached' if UNREACHED else 'bganim' if BGANIM else 'metatiles' if METATILES else 'tilesets' if TILE_VARIANTS else 'rooms'
os.makedirs(os.path.join(OUT, SUB), exist_ok=True)
with open(os.path.join(OUT, SUB, 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for row in layouts:
        f.write('%s\t%d\t%d\t%016x\n' % row)
for fn in ('drawn_tiles.txt', 'laid_tiles.txt'):                 # BG layers: one tile per 8x8 cell, every full block a row
    with open(os.path.join(OUT, fn), 'w') as f:
        for t in sorted(drawn):
            f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\titem\tsource\tfile\n')
    for row in index:
        f.write('\t'.join(row) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as f:
    f.write('# item\treason\n')
    for row in skipped:
        f.write('\t'.join(row) + '\n')
print('rooms', n_rooms, 'layers drawn', len(index), 'images', len(seen), 'skipped', len(skipped), 'special cells', special_cells,
      'tiles drawn', len(drawn))
print(collections.Counter(r[1].split(' (')[0].split(':')[0][:40] for r in skipped).most_common(8))

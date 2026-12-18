#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""BZME01 (The Minish Cap, USA): draw the menu, title and cutscene screens built from gfx groups, as their loaders build them (Marrow/OPUSB).

  tmc_render_screens.py ROM SPEC.tsv OUTDIR [--objtail LAID_DIR...]

Reference zeldaret/tmc beaf1ade (tmc.sha1 = this cart), read as text. SPEC.tsv rows: screen, state, step, load, arg, file_line; the steps
of one (screen, state) run in order from a fresh memory model (VRAM 06000000-06017FFF, EWRAM 02000000-0203FFFF, the 512-colour palette
buffer):
  gfx N         LoadGfxGroup(N) (src/common.c:268-327): items {u32 offset | ctrl << 24, dest, s32 size} of gGfxGroups (08100AA8) from
                gGlobalGfxAndPalettes (085A2E80); ctrl & 0xF: 7 always, 0xD stop, 0xE not JP/EN, 0xF not JP, else == language (English
                = 1); size < 0: LZ77, else a copy of size bytes; bit 7 of the ctrl byte: another item follows
  pal N         LoadPaletteGroup(N) (src/common.c:226-240), gPaletteGroups (080FF850)
  bgcnt K:V     BGK control V (BGxCNT: char base bits 2-3, 8bpp bit 7, screen base bits 8-12, size bits 14-15)
  dispcnt V     DISPCNT V (layers on: bits 8-11)
  color I:V     SetColor(I, V) (src/common.c:254-257)
  skipbg K      leave BG K undrawn (the spec row says why)
  drawmap K:A:N draw BG K (its BGCNT's tiles and colour mode) over N 32x32 blocks of screen entries at A, every loaded cell: maps a
                manager builds or windows by code from a fixed source (e.g. the minish path maps in gMapDataTopSpecial) and the area
                tileset's own BG3 map
  memcopy S:D:N MemCopy(S, D, N) from the cart; D an address or pal+C (palette buffer colour C)
  clear A:N     MemClear(A, N): N zero bytes, loaded (e.g. DispReset's tile 0 of char base 3, src/common.c:487)
  palid I:B:N   LoadPalettes(gGlobalGfxAndPalettes + 32 * I, B, N) (palette cycles read from ROM tables)
  room A:R      the room's own loads, as tmc_render_rooms.py replays them: palette groups 11 and 12, then the tileset, tiles and map
                MapDataDefinition chains of area A room R (gAreaTileSets 0810246C, gAreaTiles 0810309C, gAreaRoomMaps 08107988, room
                headers 0811E214; LoadMapData src/beanstalkSubtask.c:140-163); what it writes is loaded but not 'written by the state', so
                only the later steps' map writes choose the layers drawn (a room's background manager, e.g.)
Layers: BG K's map is gScreen.bgK.subTileMap = gBGKBuffer (02034CB0, 02021F30, 020344B0, 02001A40; src/common.c:503-516), uploaded to its
screen base each frame (src/interrupts.c:92-99), or the screen block in VRAM when the state loaded that directly. Each enabled text layer
(BGCNT set, DISPCNT bit) is drawn over the map cells the state wrote; a cell naming a tile the state never loads (text drawn into VRAM
by code, e.g.) is left empty and counted in skipped.tsv, and so is a cell using a colour the state never loads. Affine layers (mode 1 BG2, mode 2 BG2/BG3): u8 map entries naming 8bpp tiles. Output (Kirby form):
OUTDIR/screens/<sha1-16>.png + LAYOUT.tsv, index.tsv, skipped.tsv, drawn_tiles.txt / laid_tiles.txt (32-byte 4bpp / 64-byte 8bpp keys).
"""
import collections, hashlib, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[3]; N = len(rom)
u8 = lambda a: rom[a - B]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + N
GFXPAL, PALGROUPS, GFXGROUPS = 0x085A2E80, 0x080FF850, 0x08100AA8
BUFFERS = (0x02034CB0, 0x02021F30, 0x020344B0, 0x02001A40)
LANGUAGE = 1
OBJTAIL = len(sys.argv) > 4 and sys.argv[4] == '--objtail'          # owner-tail (gba #1079): LAID dirs follow
LAID_BEFORE = set()
for d_ in (sys.argv[5:] if OBJTAIL else []):
    for line in open(os.path.join(d_, 'laid_tiles.txt')):
        LAID_BEFORE.add(bytes.fromhex(line.strip()))
OBJTAIL_DONE = set()
MAPDATA, TILESETS, TILES, ROOMMAPS, ROOMHDRS = 0x08324AE4, 0x0810246C, 0x0810309C, 0x08107988, 0x0811E214
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def lz77(at):
    if not isrom(at) or rom[at - B] != 0x10:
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
    def __init__(self):
        self.vram, self.vok, self.vnew = bytearray(0x18000), bytearray(0x18000), bytearray(0x18000)
        self.ew, self.eok, self.enew = bytearray(0x40000), bytearray(0x40000), bytearray(0x40000)
        self.pal, self.pok = [0] * 512, [False] * 512
        self.bgcnt = [None] * 4; self.disp = 0; self.skip = set()

    def write(self, dest, data):
        for base, size, buf, ok, new in ((0x06000000, 0x18000, self.vram, self.vok, self.vnew), (0x02000000, 0x40000, self.ew, self.eok, self.enew)):
            if base <= dest < base + size:
                o = dest - base; n = min(len(data), size - o)
                buf[o:o + n] = data[:n]; ok[o:o + n] = b'\1' * n; new[o:o + n] = b'\1' * n

    def gfx(self, g):
        p = u32(GFXGROUPS + 4 * g); bad = []
        if not isrom(p):
            return ['gfx group %d is NULL' % g]
        for _ in range(64):
            w0, dest, size = u32(p), u32(p + 4), struct.unpack_from('<i', rom, p + 8 - B)[0]; ctrl = (w0 >> 24) & 0xF
            if ctrl == 0xD:
                break
            load = ctrl == 7 or (ctrl == 0xE and LANGUAGE not in (0, 1)) or (ctrl == 0xF and LANGUAGE != 0) or ctrl == LANGUAGE
            if load:
                src = GFXPAL + (w0 & 0xFFFFFF)
                data = lz77(src) if size < 0 else bytes(rom[src - B:src - B + size])
                if data is None:
                    bad.append('gfx %d item at %08x does not decode' % (g, src))
                else:
                    self.write(dest, data)
            if not (w0 >> 24) & 0x80:
                break
            p += 12
        return bad

    def room(self, a, r):
        h = u32(ROOMHDRS + 4 * a) + 10 * r; tsid = u16(h + 8)
        ts = u32(u32(TILESETS + 4 * a) + 4 * tsid); tl = u32(TILES + 4 * a); mp = u32(u32(ROOMMAPS + 4 * a) + 4 * r)
        if not (isrom(ts) and isrom(tl) and isrom(mp)):
            return ['area %x room %d: tileset, tiles or map pointer outside the ROM' % (a, r)]
        bad = self.palette_group(11) + self.palette_group(12)
        for d in (ts, tl, mp):
            for _ in range(64):
                src, dest, size = u32(d), u32(d + 4), u32(d + 8)
                if dest:
                    at = MAPDATA + (src & 0x7FFFFFFF)
                    data = (lz77(at) if isrom(at) else None) if size & 0x80000000 else bytes(rom[at - B:at - B + size])
                    if data is None:
                        bad.append('room stream at %08x does not decode' % at)
                    else:
                        self.write(dest, data)
                else:
                    bad += self.palette_group(src & 0xFFFF)
                    for k in range(5):                      # sub_080533CC: BG colours 32-36 = OBJ colours 288-292
                        self.pal[32 + k] = self.pal[288 + k]; self.pok[32 + k] = self.pok[288 + k]
                if not src & 0x80000000:
                    break
                d += 12
        self.vnew, self.enew = bytearray(len(self.vnew)), bytearray(len(self.enew))
        return bad

    def palette_group(self, g):
        p = u32(PALGROUPS + 4 * g)
        if not isrom(p):
            return ['palette group %d is NULL' % g]
        for _ in range(64):
            pid, dest, cnt = u16(p), u8(p + 2), u8(p + 3)
            for k in range(16 * ((cnt & 0xF) or 16)):
                if 16 * dest + k < 512:
                    self.pal[16 * dest + k] = u16(GFXPAL + 32 * pid + 2 * k); self.pok[16 * dest + k] = True
            if not cnt & 0x80:
                break
            p += 4
        return []


def nonuniform(t):
    """the coverage rule (tools/agb/kirby/coverage_a7k.py:21): an 8bpp tile is uniform when all its bytes are equal, a 4bpp tile when
    all its pixels (nibbles) are"""
    return len(set(t)) > 1 if len(t) == 64 else len({b & 15 for b in t} | {b >> 4 for b in t}) > 1


def rgba(c):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 255)


layouts = []; index = []; skipped = []; drawn = set(); seen = set()
def draw_layer(mem, k, what, cite):
    cnt = mem.bgcnt[k]
    sb, size = ((cnt >> 8) & 31) * 0x800, cnt >> 14
    blocks = (1, 2, 2, 4)[size] if k < 3 else 2               # gBG3Buffer is 0x800 entries (include/vram.h:56)
    buf = BUFFERS[k] - 0x02000000
    if any(mem.enew[buf:buf + 0x800 * min(blocks, 2 if k == 3 else 1)]):
        draw_blocks(mem, k, mem.ew, mem.enew, buf, 2 if k == 3 else 1, 'gBG%dBuffer' % k, what, cite)
    elif any(mem.vnew[sb:sb + 0x800 * blocks]):
        draw_blocks(mem, k, mem.vram, mem.vnew, sb, blocks, 'VRAM %05x' % sb, what, cite)


def draw_map(mem, k, addr, nblk, what, cite):
    """drawmap: BG K's tiles and palettes over nblk 32x32 blocks of screen entries at addr (EWRAM or VRAM), every loaded cell"""
    if 0x06000000 <= addr < 0x06018000:
        draw_blocks(mem, k, mem.vram, mem.vok, addr - 0x06000000, nblk, 'VRAM %05x' % (addr - 0x06000000), what, cite)
    else:
        draw_blocks(mem, k, mem.ew, mem.eok, addr - 0x02000000, nblk, 'EWRAM %08x' % addr, what, cite)


def draw_affine(mem, k, what, cite):
    """an affine BG (mode 1 BG2, mode 2 BG2/BG3): u8 map entries (8bpp tile numbers, no flips) at the screen base, 16 << size tiles a
    side, drawn in 32x32-cell chunks over the cells the state wrote"""
    cnt = mem.bgcnt[k]
    cb, sb, n = ((cnt >> 2) & 3) * 0x4000, ((cnt >> 8) & 31) * 0x800, 16 << (cnt >> 14)
    if not any(mem.vnew[sb:sb + n * n]):
        return
    for cy in range(0, n, 32):
        for cx in range(0, n, 32):
            idx = np.zeros((256, 256), np.int16); tiles = set(); rows = set(); empty = 0
            for ty in range(cy, min(cy + 32, n)):
                for tx in range(cx, min(cx + 32, n)):
                    a = sb + ty * n + tx
                    if not mem.vnew[a]:
                        continue
                    t = cb + 64 * mem.vram[a]
                    if not all(mem.vok[t:t + 64]):
                        empty += 1; continue
                    tb = bytes(mem.vram[t:t + 64]); tiles.add(tb); rows.add(ty - cy)
                    idx[8 * (ty - cy):8 * (ty - cy) + 8, 8 * (tx - cx):8 * (tx - cx) + 8] = np.frombuffer(tb, np.uint8).reshape(8, 8)
            if not rows:
                continue
            label = '%s BG%d affine VRAM %05x chunk %d,%d (BGCNT %04x)' % (what, k, sb, cx // 32, cy // 32, cnt)
            if empty:
                skipped.append((label, '%d cells name tiles the state never loads: left empty, the rest drawn' % empty))
            emit_idx(mem, idx, rows, tiles, label, cite)


def objtail(mem, what, cite):
    """--objtail: the tiles (OBJ 06010000-06017FFF, and BG character VRAM 06000000-0600DFFF) this state's gfx groups write that no LAID dir
    keys, 16 per row, in each OBJ slot / BG bank the state's palette groups fully load (BG tiles of an 8bpp layer's char base: as 8bpp in
    the whole BG palette); tiles that would draw an unloaded or placeholder colour there are left out; each (tile set, colours) once"""
    bg8 = {((mem.bgcnt[k] >> 2) & 3) * 0x4000 for k in range(4) if mem.bgcnt[k] is not None and mem.bgcnt[k] & 0x80}
    for kind, lo, hi, base in (('OBJ', 0x10000, 0x18000, 256), ('BG', 0x0, 0xE000, 0)):
        sz8 = kind == 'BG' and any(cb <= lo < cb + 0x4000 for cb in bg8)
        tiles4, tiles8 = [], []
        for o in range(lo, hi, 32):
            if kind == 'BG' and any(cb <= o < cb + 0x4000 for cb in bg8):
                if o % 64 == 0 and all(mem.vnew[o:o + 64]) and all(mem.vok[o:o + 64]):
                    t = bytes(mem.vram[o:o + 64])
                    if t not in LAID_BEFORE and nonuniform(t) and t not in tiles8:
                        tiles8.append(t)
                continue
            if mem.vnew[o] and all(mem.vok[o:o + 32]):
                t = bytes(mem.vram[o:o + 32])
                if t not in LAID_BEFORE and nonuniform(t) and t not in tiles4:
                    tiles4.append(t)
        sheets = []
        for slot in range(16):
            c0 = base + 16 * slot
            if tiles4 and all(mem.pok[c0 + 1:c0 + 16]):
                cols = mem.pal[c0:c0 + 16]
                keep = [t for t in tiles4 if all(cols[c] != 0x7C1F for c in set(np.stack([np.frombuffer(t, np.uint8) & 15, np.frombuffer(t, np.uint8) >> 4], -1).reshape(-1).tolist()) - {0})]
                sheets.append(('%s slot %d' % (kind, slot), keep, c0, 4))
        if tiles8:
            keep = [t for t in tiles8 if all(mem.pok[c] and mem.pal[c] != 0x7C1F for c in set(t) - {0})]
            sheets.append(('BG 8bpp', keep, 0, 8))
        for label, keep, c0, bpp in sheets:
            key = (tuple(keep), tuple(mem.pal[c0:c0 + (256 if bpp == 8 else 16)]))
            if not keep or key in OBJTAIL_DONE:
                continue
            OBJTAIL_DONE.add(key)
            rows_ = (len(keep) + 15) // 16
            idx = np.zeros((8 * rows_, 128), np.int16)
            for n, t in enumerate(keep):
                d = np.frombuffer(t, np.uint8)
                blk = d.reshape(8, 8).astype(np.int16) if bpp == 8 else np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
                idx[8 * (n // 16):8 * (n // 16) + 8, 8 * (n % 16):8 * (n % 16) + 8] = np.where(blk > 0, blk + (0 if bpp == 8 else c0), 0)
            lut = np.array([rgba(mem.pal[i]) for i in range(512)], np.uint8)
            img = lut[idx]; img[idx == 0] = 0
            im = Image.fromarray(img, 'RGBA')
            name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
            d = os.path.join(OUT, 'objtail'); os.makedirs(d, exist_ok=True)
            new = name not in seen
            if new:
                seen.add(name); im.save(os.path.join(d, name))
            for n, t in enumerate(keep):                      # a tile counts only where its block makes a LAYOUT row
                x, y = 8 * (n % 16), 8 * (n // 16)
                b8 = img[y:y + 8, x:x + 8].copy(); b8[b8[..., 3] == 0] = 0
                if len({tuple(q) for q in b8.reshape(-1, 4)}) >= 2:
                    drawn.add(t)
                    if new:
                        objlayouts.append((name, x, y, identity(b8.tobytes())))
            index.append(('objtail', '%s %s (%d tiles)' % (what, label, len(keep)), cite[:300], 'objtail/' + name))


objlayouts = []
def emit_idx(mem, idx, rows, tiles, label, cite):
    """colour checks (cells with unloaded or placeholder colours left empty), then the image, its LAYOUT rows and the index row"""
    used = set(np.unique(idx).tolist()) - {0}
    miss = sorted(u for u in used if not mem.pok[u])
    if miss:                                            # cells using a colour the state never loads (left over from an earlier
        hit = np.isin(idx, miss)                        # screen): left empty and counted, the rest drawn
        cells = {(x // 8, y // 8) for y, x in zip(*np.nonzero(hit))}
        for cx, cy in cells:
            idx[8 * cy:8 * cy + 8, 8 * cx:8 * cx + 8] = 0
        rows = {cy for cy in rows if idx[8 * cy:8 * cy + 8].any()} or rows
        skipped.append((label, '%d cells use colours the state never loads %s: left empty, the rest drawn' % (len(cells), miss[:8])))
        label += ' (%d cells without loaded colours left empty)' % len(cells)
        used = set(np.unique(idx).tolist()) - {0}
        if not used:
            return
    ph = [u for u in used if mem.pal[u] == 0x7C1F]
    if ph:                                              # cells drawing the placeholder colour: left empty and counted
        hit = np.isin(idx, ph); cells = {(x // 8, y // 8) for y, x in zip(*np.nonzero(hit))}
        for cx, cy in cells:
            idx[8 * cy:8 * cy + 8, 8 * cx:8 * cx + 8] = 0
        skipped.append((label, '%d cells draw the placeholder colour 0x7C1F: left empty, the rest drawn' % len(cells)))
        label += ' (%d placeholder cells left empty)' % len(cells)
        if not idx.any():
            return
    h = 8 * (max(rows) + 1)
    lut = np.array([rgba(mem.pal[i]) for i in range(256)], np.uint8)
    img = lut[idx[:h]]; img[idx[:h] == 0] = 0
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'screens'); os.makedirs(d, exist_ok=True)
    if name not in seen:
        seen.add(name); im.save(os.path.join(d, name))
        for y in range(0, img.shape[0] - 7, 8):
            for x in range(0, img.shape[1] - 7, 8):
                b8 = img[y:y + 8, x:x + 8].copy(); b8[b8[..., 3] == 0] = 0
                if len({tuple(q) for q in b8.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(b8.tobytes())))
    drawn.update(tiles)
    index.append(('screen', label, cite[:300], 'screens/' + name))


def draw_blocks(mem, k, src, new, base, nblk, where, what, cite):
    cnt = mem.bgcnt[k]
    cb, bpp8 = ((cnt >> 2) & 3) * 0x4000, bool(cnt & 0x80)
    for blk in range(nblk):
        o = base + 0x800 * blk
        if not any(new[o:o + 0x800]):
            continue
        idx = np.zeros((256, 256), np.int16); tiles = set(); bad = ''; rows = set(); empty = 0
        for ty in range(32):
            for tx in range(32):
                a = o + 2 * (32 * ty + tx)
                if not new[a]:
                    continue
                e = src[a] | src[a + 1] << 8; tn = e & 0x3FF; sz = 64 if bpp8 else 32; t = cb + sz * tn
                if t + sz > 0x10000 or not all(mem.vok[t:t + sz]):
                    empty += 1; continue                    # a tile the state never loads (e.g. text drawn into VRAM by code): left empty
                tb = bytes(mem.vram[t:t + sz]); tiles.add(tb); rows.add(ty)
                if bpp8:
                    px = np.frombuffer(tb, np.uint8).reshape(8, 8).astype(np.int16)
                else:
                    d = np.frombuffer(tb, np.uint8); px = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
                    px = np.where(px > 0, px + 16 * (e >> 12), 0)
                if e & 0x400: px = px[:, ::-1]
                if e & 0x800: px = px[::-1, :]
                idx[8 * ty:8 * ty + 8, 8 * tx:8 * tx + 8] = px
            if bad:
                break
        label = '%s BG%d %s block %d (BGCNT %04x)' % (what, k, where, blk, cnt)
        if empty:
            skipped.append((label, '%d cells name tiles the state never loads: left empty, the rest drawn' % empty))
            label += ' (%d cells left empty)' % empty
        if not rows:
            continue
        if bad:
            skipped.append((label, bad)); continue
        emit_idx(mem, idx, rows, tiles, label, cite)


states = collections.OrderedDict()
for line in open(sys.argv[2]):
    if line.startswith('#') or line.startswith('screen\t') or not line.strip():
        continue
    f = line.rstrip('\n').split('\t')
    states.setdefault((f[0], f[1]), []).append(f)
for (screen, state), steps in states.items():
    mem = Mem(); bad = []; cites = []; maps = []
    for f in sorted(steps, key=lambda f: int(f[2])):
        load, arg = f[3], f[4]; cites.append(f[5] if len(f) > 5 else '')
        if load == 'gfx':
            bad += mem.gfx(int(arg, 0))
        elif load == 'pal':
            bad += mem.palette_group(int(arg, 0))
        elif load == 'bgcnt':
            k, v = arg.split(':'); mem.bgcnt[int(k)] = int(v, 0)
        elif load == 'dispcnt':
            mem.disp = int(arg, 0)
        elif load == 'skipbg':                              # a layer the spec leaves undrawn (reason in its file_line)
            mem.skip.add(int(arg))
        elif load == 'memcopy':                             # MemCopy from the cart: SRC:DEST:LEN, DEST an address or pal+N (colour N)
            src_, dest_, n = arg.split(':'); src_, n = int(src_, 0), int(n, 0); data = rom[src_ - B:src_ - B + n]
            if dest_.startswith('pal+'):
                c0 = int(dest_[4:], 0)
                for k in range(n // 2):
                    if c0 + k < 512:
                        mem.pal[c0 + k] = data[2 * k] | data[2 * k + 1] << 8; mem.pok[c0 + k] = True
            else:
                mem.write(int(dest_, 0), data)
        elif load == 'clear':                               # MemClear: zero bytes, loaded
            addr, n = (int(x, 0) for x in arg.split(':')); mem.write(addr, bytes(n))
        elif load == 'drawmap':
            k, addr, n = arg.split(':'); maps.append((int(k), int(addr, 0), int(n)))
        elif load == 'palid':
            pid, bank, n = (int(x, 0) for x in arg.split(':'))
            for c in range(16 * n):
                if 16 * bank + c < 512:
                    mem.pal[16 * bank + c] = u16(GFXPAL + 32 * pid + 2 * c); mem.pok[16 * bank + c] = True
        elif load == 'room':
            ra, rr = arg.split(':'); bad += mem.room(int(ra, 0), int(rr, 0))
        elif load == 'color':
            i, v = arg.split(':'); mem.pal[int(i, 0)] = int(v, 0); mem.pok[int(i, 0)] = True
    what = '%s / %s' % (screen, state)
    if bad:
        skipped.append((what, '; '.join(bad))); continue
    if OBJTAIL:
        objtail(mem, what, '; '.join(c for c in dict.fromkeys(cites) if c)); continue
    mode = mem.disp & 7
    for k in range(4):
        if mem.bgcnt[k] is None or not mem.disp & (0x100 << k) or k in mem.skip:
            continue
        if (mode == 1 and k == 2) or (mode == 2 and k >= 2):
            draw_affine(mem, k, what, '; '.join(c for c in dict.fromkeys(cites) if c))
        else:
            draw_layer(mem, k, what, '; '.join(c for c in dict.fromkeys(cites) if c))
    for k, addr, n in maps:
        if mem.bgcnt[k] is not None:
            draw_map(mem, k, addr, n, what, '; '.join(c for c in dict.fromkeys(cites) if c))
if objlayouts:
    os.makedirs(os.path.join(OUT, 'objtail'), exist_ok=True)
    with open(os.path.join(OUT, 'objtail', 'LAYOUT.tsv'), 'w') as f:
        f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
        for row in objlayouts:
            f.write('%s\t%d\t%d\t%016x\n' % row)
os.makedirs(os.path.join(OUT, 'screens'), exist_ok=True)
with open(os.path.join(OUT, 'screens', 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for row in layouts:
        f.write('%s\t%d\t%d\t%016x\n' % row)
for fn in ('drawn_tiles.txt', 'laid_tiles.txt'):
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
print('states', len(states), 'layers drawn', len(index), 'images', len(seen), 'skipped', len(skipped), 'tiles drawn', len(drawn))
print(collections.Counter(r[1].split(':')[0][:50] for r in skipped).most_common(6))

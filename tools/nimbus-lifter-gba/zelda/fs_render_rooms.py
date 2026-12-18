#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Four Swords (AZLE01 USA): draw every room and block background from the ROM, as the stage loader builds them (Marrow/OPUSB).

  fs_render_rooms.py ROM OUTDIR [--metatiles | --bganim | --unreached LAID_DIR...]

Reference: the zeldaalttp decomp (d3802f5, checksum.sha1 = this cart; asm read as text) and the engine map
~/.cache/b8ke-move/fs/fs_engine_map.md (file:line below in that tree). Same engine family as The Minish Cap (tmc_render_rooms.py).
- Archives: gGfx 0844DD74, gMapData 0854F7E8 (src/main.c:58-59).
- Records (sub_0801484C @0801484C, asm/file_select.s:10569-10646): 12 bytes {u32 src (bit 31 = another follows; low 31 = gMapData offset),
  u32 dest, s32 size}; dest 0 = palette group src & 0x7FFFFFFF; size < 0 = LZ77, else a copy of (size << 10) >> 11 halfwords.
- Palette groups (load_palette_from_gfx_group @0800B890, src/rom2.c:4-27): gPaletteGroups 08429750 (42 pointers) -> 4-byte entries
  {u16 gGfx byte offset, u8 bank 0-31, u8 count (low nibble, 0 = 16) | continue << 7}. Brightness 1 (no LUT) = direct BGR555.
- Tables (fs_engine_map.md 1.2): tileset chains 08146078[6], room chains 08146090[123] (63x63 metatile maps: bottom -> 02038000, top
  -> 0203A000), block chains 0814627C[217] (28x28: bottom -> 02038000, top -> 02038800), BG-animation id lists 08146060[6].
- Rooms: descriptors {u8 room, u8 tileset, ...} from 0842B8A8[stage] (8-byte rows {desc*, flags}, counts 0842B8C0) plus 0842AD18,
  0842AD08 and 0842F0D4 (sub_080133D0 @080133D0 file_select.s:7710). Blocks: 0842B8CC[stage] rows {blockDesc*, flags} (counts
  0842B8DC; blockDesc u16 block), drawn in their stage's tileset (stage 0 -> 1, 1 -> 3, 2 -> 0, 3 -> 2; sub_080131FC file_select.s:7462).
- Layers (MapLayer as TMC): bottom 0201F020 (BG2 0x1C02, char base 0), top 0200B320 (BG1 0x1D05, char base 1); metatile v draws
  defs layer + 0x7004 + 8v as TL, TR, BL, BR (sub_080159F4 file_select.s:12934). BG3 0x1E07 (char base 1, screen 0600F000) where
  the tileset chain loads that map (sub_0801620C file_select.s:14054).
- Event chains: code that calls LoadMapData on a chain of its own mid-stage: 08143FD8 (sub_080456F0 game_select.s:44463-44466, when the
  entity's counter reaches 4): BG tiles -> 06008000, a BG3 screen -> 0600F000, palette group 0x27 (all BG banks); drawn from that
  chain alone as BG3 0x1E07 (08142374[+38], sub_0801620C file_select.s:14066-14069). (08143FFC, sub_08035DC4 game_select.s:10898,
  reloads tileset 0's own BG3 tiles, screen and palette group 0x0A: drawn with tileset 0.)
--metatiles: every metatile definition each tileset chain loads, 16 per row at a 24 px stride, only BG banks the chains write; empty
  definitions and metatiles drawing 0x7C1F left out (gba #1045 rules).
--bganim: animations 08138BB4[id] of the tileset's list: frames {u32 record*, s32 timer} (terminator record 0); records {u16
  vramOffset, u8 count - 1, u8 flags (bit 4 = palette), u32 gGfx offset} (+ continue bit 31) (sub_08015D04 file_select.s:13358);
  after every animation's frame 0, each frame k of animation A: a sheet of the metatiles reading A's tiles or palettes.
--unreached: owner-tail sheets (gba #1079; tmc_render_rooms.py --unreached, Taiketsu render_unreached): per tileset alone and per room
  and block on it, the BG tiles its chains load (06000000-0600BFFF) and the tiles its BG animations copy in, that no
  LAID_DIR/laid_tiles.txt keys, 16 per row, in each BG bank the chains write (a tile is left out of a bank where it would use an
  unloaded or placeholder colour); each (tile list, bank colours) once; reported side by side with the bound figure.
Output (Kirby form): OUTDIR/<mode>/<sha1-16>.png + LAYOUT.tsv, index.tsv, skipped.tsv, drawn_tiles.txt / laid_tiles.txt.
"""
import collections, hashlib, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]; N = len(rom)
MODE = sys.argv[3] if len(sys.argv) > 3 else ''
u8 = lambda a: rom[a - B]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + N
GFX, MAPDATA, PALGROUPS = 0x0844DD74, 0x0854F7E8, 0x08429750
TILESETS, ROOMS, BLOCKS, ANIMLISTS, ANIMTAB = 0x08146078, 0x08146090, 0x0814627C, 0x08146060, 0x08138BB4
BOTTOM, TOP = 0x0201F020, 0x0200B320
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
        self.vram, self.vok = bytearray(0x10000), bytearray(0x10000)
        self.ew, self.eok = bytearray(0x40000), bytearray(0x40000)
        self.pal, self.pok = [0] * 512, [False] * 512
        self.cbanks = set()

    def clone(self):
        m = Mem(); m.vram, m.vok, m.ew, m.eok = bytearray(self.vram), bytearray(self.vok), bytearray(self.ew), bytearray(self.eok)
        m.pal, m.pok, m.cbanks = list(self.pal), list(self.pok), set(self.cbanks)
        return m

    def write(self, dest, data):
        if 0x06000000 <= dest < 0x06010000:
            o = dest - 0x06000000; n = min(len(data), 0x10000 - o); self.vram[o:o + n] = data[:n]; self.vok[o:o + n] = b'\1' * n
        elif 0x02000000 <= dest < 0x02040000:
            o = dest - 0x02000000; n = min(len(data), 0x40000 - o); self.ew[o:o + n] = data[:n]; self.eok[o:o + n] = b'\1' * n

    def palette_group(self, g):
        p = u32(PALGROUPS + 4 * g)
        for _ in range(64 if isrom(p) else 0):
            off, bank, cnt = u16(p), u8(p + 2), u8(p + 3)
            for k in range(16 * ((cnt & 0xF) or 16)):
                if 16 * bank + k < 512:
                    self.pal[16 * bank + k] = u16(GFX + off + 2 * k); self.pok[16 * bank + k] = True
            self.cbanks |= {b for b in range(bank, bank + ((cnt & 0xF) or 16)) if b < 16}
            if not cnt & 0x80:
                break
            p += 4

    def chain(self, d):
        bad = []
        for _ in range(64):
            src, dest, size = u32(d), u32(d + 4), struct.unpack_from('<i', rom, d + 8 - B)[0]
            if dest:
                a = MAPDATA + (src & 0x7FFFFFFF)
                data = lz77(a) if size < 0 else bytes(rom[a - B:a - B + (((size << 10) & 0xFFFFFFFF) >> 11) * 2])
                if data is None:
                    bad.append('stream at %08x does not decode' % a)
                else:
                    self.write(dest, data)
            else:
                self.palette_group(src & 0x7FFFFFFF)
            if not src & 0x80000000:
                break
            d += 12
        return bad

    def u16s(self, addr, n):
        o = addr - 0x02000000
        return struct.unpack_from('<%dH' % n, self.ew, o), all(self.eok[o:o + 2 * n])


def nonuniform(t):
    """the coverage rule (tools/agb/kirby/coverage_a7k.py:21): a 4bpp tile is uniform when all its pixels (nibbles) are equal"""
    return len({b & 15 for b in t} | {b >> 4 for b in t}) > 1


def rgba(c):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 255)


layouts = collections.defaultdict(list); index = []; skipped = []; drawn = set(); seen = set()
def entries_idx(mem, ents, w, h, cb):
    idx = np.zeros((8 * h, 8 * w), np.int16); tiles = set()
    for ty in range(h):
        for tx in range(w):
            e = ents[ty * w + tx]
            if e is None:
                continue
            t = cb + 32 * (e & 0x3FF)
            if t + 32 > 0x10000 or not all(mem.vok[t:t + 32]):
                return None, None, 'cell %d,%d names tile %d the state never loads' % (tx, ty, e & 0x3FF)
            tb = bytes(mem.vram[t:t + 32]); tiles.add(tb)
            d = np.frombuffer(tb, np.uint8); blk = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
            blk = np.where(blk > 0, blk + 16 * (e >> 12), 0)
            if e & 0x400: blk = blk[:, ::-1]
            if e & 0x800: blk = blk[::-1, :]
            idx[8 * ty:8 * ty + 8, 8 * tx:8 * tx + 8] = blk
    return idx, tiles, ''


def emit(mem, idx, tiles, what, src, sub):
    used = set(np.unique(idx).tolist()) - {0}
    miss = sorted(u for u in used if not mem.pok[u])
    if miss:
        skipped.append((what, 'uses colours the state never loads: %s' % miss[:8])); return
    if any(mem.pal[u] == 0x7C1F for u in used):
        skipped.append((what, 'draws the placeholder colour 0x7C1F')); return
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
                    layouts[sub].append((name, x, y, identity(blk.tobytes())))
    drawn.update(tiles)
    index.append((sub, what, src, sub + '/' + name))


def draw_map(mem, what, src, layer, mapaddr, w, h, cb, sub='rooms'):
    m, ok = mem.u16s(mapaddr, w * h)
    if not ok:
        skipped.append((what, 'map not loaded')); return
    st, _ = mem.u16s(layer + 0x7004, 0x2000); lo = layer + 0x7004 - 0x02000000
    ents = [None] * (4 * w * h)
    for ty in range(h):
        for tx in range(w):
            v = m[ty * w + tx]
            if v >= 0x800 or not all(mem.eok[lo + 8 * v:lo + 8 * v + 8]):
                skipped.append((what, 'metatile %d at %d,%d beyond the loaded definitions' % (v, tx, ty))); return
            for k in range(4):
                ents[(2 * ty + k // 2) * 2 * w + 2 * tx + k % 2] = st[4 * v + k]
    idx, tiles, why = entries_idx(mem, ents, 2 * w, 2 * h, cb)
    if why:
        skipped.append((what, why)); return
    emit(mem, idx, tiles, what, src, sub)


def sheet(mem, st, sel, cb, what, src, sub, allowed):
    cols = min(16, len(sel)); rows = (len(sel) + cols - 1) // cols
    idx = np.zeros((24 * rows - 8, 24 * cols - 8), np.int16); tiles = set(); nbad = 0
    for n, v in enumerate(sel):
        es = st[4 * v:4 * v + 4]
        if any((e >> 12) not in allowed for e in es):
            nbad += 1; continue
        part, t, why = entries_idx(mem, list(es), 2, 2, cb)
        if why or any(mem.pal[c] == 0x7C1F for c in np.unique(part).tolist() if c):
            nbad += 1; continue
        tiles |= t; idx[24 * (n // cols):24 * (n // cols) + 16, 24 * (n % cols):24 * (n % cols) + 16] = part
    if nbad:
        skipped.append((what, '%d of %d metatiles left out (bank not written, tile not loaded or 0x7C1F)' % (nbad, len(sel))))
    if nbad < len(sel):
        emit(mem, idx, tiles, what + ' (%d metatiles)' % (len(sel) - nbad), src, sub)


def anim_frames(i):
    f = u32(ANIMTAB + 4 * i); out = []
    for _ in range(64 if isrom(f) else 0):
        g = u32(f)
        if not g:
            break
        recs = []
        for _ in range(16):
            w = u32(g); recs.append((w & 0xFFFF, ((w >> 16) & 0xFF) + 1, bool(w >> 28 & 1), GFX + u32(g + 4)))
            if not w >> 31:
                break
            g += 8
        out.append(recs); f += 8
    return out


def apply_frame(mem, recs):
    for off, n, is_pal, src in recs:
        if is_pal:
            for k in range(16 * n):
                if off // 2 + k < 512:
                    mem.pal[off // 2 + k] = u16(src + 2 * k); mem.pok[off // 2 + k] = True
        else:
            mem.write(0x06000000 + off, rom[src - B:src - B + 32 * n])


def tileset_state(t):
    mem = Mem(); bad = mem.chain(u32(TILESETS + 4 * t))
    return mem, bad


LAYERS = (('bottom', BOTTOM, 0x0000), ('top', TOP, 0x4000))
# rooms and blocks from the cart's descriptor tables
rooms = collections.OrderedDict(); blocks = collections.OrderedDict()
STAGE_TILESET = {0: 1, 1: 3, 2: 0, 3: 2}
for stage in range(6):
    tab, cnt = u32(0x0842B8A8 + 4 * stage), u8(0x0842B8C0 + stage)
    for k in range(cnt if isrom(tab) else 0):
        d = u32(tab + 8 * k)
        if isrom(d):
            rooms.setdefault((u8(d), u8(d + 1)), 'stage %d row %d (descriptor %08x)' % (stage, k, d))
for tab, n in ((0x0842AD18, 4), (0x0842AD08, 4)):
    for k in range(n):
        d = u32(tab + 4 * k)
        if isrom(d):
            rooms.setdefault((u8(d), u8(d + 1)), 'table %08x[%d] (descriptor %08x)' % (tab, k, d))
rooms.setdefault((u8(0x0842F0D4), u8(0x0842F0D5)), 'descriptor 0842F0D4')
for stage in range(4):
    tab, cnt = u32(0x0842B8CC + 4 * stage), u8(0x0842B8DC + stage)
    for k in range(cnt if isrom(tab) else 0):
        d = u32(tab + 8 * k)
        if isrom(d):
            blocks.setdefault(u16(d), (STAGE_TILESET[stage], 'stage %d row %d' % (stage, k)))
done_sets = set()
if MODE == '':
    for (r, t), why in rooms.items():
        if r >= 123 or t >= 6:
            skipped.append(('room %d tileset %d' % (r, t), 'index outside the tables (%s)' % why)); continue
        mem, bad = tileset_state(t); bad += mem.chain(u32(ROOMS + 4 * r))
        what = 'room %d tileset %d' % (r, t); src = why
        if bad:
            skipped.append((what, '; '.join(bad))); continue
        for lname, layer, cb in LAYERS:
            draw_map(mem, what + ' ' + lname, src, layer, 0x02038000 if lname == 'bottom' else 0x0203A000, 63, 63, cb)
        if any(mem.vok[0xF000:0xF800]) and (t, 'bg3') not in done_sets:   # the tileset's BG3 map (0x1E07: char base 1, screen 0x1E)
            done_sets.add((t, 'bg3'))
            ents = list(struct.unpack_from('<1024H', mem.vram, 0xF000))
            idx, tiles, why2 = entries_idx(mem, ents, 32, 32, 0x4000)
            if why2:
                skipped.append(('tileset %d BG3' % t, why2))
            else:
                emit(mem, idx, tiles, 'tileset %d BG3 (0x1E07)' % t, src, 'rooms')
    for chain, cite in ((0x08143FD8, 'event chain 08143FD8: sub_080456F0 game_select.s:44463-44466; BG3 0x1E07 sub_0801620C file_select.s:14066-14069'),):
        mem = Mem(); bad = mem.chain(chain)
        ents = list(struct.unpack_from('<1024H', mem.vram, 0xF000))
        idx, tiles, why2 = (None, None, '; '.join(bad)) if bad else entries_idx(mem, ents, 32, 32, 0x4000)
        if why2:
            skipped.append(('event chain %08x BG3' % chain, why2))
        else:
            emit(mem, idx, tiles, 'event chain %08x BG3 (0x1E07)' % chain, cite, 'rooms')
    for b, (t, why) in blocks.items():
        if b >= 217:
            continue
        mem, bad = tileset_state(t); bad += mem.chain(u32(BLOCKS + 4 * b))
        what = 'block %d tileset %d' % (b, t)
        if bad:
            skipped.append((what, '; '.join(bad))); continue
        for lname, layer, cb in LAYERS:
            draw_map(mem, what + ' ' + lname, why, layer, 0x02038000 if lname == 'bottom' else 0x02038800, 28, 28, cb)
elif MODE == '--metatiles':
    for t in range(6):
        mem, bad = tileset_state(t)
        if bad:
            skipped.append(('tileset %d' % t, '; '.join(bad))); continue
        for lname, layer, cb in LAYERS:
            st, _ = mem.u16s(layer + 0x7004, 0x2000); lo = layer + 0x7004 - 0x02000000
            sel = [v for v in range(0x800) if all(mem.eok[lo + 8 * v:lo + 8 * v + 8]) and (v == 0 or any(st[4 * v:4 * v + 4]))]
            for c in range(0, len(sel), 256):
                sheet(mem, st, sel[c:c + 256], cb, 'tileset %d %s metatiles %d-%d' % (t, lname, sel[c], sel[min(c + 255, len(sel) - 1)]),
                      'tileset chain %08x' % u32(TILESETS + 4 * t), 'metatiles', mem.cbanks)
elif MODE == '--bganim':
    for t in range(6):
        base, bad = tileset_state(t)
        lst = u32(ANIMLISTS + 4 * t); ids = []
        while isrom(lst) and len(ids) < 16 and u16(lst + 2 * len(ids)) != 0xFFFF:
            ids.append(u16(lst + 2 * len(ids)))
        anims = {i: anim_frames(i) for i in ids}
        for i in ids:
            if anims[i]:
                apply_frame(base, anims[i][0])
        for i in ids:
            hits, pals = [], set()
            for recs in anims[i]:
                for off, n, is_pal, _ in recs:
                    if is_pal:
                        pals.update(range(off // 32, off // 32 + n))
                    else:
                        hits.append((off, off + 32 * n))
            for lname, layer, cb in LAYERS:
                st, _ = base.u16s(layer + 0x7004, 0x2000); lo = layer + 0x7004 - 0x02000000; sel = []
                for v in range(0x800):
                    es = st[4 * v:4 * v + 4]
                    if not all(base.eok[lo + 8 * v:lo + 8 * v + 8]) or (v and not any(es)):
                        continue
                    if any(any(s0 < cb + 32 * (e & 0x3FF) + 32 and cb + 32 * (e & 0x3FF) < e1 for s0, e1 in hits) or (e >> 12) in pals for e in es):
                        sel.append(v)
                if not sel:
                    continue
                for k, recs in enumerate(anims[i]):
                    m = base.clone(); apply_frame(m, recs)
                    sheet(m, st, sel, cb, 'tileset %d %s bg anim %d frame %d' % (t, lname, i, k), 'anim table 08138BB4[%d]' % i, 'bganim',
                          m.cbanks | pals)
elif MODE == '--unreached':
    LAID_BEFORE = set()
    for d_ in sys.argv[4:]:
        LAID_BEFORE |= {bytes.fromhex(l.strip()) for l in open(os.path.join(d_, 'laid_tiles.txt'))}
    done_un = set()
    def unreached(mem, t, what, src):
        srcs = [bytes(mem.vram[o:o + 32]) for o in range(0, 0xC000, 32) if all(mem.vok[o:o + 32])]
        lst = u32(ANIMLISTS + 4 * t); n = 0
        while isrom(lst) and n < 16 and u16(lst + 2 * n) != 0xFFFF:
            for recs in anim_frames(u16(lst + 2 * n)):
                for off, cnt, is_pal, at in recs:
                    if not is_pal:
                        srcs += [bytes(rom[at + 32 * k - B:at + 32 * k + 32 - B]) for k in range(cnt)]
            n += 1
        tiles = list(dict.fromkeys(x for x in srcs if x not in LAID_BEFORE and nonuniform(x)))
        for bank in sorted(mem.cbanks):
            keep = []
            for x in tiles:
                d = np.frombuffer(x, np.uint8); used = {int(c) for c in np.stack([d & 15, d >> 4], -1).reshape(-1)} - {0}
                if all(mem.pok[16 * bank + c] and mem.pal[16 * bank + c] != 0x7C1F for c in used):
                    keep.append(x)
            key = (tuple(keep), tuple(mem.pal[16 * bank:16 * bank + 16]))
            if not keep or key in done_un:
                continue
            done_un.add(key)
            idx = np.zeros((8 * ((len(keep) + 15) // 16), 8 * min(16, len(keep))), np.int16)
            for k, x in enumerate(keep):
                d = np.frombuffer(x, np.uint8); blk = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
                idx[8 * (k // 16):8 * (k // 16) + 8, 8 * (k % 16):8 * (k % 16) + 8] = np.where(blk > 0, blk + 16 * bank, 0)
            emit(mem, idx, set(keep), '%s unreached tiles bank %d (%d tiles)' % (what, bank, len(keep)), src, 'unreached')
    for t in range(6):
        mem, bad = tileset_state(t)
        if not bad:
            unreached(mem, t, 'tileset %d' % t, 'tileset chain %08x' % u32(TILESETS + 4 * t))
    for (r, t), why in rooms.items():
        if r < 123 and t < 6:
            mem, bad = tileset_state(t); bad += mem.chain(u32(ROOMS + 4 * r))
            if not bad:
                unreached(mem, t, 'room %d tileset %d' % (r, t), why)
    for b, (t, why) in blocks.items():
        if b < 217:
            mem, bad = tileset_state(t); bad += mem.chain(u32(BLOCKS + 4 * b))
            if not bad:
                unreached(mem, t, 'block %d tileset %d' % (b, t), why)
for sub, rows in layouts.items():
    with open(os.path.join(OUT, sub, 'LAYOUT.tsv'), 'w') as f:
        f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
        for r in rows:
            f.write('%s\t%d\t%d\t%016x\n' % r)
os.makedirs(OUT, exist_ok=True)
for fn in ('drawn_tiles.txt', 'laid_tiles.txt'):
    with open(os.path.join(OUT, fn), 'w') as f:
        for t in sorted(drawn):
            f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\titem\tsource\tfile\n')
    for r in index:
        f.write('\t'.join(r) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as f:
    f.write('# item\treason\n')
    for r in skipped:
        f.write('\t'.join(r) + '\n')
print('rooms', len(rooms), 'blocks', len(blocks), 'layers drawn', len(index), 'images', len(seen), 'skipped', len(skipped), 'tiles drawn', len(drawn))
print(collections.Counter(r[1].split(' at ')[0].split(' (')[0][:50] for r in skipped).most_common(6))

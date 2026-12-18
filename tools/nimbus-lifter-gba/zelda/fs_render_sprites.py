#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Four Swords (AZLE01 USA): draw sprite frames from the ROM in the palettes the game pairs with them (Marrow/OPUSB).

  fs_render_sprites.py ROM BINDINGS.tsv OUTDIR

Same engine family as BZME01 (tmc_render_sprites.py); FS formats from ~/.cache/b8ke-move/fs/fs_engine_map.md section 2 (zeldaalttp
decomp d3802f5, asm read as text):
- Animations 08003228[s] -> animation pointers -> 4-byte frames {u8 frameIndex, u8 duration, u8 spriteSettings, u8 frameSettings}, bit 7
  of byte 3 ends the list (sub_08003870 @08003870 asm/rom1.s:4672-4713); frame 0xFF = none.
- OAM lists 0862F52C: two levels of u32 offsets from the table start (sub_08000CFC asm/rom1.s:1159-1172); u8 count, 5-byte pieces
  {s8 x, s8 y, b2, b3, b4}: b2 bits 6-7 shape, 4-5 size, bit 2 hflip, bit 3 vflip, bits 0-1 tile bits 8-9; tile = base + b3 + ((b2 & 3)
  << 8); b4 bit 7 = absolute OBJ palette b4 & 0xF, else the entity's (rom1.s:1159-1366). Unflipped top-left = (x, y); 1D mapping.
- gfx_mode dynamic k: sheet gGfx + 080034E8[k], frame tile table 080034F8[k] {u16 numTiles, u16 firstTile} (sub_080037EC rom1.s:4596).
  fixed T: gfx table 0842AA54[T] -> 8-byte records {u32 gGfx offset | continue << 31, u32 size}, each uploaded to the next 512-byte slot
  after the previous record (sub_0802C070 / sub_0802BFC4 file_select.s:62028-62286).
- palette_id objpal:N: 08146DBC[N] = count << 24 | gGfx byte offset (sub_0802C2DC file_select.s:62490); slot:N: OBJ bank N after the
  gameplay palette groups (2, game_select.s:1479) and the stage's tileset group; absolute pieces read those slots too.
--tail LAID_DIR...: owner-tail sheets (gba #1079; tmc_render_sprites.py --tail): per bound pairing of a dynamic or fixed sheet, the
tiles its shown frames upload (dynamic: the frame's tiles; fixed: the whole block) that no LAID_DIR/laid_tiles.txt keys, 16 per row
in bank 0 of the pairing's palette (tiles drawing 0x7C1F there left out), OUTDIR/tail/.
gfx_mode fixedswap 'T:BYTEOFF:GFXOFF:N': fixed type T's block with N bytes from gGfx + GFXOFF written at BYTEOFF (code that swaps
part of an entity's sheet, e.g. enemy 46 sub_0802A028 file_select.s:57727-57755); lz 'GFXOFF': an LZ77 stream at gGfx + GFXOFF
decompressed at the entity's base tile (e.g. object 98 form 1, sub_08034F78 game_select.s:8885-8924).
BINDINGS.tsv: rows (source, entity, sprite_index, gfx_mode, gfx_value, palette_id, file_line, confidence, notes, anim_kind, anim_values)
as tmc_render_sprites.py; anim_kind animations / frames / all. Frames drawing 0x7C1F are dropped. Output (Kirby form): OUTDIR/sprites/,
pieces/ (+ LAYOUT.tsv each), index.tsv, skipped.tsv, drawn_tiles.txt, laid_tiles.txt.
"""
import collections, hashlib, os, re, struct, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'kirby'))
from oam_layout import piece_cells, piece_image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[3]; N = len(rom)
TAIL = '--tail' in sys.argv
DRAWN_BEFORE = {bytes.fromhex(l.strip()) for d_ in (sys.argv[sys.argv.index('--tail') + 1:] if TAIL else [])
                for l in open(os.path.join(d_, 'laid_tiles.txt'))}
u8 = lambda a: rom[a - B]
s8 = lambda a: struct.unpack_from('<b', rom, a - B)[0]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + N
GFX, ANIMS, FOL, DYNOFF, DYNFR, FIXED, OBJPAL, PALGROUPS = 0x0844DD74, 0x08003228, 0x0862F52C, 0x080034E8, 0x080034F8, 0x0842AA54, 0x08146DBC, 0x08429750
NSPR = 176
SHAPE = {(0, 0): (1, 1), (0, 1): (2, 2), (0, 2): (4, 4), (0, 3): (8, 8), (1, 0): (2, 1), (1, 1): (4, 1), (1, 2): (4, 2), (1, 3): (8, 4),
         (2, 0): (1, 2), (2, 1): (1, 4), (2, 2): (2, 4), (2, 3): (4, 8)}
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


L1 = [u32(FOL + 4 * k) for k in range(NSPR)]; STARTS = sorted({x for x in L1 if x})
def nframes(s):
    if not L1[s]:
        return 0
    nx = [x for x in STARTS if x > L1[s]]; lim = nx[0] if nx else 1 << 32; k = 0
    while L1[s] + 4 * k < lim:
        v = u32(FOL + L1[s] + 4 * k)
        if v > L1[s]:
            lim = min(lim, v)
        k += 1
    return k


def objlist(s, f):
    return FOL + u32(FOL + L1[s] + 4 * f)


def anim_frames(s, anims):
    tab = u32(ANIMS + 4 * s)
    if not isrom(tab):
        return None
    out = set()
    for a in anims:
        p = u32(tab + 4 * a)
        if not isrom(p):
            return None
        for k in range(256):
            if u8(p + 4 * k) != 0xFF:
                out.add(u8(p + 4 * k))
            if u8(p + 4 * k + 3) & 0x80:
                break
    return out


def pal_banks(group_ids):
    pal = [None] * 512
    for g in group_ids:
        p = u32(PALGROUPS + 4 * g)
        for _ in range(64 if isrom(p) else 0):
            off, bank, cnt = u16(p), u8(p + 2), u8(p + 3)
            for k in range(16 * ((cnt & 0xF) or 16)):
                if 16 * bank + k < 512:
                    pal[16 * bank + k] = u16(GFX + off + 2 * k)
            if not cnt & 0x80:
                break
            p += 4
    return {k: pal[256 + 16 * k:256 + 16 * k + 16] for k in range(16) if pal[256 + 16 * k] is not None}


GAMEPLAY = pal_banks((2,))                                     # gameplay OBJ banks (palette group 2, game_select.s:1479)


def fixed_block(t):
    p = u32(FIXED + 4 * t); out = bytearray()
    for _ in range(32 if isrom(p) else 0):
        w, size = u32(p), u32(p + 4)
        data = rom[GFX + (w & 0x7FFFFFFF) - B:GFX + (w & 0x7FFFFFFF) - B + size]
        out += data + bytes(-len(data) % 512)                 # the next record starts at the next 512-byte slot
        if not w >> 31:
            break
        p += 8
    return bytes(out) or None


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


def draw(s, what, mode, value, pid, only, env=None):
    env = GAMEPLAY if env is None else env
    okmask = None
    if mode == 'buf':
        buf0, label0, okmask = value
        src_of = lambda f: (buf0, label0)
    elif mode == 'dynamic':
        if not value.isdigit():
            skipped.append((what, 'dynamic sheet %s not resolved by the bindings' % value)); return
        k = int(value, 0); off = u32(DYNOFF + 4 * k); ftab = u32(DYNFR + 4 * k)
        def src_of(f):
            nt, first = u16(ftab + 4 * f), u16(ftab + 4 * f + 2)
            return (rom[GFX + off + 32 * first - B:GFX + off + 32 * (first + nt) - B], 'dynamic %d frame %d' % (k, f)) if nt else None
    elif mode == 'fixedswap':
        t_, at_, off_, n_ = (int(x, 0) for x in value.split(':'))
        blk = bytearray(fixed_block(t_) or b'')
        if len(blk) < at_ + n_:
            blk += bytes(at_ + n_ - len(blk))
        blk[at_:at_ + n_] = rom[GFX + off_ - B:GFX + off_ + n_ - B]
        src_of = lambda f, blk=bytes(blk): (blk, 'fixed %d with gGfx+%#x at %#x' % (t_, off_, at_))
    elif mode == 'lz':
        blk = lz77(GFX + int(value, 0))
        if not blk:
            skipped.append((what, 'gGfx+%s is not an LZ77 stream' % value)); return
        src_of = lambda f, blk=blk: (blk, 'LZ77 gGfx+%s' % value)
    elif mode == 'fixed':
        if not value.isdigit():
            skipped.append((what, 'fixed type %s not resolved by the bindings' % value)); return
        blk = fixed_block(int(value, 0))
        if not blk:
            skipped.append((what, 'fixed type %s has no records' % value)); return
        src_of = lambda f, blk=blk: (blk, 'fixed %s' % value)
    else:
        skipped.append((what, 'graphics mode %s not drawn here' % mode)); return
    if (pid.startswith('objpal:') and not pid[7:].isdigit()) or (pid.startswith('slot:') and not pid[5:].isdigit()):
        skipped.append((what, 'palette %s not resolved by the bindings' % pid)); return
    if pid.startswith('objpal:'):
        w = u32(OBJPAL + 4 * int(pid[7:], 0)); n = (w >> 24) or 1
        banks = [[u16(GFX + (w & 0xFFFFFF) + 32 * b + 2 * c) for c in range(16)] for b in range(n)]
    elif pid.startswith('slot:'):
        n0 = int(pid[5:], 0); banks = [env[k] for k in range(n0, 16) if k in env]
        if n0 not in env:
            skipped.append((what, 'OBJ slot %d not loaded by the palette groups of this state' % n0)); return
    else:
        skipped.append((what, 'palette %s not resolved by the bindings' % (pid or '(none)'))); return
    lut = np.zeros((512, 4), np.uint8)
    for b, cols in list(enumerate(banks[:16])) + [(16 + k, v) for k, v in env.items()]:
        for c, col in enumerate(cols):
            lut[16 * b + c] = rgba(col, c)
    def rgba_of(blk):
        o = lut[np.clip(blk, 0, 511)]; o[(blk <= 0) | (blk % 16 == 0)] = 0
        return o
    done = set(); tail = {}
    for f in range(max(nframes(s), max(only) + 1 if only else 0)):
        if only is not None and f not in only:
            continue
        got = src_of(f)
        if not got or not L1[s]:
            continue
        buf, label = got; nt = len(buf) // 32
        if TAIL:                                              # owner-tail: the tiles this shown frame uploads that no set keys
            if mode in ('dynamic', 'fixed'):
                for k in range(nt):
                    t = bytes(buf[32 * k:32 * k + 32])
                    if t not in DRAWN_BEFORE and len({b & 15 for b in t} | {b >> 4 for b in t}) > 1:
                        tail.setdefault(t, None)
            continue
        ol = objlist(s, f)
        if not isrom(ol) or not u8(ol) or (ol, label) in done:
            continue
        done.add((ol, label)); pieces = []; bad = ''
        for k in range(u8(ol)):
            p = ol + 1 + 5 * k
            x, y, b2, b3, b4 = s8(p), s8(p + 1), u8(p + 2), u8(p + 3), u8(p + 4)
            w, h = SHAPE.get(((b2 >> 6) & 3, (b2 >> 4) & 3), (0, 0))
            if not w:
                bad = 'piece %d shape' % k; break
            t0 = b3 + ((b2 & 3) << 8)
            if t0 + w * h > nt:
                bad = 'piece %d reads tiles %d..%d, outside the %d tiles' % (k, t0, t0 + w * h - 1, nt); break
            if okmask is not None and not all(okmask[32 * t0:32 * (t0 + w * h)]):
                bad = 'piece %d reads OBJ tiles the state never loads' % k; break
            if b4 & 0x80:
                if (b4 & 0xF) not in env:
                    bad = 'piece %d absolute slot %d not loaded' % (k, b4 & 0xF); break
                bank = 16 + (b4 & 0xF)
            else:
                bank = 0
            pieces.append((x, y, w, h, b2 & 4, b2 & 8, t0, bank))
        if bad:
            skipped.append((what + ' frame %d' % f, bad)); continue
        x0 = min(p[0] for p in pieces); y0 = min(p[1] for p in pieces)
        x1 = max(p[0] + 8 * p[2] for p in pieces); y1 = max(p[1] + 8 * p[3] for p in pieces)
        idx = np.zeros((y1 - y0, x1 - x0), np.int16); parts = []; pend = []
        for x, y, w, h, hf, vf, t0, bank in pieces:
            blk = np.zeros((8 * h, 8 * w), np.int16); raws = {}
            for k in range(w * h):
                tb = bytes(buf[32 * (t0 + k):32 * (t0 + k) + 32]); pend.append(tb)
                d = np.frombuffer(tb, np.uint8); cx, cy = k % w, k // w
                blk[8 * cy:8 * cy + 8, 8 * cx:8 * cx + 8] = np.stack([d & 15, d >> 4], -1).reshape(8, 8)
                raws[(8 * (w - 1 - cx if hf else cx), 8 * (h - 1 - cy if vf else cy))] = tb
            if hf: blk = blk[:, ::-1]
            if vf: blk = blk[::-1, :]
            blk = np.where(blk > 0, blk + 16 * bank, 0); parts.append((x - x0, y - y0, blk, raws))
            sub = idx[y - y0:y - y0 + 8 * h, x - x0:x - x0 + 8 * w]
            idx[y - y0:y - y0 + 8 * h, x - x0:x - x0 + 8 * w] = np.where(sub > 0, sub, blk)
        img = rgba_of(idx)
        if ((img[..., 3] > 0) & (img[..., 0] == 255) & (img[..., 1] == 0) & (img[..., 2] == 255)).any():
            skipped.append((what + ' frame %d' % f, 'draws the placeholder colour 0x7C1F')); continue
        cells, occluded, lt = piece_cells(img, parts, rgba_of); laid.update(lt); drawn.update(pend)
        row = (what + ' frame %d' % f, 'sprite %d %s' % (s, label), pid)
        index.append(('sprite',) + row + ('sprites/' + emit('sprites', img, cells),))
        for n in occluded:
            pimg, pc, lt = piece_image(parts[n][2], parts[n][3], rgba_of); laid.update(lt)
            index.append(('piece',) + row + ('pieces/' + emit('pieces', pimg, pc),))

    if TAIL and tail:                                         # 16 per row in bank 0 of the pairing's palette
        keep = []
        for t in tail:
            d = np.frombuffer(t, np.uint8); v = set(np.stack([d & 15, d >> 4], -1).reshape(-1).tolist()) - {0}
            if all(banks[0][c] != 0x7C1F for c in v):
                keep.append(t)
        if keep:
            idx = np.zeros((8 * ((len(keep) + 15) // 16), 8 * min(16, len(keep))), np.int16); cells = []
            for n, t in enumerate(keep):
                d = np.frombuffer(t, np.uint8); x, y = 8 * (n % 16), 8 * (n // 16)
                idx[y:y + 8, x:x + 8] = np.stack([d & 15, d >> 4], -1).reshape(8, 8); cells.append((x, y))
                laid.add(t); drawn.add(t)
            index.append(('tail', what, '%d uploaded tiles no set keys' % len(keep), pid, 'tail/' + emit('tail', rgba_of(idx), cells)))


GFXGROUPS, PALGROUP_OF = 0x084297F8, {
    # gfx group -> the palette groups the same code loads with it (fs_engine_map.md 4.3; file:line in the zeldaalttp decomp d3802f5)
    16: (2,), 13: (2,), 14: (2,), 15: (2,),               # gameplay sub_0803194C game_select.s:1435-1479 (stage OBJ sets 08427A04)
    2: (23,),                                              # sub_0802E78C rom2a.s:1539-1544
    3: (5,),                                               # sub_0802FB28 rom2a.s:4141-4144
    12: (35,),                                             # sub_080310DC game_select.s:322-325
    20: (15,),                                             # sub_08030100 rom2a.s:4872-4875
    21: (16, 17), 23: (16, 17),                            # file select sub_0800F9AC src/file_select.c:129-131 (+ sub_0800FDD4)
    28: (22,),                                             # sub_080308F8 src/game_select.c:85-86
    35: (20,),                                             # sub_0802DEB8 rom2a.s:342-350
}


def lz77(at):
    at -= B
    if rom[at] != 0x10:
        return None
    n = int.from_bytes(rom[at + 1:at + 4], 'little'); o = bytearray(); ip = at + 4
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


def group_mem(g, state=None):
    """(OBJ VRAM 06010000-06017FFF, its loaded mask, EWRAM) after load_gfx_group(g) (src/rom2.c:97-139; English: ctrl 7, 15 or 1) on top
    of state"""
    obj, ok, ew = (bytearray(x) for x in state) if state else (bytearray(0x8000), bytearray(0x8000), bytearray(0x40000))
    p = u32(GFXGROUPS + 4 * g)
    for _ in range(64 if isrom(p) else 0):
        w0, dest, size = u32(p), u32(p + 4), struct.unpack_from('<i', rom, p + 8 - B)[0]; ctrl = (w0 >> 24) & 0xF
        if ctrl in (7, 15, 1):
            src = GFX + (w0 & 0xFFFFFF); data = lz77(src) if size < 0 else rom[src - B:src - B + size]
            if data and 0x06010000 <= dest < 0x06018000:
                o = dest - 0x06010000; n = min(len(data), 0x8000 - o); obj[o:o + n] = data[:n]; ok[o:o + n] = b'\1' * n
            elif data and 0x02000000 <= dest < 0x02040000:
                o = dest - 0x02000000; ew[o:o + len(data)] = data[:0x40000 - o]
        if not (w0 >> 24) & 0x80:
            break
        p += 12
    return obj, ok, ew


STAGE_SETS = [u8(0x08427A04 + k) for k in range(6)]       # gameplay: gfx 16, then 08427A04[stage], then 1 (game_select.s:1481-1490)


def objvram_alts(value, who):
    """'G1/G2/...@T' (gfx groups whose OBJ records cover base tile T, fs_bindings_notes.md 7) or 'preview@T': [(label, OBJ bytes from
    tile T, loaded mask, palette group ids)] or a reason string.
    - a list with 16 (gameplay): the gameplay state of each stage: gfx 16, then the stage set 08427A04[stage] over it
      (game_select.s:1481-1488); tiles 0-0x7F are the players' dynamic slots then, not group graphics
    - one other group: that group's state, palette groups PALGROUP_OF; several other groups: which screen spawns it is not proven
    - preview: gfx 20 + the stage preview DMA sub_08030214 (rom2a.s:4996-5013), buffers 08427910[k] -> 06014000, k 0-4"""
    head, t = value.split('@'); t = int(t, 0); out = []
    if head == 'preview':                                    # object 70's definition gives base tile 0; its pieces name tiles 0x200+
        t = 0
        obj, ok, ew = group_mem(20)
        ks = sorted({int(m) for w in who for m in re.findall(r'sub_0804C8A8\(70,\d+,(\d)\)', w)}) or range(5)
        for k in ks:
            src, n = u32(0x08427910 + 8 * k) - 0x02000000, u32(0x08427914 + 8 * k) & 0xFFFF
            o2, k2 = bytearray(obj), bytearray(ok); o2[0x4000:0x4000 + n] = ew[src:src + n]; k2[0x4000:0x4000 + n] = b'\1' * n
            out.append(('gfx 20 + stage preview %d' % k, bytes(o2[32 * t:]), bytes(k2[32 * t:]), (15,)))
        return out
    gs = [int(g) for g in head.split('/') if g.isdigit()]
    if 16 in gs or (gs and set(gs) <= set(STAGE_SETS)):          # stage sets load only in gameplay (over gfx 16)
        if t < 0x80:
            return 'base tile %#x: the players\' dynamic slots in gameplay, not group graphics' % t
        seen_b = set()
        ok16 = group_mem(16)[1]
        for st, g2 in enumerate(STAGE_SETS):
            ok2 = group_mem(g2)[1]
            if (g2 if ok2[32 * t] else 16 if ok16[32 * t] else None) not in gs:
                continue                                  # in this stage the base tile holds another group's graphics
            obj, ok, _ = group_mem(g2, group_mem(16))
            key = bytes(obj[32 * t:])
            if key not in seen_b:
                seen_b.add(key); out.append(('gameplay stage %d (gfx 16 + %d)' % (st, g2), key, bytes(ok[32 * t:]), (2,)))
        return out
    if len(gs) != 1:
        return 'candidate groups %s: the screen that spawns it is not proven' % head
    if gs[0] not in PALGROUP_OF:
        return 'no palette group is proven for gfx group %d' % gs[0]
    obj, ok, _ = group_mem(gs[0])
    return [('gfx group %d' % gs[0], bytes(obj[32 * t:]), bytes(ok[32 * t:]), PALGROUP_OF[gs[0]])]


pairs = collections.OrderedDict()
for line in open(sys.argv[2]):
    f = line.rstrip('\n').split('\t')
    if line.startswith('#') or line.startswith('source\t') or len(f) < 7:
        continue
    try:
        s = int(f[2], 0)
    except ValueError:
        continue
    akind, avals = (f[9], f[10]) if len(f) > 10 else ('all', '')
    pairs.setdefault((s, f[3], f[4], f[5], akind, avals), []).append('%s %s (%s)' % (f[0], f[1], f[6]))
for (s, mode, value, pid, akind, avals), who in pairs.items():
    what = 'sprite %d %s %s %s %s %s [%s%s]' % (s, mode, value, pid, akind, avals[:40], who[0][:80], ' +%d more' % (len(who) - 1) if len(who) > 1 else '')
    if not 0 <= s < NSPR:
        skipped.append((what, 'sprite index outside the 176-entry tables')); continue
    if s == 0 and not all(w.startswith('player') for w in who):
        skipped.append((what, "sprite 0 is the players' frame table; a non-player definition naming sprite 0 sets its sprite in code")); continue
    only = None
    if akind in ('animations', 'frames'):
        vals = [int(v) for v in avals.split(',') if v.strip().isdigit()]
        only = set(vals) if akind == 'frames' else anim_frames(s, vals)
        if only is None:
            skipped.append((what, 'no animation table for sprite %d' % s)); continue
    if mode == 'objvram':
        if '@' not in value:
            skipped.append((what, 'objvram value %s not understood' % value)); continue
        alts = objvram_alts(value, who)
        if isinstance(alts, str):
            skipped.append((what, alts)); continue
        for label, buf, ok, pgs in alts:
            draw(s, what + ' ' + label, 'buf', (buf, label, ok), pid, only, pal_banks(pgs))
        continue
    draw(s, what, mode, value, pid, only)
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
print('pairings', len(pairs), 'frames drawn', sum(1 for r in index if r[0] == 'sprite'), 'images', len(seen), 'skipped', len(skipped), 'laid', len(laid))
print(collections.Counter(r[1][:45] for r in skipped).most_common(6))

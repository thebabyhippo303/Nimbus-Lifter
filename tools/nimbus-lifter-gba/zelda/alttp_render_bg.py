#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A Link to the Past (AZLE01 USA, the ALttP half): draw the overworld screens and dungeon rooms from the ROM, as the loaders build
them (Marrow/OPUSB).

  alttp_render_bg.py ROM OUTDIR [--rooms ROOMSETS.tsv]

Reference: zeldaalttp decomp d3802f5 (asm read as text) and ~/.cache/b8ke-move/alttp/alttp_engine_map.md (file:line below in that tree).
- Backgrounds are stored as finished GBA screen entries (map 3.0): LZ77 streams of 8192 B = 4 screen blocks TL, TR, BL, BR (512x512 px),
  entries {tile 0-9 (char block 0), hflip 10, vflip 11, BG bank 12-15}.
  Overworld area A: screen s = 0814FC30[A]; BG2 ground = 0814FCC0[s], BG1 overlay = 0814FF40[s]; a large area (its quadrant areas share s)
  also draws s+1, s+8, s+9 (sub_08076D10 rom3.s:51814-52083). Dungeon room R: BG3 08162258[R], BG2 081618D8[R], BG1 08161D98[R]
  (sub_0807FF10 rom3.s:71431-72003, upload sub_08079204 rom3.s:56625-56700).
- Tiles (sub_0812E8DC rom5.s:2825-3327): main set m = 0822B4FC[0xC99] (8 BG sheet ids), aux a = 0822B864[0xC9A] (4, 255 = keep m):
  06000000 + 0x800 k <- sheet {m0, m1, m2, a0|m3, a1|m4, a2|m5, a3|m6, m7}[k] from 0822B150 (LZ77, 64 tiles); file load (sub_0812EED8
  rom5.s:3561-3652, sub_0812FB90 rom5.s:5199-5225): 0822B9E4[lang 1] -> 06004000/5000/6000, 0822B9C8[1] -> 06007000. Overworld: 0xC99 =
  0x20 / 0x21 (area & 0x40), 0xC9A = 0814C868[A] (sub_0806A0C0 rom3.s:23999-24135). Room: 0xC9A = header byte 2 (08164020[R], sub_08080D00
  rom3.s:75066-75418); 0xC99 from the entrance record +30 (08150EC4, 44-byte rows, rom3.s:55669-55690, 55966-55970) given in ROOMSETS.tsv.
- Colours (map 2): RAM image i = LUT1(083BD758[i]) for i < 4096 (sub_08130D9C rom5.s:7700-7862; LUT 0822BE66 + 64 * 1, brightness byte
  1 = normal); fixed BG 128-255 = LUT1(083BF758[0..127]) (sub_08130384 rom5.s:6310-6391). Overworld: BG main 0822BC38[CAB] + 0xD00, five
  8-colour half-rows -> banks 2-6 cols 0-7 (sub_081305E0 rom5.s:6635-6730; walk: +8 after each half-row unless the low byte is 0,
  (s & 0xF8) == 0xF8 -> s & 0xFF08); CAB = (A & 0x3F in {3,5,7} ? 2 : 0) + (A & 0x40 ? 1 : 0) (sub_080774C8 rom3.s:52804-52875); then
  sub_0813084C(spr, bg = 0814C8E8[A]) (rom5.s:6977-7134): 0822BD1C[4 bg + 0/1/2] -> CAC / CAD / CB0 (negative = none); aux 1 0822BC44[CAC]
  + 0xE00 -> banks 2-4 cols 8-15, aux 2 0822BC44[CAD] + 0xE00 -> banks 5-7 cols 8-15 (sub_0813068C / sub_0813076C, same walk), backdrop
  LUT1(0x2669 LW / 0x2A32 DW) -> colour 8 of banks 2-7 (rom5.s:6817-6835), aux 3 0822BB64[CB0] + 0xC00, 8 colours -> bank 7 cols 0-7
  (rom5.s:7051-7066). Room: 0822BC6C[4 * header byte 1] = CAE; 0822BC10[CAE] + 0x400, 96 colours -> banks 2-7 (sub_0813041C
  rom5.s:6392-6440).
--screens (map 5-6): title (sub_0812D430 rom5.s:140-212: 083B37B4 -> 06000000, 083B47FC -> 06003400, 083C23D4 -> 06002000 for
language != 0; maps 083B53A0 BG2, 083B5144 BG1; colours sub_0812D338 rom5.s:15-135: fixed banks, 083B556C 128 -> BG 32..159,
0822B048 16 -> bank 13, all via LUT1); save-error screen, US (sub_080697D8 rom3.s:22769-22895: 083B2064 -> 06000000, map 083B3154,
083B1998 80 colours direct -> BG 0..79); Mode 7 world map (sub_080B1DB4 rom3a.s:22686-22842: raw 8bpp 0828A7E0 (256 tiles), u8 affine
map 64x64 083BFEF8 LW / 083C0EF8 DW, 256 colours 083BFA58 / 083BFB58 via LUT1).
--unreached LAID_DIR... (with or without --rooms): owner-tail sheets (gba #1079): per area / room state, the BG sheet tiles it loads
into char block 0 (06000000-06003FFF) that no LAID_DIR/laid_tiles.txt keys, 16 per row, in each BG bank 2-7 its palette loaders write
(a tile is left out of a bank where it would use an unloaded or placeholder colour); each (tile list, bank colours) once.
--hud LAID_DIR...: owner-tail sheets of BG char block 1 (06004000-06007FFF, BG0 0xF004) in BG banks 0-1 = the HUD palette, eight
4-colour groups from RAM 0x308 + 0822BC0C[CAA] at a 16-colour stride (sub_08130384 rom5.s:6310-6391), CAA = 0 in gameplay (rom3.s:
24143-24146, sub_08073ACC rom3.s:45010-45013): (1) gameplay HUD: 0822B9E4[language 1] -> 06004000/5000/6000 (sub_0812EED8),
0822B9C8[1] -> 06007000 (sub_0812FB90); (2) item menu (sub_081293B0 src/interface.c:5-96, which loads no colours): font2 083BA758
-> 06004000, font3 083BB758 -> 06005000 (language 1, :77-78); and with gRam+0x9AD == 76 LZ 08279684 / 08279B88 / 0827A228 ->
06005600 / 06006000 / 06007000 (:8-10).
--hud also draws every language L = 0..6 (gba #1147: alt-lang tiles stay in the denominator and are drawn in their loader-bound
colours, as KirBA render_raw.py / render_bgscreens.py do): 0822B9E4[3L..3L+2] + 0822B9C8[L], and the item-menu fonts of L
(src/interface.c:76-93: L 0 font6 083BCF58 -> 06005000 (its 02003080 glyph buffer is built by code, not drawn); L 1-2 font2/font3;
L 3/5/6 font1 083B6358 (0x1400) + font4 083BBF58 -> 06005400; L 4 font1 + font5 083BC758), all in the HUD palette (no language
input). --screens also draws the language-0 save-error screen (sub_080697D8 rom3.s:22769-22895: 083B0F1C, map 083B1A38, 083B1998).
--extra ROOMSETS.tsv LAID_DIR...: owner tails (~/.cache/b8ke-move/alttp/screens2.md): dungeon map (module 14 sub 3, sub_080B3770
rom3a.s:26070-26231, sub_0812ECDC rom5.s:3328-3485): BG tiles 0822B9AC[L] -> 06008000 and the sprite set's sheets 1-3 -> 06008800/9000/
9800, 0822B9C8[L] -> 06007000 (L 0..6; every room sprite set), colours RAM 0xB80.. -> BG 32..127 (sub_08133304 rom5.s:12879-12912),
HUD set 1 -> BG 0..31 (CAA = 1, rom3a.s:26162-26165), drawn in BG banks 0-7; OBJ: 0822B9AC[L] + the sheets in OBJ banks 4-6 (cols 0-7
= RAM 0x3D0 / 0x3E0 / 0x3F0, sub_08130260 rom5.s:6148-6216) and 7 (Link); attract legend pictures 082788B8 -> 06006000 (src/
interface.c:414-418) shown in BG bank 1 by the VRAM lists 08170634 (sub_080B7F6C rom3a.s:35804-35833), colours 0816FF2E via LUT1 ->
BG 0..191 (rom3a.s:32403-32414), HUD set 1, BG 26 = 0x7FFF (rom3a.s:32430-32433); dialogue glyphs hud.4bpp 083B5758 (copied whole
when 8-px aligned, src/hud.c:18-110) in BG bank 1 (text entries 0x1180 + n, hud.s:2659-2908), gameplay HUD colours (CAA 0).
--anim: overworld animated tiles (map 7): sub_0812FD88 rom5.s:5465-5510 caches BG sheet k (2 KB) at 02009A00 and the first 1 KB of
sheet k + 1 at 0200A200, k = 88 for mountain areas (A & 0xBF in {3, 5, 7}) else 90 (rom3a.s:36130-36150); sub_080A7048 (src/rom3a.c:
268-272) copies frame f (0x400 B at 0x400 f) to 06003800 (tiles 448-479); every area layer that names those tiles is drawn once per
frame 0-2.
--screens also: the Triforce room (sub_0806B528 rom3.s:26690-26760: main 36, aux 81; sub_08077E64(4) = BG main CAB 4, then
sub_0813084C(14, 0); maps LZ 083C1EF8 BG2, 083C2270 BG1, 083C20E4 BG3) and the special areas 0x80 / 0x81 (sub_08078274 rom3.s:
54575-54755: main 0x20, aux 08150CE0[k] = 47, sub_0813084C(08150D00[k], 08150CF0[k] = 10), CAB kept (LW 0); screens 0814FC30[A] =
128 / 129). With --unreached LAID_DIR... after --screens, their owner tails too.
--anim with --rooms: dungeon animated tiles: sub_0812FCDC(0814CE1C[main set]) (rom3.s:25496-25511, 37140-37156; rom5.s) caches,
per frame f 0-2, 512 B of BG sheet k (93 / 94 / 95) at 0x200 f and 512 B of sheet 92 at 0x200 f (02009A00 / 02009E00 / 0200A200 +
02009C00 / 0200A000 / 0200A400) and sets gRam+0xA3A = 0x3600, so frames go to 06003600 (tiles 432-463); every room layer naming those
tiles is drawn once per frame.
Each layer image keeps the cells whose tiles and colours the state loads (others left empty, counted in skipped.tsv). Output (Kirby
form): OUTDIR/bg/<sha1-16>.png + LAYOUT.tsv, index.tsv, skipped.tsv, drawn_tiles.txt / laid_tiles.txt.
"""
import collections, hashlib, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]; N = len(rom)
u8 = lambda a: rom[a - B]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + N
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
# ALTTP_LUT=0/1/2 picks the brightness table (0822BE66 + 64 n; the game uses 1 = normal); 0 (identity) feeds alttp_lut_alias.py
LUT = [u16(0x0822BE66 + 64 * int(os.environ.get("ALTTP_LUT", "1")) + 2 * k) for k in range(32)]


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def lz77(at):
    if not isrom(at) or rom[at - B] != 0x10:
        return None
    at -= B; n = int.from_bytes(rom[at + 1:at + 4], 'little'); o = bytearray(); ip = at + 4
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


def conv(c):
    return LUT[c & 31] | LUT[(c >> 5) & 31] << 5 | LUT[(c >> 10) & 31] << 10


RAM = [conv(u16(0x083BD758 + 2 * i)) for i in range(4096)]
FIXED_BG = [conv(u16(0x083BF758 + 2 * i)) for i in range(128)]


def nonuniform(t):
    return len({b & 15 for b in t} | {b >> 4 for b in t}) > 1


def rgba(c):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 255)


class State:
    def __init__(self):
        self.vram, self.vok = bytearray(0x8000), bytearray(0x8000)
        self.pal, self.pok = [0] * 256, [False] * 256
        for i, c in enumerate(FIXED_BG):
            self.pal[128 + i] = c; self.pok[128 + i] = True

    def sheet(self, dest, at):
        d = lz77(at)
        if d is None:
            return 'sheet at %08x is not LZ77' % at
        o = dest - 0x06000000; n = min(len(d), 0x8000 - o); self.vram[o:o + n] = d[:n]; self.vok[o:o + n] = b'\1' * n
        return ''

    def sets(self, main, aux):
        m = [u8(0x0822B4FC + 8 * main + k) for k in range(8)]; a = [u8(0x0822B864 + 4 * aux + k) for k in range(4)]
        ids = [m[0], m[1], m[2]] + [a[k] if a[k] != 255 else m[3 + k] for k in range(4)] + [m[7]]
        bad = [self.sheet(0x06000000 + 0x800 * k, u32(0x0822B150 + 4 * s)) for k, s in enumerate(ids)]
        for k, at in enumerate((u32(0x0822B9E4 + 12 + 4 * j) for j in range(3))):
            bad.append(self.sheet(0x06004000 + 0x1000 * k, at))
        bad.append(self.sheet(0x06007000, u32(0x0822B9C8 + 4)))
        return [b for b in bad if b], ids

    def halfrows(self, s, dest, rows):
        for _ in range(rows):
            for k in range(8):
                self.pal[dest + k] = RAM[s & 0xFFF]; self.pok[dest + k] = True; s += 1
            if s & 0xFF:
                s = s & 0xFF08 if (s & 0xF8) == 0xF8 else s + 8
            dest += 16


layouts = []; index = []; skipped = []; drawn = set(); seen = set()
def draw_layer(st, data, what, src):
    if data is None or len(data) < 0x2000:
        skipped.append((what, 'layer stream does not decode to 8192 B')); return
    ents = struct.unpack_from('<4096H', data)
    idx = np.zeros((512, 512), np.int16); tiles = set(); empty = 0; nocol = 0
    for q in range(4):
        qx, qy = 256 * (q & 1), 256 * (q >> 1)
        for c in range(1024):
            e = ents[1024 * q + c]; t = 32 * (e & 0x3FF)
            if t + 32 > 0x8000 or not all(st.vok[t:t + 32]):
                empty += 1; continue
            tb = bytes(st.vram[t:t + 32]); d = np.frombuffer(tb, np.uint8)
            px = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
            bank = e >> 12; used = {int(v) for v in np.unique(px)} - {0}
            if any(not st.pok[16 * bank + v] or st.pal[16 * bank + v] == 0x7C1F for v in used):
                nocol += 1; continue
            px = np.where(px > 0, px + 16 * bank, 0)
            if e & 0x400: px = px[:, ::-1]
            if e & 0x800: px = px[::-1, :]
            y, x = qy + 8 * (c // 32), qx + 8 * (c % 32); idx[y:y + 8, x:x + 8] = px; tiles.add(tb)
    if empty or nocol:
        skipped.append((what, '%d cells name tiles the state never loads, %d use colours it never loads: left empty, the rest drawn' % (empty, nocol)))
    if not idx.any():
        return
    lut = np.array([rgba(st.pal[i]) for i in range(256)], np.uint8)
    img = lut[idx]; img[idx == 0] = 0
    im = Image.fromarray(img, 'RGBA'); name = hashlib.sha1(img.tobytes()).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'bg'); os.makedirs(d, exist_ok=True)
    if name not in seen:
        seen.add(name); im.save(os.path.join(d, name))
        for y in range(0, 512, 8):
            for x in range(0, 512, 8):
                b8 = img[y:y + 8, x:x + 8].copy(); b8[b8[..., 3] == 0] = 0
                if len({tuple(q) for q in b8.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(b8.tobytes())))
    drawn.update(t for t in tiles if nonuniform(t))
    index.append(('bg', what, src, 'bg/' + name))


def emit8(img, tiles, what, src):
    im = Image.fromarray(img, 'RGBA'); name = hashlib.sha1(img.tobytes()).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'bg'); os.makedirs(d, exist_ok=True)
    if name not in seen:
        seen.add(name); im.save(os.path.join(d, name))
        for y in range(0, img.shape[0], 8):
            for x in range(0, img.shape[1], 8):
                b8 = img[y:y + 8, x:x + 8].copy(); b8[b8[..., 3] == 0] = 0
                if len({tuple(q) for q in b8.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(b8.tobytes())))
    drawn.update(t for t in tiles if len(set(t)) > 1)
    index.append(('bg', what, src, 'bg/' + name))


HUD = '--hud' in sys.argv
EXTRA = sys.argv[sys.argv.index('--extra') + 1] if '--extra' in sys.argv else None
UNREACHED = '--unreached' in sys.argv or HUD or bool(EXTRA)
LAID_BEFORE = set()
if UNREACHED:
    for d_ in sys.argv[sys.argv.index('--hud' if HUD else '--extra' if EXTRA else '--unreached') + (2 if EXTRA else 1):]:
        if d_.startswith('--'):
            break
        LAID_BEFORE |= {bytes.fromhex(l.strip()) for l in open(os.path.join(d_, 'laid_tiles.txt'))}
done_un = set()


def unreached(st, what, src, lo=0, hi=0x4000, banks=range(2, 8)):
    tiles = list(dict.fromkeys(bytes(st.vram[o:o + 32]) for o in range(lo, hi, 32) if all(st.vok[o:o + 32])))
    tiles = [t for t in tiles if t not in LAID_BEFORE and nonuniform(t)]
    for bank in banks:
        keep = []
        for t in tiles:
            d = np.frombuffer(t, np.uint8); used = {int(v) for v in np.stack([d & 15, d >> 4], -1).reshape(-1)} - {0}
            if all(st.pok[16 * bank + v] and st.pal[16 * bank + v] != 0x7C1F for v in used):
                keep.append(t)
        key = (tuple(keep), tuple(st.pal[16 * bank:16 * bank + 16]))
        if not keep or key in done_un:
            continue
        done_un.add(key)
        idx = np.zeros((8 * ((len(keep) + 15) // 16), 8 * min(16, len(keep))), np.int16)
        for k, t in enumerate(keep):
            d = np.frombuffer(t, np.uint8); px = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
            idx[8 * (k // 16):8 * (k // 16) + 8, 8 * (k % 16):8 * (k % 16) + 8] = np.where(px > 0, px + 16 * bank, 0)
        lut = np.array([rgba(st.pal[i]) for i in range(256)], np.uint8)
        img = lut[idx]; img[idx == 0] = 0
        emit8(img, set(keep), '%s unreached tiles bank %d (%d tiles)' % (what, bank, len(keep)), src)


ROOMS = sys.argv[sys.argv.index('--rooms') + 1] if '--rooms' in sys.argv else None
SCREENS = '--screens' in sys.argv
ANIM = '--anim' in sys.argv
done = set()
for A in (range(0x80) if not (ROOMS or SCREENS or HUD or EXTRA) else ()):
    lw = not A & 0x40; s = u8(0x0814FC30 + A)
    st = State(); bad, ids = st.sets(0x20 if lw else 0x21, u8(0x0814C868 + A))
    cab = (2 if (A & 0x3F) in (3, 5, 7) else 0) + (0 if lw else 1)
    st.halfrows(0xD00 + u16(0x0822BC38 + 2 * cab), 32, 5)
    bg = u8(0x0814C8E8 + A); i3 = [struct.unpack_from('<b', rom, 0x0822BD1C + 4 * bg + k - B)[0] for k in range(3)]
    if i3[0] >= 0: st.halfrows(0xE00 + u16(0x0822BC44 + 2 * i3[0]), 40, 3)
    if i3[1] >= 0: st.halfrows(0xE00 + u16(0x0822BC44 + 2 * i3[1]), 88, 3)
    bk = conv(0x2669 if lw else 0x2A32)
    for b in range(2, 8):
        st.pal[16 * b + 8] = bk; st.pok[16 * b + 8] = True
    if i3[2] >= 0:
        v = 0xC00 + u16(0x0822BB64 + 2 * i3[2])
        for k in range(8):
            st.pal[112 + k] = RAM[v + k]; st.pok[112 + k] = True
    what0 = 'area %02X (%s, screen %d, sheets %s, CAB %d, bg %d -> %s)' % (A, 'LW' if lw else 'DW', s, ids, cab, bg, i3)
    if bad:
        skipped.append((what0, '; '.join(bad))); continue
    if UNREACHED:
        unreached(st, what0, 'area loads (sub_0812E8DC, sub_08073B98)'); continue
    large = A + 1 < 0x80 and u8(0x0814FC30 + A + 1) == s and A % 8 != 7
    for sc in ((s, s + 1, s + 8, s + 9) if large else (s,)):
        key = (sc, tuple(st.pal), bytes(st.vram))
        if key in done or sc >= 160:
            continue
        done.add(key)
        for lname, tab in (('BG2 ground', 0x0814FCC0), ('BG1 overlay', 0x0814FF40)):
            p = u32(tab + 4 * sc); data = lz77(p) if isrom(p) else None
            if ANIM:
                if data is None or not any(448 <= (e & 0x3FF) < 480 for e in struct.unpack_from('<4096H', data)):
                    continue
                k = 88 if (A & 0xBF) in (3, 5, 7) else 90
                cache = lz77(u32(0x0822B150 + 4 * k))[:0x800] + lz77(u32(0x0822B150 + 4 * (k + 1)))[:0x400]
                for f in range(3):
                    st2 = State(); st2.vram, st2.vok, st2.pal, st2.pok = bytearray(st.vram), bytearray(st.vok), list(st.pal), list(st.pok)
                    st2.vram[0x3800:0x3C00] = cache[0x400 * f:0x400 * f + 0x400]; st2.vok[0x3800:0x3C00] = b'\1' * 0x400
                    draw_layer(st2, data, what0 + ' screen %d %s anim sheet %d frame %d' % (sc, lname, k, f), '%08x[%d]; anim cache 02009A00' % (tab, sc))
                continue
            draw_layer(st, data, what0 + ' screen %d %s' % (sc, lname), '%08x[%d] = %08x' % (tab, sc, p))
def padded(at):
    d = lz77(at)
    return d + bytes(0x2000 - len(d)) if d is not None and len(d) < 0x2000 else d


if HUD:
    def hud_state():
        st = State(); st.pal, st.pok = [0] * 256, [False] * 256
        src = 0x308 + u16(0x0822BC0C)
        for g in range(8):
            for k in range(4):
                st.pal[4 * g + k] = RAM[src + 16 * g + k]; st.pok[4 * g + k] = True
        return st
    def raw(st, at, dest, n):
        o = dest - 0x06000000; st.vram[o:o + n] = rom[at - B:at - B + n]; st.vok[o:o + n] = b'\1' * n
    bad = []
    for L in range(7):
        st = hud_state()
        bad += [st.sheet(0x06004000 + 0x1000 * k, u32(0x0822B9E4 + 12 * L + 4 * k)) for k in range(3)] + [st.sheet(0x06007000, u32(0x0822B9C8 + 4 * L))]
        unreached(st, 'HUD sheets language %d (char block 1)' % L, 'sub_0812EED8 / sub_0812FB90 0822B9E4/0822B9C8[%d]; HUD palette CAA 0' % L, 0x4000, 0x8000, (0, 1))
        st = hud_state()
        fonts = {0: ((0x083BCF58, 0x06005000, 0x800),), 1: ((0x083BA758, 0x06004000, 0x1000), (0x083BB758, 0x06005000, 0x800)),
                 3: ((0x083B6358, 0x06004000, 0x1400), (0x083BBF58, 0x06005400, 0x800)), 4: ((0x083B6358, 0x06004000, 0x1400), (0x083BC758, 0x06005400, 0x800))}
        for at, dest, n in fonts[{0: 0, 1: 1, 2: 1, 3: 3, 4: 4, 5: 3, 6: 3}[L]]:
            raw(st, at, dest, n)
        unreached(st, 'item menu fonts language %d' % L, 'src/interface.c:76-93; HUD palette CAA 0', 0x4000, 0x8000, (0, 1))
    # The gameplay HUD map: rom3a.s:600-606 CpuFastSets the 384-byte template gUnknown_0816B65C (6 rows x 32 entries) to the HUD map
    # buffer 0200B180 (screen rows 1-6 of BG0, char block 1 = 06004000); its icons and frames name the fixed BG colours 128-255
    # (banks 8-15, sub_08130384), which the unreached sheets above (banks 0-1) never pair. Drawn per language over the HUD sheets.
    for L in range(7):
        st = hud_state()
        for i, c in enumerate(FIXED_BG):                     # sub_08130384 loads the HUD groups and fixed BG 128-255 together
            st.pal[128 + i] = c; st.pok[128 + i] = True
        bad += [st.sheet(0x06004000 + 0x1000 * k, u32(0x0822B9E4 + 12 * L + 4 * k)) for k in range(3)] + [st.sheet(0x06007000, u32(0x0822B9C8 + 4 * L))]
        idx = np.zeros((48, 256), np.int16); idx2 = np.zeros((48, 136), np.int16); tiles = set(); miss = 0
        for r in range(6):
            for c in range(32):
                e = u16(0x0816B65C + 64 * r + 2 * c); t = 0x4000 + 32 * (e & 0x3FF)
                if t + 32 > 0x8000 or not all(st.vok[t:t + 32]):
                    miss += 1; continue
                tb = bytes(st.vram[t:t + 32]); d_ = np.frombuffer(tb, np.uint8)
                px = np.stack([d_ & 15, d_ >> 4], -1).reshape(8, 8).astype(np.int16); bank = e >> 12
                if any(not st.pok[16 * bank + v] for v in {int(v) for v in np.unique(px)} - {0}):
                    miss += 1; continue
                px = np.where(px > 0, px + 16 * bank, 0)
                if e & 0x400: px = px[:, ::-1]
                if e & 0x800: px = px[::-1, :]
                idx[8 * r:8 * r + 8, 8 * c:8 * c + 8] = px; tiles.add(tb)
        # what the game writes over the template (same state): the half-magic marker B0F7 B051 B0FA (sub_080A75FC rom3a.s:63-77, when
        # gMagicUsage), the bow / arrow icon 8086 8087 (rom3a.c:943-947), the magic meter column of every level (gUnknown_0816B7E8, 4
        # entries per level down the column, rom3a.s:78-104) and the counter digits: the low byte is 0x90 | digit (rom3a.s:484-500),
        # stored by byte so the cell keeps its bank, 8 in the live HUD (boot with the provided card, 0200B1A4..)
        extra = [(c, 0, e) for c, e in enumerate((0xB0F7, 0xB051, 0xB0FA))] + [(4 + c, 0, e) for c, e in enumerate((0x8086, 0x8087))]
        extra += [(7 + d, 0, 0x8090 + d) for d in range(10)]
        for lv in range(17):
            extra += [(lv, 2 + r, u16(0x0816B7E8 + 2 * (4 * lv + r))) for r in range(4)]
        for c, r, e in extra:
            t = 0x4000 + 32 * (e & 0x3FF); bank = e >> 12
            if t + 32 > 0x8000 or not all(st.vok[t:t + 32]):
                miss += 1; continue
            tb = bytes(st.vram[t:t + 32]); d_ = np.frombuffer(tb, np.uint8)
            px = np.stack([d_ & 15, d_ >> 4], -1).reshape(8, 8).astype(np.int16)
            if any(not st.pok[16 * bank + v] for v in {int(v) for v in np.unique(px)} - {0}):
                miss += 1; continue
            px = np.where(px > 0, px + 16 * bank, 0)
            if e & 0x400: px = px[:, ::-1]
            if e & 0x800: px = px[::-1, :]
            idx2[8 * r:8 * r + 8, 8 * c:8 * c + 8] = px; tiles.add(tb)
        if miss:
            skipped.append(('HUD map template language %d' % L, '%d cells name tiles or colours the state never loads' % miss))
        lut = np.array([rgba(st.pal[i]) for i in range(256)], np.uint8); img = lut[idx]; img[idx == 0] = 0
        emit8(img, tiles, 'HUD map template language %d (gUnknown_0816B65C -> 0200B180, rom3a.s:600-606)' % L,
              '0816B65C over 0822B9E4/0822B9C8[%d]; HUD palette CAA 0 + fixed BG 128-255' % L)
        img = lut[idx2]; img[idx2 == 0] = 0
        emit8(img, tiles, 'HUD code-written cells language %d (half magic, bow icon, digits 0-9, magic meter levels 0-16)' % L,
              'rom3a.s:63-104, 484-500; rom3a.c:943-947; 0816B7E8 over 0822B9E4/0822B9C8[%d]' % L)
    for L in range(7):                                       # item menu (sub_080AABC0 rom3a.s:7283-7293): 0816BE94[L] -> 06007000
        st = hud_state()
        bad.append(st.sheet(0x06007000, u32(0x0816BE94 + 4 * L)))
        unreached(st, 'item menu sheet language %d' % L, 'sub_080AABC0 rom3a.s:7283-7293 0816BE94[%d]; HUD palette CAA 0' % L, 0x7000, 0x8000, (0, 1))
    st = hud_state()
    bad += [st.sheet(0x06005600, 0x08279684), st.sheet(0x06006000, 0x08279B88), st.sheet(0x06007000, 0x0827A228)]
    unreached(st, 'item menu (gRam+0x9AD == 76)', 'src/interface.c:8-10; HUD palette CAA 0', 0x4000, 0x8000, (0, 1))
    skipped.extend(('hud', b_) for b_ in bad if b_)
if EXTRA:
    def hudset(st, caa):
        src = 0x308 + u16(0x0822BC0C + 2 * caa)
        for g in range(8):
            for k in range(4):
                st.pal[4 * g + k] = RAM[src + 16 * g + k]; st.pok[4 * g + k] = True
    sets_ = set()
    for l in open(EXTRA):
        f = l.split('\t')
        if f[0].isdigit():
            h = u32(0x08164020 + 4 * int(f[0]))
            if isrom(h):
                sets_.add(u8(h + 3) + 0x40)
    import itertools
    objdone = set()
    for L in range(7):
        for sset in sorted(sets_):
            st = State(); st.pal, st.pok = [0] * 256, [False] * 256
            hudset(st, 1)
            for i in range(96):
                st.pal[32 + i] = RAM[0xB80 + i]; st.pok[32 + i] = True
            bad = [st.sheet(0x06008000, u32(0x0822B9AC + 4 * L)), st.sheet(0x06007000, u32(0x0822B9C8 + 4 * L))]
            for k in range(1, 4):
                sid = u8(0x0822B624 + 4 * sset + k)
                if sid != 255:
                    bad.append(st.sheet(0x06008800 + 0x800 * (k - 1), u32(0x0822B324 + 4 * sid)))
            unreached(st, 'dungeon map BG (language %d, sprite set %d)' % (L, sset), 'sub_0812ECDC rom5.s:3449-3486; colours sub_08133304 + HUD set 1',
                      0x7000, 0xA000, range(0, 8))
            skipped.extend(('dungeon map', b_) for b_ in bad if b_)
            # OBJ: same sheets in OBJ banks 4-6 (cols 0-7) and 7 (Link armour 0)
            ot = bytes(st.vram[0x8000:0xA000]); ok = all(st.vok[0x8000:0xA000])
            if ot in objdone:
                continue
            objdone.add(ot)
            so = State(); so.pal, so.pok = [0] * 256, [False] * 256
            for b, at in ((4, 0x3D0), (5, 0x3E0), (6, 0x3F0)):
                for k in range(8):
                    so.pal[16 * b + k] = RAM[at + k]; so.pok[16 * b + k] = True
            for k in range(16):
                so.pal[112 + k] = RAM[0xB0 + u16(0x0822BB64) + k]; so.pok[112 + k] = True
            so.vram[0:0x2000] = ot; so.vok[0:0x2000] = st.vok[0x8000:0xA000]
            unreached(so, 'dungeon map OBJ (language %d, sprite set %d)' % (L, sset), 'sub_0812ECDC rom5.s:3336-3447; OBJ colours sub_08130260 rom5.s:6148-6216',
                      0, 0x2000, (4, 5, 6, 7))
    st = State(); st.pal, st.pok = [0] * 256, [False] * 256
    for i in range(192):
        st.pal[i] = conv(u16(0x0816FF2E + 2 * i)); st.pok[i] = True
    hudset(st, 1); st.pal[26] = 0x7FFF
    bad = [st.sheet(0x06006000, 0x082788B8)]
    unreached(st, 'attract legend pictures', 'src/interface.c:414-418; VRAM lists 08170634 in bank 1; colours rom3a.s:32403-32433', 0x6000, 0x7000, (1,))
    st = State(); st.pal, st.pok = [0] * 256, [False] * 256
    hudset(st, 0)
    n = 3072                                                # hud.4bpp: 96 tiles
    st.vram[0x7000:0x7000 + n] = rom[0x083B5758 - B:0x083B5758 - B + n]; st.vok[0x7000:0x7000 + n] = b'\1' * n
    unreached(st, 'dialogue glyphs hud.4bpp', 'src/hud.c:18-110; text entries 0x1180+n (bank 1); HUD colours CAA 0', 0x7000, 0x7000 + n, (1,))
    skipped.extend(('extra', b_) for b_ in bad if b_)
if SCREENS:
    st = State()
    bad = [st.sheet(0x06000000, 0x083B37B4), st.sheet(0x06003400, 0x083B47FC), st.sheet(0x06002000, 0x083C23D4)]
    for i in range(128):
        st.pal[32 + i] = conv(u16(0x083B556C + 2 * i)); st.pok[32 + i] = True
    for i in range(16):
        st.pal[208 + i] = conv(u16(0x0822B048 + 2 * i)); st.pok[208 + i] = True
    hsrc = 0x308 + u16(0x0822BC0C)                         # sub_0812D338 rom5.s:15-135: HUD colours (CAA 0) -> BG 0..31
    for g in range(8):
        for k in range(4):
            st.pal[4 * g + k] = RAM[hsrc + 16 * g + k]; st.pok[4 * g + k] = True
    for lname, at in (('BG2', 0x083B53A0), ('BG1', 0x083B5144)):
        draw_layer(st, padded(at), 'title %s (sub_0812D430; language-1 VRAM patches 0822B088 not applied)' % lname, 'LZ %08x' % at)
    if UNREACHED:
        unreached(st, 'title', 'sub_0812D430 rom5.s:140-212; colours sub_0812D338', 0, 0x4000, range(16))
    if UNREACHED:                                           # language 0: 083C23D4 not loaded (rom5.s:165-167); title animation sheets
        st0 = State(); st0.pal, st0.pok = list(st.pal), list(st.pok)   # 93 / 92 (sub_0812FCDC, frame cache 02009A00 -> 06003600)
        st0.sheet(0x06000000, 0x083B37B4); st0.sheet(0x06003400, 0x083B47FC)
        unreached(st0, 'title language 0', 'sub_0812D430 rom5.s:151-157 (no 083C23D4 for language 0)', 0, 0x4000, range(16))
        sa = State(); sa.pal, sa.pok = list(st.pal), list(st.pok)
        sa.sheet(0x06000000, u32(0x0822B150 + 4 * 93)); sa.sheet(0x06000800, u32(0x0822B150 + 4 * 92))
        unreached(sa, 'title animation sheets 93 / 92', 'sub_0812FCDC rom5.s (frame cache 02009A00 -> 06003600); title colours', 0, 0x1000, range(16))
    st = State(); st.pal, st.pok = [0] * 256, [False] * 256
    bad.append(st.sheet(0x06000000, 0x083B2064))
    for i in range(80):
        st.pal[i] = u16(0x083B1998 + 2 * i); st.pok[i] = True
    draw_layer(st, padded(0x083B3154), 'save-error screen BG0 (sub_080697D8, US)', 'LZ 083B3154')
    if UNREACHED:
        unreached(st, 'save-error screen (US)', 'sub_080697D8 rom3.s:22769-22895; 083B1998 direct', 0, 0x4000, range(0, 5))
    st = State(); st.pal, st.pok = [0] * 256, [False] * 256
    bad.append(st.sheet(0x06000000, 0x083B0F1C))
    for i in range(80):
        st.pal[i] = u16(0x083B1998 + 2 * i); st.pok[i] = True
    draw_layer(st, padded(0x083B1A38), 'save-error screen BG0 (sub_080697D8, language 0)', 'LZ 083B1A38')
    t8 = rom[0x0828A7E0 - B:0x0828A7E0 - B + 0x4000]
    for wname, mp, pl in (('Light World', 0x083BFEF8, 0x083BFA58), ('Dark World', 0x083C0EF8, 0x083BFB58)):
        lut = np.array([rgba(conv(u16(pl + 2 * i))) for i in range(256)], np.uint8)
        idx = np.zeros((512, 512), np.int16); tiles = set()
        for c in range(4096):
            tn = rom[mp - B + c]; tb = t8[64 * tn:64 * tn + 64]; tiles.add(bytes(tb))
            idx[8 * (c // 64):8 * (c // 64) + 8, 8 * (c % 64):8 * (c % 64) + 8] = np.frombuffer(tb, np.uint8).reshape(8, 8)
        img = lut[idx]; img[idx == 0] = 0
        emit8(img, tiles, 'Mode 7 world map %s (sub_080B1DB4, BG2 affine 0x98C2)' % wname, 'tiles 0828A7E0, map %08x, colours %08x' % (mp, pl))
    def ow_pal(st, cab, bgi, lw=True):
        st.halfrows(0xD00 + u16(0x0822BC38 + 2 * cab), 32, 5)
        i3 = [struct.unpack_from('<b', rom, 0x0822BD1C + 4 * bgi + k - B)[0] for k in range(3)]
        if i3[0] >= 0: st.halfrows(0xE00 + u16(0x0822BC44 + 2 * i3[0]), 40, 3)
        if i3[1] >= 0: st.halfrows(0xE00 + u16(0x0822BC44 + 2 * i3[1]), 88, 3)
        for b_ in range(2, 8):
            st.pal[16 * b_ + 8] = conv(0x2669 if lw else 0x2A32); st.pok[16 * b_ + 8] = True
        if i3[2] >= 0:
            for k in range(8):
                st.pal[112 + k] = RAM[0xC00 + u16(0x0822BB64 + 2 * i3[2]) + k]; st.pok[112 + k] = True
    st = State(); b2, ids = st.sets(36, 81); bad += b2; ow_pal(st, 4, 0)
    if UNREACHED:
        unreached(st, 'Triforce room', 'sub_0806B528 rom3.s:26690-26760')
    else:
        for lname, at in (('BG2', 0x083C1EF8), ('BG1', 0x083C2270), ('BG3', 0x083C20E4)):
            draw_layer(st, padded(at), 'Triforce room %s (sub_0806B528, sheets %s)' % (lname, ids), 'LZ %08x' % at)
    for k in range(3):
        A = 0x80 if k < 2 else 0x81; sc = u8(0x0814FC30 + A)
        st = State(); b2, ids = st.sets(0x20, u8(0x08150CE0 + k)); bad += b2; ow_pal(st, 0, u8(0x08150CF0 + k))
        if UNREACHED:
            unreached(st, 'special area k %d' % k, 'sub_08078274 rom3.s:54575-54755'); continue
        for lname, tab in (('BG2 ground', 0x0814FCC0), ('BG1 overlay', 0x0814FF40)):
            p = u32(tab + 4 * sc)
            draw_layer(st, lz77(p), 'special area k %d (area %02X screen %d, sheets %s) %s' % (k, A, sc, ids, lname), '%08x[%d]' % (tab, sc))
    skipped.extend(('screens', b) for b in bad if b)
if ROOMS:                                                   # dungeon rooms: ROOMSETS.tsv columns 'room' and 'main_sets' (comma list)
    rows = [l.rstrip('\n').split('\t') for l in open(ROOMS) if l.strip()]
    head = rows[0]; ci, cm = head.index('room'), head.index('main_sets')
    for f in rows[1:]:
        R = int(f[ci], 0); h = u32(0x08164020 + 4 * R)
        if not isrom(h):
            skipped.append(('room %d' % R, 'header pointer outside the ROM')); continue
        b1, b2 = u8(h + 1), u8(h + 2); cae = u8(0x0822BC6C + 4 * b1)
        for ms in [int(x) for x in f[cm].split(',') if x.strip().isdigit()]:
            st = State(); bad, ids = st.sets(ms, b2)
            v = 0x400 + u16(0x0822BC10 + 2 * cae)
            for k in range(96):
                st.pal[32 + k] = RAM[(v + k) & 0xFFF]; st.pok[32 + k] = True
            what0 = 'room %d (main %d, aux %d, sheets %s, palette set %d -> CAE %d)' % (R, ms, b2, ids, b1, cae)
            if bad:
                skipped.append((what0, '; '.join(bad))); continue
            if UNREACHED:
                unreached(st, what0, 'room loads (sub_0812E8DC, sub_080795C8)'); continue
            for lname, tab in (('BG3', 0x08162258), ('BG2', 0x081618D8), ('BG1', 0x08161D98)):
                p = u32(tab + 4 * R); data = lz77(p) if isrom(p) else None
                if ANIM:
                    if data is None or ms >= 24 or not any(432 <= (e & 0x3FF) < 464 for e in struct.unpack_from('<4096H', data)):
                        continue
                    k = u8(0x0814CE1C + ms); sk = lz77(u32(0x0822B150 + 4 * k)); s92 = lz77(u32(0x0822B150 + 4 * 92))
                    for f in range(3):
                        st2 = State(); st2.vram, st2.vok, st2.pal, st2.pok = bytearray(st.vram), bytearray(st.vok), list(st.pal), list(st.pok)
                        st2.vram[0x3600:0x3A00] = sk[0x200 * f:0x200 * f + 0x200] + s92[0x200 * f:0x200 * f + 0x200]; st2.vok[0x3600:0x3A00] = b'\1' * 0x400
                        draw_layer(st2, data, what0 + ' ' + lname + ' anim sheet %d/92 frame %d' % (k, f), '%08x[%d]; sub_0812FCDC cache' % (tab, R))
                    continue
                draw_layer(st, data, what0 + ' ' + lname, '%08x[%d] = %08x' % (tab, R, p))
os.makedirs(os.path.join(OUT, 'bg'), exist_ok=True)
with open(os.path.join(OUT, 'bg', 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for r in layouts:
        f.write('%s\t%d\t%d\t%016x\n' % r)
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
print('layers drawn', len(index), 'images', len(seen), 'skipped', len(skipped), 'tiles drawn', len(drawn))

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A Link to the Past (AZLE01 USA): owner-tail sheets of the OBJ sheets each overworld area / dungeon room loads, in the OBJ banks its
palette loaders write (gba #1079), until the per-sprite draw tables are decoded (Marrow/OPUSB).

  alttp_render_obj.py ROM OUTDIR ROOMSETS.tsv [LAID_DIR...]

Reference: zeldaalttp decomp d3802f5 (asm as text), ~/.cache/b8ke-move/alttp/alttp_engine_map.md 1.4-1.5, 2.4-2.5, 4.
- OBJ sheets (LZ77, 64 tiles; 0822B324[id]) a state loads (sub_0812E7B0 rom5.s:2685-2824, sub_0812E8DC rom5.s:2825-3327, sub_0812EED8
  rom5.s:3561-3652): OBJ sheet 0 (file load), 6 and 7, LZ 0823482C (128 tiles -> 06014000), the sprite set 0822B624[s] bytes 0-3 (255 = none;
  45 -> 0822B4E0[language]; every language L 0..6 is drawn, gba #1147), and on the overworld the misc sheet 0822BA38[6] (LW, = 1) / [14] (DW, = 11). Overworld sprite set s =
  02002D40/02002D80[A], copied from 0814D7A4 (progress <= 1), 0814D7E4 (2), 0814D824 (3) / DW 0814D864 (sub_0807499C / sub_08074A44
  rom3.s:47095-47250); room: header byte 3 + 0x40 (08164020[R], sub_08080D00 rom3.s:75066-75418).
- Colours: RAM image i = LUT1(083BD758[i]) (sub_08130D9C rom5.s:7700-7862). OBJ bank b = colours 256 + 16 b:
  sprite main (sub_08130030 rom5.s:5836-5900): 64 colours from RAM 0822BBB2[world] -> banks 1-4 (overworld only: the world bit is the
  last overworld area's, not proven for a room); aux 0 (sub_08133034 rom5.s:12473-12531): RAM 0x100 + 0822BB84[CA4] (u16), 8 -> bank 0
  cols 0-7 (CA4 = 1 overworld, sub_080774C8 rom3.s:52804-52875; room 0822BC6C[4 b1 + 1]); aux 1 / aux 2 (sub_0813309C rom5.s:12532,
  sub_081300EC rom5.s:5943): RAM 0x200 + 0822BBB4[CA5 / CA6], 8 -> banks 5 / 6 cols 0-7 (overworld: 0822BD98[2 spr + 0/1], spr =
  02002DC0/02002E00[A] from 0814D8A4 / 0814D8E4 / 0814D924 / DW 0814D964, negative = none; room: 0822BC6C[4 b1 + 2 / 3]); overworld
  sub_081301B8 rom5.s:6055: RAM 0x108 + 0822BB64[7 LW / 9 DW] -> bank 0 cols 8-15, [6 / 8] -> bank 6 cols 8-15; sword / shield
  (sub_081330EC / sub_08133148 rom5.s:12577/12629): RAM 0x300 + u16 0822BBF4[1] / 0822BBFE[1], 4 each -> bank 5 cols 8-11 / 12-15 (level 1);
  Link (sub_081302F0 rom5.s:6231): RAM 0xB0 + 0822BB64[0] (green), 16 -> bank 7; fixed OBJ banks 8-15 = LUT1(083BF858[0..127])
  (sub_08130384 rom5.s:6310-6391).
Also: OBJ sheets 0, 95, 96, 84 cut into the WRAM item cache at file load (sub_0812E554 rom5.s:2414-2684; sword, shield, items drawn
with Link) join every state's sheets; Link's raw sheet 0822C82C (1024 tiles, uploaded per frame by rom3a_copy_sprite_tiles,
src/rom3a.c:160-226) in OBJ bank 7 = RAM 0xB0 + 0822BB64[gArmor] (sub_081302F0 rom5.s:6231), armour 0-2; the title OBJ stream
083B4920 (sub_0812D4CC rom5.s:268-270) in OBJ banks 0-6 = LUT1(083B566C[0..111]) (sub_0812D338 rom5.s:15-135).
More states (~/.cache/b8ke-move/alttp/spritesets_more.{md,tsv}, file:line there): every area and room also carries the item-receipt
icons 90-93 (sub_0812FBC4 rom5.s:5233-5323), sword 94 (sub_0812F250 rom5.s:3996-4030), follower tiles 88/89/100-102 (sub_0812F9A8
rom5.s:4943-5003) and the follower misc-slot sheets 2-5, 8, 9 (sub_0812FA28 rom5.s:5009-5170); rooms carry misc sheet 10 (sub_080700F8
rom3.s:37158-37162, sub_0806AB88 rom3.s:25515-25519); the special overworld areas 0x80/0x81 (sub_08078274 rom3.s:54575-54755: sets
08150CD0[k], aux 1/2 from sub_0813084C(08150D00[k], ..), the rest of the LW loads kept); the end-sequence scenes (tables 0817064C /
08170698 / 081706BE: sprite set, misc 1 / 11 / 10, sprite main, aux and CA9 per scene); the Triforce room (sub_0806B528: set 125,
CA5/CA6 from sub_0813084C(14, 0)); the pyramid scene (sub_080B8A48: set 45 every language, misc 8, spr 19); attract room scenes
(sub_080793C0: sets 126 / 127, CA5 14, CA6 3); the dungeon map's OBJ (sub_0812ECDC: sets 128-141 bytes 1-3 + 0822B9AC[L] in OBJ banks
4-6 (RAM 0x3D0 / 0x3E0 / 0x3F0, sub_08130260 rom5.s:6148-6216) and 7). Banks a state does not provably load are not drawn.
Each sheet: a state's loaded OBJ tiles that no LAID_DIR keys, 16 per row, in one OBJ bank whose colours the tiles use are all loaded
(no 0x7C1F); each (tile list, bank colours) once. Output (Kirby form): OUTDIR/objtail/ + LAYOUT.tsv, index.tsv, drawn/laid_tiles.txt.
"""
import hashlib, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]; N = len(rom)
u8 = lambda a: rom[a - B]
s8 = lambda a: struct.unpack_from('<b', rom, a - B)[0]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
# ALTTP_LUT=0/1/2 picks the brightness table (0822BE66 + 64 n; the game uses 1 = normal); 0 (identity) feeds alttp_lut_alias.py
LUT = [u16(0x0822BE66 + 64 * int(os.environ.get("ALTTP_LUT", "1")) + 2 * k) for k in range(32)]
conv = lambda c: LUT[c & 31] | LUT[(c >> 5) & 31] << 5 | LUT[(c >> 10) & 31] << 10
RAM = [conv(u16(0x083BD758 + 2 * i)) for i in range(4096)]
LAID = set()
for d_ in sys.argv[4:]:
    LAID |= {bytes.fromhex(l.strip()) for l in open(os.path.join(d_, 'laid_tiles.txt'))}


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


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


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i % 16 == 0 else 255)


def obj_tiles(sheet_ids, extra=(), lang=1):
    out = []
    for sid in sheet_ids:
        at = u32(0x0822B4E0 + 4 * lang) if sid == 45 else u32(0x0822B324 + 4 * sid)
        d = lz77(at)
        if d:
            out += [d[k:k + 32] for k in range(0, len(d) - 31, 32)]
    for at in extra:
        d = lz77(at)
        if d:
            out += [d[k:k + 32] for k in range(0, len(d) - 31, 32)]
    return out


# ALTTP_EQUIP=SWORD,SHIELD (indexes into 0822BBF4 / 0822BBFE, 0-4): OBJ bank 5 colours 8-11 / 12-15 are the sword / shield palettes
# (sub_081330EC / sub_08133148 rom5.s:12577/12629), which this file otherwise fixes at level 1. In that mode only bank 5 is drawn, and every
# sheet tile whose pixels use colours 8-15 (laid before or not): the same states, the player's other equipment.
EQUIP = tuple(int(x) for x in os.environ['ALTTP_EQUIP'].split(',')) if os.environ.get('ALTTP_EQUIP') else None


def base_pal():
    pal, ok = [0] * 256, [False] * 256
    for i in range(128):
        pal[128 + i] = conv(u16(0x083BF858 + 2 * i)); ok[128 + i] = True
    def put(dst, src, n):
        for k in range(n):
            pal[dst + k] = RAM[(src + k) & 0xFFF]; ok[dst + k] = True
    sw, sh = EQUIP if EQUIP else (1, 1)
    # u16 tables (5 entries each, 10 bytes apart): sword {0,0,16,32,48}, shield {4,4,20,36,52}. Until 2026-12-02 this read u8 at +1, i.e.
    # sword 0 and shield 0 (the sword's colours in cols 12-15): objtail.v1-v4 bank 5 carries that error; objequip.v2 draws bank 5 right.
    put(16 * 5 + 8, 0x300 + u16(0x0822BBF4 + 2 * sw), 4); put(16 * 5 + 12, 0x300 + u16(0x0822BBFE + 2 * sh), 4)
    put(16 * 7, 0xB0 + u16(0x0822BB64), 16)
    return pal, ok, put


layouts = []; index = []; drawn = set(); seen = set(); done = set()
def tail(tiles, pal, ok, what, src):
    if EQUIP:
        tl = list(dict.fromkeys(t for t in tiles if len({b & 15 for b in t} | {b >> 4 for b in t}) > 1 and ({b & 15 for b in t} | {b >> 4 for b in t}) & set(range(8, 16))))
    else:
        tl = list(dict.fromkeys(t for t in tiles if t not in LAID and len({b & 15 for b in t} | {b >> 4 for b in t}) > 1))
    lut = np.array([rgba(pal[i], i) for i in range(256)], np.uint8)
    for bank in ((5,) if EQUIP else range(16)):
        keep = []
        for t in tl:
            d = np.frombuffer(t, np.uint8); used = {int(v) for v in np.stack([d & 15, d >> 4], -1).reshape(-1)} - {0}
            if all(ok[16 * bank + v] and pal[16 * bank + v] != 0x7C1F for v in used):
                keep.append(t)
        key = (tuple(keep), tuple(pal[16 * bank:16 * bank + 16]))
        if not keep or key in done:
            continue
        done.add(key)
        idx = np.zeros((8 * ((len(keep) + 15) // 16), 8 * min(16, len(keep))), np.int16)
        for k, t in enumerate(keep):
            d = np.frombuffer(t, np.uint8); px = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
            idx[8 * (k // 16):8 * (k // 16) + 8, 8 * (k % 16):8 * (k % 16) + 8] = np.where(px > 0, px + 16 * bank, 0)
        img = lut[idx]; img[idx == 0] = 0
        im = Image.fromarray(img, 'RGBA'); name = hashlib.sha1(img.tobytes()).hexdigest()[:16] + '.png'
        os.makedirs(os.path.join(OUT, 'objtail'), exist_ok=True)
        if name not in seen:
            seen.add(name); im.save(os.path.join(OUT, 'objtail', name))
            for y in range(0, img.shape[0], 8):
                for x in range(0, img.shape[1], 8):
                    b8 = img[y:y + 8, x:x + 8].copy(); b8[b8[..., 3] == 0] = 0
                    if len({tuple(q) for q in b8.reshape(-1, 4)}) >= 2:
                        layouts.append((name, x, y, identity(b8.tobytes())))
        drawn.update(keep)
        index.append(('objtail', '%s OBJ bank %d (%d tiles)' % (what, bank, len(keep)), src, 'objtail/' + name))


COMMON = (0, 6, 7, 84, 95, 96, 90, 91, 92, 93, 94, 88, 89, 100, 101, 102, 2, 3, 4, 5, 8, 9)
for A in range(0x80):
    dw = bool(A & 0x40)
    for prog, stab, ptab in (((0, 1), 0x0814D7A4, 0x0814D8A4), ((2,), 0x0814D7E4, 0x0814D8E4), ((3,), 0x0814D824, 0x0814D924)) if not dw else \
            (((0, 1, 2, 3), 0x0814D864, 0x0814D964),):
        s = u8(stab + (A & 0x3F)); spr = u8(ptab + (A & 0x3F))
        sheets = list(COMMON) + [u8(0x0822BA38 + (14 if dw else 6))] + [x for x in (u8(0x0822B624 + 4 * s + k) for k in range(4)) if x != 255]
        pal, ok, put = base_pal()
        put(16, u8(0x0822BBB2 + (1 if dw else 0)), 64)
        put(0, 0x100 + u16(0x0822BB84 + 2 * 1), 8)
        k9 = 9 if dw else 7
        put(8, 0x108 + u16(0x0822BB64 + 2 * k9), 8); put(16 * 6 + 8, 0x108 + u16(0x0822BB64 + 2 * (k9 - 1)), 8)
        for j, dst in ((0, 16 * 5), (1, 16 * 6)):
            v = s8(0x0822BD98 + 2 * spr + j)
            if v >= 0:
                put(dst, 0x200 + u16(0x0822BBB4 + 2 * v), 8)
        for L in (range(7) if 45 in sheets else (1,)):
            tail(obj_tiles(sheets, (0x0823482C,), L), pal, ok, 'area %02X progress %s (sprite set %d, sheets %s, spr %d%s)' % (A, prog, s, sheets, spr, ', sheet 45 language %d' % L if 45 in sheets else ''),
                 'sprite set 0822B624[%d]; palettes per area' % s)
rows = [l.rstrip('\n').split('\t') for l in open(sys.argv[3]) if l.strip()]
ci = rows[0].index('room')
for f in rows[1:]:
    R = int(f[ci]); h = u32(0x08164020 + 4 * R)
    if not B <= h < B + N:
        continue
    b1, b3 = u8(h + 1), u8(h + 3); s = b3 + 0x40
    sheets = list(COMMON) + [10] + [x for x in (u8(0x0822B624 + 4 * s + k) for k in range(4)) if x != 255]
    pal, ok, put = base_pal()
    ca4, ca5, ca6 = (u8(0x0822BC6C + 4 * b1 + k) for k in (1, 2, 3))
    put(0, 0x100 + u16(0x0822BB84 + 2 * ca4), 8)
    put(16 * 5, 0x200 + u16(0x0822BBB4 + 2 * ca5), 8); put(16 * 6, 0x200 + u16(0x0822BBB4 + 2 * ca6), 8)
    for L in (range(7) if 45 in sheets else (1,)):
        tail(obj_tiles(sheets, (0x0823482C,), L), pal, ok, 'room %d (sprite set %d, sheets %s, CA4/5/6 %d/%d/%d%s)' % (R, s, sheets, ca4, ca5, ca6, ', sheet 45 language %d' % L if 45 in sheets else ''),
             'header 08164020[%d] byte 3 + 0x40; palette set 0822BC6C[4 * %d]' % (R, b1))
def ow_state(sset, misc, dw, spr=None, ca5=None, ca6=None, mainpal=True):
    pal, ok, put = base_pal()
    if mainpal:
        put(16, u8(0x0822BBB2 + (1 if dw else 0)), 64)
        put(0, 0x100 + u16(0x0822BB84 + 2 * 1), 8)
        k9 = 9 if dw else 7
        put(8, 0x108 + u16(0x0822BB64 + 2 * k9), 8); put(16 * 6 + 8, 0x108 + u16(0x0822BB64 + 2 * (k9 - 1)), 8)
    if spr is not None:
        ca5, ca6 = (s8(0x0822BD98 + 2 * spr + j) for j in (0, 1))
    if ca5 is not None and ca5 >= 0: put(16 * 5, 0x200 + u16(0x0822BBB4 + 2 * ca5), 8)
    if ca6 is not None and ca6 >= 0: put(16 * 6, 0x200 + u16(0x0822BBB4 + 2 * ca6), 8)
    sheets = list(COMMON) + ([misc] if misc is not None else []) + [x for x in (u8(0x0822B624 + 4 * sset + k) for k in range(4)) if x != 255]
    return sheets, pal, ok


def dun_state(sset, ca4, ca5, ca6, ca9=10):
    pal, ok, put = base_pal()
    put(0, 0x100 + u16(0x0822BB84 + 2 * ca4), 8)
    put(16 * 5, 0x200 + u16(0x0822BBB4 + 2 * ca5), 8); put(16 * 6, 0x200 + u16(0x0822BBB4 + 2 * ca6), 8)
    put(16 * 6 + 8, 0x108 + u16(0x0822BB64 + 2 * ca9), 8)
    sheets = list(COMMON) + [10] + [x for x in (u8(0x0822B624 + 4 * sset + k) for k in range(4)) if x != 255]
    return sheets, pal, ok


EXTRA_OW = [(40, 1, 0, 3, 10), (39, 1, 0, 3, 10), (46, 1, 0, 0, 2), (43, 1, 0, 3, 10), (14, 1, 0, 3, 10), (44, 1, 0, 10, 2), (26, 1, 0, 3, 10),
            (41, 1, 0, 3, 10), (42, 1, 0, 3, 10), (23, 11, 1, 15, 5), (19, 11, 1, 3, 5), (21, 11, 1, 15, 2), (25, 11, 1, 3, 5), (22, 11, 1, 3, 7),
            (20, 11, 1, 9, 11), (38, 11, 1, 3, 5)]
for sset, misc, dw, c5, c6 in EXTRA_OW:
    sh, pal, ok = ow_state(sset, misc, dw, ca5=c5, ca6=c6)
    tail(obj_tiles(sh, (0x0823482C,)), pal, ok, 'end-sequence %s scene (set %d, misc %d, CA5 %d, CA6 %d)' % ('DW' if dw else 'LW', sset, misc, c5, c6),
         'tables 0817064C/08170698/081706BE (spritesets_more.tsv)')
for sset, c4, c5, c6 in ((70, 0, 3, 1), (71, 0, 3, 10), (40, 0, 3, 1), (85, 0, 16, 12), (84, 0, 15, 20), (90, 0, 2, 12), (96, 0, 20, 12), (86, 0, 4, 9),
                         (86, 0, 7, 15), (87, 6, 16, 12), (88, 2, 0, 7), (98, 8, 19, 13)):
    sh, pal, ok = dun_state(sset, c4, c5, c6)
    tail(obj_tiles(sh, (0x0823482C,)), pal, ok, 'end-sequence dungeon scene (set %d, CA4 %d, CA5 %d, CA6 %d)' % (sset, c4, c5, c6),
         'sub_080B835C; spritesets_more.tsv')
for k in range(3):
    sset = u8(0x08150CD0 + k); spr = u8(0x08150D00 + k)
    sh, pal, ok = ow_state(sset, 1, 0, spr=spr)
    tail(obj_tiles(sh, (0x0823482C,)), pal, ok, 'special overworld area k %d (set %d, spr %d)' % (k, sset, spr), 'sub_08078274 rom3.s:54575-54755')
sh, pal, ok = ow_state(125, 1, 0, spr=14, mainpal=False)
for b in range(1, 5):
    for i in range(16): ok[16 * b + i] = False
tail(obj_tiles(sh, (0x0823482C,)), pal, ok, 'Triforce room (set 125)', 'sub_0806B528 rom3.s:26700-26716')
for L in range(7):
    sh, pal, ok = ow_state(45, 8, 0, spr=19, mainpal=False)
    tail(obj_tiles(sh, (0x0823482C,), L), pal, ok, 'pyramid scene (set 45 language %d, misc 8)' % L, 'sub_080B8A48 / sub_080B82B4')
for sset in (126, 127):
    sh, pal, ok = ow_state(sset, 10, 0, ca5=14, ca6=3, mainpal=False)
    tail(obj_tiles(sh, (0x0823482C,)), pal, ok, 'attract room scene (set %d)' % sset, 'sub_080793C0 rom3.s:56856-56870')
for L in range(7):
    for sset in range(128, 142):
        ids = [x for x in (u8(0x0822B624 + 4 * sset + k) for k in range(1, 4)) if x != 255]
        pal, ok = [0] * 256, [False] * 256
        for b, at in ((4, 0x3D0), (5, 0x3E0), (6, 0x3F0)):
            for k in range(8): pal[16 * b + k] = RAM[at + k]; ok[16 * b + k] = True
        for k in range(16): pal[112 + k] = RAM[0xB0 + u16(0x0822BB64) + k]; ok[112 + k] = True
        tail(obj_tiles(ids, (u32(0x0822B9AC + 4 * L),)), pal, ok, 'dungeon map OBJ (set %d, language %d)' % (sset, L), 'sub_0812ECDC rom5.s:3336-3447')


link = [rom[0x0822C82C - B + 32 * k:0x0822C82C - B + 32 * k + 32] for k in range(1024)]
for armour in range(3):
    pal, ok = [0] * 256, [False] * 256
    for k in range(16):
        pal[112 + k] = RAM[0xB0 + u16(0x0822BB64 + 2 * armour) + k]; ok[112 + k] = True
    tail(link, pal, ok, 'Link sheet armour %d' % armour, 'gGfx_link4bpp 0822C82C; bank 7 = RAM 0xB0 + 0822BB64[%d]' % armour)
pal, ok = [0] * 256, [False] * 256
for k in range(112):
    pal[k] = conv(u16(0x083B566C + 2 * k)); ok[k] = True
tail(obj_tiles((), (0x083B4920,)), pal, ok, 'title OBJ', 'LZ 083B4920 -> 06011000; colours 083B566C -> OBJ 0..111')
os.makedirs(os.path.join(OUT, 'objtail'), exist_ok=True)
with open(os.path.join(OUT, 'objtail', 'LAYOUT.tsv'), 'w') as f:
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
print('sheets', len(index), 'images', len(seen), 'tiles', len(drawn))

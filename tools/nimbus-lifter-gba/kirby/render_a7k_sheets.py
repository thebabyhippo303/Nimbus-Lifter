#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01: render the frames drawn from preloaded OBJ sheets whose tile base, palette and frame tables are proven (Marrow/OPUSB).

  render_a7k_sheets.py ROM KNIDL_SRC OUTDIR

OBJ VRAM is 2D-mapped (gDispCnt = 128, agb_init.c:205): RequestCopy mode 3 fills columns 0-15 of each 32-tile row, mode 4 columns 16-31
(main_copy_queue.c:144-176), so sheet tile k lands at base + (k / 16) * 32 + k % 16. A sheet is a GfxHeader {paletteBankCount, tileCount,
unk04, palette, tiles} (include/*.h struct GfxHeader). Frames are OAM template streams (8-byte {attr0, attr1, attr1_flipped, attr2} to
attr0 bit 12) listed by a frame table (src/data/frame_tables.c; entry counts read from that file). BuildOam (main_build_oam.c:53-95) adds
tileWord & 0x7FF to each piece's tile and, with tileWord bit 11, adds tileWord & 0xF000 to the piece's bank (if that does not wrap), else
replaces the bank by tileWord >> 12. Bindings (survey ~/.cache/b8ke-move/a7k_obj_sheets.tsv, proven rows):
  cutscene sheets gCutsceneSheets[0..6] (08731F78): LZ77 -> mode 4 at OBJ 0 -> base 16, palette banks 8.. (cutscene_main.c:87-95),
    tileWord 0x8810 (cutscene_director_duel.c:44-45); frame tables gCutsceneDuel/Beach/Bomb/Balloons/Tomato/Ship/SingingFrames
  Quick Draw opponents gQuickDrawOpponentGfx[0..4] (087564D0): base 384, banks 8-9, tileWord 0x8180
  intro story pictures gUnk_087555FC[p] (p = 0..8): base 0, banks 0.., tileWord 0x800, frame p of gIntroStoryPictureFrames
    (hud_init_counters.c:31-39)
  ending epilogue 085995AC and star-rod return 0859A09C: base 16, banks 8.., tileWord 0x8810 (ending_epilogue*.c, ending_star_rod_return.c:121)
  Nightmare power orb 082FE0D0 (base 528, bank 9, tileWord 0x9210); raw sheets 082FEFF4 (base 272, palette 082FE124 bank 10, 0xA110)
    and 082FFDF0 (base 16, palette 082FF008 bank 8, 0x8010)
Not drawn here: room sheets (tile base and bank from each room's object order), the sub-game sheets (player-dependent banks), the goal
game and star-rod piece sheets (several tileWords / runtime palette). A frame is drawn only when every tile and colour its pieces use
was loaded (else skipped.tsv). Output form as render_bound.py: OUTDIR/sheets/<sha1-16>.png + LAYOUT.tsv, index.tsv, skipped.tsv,
drawn_tiles.txt.
"""
import hashlib, os, re, struct, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oam_layout import piece_cells, piece_image, raws_of

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); SRC = sys.argv[2]; OUT = sys.argv[3]; N = len(rom)
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
isrom = lambda v: B <= v < B + N
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
SHAPE = {(0, 0): (1, 1), (0, 1): (2, 2), (0, 2): (4, 4), (0, 3): (8, 8), (1, 0): (2, 1), (1, 1): (4, 1), (1, 2): (4, 2), (1, 3): (8, 4),
         (2, 0): (1, 2), (2, 1): (1, 4), (2, 2): (2, 4), (2, 3): (4, 8)}
FT_SRC = open(os.path.join(SRC, 'src', 'data', 'frame_tables.c')).read()
COUNTS = {m.group(1): len([x for x in m.group(2).split(',') if x.strip()]) for m in re.finditer(r'u32 (\w+)\[\] FRAME_TABLE = \{(.*?)\};', FT_SRC, re.S)}
NAME_ADDR = {}
ADDR_COUNTS = {}                     # table address -> entries: from the 'pointer_tables 0xSTART-' comment before it, else its gUnk_ name
for m in re.finditer(r'/\*(?:(?!\*/).)*?\*/\s*u32 (\w+)\[\] FRAME_TABLE', FT_SRC, re.S):
    c = re.sub(r'\s*\n\s*\*\s*', ' ', m.group(0))       # comments wrap 'pointer_tables' / its address across lines
    e = re.search(r'pointer_tables 0x([0-9A-Fa-f]{8})', c) or re.match(r'gUnk_([0-9A-Fa-f]{8})$', m.group(1))
    if e:
        ADDR_COUNTS[int(e.group(1), 16)] = COUNTS[m.group(1)]; NAME_ADDR[m.group(1)] = int(e.group(1), 16)


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 255)


def lz77(at):
    n = rom[at + 1 - B] | rom[at + 2 - B] << 8 | rom[at + 3 - B] << 16; out = bytearray(); ip = at + 4 - B
    while len(out) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(out) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                for _ in range((b0 >> 4) + 3):
                    out.append(out[-d])
            else:
                out.append(rom[ip]); ip += 1
    return bytes(out[:n])


layouts = []; index = []; skipped = []; drawn = set(); done = set(); laid = set()   # laid: tiles an emitted LAYOUT row keys
def save(img, cells=None, st='sheets'):
    """save img once with its LAYOUT rows: at cells (an OAM frame's piece cells, oam_layout.py), else at every full 8x8 block; a block
    must lie inside the image (agb_assets.cpp:171 rejects one that does not, Vellum gba #980)"""
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, st); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        if cells is None:
            cells = [(x, y) for y in range(0, img.shape[0] - 7, 8) for x in range(0, img.shape[1] - 7, 8)]
        for x, y in cells:
            blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
            if blk.shape[:2] == (8, 8) and len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                layouts.append((st + '/' + name, x, y, identity(blk.tobytes())))
    return name


def oam_entries(a):
    out = []
    for _ in range(128):
        a0, a1, a2 = u16(a), u16(a + 2), u16(a + 6)
        out.append((a0, a1, a2)); a += 8
        if a0 & 0x1000:
            return out
    return None


def draw_sheet(name, hdr, compressed, base, palbank, pal_src, tileword, table, count, frames=None):
    """load the sheet into a 1024-tile OBJ VRAM and draw the table's frames (all, or the given indices)"""
    nbank, ntile, pal, tiles = u16(hdr), u16(hdr + 2), u32(hdr + 8), u32(hdr + 12)
    data = lz77(tiles) if compressed else rom[tiles - B:tiles - B + 32 * ntile]
    vram = bytearray(0x8000); ok = bytearray(1024)
    for k in range(len(data) // 32):
        t = base + (k // 16) * 32 + k % 16
        if t < 1024:
            vram[32 * t:32 * t + 32] = data[32 * k:32 * k + 32]; ok[t] = 1
    src = pal_src or pal; nb = 1 if pal_src else max(1, nbank)
    lut = np.zeros((256, 4), np.uint8); have = np.zeros(256, bool)
    for k in range(16 * nb):
        lut[16 * palbank + k] = rgba(u16(src + 2 * k)); have[16 * palbank + k] = True
    draw_frames(name, '%08x' % hdr, '%08x:%d banks@%d' % (src, nb, palbank), vram, ok, lut, have, tileword, table, count, frames)


class ObjState:
    """OBJ VRAM (0x06010000, 1024 tiles), the WRAM staging buffer and the OBJ half of the palette shadow (0x03001470), filled as the
    TransferNode lists do (main_copy_queue.c:104-210: 1/2/5 copy, 3/4 0x200-byte rows at stride 0x400 (4 from +0x200), 6 fill, 8 LZ77)"""
    def __init__(self):
        self.mem = {'obj': [0x06010000, bytearray(0x8000), bytearray(0x8000)], 'wram': [0x02020000, bytearray(0x20000), bytearray(0x20000)],
                    'pal': [0x03001470, bytearray(0x200), bytearray(0x200)]}

    def where(self, a):
        for k, (base, buf, ok) in self.mem.items():
            if base <= a < base + len(buf):
                return k, a - base
        return None, 0

    def read(self, a, n):
        if isrom(a):
            return bytes(rom[a - B:a - B + n]), True
        k, o = self.where(a)
        if k is None:
            return bytes(n), False
        return bytes(self.mem[k][1][o:o + n]), all(self.mem[k][2][o:o + n])

    def write(self, a, data, valid=True):
        k, o = self.where(a)
        if k is None:
            return
        buf, ok = self.mem[k][1], self.mem[k][2]; n = min(len(data), len(buf) - o)
        buf[o:o + n] = data[:n]; ok[o:o + n] = (b'\1' if valid else b'\0') * n

    def gfxset(self, s):
        p = u32(0x0873185C + 4 * s)
        while u32(p):
            cmd, src, dst = u32(p), u32(p + 4), u32(p + 8); mode, size = cmd & 15, cmd >> 8
            if mode in (1, 2, 5):
                d, v = self.read(src, size); self.write(dst, d, v)
            elif mode in (3, 4):
                self.rows(src, dst + (0x200 if mode == 4 else 0), size)
            elif mode == 6:
                self.write(dst, struct.pack('<H', src & 0xFFFF) * (size // 2))
            elif mode == 8:
                self.write(dst, lz77(src))
            p += 12

    def rows(self, src, dst, size):
        while size:
            c = min(size, 0x200); d, v = self.read(src, c); self.write(dst, d, v); size -= c; src += 0x200; dst += 0x400

    def view(self):
        obj, ok = self.mem['obj'][1], self.mem['obj'][2]; pal, pok = self.mem['pal'][1], self.mem['pal'][2]
        tok = bytearray(1 if all(ok[32 * t:32 * t + 32]) else 0 for t in range(1024))
        lut = np.zeros((256, 4), np.uint8); have = np.zeros(256, bool)
        for i in range(256):
            if pok[2 * i] and pok[2 * i + 1]:
                lut[i] = rgba(pal[2 * i] | pal[2 * i + 1] << 8); have[i] = True
        return bytes(obj), tok, lut, have


def draw_frames(name, sheet, palname, vram, ok, lut, have, tileword, table, count, frames=None):
    pal_add, tile_add = tileword & 0xF800, tileword & 0x7FF
    for fi in (frames if frames is not None else range(count)):
        tmpl = u32(table + 4 * fi)
        if not isrom(tmpl):
            continue
        ents = oam_entries(tmpl)
        if not ents:
            skipped.append((name, '%d' % fi, 'OAM template does not end')); continue
        pieces = []; bad = ''
        for a0, a1, a2 in ents:
            w, h = SHAPE.get((a0 >> 14, a1 >> 14), (0, 0))
            if not w or a0 & 0x2000 or a0 & 0x100 or (a0 & 0x300) == 0x200:
                continue
            v = a2
            if pal_add:                                   # BuildOam touches the bank only when pal != 0 (main_build_oam.c:85)
                if pal_add & 0x800:
                    if ((v + (pal_add & 0xF000)) & 0xF000) >= (pal_add & 0xF000):
                        v = (v + (pal_add & 0xF000)) & 0xFFFF
                else:
                    v = (v & 0xFFF) | pal_add
            v = (v + tile_add) & 0xFFFF
            x, y = a1 & 0x1FF, a0 & 0xFF
            x -= 512 if x >= 256 else 0; y -= 256 if y >= 128 else 0
            pieces.append((x, y, w, h, a1 & 0x1000, a1 & 0x2000, v & 0x3FF, v >> 12))
        if not pieces:
            continue
        key = (sheet, tuple(pieces), bytes(lut[16 * min(p[7] for p in pieces):16 * (max(p[7] for p in pieces) + 1)]))
        if key in done:
            continue
        done.add(key)
        x0 = min(p[0] for p in pieces); y0 = min(p[1] for p in pieces)
        x1 = max(p[0] + 8 * p[2] for p in pieces); y1 = max(p[1] + 8 * p[3] for p in pieces)
        idx = np.zeros((y1 - y0, x1 - x0), np.int16); pend = []; parts = []
        for px, py, w, h, hf, vf, t0, bank in pieces:
            blk = np.zeros((8 * h, 8 * w), np.int16); tg = [[None] * w for _ in range(h)]
            for cy in range(h):
                for cx in range(w):
                    t = t0 + 32 * cy + cx
                    if t >= 1024 or not ok[t]:
                        bad = 'piece names OBJ tile %d the sheet never loads' % t; break
                    tb = bytes(vram[32 * t:32 * t + 32]); pend.append(tb); tg[cy][cx] = tb
                    d = np.frombuffer(tb, np.uint8)
                    blk[8 * cy:8 * cy + 8, 8 * cx:8 * cx + 8] = np.stack([d & 15, d >> 4], -1).reshape(8, 8)
                if bad:
                    break
            if bad:
                break
            if hf: blk = blk[:, ::-1]
            if vf: blk = blk[::-1, :]
            blkc = np.where(blk > 0, blk + 16 * bank, 0); parts.append((px - x0, py - y0, blkc, raws_of(tg, w, h, hf, vf)))
            sub = idx[py - y0:py - y0 + 8 * h, px - x0:px - x0 + 8 * w]
            idx[py - y0:py - y0 + 8 * h, px - x0:px - x0 + 8 * w] = np.where(sub > 0, sub, blkc)   # a lower OAM index is on top
        if not bad:
            used = [u for u in np.unique(idx).tolist() if u % 16]
            if not all(have[u] for u in used):
                bad = 'a piece uses a colour the sheet palette does not hold'
        if bad:
            skipped.append((name, '%d' % fi, bad)); continue
        def rgba_of(b):
            o = lut[np.clip(b, 0, 255)]; o[(b <= 0) | (b % 16 == 0)] = 0
            return o
        img = rgba_of(idx)
        cells, occluded, lt = piece_cells(img, parts, rgba_of); laid.update(lt)
        fn = save(img, cells); drawn.update(pend)
        what = ('%s frame %d (table %08x, template %08x)' % (name, fi, table, tmpl), sheet, '%s tileWord %04x' % (palname, tileword))
        index.append(('sheet-frame',) + what + ('sheets/' + fn,))
        for n in occluded:                                 # a piece another piece draws over: also drawn alone (Vellum gba #980)
            pimg, pc, lt = piece_image(parts[n][2], parts[n][3], rgba_of); laid.update(lt)
            index.append(('sheet-piece',) + what + ('pieces/' + save(pimg, pc, 'pieces'),))


CUTSCENE = ('gCutsceneDuelFrames', 'gCutsceneBeachFrames', 'gCutsceneBombFrames', 'gCutsceneBalloonsFrames', 'gCutsceneTomatoFrames',
            'gCutsceneShipFrames', 'gCutsceneSingingFrames')
CUT_TABLE = (0x08754A14, 0x08754ABC, 0x08754B80, 0x08754C90, 0x08754D60, 0x08754E7C, 0x08754F68)
for i in range(7):
    draw_sheet('cutscene sheet %d' % i, u32(0x08731F78 + 4 * i), True, 16, 8, 0, 0x8810, CUT_TABLE[i], COUNTS[CUTSCENE[i]])
QD = (('gQuickDrawWaddleDooFrames', 0x087559E4), ('gQuickDrawWheelieFrames', 0x087559F4), ('gQuickDrawChefKawasakiFrames', 0x08755A04),
      ('gQuickDrawKingDededeFrames', 0x08755A24), ('gQuickDrawMetaKnightFrames', 0x08755A14))
for k, (nm, tab) in enumerate(QD):
    draw_sheet('Quick Draw opponent %d' % k, u32(0x087564D0 + 4 * k), True, 384, 8, 0, 0x8180, tab, COUNTS[nm])
for p in range(9):
    draw_sheet('intro story picture %d' % p, u32(0x087555FC + 4 * p), True, 0, 0, 0, 0x800, 0x087555D8, 9, [p])
draw_sheet('ending epilogue', 0x085995AC, True, 16, 8, 0, 0x8810, 0x08755708, COUNTS['gEndingEpilogueFrames'])
draw_sheet('ending star rod return', 0x0859A09C, True, 16, 8, 0, 0x8810, 0x0875585C, COUNTS['gEndingStarRodReturnFrames'])
draw_sheet('Nightmare power orb', 0x082FE0D0, True, 528, 9, 0, 0x9210, 0x087553DC, COUNTS['gCutsceneFountainNightmarePowerOrbFrames'])
draw_sheet('Nightmare power orb star', 0x082FEFF4, False, 272, 10, 0x082FE124, 0xA110, 0x08754504, COUNTS['gNightmarePowerOrbStarFrames'])
draw_sheet('Nightmare shrink-away', 0x082FFDF0, False, 16, 8, 0x082FF008, 0x8010, 0x08754560, COUNTS['gUnk_08754560'])
# Room sheets (bosses, mid-bosses, Meta Knights; survey B, all proven): LoadRoomMidBossGfx / LoadRoomBossGfx (room_gfx_spawns.c:88-176)
# put the sheet at T = AllocObjTiles(..)*2+16 and its palette at R = AllocObjPalettes(..), fixed per room by gRoomObjectList order; the
# spawn word is (R<<12)|T (room_gfx_spawns.c:380-381, room_spawn_objects.c:149-150, 254-255). A frame's pixels do not depend on T and R
# (sheet and palette move with them), so each sheet is drawn at one canonical place, T = 16, R = 8; d = the bank offset the code adds
# (R+d absolute), rel = the code ORs 0x800 (bank = R + template bank).
def room_sheet(name, hdr, tables):
    T, R = 16, 8
    nbank = u16(hdr); tiles = lz77(u32(hdr + 12)); pal = u32(hdr + 8)
    vram = bytearray(0x8000); ok = bytearray(1024)
    for k in range(len(tiles) // 32):
        t = T + (k // 16) * 32 + k % 16
        if t < 1024:
            vram[32 * t:32 * t + 32] = tiles[32 * k:32 * k + 32]; ok[t] = 1
    lut = np.zeros((256, 4), np.uint8); have = np.zeros(256, bool)
    for k in range(16 * max(1, nbank) if pal else 0):
        lut[16 * R + k] = rgba(u16(pal + 2 * k)); have[16 * R + k] = True
    for k in range(32):                               # banks 14-15: the common sheet's palette, loaded by gfx set 0 in gameplay
        lut[224 + k] = rgba(u16(0x080D0788 + 2 * k)); have[224 + k] = True
    for table, d, rel, idxs in tables:
        tw = ((R << 12) | 0x800 | T) if rel else (((15 if d == 'F' else R + d) << 12) | T)
        draw_frames(name, '%08x' % hdr, '%08x:%d banks@%d (canonical R=8, T=16)' % (pal, nbank, R), bytes(vram), ok, lut, have, tw, table,
                    ADDR_COUNTS[table], idxs)


ALL = None
for nm, hdr, tabs in (
        ('Bonkers nut', 0x0826A654, [(0x08752F60, 0, False, ALL)]),
        ('Poppy Bros Sr', 0x0827565C, [(0x087530F8, 0, False, ALL), (0x08753128, 0, False, ALL), (0x08753148, 0, False, ALL),
                                       (0x08753160, 1, False, ALL)]),
        ('Grand Wheelie mini wheelie', 0x0826F630, [(0x08753054, 0, False, ALL)]),
        ('Mr Tick Tock ring/note', 0x08279E40, [(0x087531C4, 0, False, ALL), (0x087531DC, 0, False, ALL)]),
        ('Bugzzy ladybug/afterimage', 0x08295994, [(0x087536FC, 1, False, ALL), (0x087536FC, 0, False, ALL)]),
        ('Phan Phan apple', 0x082BFE8C, [(0x087538B0, 0, False, ALL)]),
        ('King Dedede air puff', 0x082D8624, [(0x08753990, 0, False, ALL)]),
        ('Paint Roller', 0x082DFF94, [(0x08753BA4, 0, False, ALL), (0x08753AAC, 1, False, ALL), (0x08753AC8, 0, False, ALL),
                                      (0x08753B68, 1, False, ALL), (0x08753B48, 1, False, ALL), (0x08753A8C, 1, False, ALL),
                                      (0x08753B04, 0, False, ALL), (0x08753AE8, 0, False, ALL), (0x08753B20, 0, False, ALL),
                                      (0x08753B88, 0, False, ALL)]),
        ('Meta Knight sword/cape/mask', 0x082F4268, [(0x08753DA0, 0, False, ALL), (0x08753DA0, 1, False, ALL)]),
        ('Heavy Mole', 0x082F65C0, [(0x08753E3C, 0, True, ALL), (0x08753E8C, 0, True, ALL), (0x087540AC, 0, True, ALL),
                                    (0x087540EC, 0, True, ALL)]),
        ('Mr Shine', 0x082F8214, [(0x08754210, 0, False, ALL), (0x08754260, 0, False, ALL), (0x087542A8, 0, False, ALL),
                                  (0x08754280, 1, False, ALL), (0x08754290, 2, False, ALL)]),
        ('Whispy Woods', 0x082FBDE4, [(0x087542C0, 0, False, ALL), (0x08754358, 0, False, ALL), (0x087543A0, 0, False, ALL),
                                      (0x08754308, 1, False, ALL)]),
        ('Kracko', 0x082FD424, [(0x087543E8, 0, True, ALL), (0x08754418, 0, True, ALL), (0x08754448, 0, True, ALL), (0x0875447C, 0, True, ALL)]),
        ('Nightmare power orb (room)', 0x082FE0D0, [(0x087544B4, 0, True, ALL)]),
        ('Nightmare Wizard', 0x0833446C, [(0x08754738, 0, True, list(range(13))), (0x08754738, 0, False, list(range(13, 18)))])):
    room_sheet(nm, hdr, tabs)
# goal game (sub_0805b370 effect_goal_game_dance.c:268-282: GfxHeader gUnk_085B9B6C, mode 4 at tile 16, 4 banks -> bank 8); every drawer
# adds 16 and replaces the bank: layer signs 0x8010 (gUnk_0873DD64[variant]), springs 0x9010 (l.1125; one per player for 2-4),
# player markers 0xA010 (l.1148, 2+ players), TASK_88 0xB010 frame 0 (l.1468-1487), the press prompt template gUnk_085B9B2C at 0x9010
# (QueueSprite l.711-717, = gUnk_087548A0[1])
for nm_, a_ in (('gGoalGameSpringFrames', 0x08754850), ('gGoalGamePlayerMarkerFrames', 0x0875488C)):
    ADDR_COUNTS.setdefault(a_, COUNTS[nm_])            # their comments say 'pointer_tables entry 0x..' (frame_tables.c:12452, 12506)
room_sheet('Goal game', 0x085B9B6C, [(t, 0, False, ALL) for t in (0x087547C4, 0x087547D8, 0x087547EC, 0x08754800, 0x08754814, 0x08754828,
                                                                  0x0875483C)] +
           [(t, 1, False, ALL) for t in (0x08754850, 0x0875485C, 0x08754868, 0x08754874, 0x08754880)] +
           [(0x0875488C, 2, False, ALL), (0x087548A0, 3, False, [0]), (0x087548A0, 1, False, [1])])
# enemies and stage objects (survey A, all proven): LoadRoomEnemyGfx / LoadRoomStageObjectGfx (room_enemy_gfx.c:47-111,
# room_gfx_spawns.c:211-254), spawn word (bank << 12) | T (room_gfx_spawns.c:279, room_spawn_objects.c:200-201); children that redraw room
# tiles in absolute bank 15 ((tileWord & 0xFFF) | 0xF000) are 'F'
R0 = lambda *t: [(x, 0, False, ALL) for x in t]
for nm, hdr, tabs in (
        ('Waddle Dee', 0x0824BCB0, R0(0x08752118)), ('Rocky', 0x0824CC84, R0(0x08752194)), ('Noddy', 0x0824C4C0, R0(0x08752150, 0x08752190)),
        ('Broom Hatter', 0x0824D150, R0(0x087521D8) + [(0x087521D8, 'F', False, [8, 9, 10])]),
        ('Pengy', 0x0824D980, R0(0x08752204) + [(0x08752234, 'F', False, ALL)]), ('Laser Ball', 0x0824F3FC, R0(0x08752248, 0x0875227C)),
        ('Chilly', 0x0824EF38, R0(0x08752284) + [(0x087522B4, 'F', False, ALL)]), ('Sir Kibble', 0x0824E314, R0(0x0875230C, 0x0875233C)),
        ('Cappy', 0x0824F9AC, R0(0x0875235C, 0x0875237C)), ('Waddle Doo', 0x08250398, R0(0x087523A0, 0x087523E4)),
        ('Cool Spook', 0x08250878, R0(0x087523EC)), ('Bronto Burt', 0x08250D80, R0(0x0875240C)), ('Kabu', 0x082511CC, R0(0x08752438)),
        ('Bomber', 0x08251828, R0(0x0875246C)), ('Coconut', 0x08251D9C, R0(0x087524A4)), ('Twizzy', 0x08252568, R0(0x08752560)),
        ('Shotzo', 0x08252190, R0(0x087524E4, 0x08752520)), ('Sparky', 0x082530B4, R0(0x08752584)), ('Twister', 0x08253728, R0(0x087525E4)),
        ('Squishy', 0x08253D8C, R0(0x0875262C)), ('Scarfy', 0x0825502C, R0(0x0875265C, 0x08752680)), ('Bubbles', 0x08255750, R0(0x087526A8)),
        ('Starman', 0x0825491C, R0(0x08752708)), ('Hot Head', 0x082563A4, R0(0x0875275C) + [(0x08752794, 'F', False, ALL)]),
        ('Glunk', 0x08256744, R0(0x087527DC, 0x08752808)), ('Slippy', 0x08256D2C, R0(0x08752828)),
        ('Blipper', 0x08257414, R0(0x08752858, 0x087528C8)), ('Sword Knight', 0x08258804, R0(0x087529D8)),
        ('Blade Knight', 0x08259264, R0(0x08752A24)),
        ('Poppy Bros Jr', 0x08257E9C, R0(0x087528D0) + [(x, 'F', False, ALL) for x in (0x087528F0, 0x08752934, 0x08752978, 0x087529A8)]),
        ('Coner', 0x08259514, R0(0x08752A70)), ('Wheelie', 0x082598B4, R0(0x08752A8C)), ('Flamer', 0x0825A438, R0(0x08752AB4)),
        ('Needlous', 0x0825AC4C, R0(0x08752B08)), ('UFO', 0x0825B350, R0(0x08752B4C, 0x08752B8C)), ('Gip', 0x0825BEB4, R0(0x08752BD4, 0x08752C18)),
        ('Cannon', 0x0825C6B4, R0(0x08752C38)), ('Cannon fuse', 0x0825CA30, R0(0x08752C74)), ('Big Switch', 0x0825CF70, R0(0x08752D40)),
        ('Stake', 0x0825D084, R0(0x08752D48)), ('Room particles', 0x0825DBFC, [(0x08752DB8, 'F', False, ALL), (0x08752E00, 'F', False, ALL)])):
    room_sheet(nm, hdr, tabs)
# the four Meta Knights: a composite WRAM buffer uploaded whole (enemy_meta_knights.c:235-243), each knight at a fixed tile and bank
for nm, hdr, base, bank, tabs in (('Axe Knight', 0x0827AC64, 16, 8, (0x08753204, 0x08753270)), ('Javelin Knight', 0x0827B8F8, 272, 9, (0x08753290,)),
                                  ('Mace Knight', 0x0827CA48, 528, 10, (0x08753378, 0x08753404)), ('Trident Knight', 0x0827D808, 784, 11, (0x08753414,))):
    for tab in tabs:
        draw_sheet(nm, hdr, True, base, bank, 0, (bank << 12) | base, tab, ADDR_COUNTS[tab])
# star rod piece (actor_helpers.c:1666-1682): raw sheet at tile 976, palette gStarRodPiecePalettes[gLevelIndex] -> bank 13; every level's
# palette is a state the game shows
k = 0
while k < 16 and isrom(u32(0x0873E264 + 4 * k)):
    draw_sheet('star rod piece, level palette %d' % k, 0x08334DC0, False, 976, 13, u32(0x0873E264 + 4 * k), 0xD3D0, 0x08754780,
               COUNTS['gStarRodPieceFrames']); k += 1     # by name: its old pointer_tables extent spans the later sign tables


# menu, title and game-over OBJ state from their gfx sets / loaders (survey C2, all proven; tileWord 0 = absolute template bank and
# tile, gTasks zero-filled task.c:61; game-over objects 0x4800, game_over_tasks.c:123)
def state_frames(name, sets, loads, frames):
    st = ObjState()
    for s_ in sets:
        st.gfxset(s_)
    for ld in loads:
        if ld[0] == 'lz77rows':                            # LZ77UnCompWram to 02020000, then mode 3/4 rows to OBJ VRAM
            _, src, dst, n, right = ld; st.write(0x02020000, lz77(src)); st.rows(0x02020000, dst + (0x200 if right else 0), n)
        elif ld[0] == 'pal':
            _, src, bank, n = ld; d, v = st.read(src, 2 * n); st.write(0x03001470 + 32 * bank, d, v)
        elif ld[0] == 'lz77':                              # RequestCopy mode 8 to a buffer
            _, src, dst = ld; st.write(dst, lz77(src))
        elif ld[0] == 'mode4':                             # RequestCopy mode 4: 0x200-byte rows to dst + 0x200, stride 0x400
            _, src, dst, n = ld; st.rows(src, dst + 0x200, n)
    vram, ok, lut, have = st.view()
    for table, nm, idxs, tw in frames:
        draw_frames(name, 'sets %s' % ','.join(map(str, sets)) if sets else 'loader', 'OBJ palette shadow', vram, ok, lut, have, tw, table,
                    COUNTS[nm], idxs)


# museum ability signs, level a 0-5 (LoadMuseumAbilitySignGfx mode_gfx_loaders.c:143-154 from CreateMuseumAbilitySigns(gCurLevel)):
# gLoadMuseumAbilitySignGfxPalettes[a] (0x08731B70) -> bank 13; 085A3CB8 LZ77 -> 0x02020000; mode 4, 0x100 bytes each, from
# gUnk_08731B88[a][0] (+0x100) to 0x06017800 / 0x06017C00 and, unless 0xFFFF, [a][1] (+0x100) to 0x06017900 / 0x06017D00. Sign b
# (gMuseumAbilitySignX[a][b] != -1, s16[6][2] at 0x087328C0) draws gMuseumAbilitySignFrames frame b at tileWord 0xD3C0
# (camera_warp_star_station_door.c:510-555)
for a in range(6):
    o0, o1 = u16(0x08731B88 + 4 * a), u16(0x08731B88 + 4 * a + 2)
    lds = [('pal', u32(0x08731B70 + 4 * a), 13, 16), ('lz77', 0x085A3CB8, 0x02020000),
           ('mode4', 0x02020000 + o0, 0x06017800, 0x100), ('mode4', 0x02020100 + o0, 0x06017C00, 0x100)]
    if o1 != 0xFFFF:
        lds += [('mode4', 0x02020000 + o1, 0x06017900, 0x100), ('mode4', 0x02020100 + o1, 0x06017D00, 0x100)]
    signs = [b for b in (0, 1) if struct.unpack_from('<h', rom, 0x087328C0 + 4 * a + 2 * b - B)[0] != -1]
    state_frames('museum ability signs, level %d (mode_gfx_loaders.c:143-154)' % a, [], lds,
                 [(0x087559DC, 'gMuseumAbilitySignFrames', signs, 0xD3C0)])
state_frames('boot logo (set 6, mode_boot_sequence.c:55)', [6], [], [(0x087554B8, 'gBootLogoSprites', None, 0)])
state_frames('title PRESS START (set 7, mode_boot_sequence.c:56/246)', [7], [], [(0x087555B4, 'gUnk_087555B4', None, 0)])
state_frames('file select (set 18, menu_main_save_slots.c:188)', [18], [], [(0x08755620, 'gUnk_08755620', [0, 1, 2, 6, 7, 8, 9], 0)])
state_frames('file menu (set 22, menu_main_save_slots.c:47)', [22], [], [(0x08755650, 'gUnk_08755650', None, 0)])
for es in (29, 30):
    state_frames('erase confirm (sets 22+%d, menu_file_select.c:363/374)' % es, [22, es], [], [(0x08755650, 'gUnk_08755650', [8], 0)])
for ts in (20, 28, 35, 43, 44):
    state_frames('menu title banner (set %d, menu_link_play_tasks.c:278-358)' % ts, [ts], [], [(0x08755620, 'gUnk_08755620', [10], 0)])
state_frames('sound test title banner (set 46)', [46], [], [(0x08755620, 'gUnk_08755620', [11], 0)])
state_frames('link play (set 36, menu_mode_list.c:200)', [36], [], [(0x08755688, 'gLinkPlayFrames', None, 0)])
state_frames('game over letters (set 51, game_over_screen.c:79)', [51], [], [(0x087556E0, 'gGameOverScreenFrames', None, 0)])
# the common effects sheet: gfx set 0 (gUnk_080D07C8 -> mode 3 at OBJ 0x4000 = tile 512, palette 080D0788 -> banks 14-15), drawn with
# tileWord 0 by the effect tasks (surveys A and D: tables whose templates use tiles 512+ in columns 0-15 and banks 14-15)
COMMON = ('gGordoFrames', 'gParasolFrames', 'gBlockStarFrames', 'gSmokeRingFrames', 'gFlameFrames', 'gCannonSmokeFrames', 'gCannonFuseSparkFrames',
          'gSparkleFrames', 'gUnk_0874C67C', 'gExplosionFrames', 'gUnk_0874C500', 'gUnk_08751E00', 'gUnk_0874C44C', 'gUnk_0874C600',
          'gUnk_0874CE90', 'gUnk_0874CEE8', 'gEndingEffectFrames', 'gUnk_0874CF94', 'gWarpStarVanishFrames', 'gGoalGameStarFrames', 'gOneUpFrames',
          'gDoorOverlayFrames', 'gWarpStarFrames')
COMMON += ('gRayBurstFrames', 'gStarScatterFrames', 'gUnk_0874CAD8', 'gAbilityStarFrames', 'gAbilityReleaseFlashFrames', 'gIceBlockFrames',
           'gDustFrames', 'gStarFlashFrames', 'gHitSparksFrames', 'gHitFrostFrames', 'gRingStarFrames', 'gTrailFlashFrames', 'gDashFlameFrames',
           'gInhalableStarFrames', 'gUnk_0874C718', 'gUnk_0874C828', 'gSplashFrames', 'gAirPuffFrames', 'gWhispyWoodsLeavesFrames', 'gUnk_087535A8',
           'gUnk_0874CD54', 'gUnk_0874CD68', 'gUnk_0874CDE0', 'gStarBurstFrames', 'gPlayerObjectSpitMultiStarFrames', 'gPlayerEffectBubbleFrames',
           'gPlayerObjectVanishFrames', 'gPlayerEffectDeathStarRingFrames', 'gPlayerEffectLocalPlayerArrowFrames', 'gUnk_0874C784',
           'gPlayerEffectHurtSparksFrames', 'gUnk_0874C7B4', 'gSmokePuffFrames', 'gPlayerEffectHurtBurstFrames', 'gUnk_0874C960', 'gUnk_0874C980',
           'gPlayerEffectTornadoDustFrames', 'gUnk_087520A8')      # survey C1 rows 1-3 (tileWord 0)
state_frames('common effects sheet (set 0)', [0], [], [(NAME_ADDR[n], n, None, 0) for n in dict.fromkeys(COMMON) if n in NAME_ADDR] +
             [(NAME_ADDR['gPlayerObjectStarRodShotFrames'], 'gPlayerObjectStarRodShotFrames', [4, 5, 6], 0),
              (NAME_ADDR['gUnk_08751D50'], 'gUnk_08751D50', list(range(6, 12)), 0), (NAME_ADDR['gUnk_08751F0C'], 'gUnk_08751F0C', list(range(16, 30)), 0)])
# pickups: set 0 with tileWord (tw & 0xFFF) | 0xF000 (actor_whispy_woods_items.c:935)
state_frames('pickups (set 0)', [0], [], [(NAME_ADDR[n], n, None, 0xF000) for n in ('gOneUpFrames', 'gMaximTomatoFrames', 'gInvincibleCandyFrames',
                                                                                   'gEnergyDrinkFrames')])
# hub door objects: gfx set 2 (room_spawn_door_objects.c:26), tileWord 0x8800 (camera_door_signs.c:55..533); warp star station: set 3, 0xD800
DOORS = ('gDoorMarkerFrames', 'gDoorSignDoorFrames', 'gUnk_087558C4', 'gStageDoorSignFrames', 'gLevelDoorSignFrames', 'gStageClearFlagFrames',
         'gQuickDrawDoorSignFrames', 'gBombRallyDoorSignFrames', 'gAirGrindDoorSignFrames', 'gMuseumDoorSignFrames',
         'gWarpStarStationDoorSparkleFrames', 'gArenaDoorSignFrames', 'gBossDoorSignFrames', 'gDoorOpeningFrames', 'gWarpStarStationDoorSignFrames')
state_frames('hub doors (set 2)', [2], [], [(NAME_ADDR[n], n, None, 0x8800) for n in DOORS if n in NAME_ADDR])
state_frames('warp star station signs (set 3)', [3], [], [(NAME_ADDR[n], n, None, 0xD800) for n in ('gWarpStarStationNumberFrames',
                                                                                                   'gWarpStarStationLevelSignFrames') if n in NAME_ADDR])
# sub-game screens (survey D, all proven): SubGameLoadObjTiles (mode_gfx_loaders.c:92-102) puts gUnk_08731980[game][screen][0] in the
# left half (mode 3) and [1] in the right half (mode 4); palettes from gSubGameGfxSets (66..70); tileWords per task as cited
def sub_state(name, sets, loads, frames):
    st = ObjState()
    for s_ in sets:
        st.gfxset(s_)
    for ld in loads:
        if ld[0] == 'lz77rows':
            _, src, dst, n, right = ld; st.write(0x02020000, lz77(src)); st.rows(0x02020000, dst + (0x200 if right else 0), n)
        elif ld[0] == 'pal':
            _, src, bank, n = ld; d, v = st.read(src, 2 * n); st.write(0x03001470 + 32 * bank, d, v)
    vram, ok, lut, have = st.view()
    for table, idxs, tw in frames:
        if table in ADDR_COUNTS:
            draw_frames(name, 'sets %s' % ','.join(map(str, sets)), 'OBJ palette shadow', vram, ok, lut, have, tw, table, ADDR_COUNTS[table], idxs)


QD_L, QD_R = ('lz77rows', 0x085ECE00, 0x06010000, 0x4000, False), ('lz77rows', 0x085EBC5C, 0x06010000, 0x4000, True)
sub_state('Quick Draw (set 66, subgame_quick_draw_objects.c)', [66], [QD_L, QD_R],
          [(t, None, pl << 12) for t in (0x08755AF0, 0x08755B18, 0x08755B40, 0x08755B68) for pl in range(4)] +
          [(t, None, 0x800) for t in (0x08755ADC, 0x08755A34, 0x08755A5C, 0x08755A68, 0x08755A78, 0x08755A7C, 0x08755A88, 0x08755AA4,
                                      0x08755AB8, 0x08755AC8, 0x08755AD8, 0x08755B90, 0x08755BAC)])
BR_SEATS = [('pal', a_, k, 16) for k, a_ in enumerate((0x085FE468, 0x085FE488, 0x085FE4A8, 0x085FE4C8))]   # subgame_bomb_rally.c:333-334
sub_state('Bomb Rally (set 68, subgame_bomb_rally*.c)', [68],
          [('lz77rows', 0x085F9E60, 0x06010000, 0x3800, False), ('lz77rows', 0x085FBADC, 0x06010000, 0x4000, True)] + BR_SEATS,
          [(0x08755BC0, None, 0), (0x08755C40, None, 0), (0x08755CC0, None, 0), (0x08755D40, None, 0x2800)] +
          [(t, None, 0) for t in (0x08755DC4, 0x08755DD8, 0x08755DEC, 0x08755E00, 0x08755EB4, 0x08755EB8, 0x08755EC4, 0x08755DC0,
                                  0x08755E0C, 0x08755E44, 0x08755E7C)] + [(0x08755EFC, [0, 1], 0)])
sub_state('Bomb Rally results (set 68 carried over)', [68],
          [('lz77rows', 0x085FDAA0, 0x06010000, 0x1800, False), ('lz77rows', 0x085FBADC, 0x06010000, 0x4000, True)] + BR_SEATS,
          [(0x08755F1C, None, (seat << 12) | 0x800) for seat in range(4)] + [(0x08755F2C, None, 0), (0x08755F3C, None, 0),
                                                                             (0x08755EFC, [2, 3, 4, 5, 6, 7], 0)])
AG_L = ('lz77rows', 0x086036F0, 0x06010000, 0x4000, False)
# scenery 0xA000 (AirGrindRollSceneryObject, subgame_air_grind_scenery.c:69); the course sign task's tileWord is never set (scenery.c:80-86,
# subgame_air_grind.c:64-70): 0; effects gUnk_08755FC4 tileWord 0 and the release effect gUnk_087572E0 0x8210 (subgame_air_grind_effects.c:40-65;
# 3 one-piece templates, late_game_rodata.s:485); start/finish banner gUnk_08755FEC 0-1 (subgame_air_grind.c:121-165) and boost ratings 14-15
# (effects.c:110-125) on tasks whose tileWord is never set
ADDR_COUNTS.setdefault(0x087572E0, 3)
sub_state('Air Grind race (set 69)', [69], [AG_L, ('lz77rows', 0x0860538C, 0x06010000, 0x4000, True)],
          [(0x08755F54, list(range(20)), slot << 12) for slot in range(4)] + [(0x08755FA8, None, 0xA000), (0x08755FBC, None, 0),
                                                                             (0x08755FC4, None, 0), (0x087572E0, None, 0x8210),
                                                                             (0x08755FEC, [0, 1, 14, 15], 0)])
sub_state('Air Grind results (set 70)', [70], [AG_L, ('lz77rows', 0x08608774, 0x06010000, 0x4000, True)],
          [(0x08755FEC, list(range(2, 14)), 0x8000), (0x0875603C, None, 0), (0x0875602C, None, 0x6000), (0x0875602C, None, 0x5000)] +
          [(0x08755F54, list(range(20)), slot << 12) for slot in range(4)])
GO_PAL = ('pal', 0x085E2C20, 4, 96)                      # GameOverLoadGraphics: 192 B -> gObjPaletteBank4 (game_over_screen.c:258)
state_frames('game over single player (game_over_screen.c:255-264)', [],
             [('lz77rows', 0x085E2CE0, 0x06012C00, 0x2A00, False), ('lz77rows', 0x085E4064, 0x06010000, 0x3A00, True), GO_PAL],
             [(0x087548B8, 'gUnk_087548B8', None, 0x4800), (0x08754908, 'gUnk_08754908', None, 0x4800),
              (0x087549B0, 'gUnk_087549B0', None, 0x4800), (0x08754914, 'gGameOverPlayerFrames', None, 0x4800),
              (0x08754984, 'gUnk_08754984', None, 0x4800), (0x087549FC, 'gUnk_087549FC', None, 0x4800)])
state_frames('game over multiplayer (game_over_screen.c:265-266)', [], [('lz77rows', 0x085E5BC4, 0x06010000, 0xC00, True), GO_PAL],
             [(0x087548A8, 'gGameOverKnockedOutPlayersFrames', None, 0x4800)])
for st in ('sheets', 'pieces'):                          # one LAYOUT.tsv per folder, rows by bare file name
    os.makedirs(os.path.join(OUT, st), exist_ok=True)
    with open(os.path.join(OUT, st, 'LAYOUT.tsv'), 'w') as f:
        f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
        for nm, x, y, k in layouts:
            if nm.startswith(st + '/'):
                f.write('%s\t%d\t%d\t%016x\n' % (nm[len(st) + 1:], x, y, k))
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as f:
    for t in sorted(drawn):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'laid_tiles.txt'), 'w') as f:      # tiles some emitted LAYOUT row keys (Vellum gba #980)
    for t in sorted(laid):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\titem\tsheet header\tpalette\tfile\n')
    for row in index:
        f.write('\t'.join(row) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as f:
    f.write('# sheet\tframe\treason\n')
    for row in skipped:
        f.write('\t'.join(row) + '\n')
print('frames drawn', len(index), 'images', len({r[-1] for r in index}), 'skipped', len(skipped), 'tiles drawn', len(drawn))

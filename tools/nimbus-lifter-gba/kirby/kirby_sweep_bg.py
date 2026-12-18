#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: bind on-screen BG cells that show still-missing inventory tiles in sweep snapshots, composed in place (Marrow/OPUSB).

  kirby_sweep_bg.py ROM OBJECTS.tsv TILES.tsv MISSING.tsv OUTDIR DUMP_DIR...

The same rule Quill's audited sweep render uses (gba #882/#896): a kept BG screen is drawn in place, every cell with its own bank and flips.
For each snapshot (host --dump-at), each enabled text BG (DISPCNT mode 0/1) whose visible 31x21 cells (scroll from BGxHOFS/VOFS) name at
least one tile of MISSING.tsv is kept only when (a) every visible cell's 32-byte tile is an inventory tile (TILES.tsv, inv10) and (b) every
bank the cells use holds colours 1-15 equal to one 16-colour row of an inventory palette item (OBJECTS.tsv classes *palette*, rows from the
item's start; uniform rows never bind, since any fade would match them) - the colours drawn are that ROM row's, never the frame's - and
(c) the screen is not transition VRAM: at least 19 of its 21 visible rows are ROM map data, a row counting when at least 22 of its 24
8-entry windows occur in a decoded inventory map (OBJECTS.tsv *map* rows; windows tolerate a tiled map's wrap point and run-time edits),
and (d) a new tile counts only where it differs from the best-matching inventory tileset at that tile number (a run-time VRAM write over
the load, e.g. the Crackity Hack crowd frames): a ROM map over a ROM tileset that shows a still-missing tile is a pairing the ROM never
makes (a room transition), because render_bound.py already draws every tile a ROM-paired map names. One image per distinct composed screen. Affine BGs are not bound
here. Output form as render_bound.py: OUTDIR/sweep-bg/<sha1-16>.png + LAYOUT.tsv, index.tsv (screen, evidence, rows), drawn_tiles.txt.
"""
import hashlib, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[5]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
rows = {}
for line in open(sys.argv[2]):
    if line.startswith('#'):
        continue
    f = line.split('\t')
    if 'palette' in f[0]:
        a, n = int(f[1], 16), int(f[2])
        for k in range(0, n - 31, 32):
            row = bytes(rom[a + k + 2 - B:a + k + 32 - B])
            if len(set(struct.unpack('<15H', row))) > 1:   # a uniform row (all black / all white) would match any fade: never binds
                rows.setdefault(row, a + k)
def lz77(at):
    at -= B; n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; o = bytearray(); ip = at + 4
    while len(o) < n:
        fl = rom[ip]; ip += 1
        for bb in range(8):
            if len(o) >= n:
                break
            if fl & (0x80 >> bb):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2; d = (((b0 & 15) << 8) | b1) + 1
                for _ in range((b0 >> 4) + 3):
                    o.append(o[-d])
            else:
                o.append(rom[ip]); ip += 1
    return bytes(o[:n])


def rl(at):
    at -= B; n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; o = bytearray(); ip = at + 4
    while len(o) < n:
        f = rom[ip]; ip += 1
        if f & 0x80:
            o += bytes([rom[ip]]) * ((f & 0x7f) + 3); ip += 1
        else:
            k = (f & 0x7f) + 1; o += rom[ip:ip + k]; ip += k
    return bytes(o[:n])


maps = []                       # every inventory map, decoded: a kept screen's rows must be ROM map data
for line in open(sys.argv[2]):
    if line.startswith('#'):
        continue
    f = line.split('	')
    if f[0].endswith('map'):
        a, n, fmt = int(f[1], 16), int(f[2]), f[3]
        try:
            maps.append(lz77(a) if fmt == 'lz77' else rl(a) if fmt == 'rl' else bytes(rom[a - B:a - B + n]))
        except IndexError:
            pass
WIN = set()                     # every 8-entry window of every inventory map (16 bytes)
for m in maps:
    for k in range(0, len(m) - 15, 2):
        WIN.add(bytes(m[k:k + 16]))
TILESETS = []                   # decoded inventory BG tilesets, for rule (d)
for line in open(sys.argv[2]):
    if line.startswith('#'):
        continue
    f = line.split('\t')
    if f[0] == 'bg-tiles' and f[3] in ('lz77', 'raw'):
        a = int(f[1], 16)
        try:
            TILESETS.append((a, lz77(a) if f[3] == 'lz77' else bytes(rom[a - B:a - B + int(f[2])])))
        except IndexError:
            pass


def best_tileset(cells):
    """the inventory tileset (and char offset) that matches the most visible cells at the tile numbers they name"""
    best = (-1, None, 0)
    for a, t in TILESETS:
        for off in (0, 0x2000, 0x4000):
            ok = sum(1 for _, _, e, tb in cells if 0 <= 32 * (e & 0x3ff) - off and t[32 * (e & 0x3ff) - off:32 * (e & 0x3ff) - off + 32] == tb)
            if ok > best[0]:
                best = (ok, t, off)
    return best


inv = set()
for line in open(sys.argv[3]):
    if not line.startswith('#'):
        inv.add(bytes.fromhex(line.split()[1]))
miss = {bytes.fromhex(l.split()[1]) for l in open(sys.argv[4])}


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


layouts = []; index = []; drawn = set(); done = set(); gained = set(); refused = {'tile not in inventory': 0, 'bank matches no ROM row': 0, 'screen rows are not ROM map data': 0, 'map/tileset pairing the ROM never makes': 0}
def save(img):
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'sweep-bg'); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        for y in range(0, img.shape[0], 8):
            for x in range(0, img.shape[1], 8):
                blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
                if len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(blk.tobytes())))
    return name


def compose(b, bg):
    """the visible 31x21 cells of text BG bg in snapshot b: [(cx, cy, entry, tile bytes)], or None"""
    vram, io = b[:0x18000], b[0x18800:]
    r16 = lambda o: io[o] | io[o + 1] << 8
    disp = r16(0); mode = disp & 7
    if mode > 1 or bg >= (4 if mode == 0 else 2) or not disp & (0x100 << bg):
        return None
    cnt = r16(8 + 2 * bg)
    if cnt & 0x80:
        return None                                        # 8bpp text BGs: not bound here
    cb = ((cnt >> 2) & 3) * 0x4000; sb = ((cnt >> 8) & 31) * 0x800; size = cnt >> 14
    w = 64 if size & 1 else 32; hh = 64 if size & 2 else 32
    hof, vof = r16(0x10 + 4 * bg) & 0x1FF, r16(0x12 + 4 * bg) & 0x1FF
    cells = []
    for cy in range(21):
        for cx in range(31):
            mx = (hof // 8 + cx) % w; my = (vof // 8 + cy) % hh
            a = sb + 0x800 * ((my // 32) * (w // 32) + mx // 32) + 2 * (32 * (my % 32) + mx % 32)
            e = vram[a] | vram[a + 1] << 8; tn = e & 0x3FF
            cells.append((cx, cy, e, bytes(vram[cb + 32 * tn:cb + 32 * tn + 32])))
    return cells, cnt, hof, vof


for dd in sys.argv[6:]:
    files = sorted(f for f in os.listdir(dd) if f.endswith('.bin'))
    for i, fn in enumerate(files):
        b = open(os.path.join(dd, fn), 'rb').read()
        if len(b) != 0x18000 + 0x860:
            continue
        pram = b[0x18000:0x18200]
        for bg in range(4):
            got = compose(b, bg)
            if not got:
                continue
            cells, cnt, hof, vof = got
            new = {t for _, _, _, t in cells if t in miss} - gained
            if not new:
                continue
            bad = ''
            if any(t not in inv and len({x & 15 for x in t} | {x >> 4 for x in t}) > 1 for _, _, _, t in cells):
                bad = 'tile not in inventory'
            if not bad:                                     # not transition VRAM: its rows are ROM map data, window by window
                good = 0
                for cy in range(21):
                    row = b''.join(struct.pack('<H', e) for cx_, cy_, e, _ in cells if cy_ == cy)
                    wins = [row[2 * k:2 * k + 16] for k in range(24)]
                    good += sum(1 for w_ in wins if w_ in WIN) >= 22   # >= 90%: a tiled map's wrap point breaks at most 1-2 windows
                if good < 19:
                    bad = 'screen rows are not ROM map data'
            banks = {e >> 12 for _, _, e, _ in cells}
            brow = {}
            for k in banks:
                row = rows.get(bytes(pram[32 * k + 2:32 * k + 32]))
                if row is None:
                    bad = bad or 'bank matches no ROM row'
                brow[k] = row
            if not bad:                                     # (d) the new tiles must be run-time VRAM writes over the loaded tileset
                ok, tset, off = best_tileset(cells)
                rt = {tb for _, _, e, tb in cells if tb in new and tset[32 * (e & 0x3ff) - off:32 * (e & 0x3ff) - off + 32] != tb}
                if not rt:
                    bad = 'map/tileset pairing the ROM never makes'
                new = rt
            if bad:
                refused[bad] += 1; continue
            idx = np.zeros((168, 248), np.int16)
            for cx, cy, e, t in cells:
                d = np.frombuffer(t, np.uint8); blk = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
                if e & 0x400: blk = blk[:, ::-1]
                if e & 0x800: blk = blk[::-1, :]
                idx[8 * cy:8 * cy + 8, 8 * cx:8 * cx + 8] = np.where(blk > 0, blk + 16 * (e >> 12), 0)
            lut = np.zeros((256, 4), np.uint8)
            for k, row in brow.items():
                for c in range(16):
                    lut[16 * k + c] = rgba(u16(row + 2 * c), c)
            img = lut[idx]; img[idx % 16 == 0] = 0
            key = hashlib.sha1(img.tobytes()).digest()
            gained |= new
            drawn.update(t for _, _, _, t in cells)
            if key in done:
                continue
            done.add(key)
            name = save(img)
            index.append(('sweep-bg', '%s/%s BG%d (BGCNT %04x, scroll %d,%d)' % (os.path.basename(dd), fn, bg, cnt, hof, vof),
                          '%d missing tiles first seen here' % len(new), ';'.join('bank %d=%08x' % (k, brow[k]) for k in sorted(brow)),
                          'sweep-bg/' + name))
os.makedirs(os.path.join(OUT, 'sweep-bg'), exist_ok=True)
with open(os.path.join(OUT, 'sweep-bg', 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for r in layouts:
        f.write('%s\t%d\t%d\t%016x\n' % r)
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as f:
    for t in sorted(drawn):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\tscreen (snapshot, BG)\tgain\tpalette rows (ROM)\tfile\n')
    for r in index:
        f.write('\t'.join(r) + '\n')
print('screens kept', len(index), 'missing tiles bound', len(gained), 'refused', refused)

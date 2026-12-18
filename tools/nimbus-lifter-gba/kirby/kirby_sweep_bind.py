#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: bind the palettes of paletteless sprite scripts from unlocked-save sweep snapshots, then draw them from the ROM (Marrow/OPUSB).

  kirby_sweep_bind.py ROM OUTDIR DUMP_DIR...
  kirby_sweep_bind.py ROM OUTDIR BINDINGS.tsv     redraw from an earlier run's bindings (same binds and evidence, no snapshots needed)

A sprite script with no -2 command draws with whatever another script put in its OBJ bank at run time (e.g. Kirby's effects take
palId = unk56 + 4, code_0806F780.c:13175), so static evidence cannot name its palette. The sweep snapshots (host --dump-at: VRAM 0x18000,
palette 0x400, OAM 0x400, IO 0x60) show it: every visible 4bpp OAM piece (DISPCNT bit 6 picks 1D or 2D OBJ mapping) whose tile bytes
belong to such a script's tile load is matched to the ROM; its bank's colours 1-15 must equal one 16-colour row of the sprite palette pool
P (header 083b909c) exactly, else the piece binds nothing (no colour is ever taken from the frame). A script binds to every ROM row so
observed; its frames are then drawn from the ROM exactly as render_bound.py draws scripted frames (frame records B, OAM pieces C, tiles
from the pool T), one image per (frame, bound row), and the evidence (snapshot, OAM slot, row) is written to bindings.tsv.
Output form as render_bound.py: OUTDIR/sweep-sprites/<sha1-16>.png + LAYOUT.tsv, index.tsv, bindings.tsv, drawn_tiles.txt.
"""
import collections, hashlib, os, struct, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oam_layout import piece_cells, piece_image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
s32 = lambda a: struct.unpack_from('<i', rom, a - B)[0]
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
SHAPE = {(0, 0): (1, 1), (0, 1): (2, 2), (0, 2): (4, 4), (0, 3): (8, 8), (1, 0): (2, 1), (1, 1): (4, 1), (1, 2): (4, 2), (1, 3): (8, 4),
         (2, 0): (1, 2), (2, 1): (1, 4), (2, 2): (2, 4), (2, 3): (4, 8)}
HDR = 0x083b909c; A, Bt, C, P, T, S = (u32(HDR + 4 * i) for i in range(6)); N = (u32(Bt) - A) // 4
LEN = {-1: 3, -2: 3, -5: 2, -6: 3, -7: 2, -8: 3, -10: 4, -11: 2, -12: 2}      # as render_bound.py (handler table 0x08d6081c)


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


# 1. the paletteless scripts: (anim, script) -> 4bpp tile load and frame ids
scripts = {}
vstarts = sorted({u32(A + 4 * k) for k in range(N)})
for anim in range(N):
    va = u32(A + 4 * anim); x = va
    vend = next((q for q in vstarts if q > va), A)
    while x < vend:
        v = u32(x)
        if not (0x083b90b4 <= v < A and v % 4 == 0):
            break
        x += 4
        c = v; load = None; has_pal = False; frames = []
        for _ in range(4096):
            op = s32(c)
            if op >= 0:
                fid = u32(c + 4); c += 8
                if fid != 0xffffffff and load is not None and load[0] >= 0:
                    frames.append((fid, load))
                continue
            if op in (-3, -4, -9) or op not in LEN:
                break
            if op == -1:
                load = (s32(c + 4), u32(c + 8) & (0x7ff if s32(c + 4) >= 0 else 0x3ff))
            elif op == -2:
                has_pal = True
            c += 4 * LEN[op]
        if not has_pal and frames:
            scripts[(anim, v)] = frames
owner = collections.defaultdict(set)                    # tile bytes -> paletteless scripts whose loads hold them
for key, frames in scripts.items():
    for fid, (i0, n) in frames:
        for k in range(n):
            owner[bytes(rom[T - B + 32 * (i0 + k):T - B + 32 * (i0 + k) + 32])].add(key)
rows = collections.defaultdict(list)                    # colours 1-15 -> ROM rows of the palette pool P..T
for a in range(P, T - 31, 32):
    rows[bytes(rom[a + 2 - B:a + 32 - B])].append(a)

# 2. the snapshots
bind = collections.defaultdict(collections.Counter); evidence = {}
nsnap = 0
if len(sys.argv) == 4 and sys.argv[3].endswith('.tsv'):  # an earlier run's bindings.tsv: anim, script, row, pieces, first evidence
    for l in open(sys.argv[3]):
        if not l.startswith('#'):
            f = l.rstrip('\n').split('\t'); key = (int(f[0]), int(f[1], 16)); a = int(f[2], 16)
            bind[key][a] = int(f[3]); evidence[(key, a)] = f[4].split(' (')[0] if f[4].endswith('rows in the pool)') else f[4]
    sys.argv = sys.argv[:3]
for d in sys.argv[3:]:
    for fn in sorted(os.listdir(d)):
        if not fn.endswith('.bin'):
            continue
        b = open(os.path.join(d, fn), 'rb').read()
        if len(b) != 0x18000 + 0x400 + 0x400 + 0x60:
            continue
        nsnap += 1
        vram, pram, oam, io = b[:0x18000], b[0x18000:0x18400], b[0x18400:0x18800], b[0x18800:]
        disp = io[0] | io[1] << 8
        if not disp & 0x1000:
            continue
        one_d = bool(disp & 0x40)
        for i in range(128):
            a0, a1, a2 = struct.unpack_from('<3H', oam, 8 * i)
            if (a0 & 0x300) == 0x200 or a0 & 0x2000:
                continue                                 # hidden, or 8bpp
            w, h = SHAPE.get((a0 >> 14, a1 >> 14), (0, 0))
            if not w:
                continue
            t0, bank = a2 & 0x3FF, a2 >> 12
            keys = None                                  # scripts whose load holds EVERY non-uniform tile of the piece
            for k in range(w * h):
                t = t0 + (k if one_d else (k // w) * 32 + k % w)
                tb = bytes(vram[0x10000 + 32 * t:0x10000 + 32 * t + 32]) if t < 1024 else b''
                if len(tb) < 32 or len({x & 15 for x in tb} | {x >> 4 for x in tb}) == 1:
                    continue
                o = owner.get(tb, set())
                keys = set(o) if keys is None else keys & o
                if not keys:
                    break
            if not keys:
                continue
            colours = bytes(pram[0x200 + 32 * bank + 2:0x200 + 32 * bank + 32])
            for a in rows.get(colours, ())[:1]:          # identical rows draw identical images: the lowest address stands for them
                for key in keys:
                    bind[key][a] += 1
                    evidence.setdefault((key, a), '%s/%s OAM %d bank %d' % (os.path.basename(d), fn, i, bank))

# 3. draw the bound scripts from the ROM
layouts = []; index = []; drawn = set(); done = set(); laid = set()   # laid: tiles some emitted LAYOUT row keys (Vellum gba #980)
def save(img, cells, st='sweep-sprites'):
    """save img once with LAYOUT rows at cells: the frame's piece cells that show the piece's own tile (oam_layout.py), each a full 8x8
    block inside the image (agb_assets.cpp:171)"""
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    dd = os.path.join(OUT, st); os.makedirs(dd, exist_ok=True)
    if not os.path.exists(os.path.join(dd, name)):
        im.save(os.path.join(dd, name))
        for x, y in cells:
            blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
            if blk.shape[:2] == (8, 8) and len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                layouts.append((st, name, x, y, identity(blk.tobytes())))
    return name


for key, cnt in sorted(bind.items()):
    anim, v = key
    for a in sorted(cnt):
        lut = np.array([rgba(u16(a + 2 * k), k) for k in range(16)], np.uint8)
        for fid, (i0, n) in scripts[key]:
            if (anim, fid, i0, n, a) in done:
                continue
            done.add((anim, fid, i0, n, a))
            fr = u32(Bt + 4 * anim) + 12 * fid; first, count = u16(fr) & 0x3fff, u16(fr + 2)
            pieces = []
            for k in range(count):
                pa = u32(C + 4 * anim) + 6 * (first + k); a0, a1, a2 = u16(pa), u16(pa + 2), u16(pa + 4)
                w, h = SHAPE.get((a0 >> 14, a1 >> 14), (0, 0))
                if not w:
                    continue
                px, py = a1 & 0x1ff, a0 & 0xff
                px -= 512 if px >= 256 else 0; py -= 256 if py >= 128 else 0
                pieces.append((px, py, w, h, a1 & 0x1000, a1 & 0x2000, a2 & 0x3ff, a0 & 0x2000))
            if not pieces or any(p[7] for p in pieces):
                continue
            x0 = min(p[0] for p in pieces); y0 = min(p[1] for p in pieces)
            x1 = max(p[0] + 8 * p[2] for p in pieces); y1 = max(p[1] + 8 * p[3] for p in pieces)
            idx = np.zeros((y1 - y0, x1 - x0), np.int16); pend = []; bad = False; parts = []
            for px, py, w, h, hf, vf, tt, _ in pieces:
                blk = np.zeros((8 * h, 8 * w), np.int16); raws = {}
                for k in range(w * h):
                    t = tt + k
                    if t >= n:
                        bad = True; break
                    tb = bytes(rom[T - B + 32 * (i0 + t):T - B + 32 * (i0 + t) + 32]); pend.append(tb)
                    cx, cy = k % w, k // w
                    raws[(8 * (w - 1 - cx if hf else cx), 8 * (h - 1 - cy if vf else cy))] = tb
                    dd = np.frombuffer(tb, np.uint8)
                    blk[(k // w) * 8:(k // w) * 8 + 8, (k % w) * 8:(k % w) * 8 + 8] = np.stack([dd & 15, dd >> 4], -1).reshape(8, 8)
                if bad:
                    break
                if hf: blk = blk[:, ::-1]
                if vf: blk = blk[::-1, :]
                parts.append((px - x0, py - y0, blk, raws))
                sub = idx[py - y0:py - y0 + 8 * h, px - x0:px - x0 + 8 * w]
                idx[py - y0:py - y0 + 8 * h, px - x0:px - x0 + 8 * w] = np.where(sub > 0, sub, blk)
            if bad:
                continue
            def rgba_of(b):
                o = lut[np.clip(b, 0, 15)]; o[b <= 0] = 0
                return o
            img = rgba_of(idx)
            cells, occluded, lt = piece_cells(img, parts, rgba_of); laid.update(lt)
            name = save(img, cells); drawn.update(pend)
            what = ('anim %d script %08x frame %d' % (anim, v, fid), '%08x+%d' % (T + 32 * i0, 32 * n),
                    '%08x:16@0 (bound by %d sweep pieces; first %s)' % (a, cnt[a], evidence[(key, a)]))
            index.append(('sweep-sprite',) + what + ('sweep-sprites/' + name,))
            for nn in occluded:                          # a piece another piece draws over: also alone (Vellum gba #980)
                pimg, pc, lt = piece_image(parts[nn][2], parts[nn][3], rgba_of); laid.update(lt)
                index.append(('piece',) + what + ('pieces/' + save(pimg, pc, 'pieces'),))
for st in ('sweep-sprites', 'pieces'):
    os.makedirs(os.path.join(OUT, st), exist_ok=True)
    with open(os.path.join(OUT, st, 'LAYOUT.tsv'), 'w') as f:
        f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
        for s_, nm, x, y, k in layouts:
            if s_ == st:
                f.write('%s\t%d\t%d\t%016x\n' % (nm, x, y, k))
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as f:
    for t in sorted(drawn):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'laid_tiles.txt'), 'w') as f:
    for t in sorted(laid):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\titem\ttiles\tpalette (bound)\tfile\n')
    for r in index:
        f.write('\t'.join(r) + '\n')
with open(os.path.join(OUT, 'bindings.tsv'), 'w') as f:
    f.write('# anim\tscript\tpalette row\tpieces\tfirst evidence\n')
    for key, cnt in sorted(bind.items()):
        for a in sorted(cnt):
            dup = len(rows[bytes(rom[a + 2 - B:a + 32 - B])])
            f.write('%d\t%08x\t%08x\t%d\t%s%s\n' % (key[0], key[1], a, cnt[a], evidence[(key, a)],
                                                   '' if dup == 1 else ' (%d identical rows in the pool)' % dup))
print('snapshots', nsnap, 'paletteless scripts', len(scripts), 'bound scripts', len(bind), 'bindings', sum(len(c) for c in bind.values()),
      'frames drawn', len(index), 'images', len({r[-1] for r in index}), 'tiles drawn', len(drawn))

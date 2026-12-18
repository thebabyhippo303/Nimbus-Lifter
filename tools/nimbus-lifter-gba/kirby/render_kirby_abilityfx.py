#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: draw the effects whose palette is the current ability's (palId = kirby->base.unk56 + 4), under every ability palette (Marrow/OPUSB).

  render_kirby_abilityfx.py ROM OUTDIR

sub_0806EFF8 (katam src/kirby.c:23662-23692) runs the current ability's animation into OBJ bank (unk56 + 4) & 0xF: gUnk_08D60FDC[ability]
[0].animId (Cook and Magic: [0x34]), variant 0, then for Hammer / Fighter / Parasol / Cupid / Master their own animation into the same bank
(gUnk_083502C0[0], 0x1FA, gUnk_08350474[0], 0x219, 0x234). The palette that script's -2 command loads (insertOffset included) is what the
effects created with palId = unk56 + 4 draw with: anim 0x166 (code_0806F780.c:13172-13175, 13252) and anim 0x205 (:14002-14005). These
effects belong to generic Kirby states (callers kirby.c:15945, 16075, 19954), so each ability's palette is a state the game shows; one image
per (frame, ability palette), labelled with the ability. Frames are drawn as render_bound.py draws scripted frames (pieces by attr2 bank).
Output form as render_bound.py: OUTDIR/ability-fx/<sha1-16>.png + LAYOUT.tsv, index.tsv, drawn_tiles.txt.
"""
import hashlib, os, struct, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oam_layout import piece_cells, piece_image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]
u8 = lambda a: rom[a - B]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
s32 = lambda a: struct.unpack_from('<i', rom, a - B)[0]
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
SHAPE = {(0, 0): (1, 1), (0, 1): (2, 2), (0, 2): (4, 4), (0, 3): (8, 8), (1, 0): (2, 1), (1, 1): (4, 1), (1, 2): (4, 2), (1, 3): (8, 4),
         (2, 0): (1, 2), (2, 1): (1, 4), (2, 2): (2, 4), (2, 3): (4, 8)}
HDR = 0x083b909c; A, Bt, C, P, T, S = (u32(HDR + 4 * i) for i in range(6))
LEN = {-1: 3, -2: 3, -5: 2, -6: 3, -7: 2, -8: 3, -10: 4, -11: 2, -12: 2}
NAMES = ('normal', 'fire', 'ice', 'burning', 'wheel', 'parasol', 'cutter', 'beam', 'stone', 'bomb', 'throw', 'sleep', 'cook', 'laser', 'ufo',
         'spark', 'tornado', 'hammer', 'sword', 'cupid', 'fighter', 'magic', 'smash', 'mini', 'crash', 'missile', 'master')
OVERRIDE = {17: u16(0x083502C0), 20: 0x1FA, 5: u16(0x08350474), 19: 0x219, 26: 0x234}     # kirby.c:23674-23689


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


def script(anim, variant):
    return u32(u32(A + 4 * anim) + 4 * variant)


def replay(v):
    """[(op, args)] of a script up to its loop/end"""
    out = []; c = v
    for _ in range(4096):
        op = s32(c)
        if op >= 0:
            out.append(('frame', u32(c + 4))); c += 8; continue
        if op in (-3, -4, -9) or op not in LEN:
            break
        if op == -1:
            out.append(('load', (s32(c + 4), u32(c + 8) & (0x7ff if s32(c + 4) >= 0 else 0x3ff))))
        elif op == -2:
            out.append(('pal', (u32(c + 4), u16(c + 8), u8(c + 10))))
        c += 4 * LEN[op]
    return out


def ability_palette(a):
    """bank-relative colour index -> RGBA that sub_0806EFF8 leaves in bank unk56+4 for ability a, or None"""
    pal = {}
    t = u32(0x08D60FDC + 4 * a)
    anims = []
    if t:
        anims.append(u16(t + 4 * (0x34 if a in (12, 21) else 0)))
    if a in OVERRIDE:
        anims.append(OVERRIDE[a])
    for anim in anims:                                   # variant 0; a later load overwrites the same bank
        for op, arg in replay(script(anim, 0)):
            if op == 'pal':
                pi, n, off = arg
                for k in range(n):
                    if off + k < 256:
                        pal[off + k] = rgba(u16(P + 32 * pi + 2 * k), (off + k) % 16)
                break
    return pal or None


layouts = []; index = []; drawn = set(); done = set(); laid = set()   # laid: tiles some emitted LAYOUT row keys (Vellum gba #980)
def save(img, cells, st='ability-fx'):
    """save img once with LAYOUT rows at cells: an OAM frame's piece cells that show the piece's own tile (oam_layout.py), each a full
    8x8 block inside the image (agb_assets.cpp:171)"""
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, st); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        for x, y in cells:
            blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
            if blk.shape[:2] == (8, 8) and len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                layouts.append((st, name, x, y, identity(blk.tobytes())))
    return name


pals = {a: ability_palette(a) for a in range(27)}
for anim, variants in ((0x166, range(4)), (0x205, range(1))):
    for var in variants:
        ops = replay(script(anim, var))
        if any(op == 'pal' for op, _ in ops):
            continue                                     # a script that loads its own palette is drawn by render_bound.py
        load = None
        for op, arg in ops:
            if op == 'load':
                load = arg
            elif op == 'frame' and load and load[0] >= 0:
                fid = arg
                fr = u32(Bt + 4 * anim) + 12 * fid; first, cnt = u16(fr) & 0x3fff, u16(fr + 2)
                pieces = []
                for k in range(cnt):
                    pa = u32(C + 4 * anim) + 6 * (first + k); a0, a1, a2 = u16(pa), u16(pa + 2), u16(pa + 4)
                    w, h = SHAPE.get((a0 >> 14, a1 >> 14), (0, 0))
                    if not w or a0 & 0x2000:
                        continue
                    px, py = a1 & 0x1ff, a0 & 0xff
                    px -= 512 if px >= 256 else 0; py -= 256 if py >= 128 else 0
                    pieces.append((px, py, w, h, a1 & 0x1000, a1 & 0x2000, a2 & 0x3ff, a2 >> 12))
                if not pieces:
                    continue
                x0 = min(p[0] for p in pieces); y0 = min(p[1] for p in pieces)
                x1 = max(p[0] + 8 * p[2] for p in pieces); y1 = max(p[1] + 8 * p[3] for p in pieces)
                idx = np.zeros((y1 - y0, x1 - x0), np.int16); pend = []; bad = False; parts = []
                for px, py, w, h, hf, vf, t0, pb in pieces:
                    blk = np.zeros((8 * h, 8 * w), np.int16); raws = {}
                    for k in range(w * h):
                        t = t0 + k
                        if t >= load[1]:
                            bad = True; break
                        tb = bytes(rom[T - B + 32 * (load[0] + t):T - B + 32 * (load[0] + t) + 32]); pend.append(tb)
                        cx, cy = k % w, k // w
                        raws[(8 * (w - 1 - cx if hf else cx), 8 * (h - 1 - cy if vf else cy))] = tb
                        d = np.frombuffer(tb, np.uint8)
                        blk[(k // w) * 8:(k // w) * 8 + 8, (k % w) * 8:(k % w) * 8 + 8] = np.stack([d & 15, d >> 4], -1).reshape(8, 8)
                    if bad:
                        break
                    if hf: blk = blk[:, ::-1]
                    if vf: blk = blk[::-1, :]
                    blk = np.where(blk > 0, blk + 16 * pb, 0); parts.append((px - x0, py - y0, blk, raws))
                    sub = idx[py - y0:py - y0 + 8 * h, px - x0:px - x0 + 8 * w]
                    idx[py - y0:py - y0 + 8 * h, px - x0:px - x0 + 8 * w] = np.where(sub > 0, sub, blk)
                if bad:
                    continue
                used = set(np.unique(idx).tolist()) - {0}
                for a, pal in pals.items():
                    if not pal or any(u not in pal for u in used):
                        continue
                    key = (anim, var, fid, tuple(sorted((u, pal[u]) for u in used)))
                    if key in done:
                        continue
                    done.add(key)
                    lut = np.zeros((256, 4), np.uint8)
                    for k, v in pal.items():
                        lut[k] = v
                    def rgba_of(b):
                        o = lut[np.clip(b, 0, 255)]; o[(b <= 0) | (b % 16 == 0)] = 0
                        return o
                    img = rgba_of(idx)
                    cells, occluded, lt = piece_cells(img, parts, rgba_of); laid.update(lt)
                    name = save(img, cells); drawn.update(pend)
                    what = ('anim %d variant %d frame %d, ability %s' % (anim, var, fid, NAMES[a]), '%08x+%d' % (T + 32 * load[0], 32 * load[1]),
                            'bank unk56+4 after sub_0806EFF8 (%s)' % NAMES[a])
                    index.append(('ability-fx',) + what + ('ability-fx/' + name,))
                    for n in occluded:                   # a piece another piece draws over: also alone (Vellum gba #980)
                        pimg, pc, lt = piece_image(parts[n][2], parts[n][3], rgba_of); laid.update(lt)
                        index.append(('piece',) + what + ('pieces/' + save(pimg, pc, 'pieces'),))
for st in ('ability-fx', 'pieces'):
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
    f.write('# kind\titem\ttiles\tpalette\tfile\n')
    for r in index:
        f.write('\t'.join(r) + '\n')
print('ability palettes', sum(1 for p in pals.values() if p), 'frames drawn', len(index), 'images', len({r[-1] for r in index}),
      'tiles drawn', len(drawn))

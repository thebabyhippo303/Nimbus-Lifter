#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01: the ending's fountain sprites, streamed frame by frame from the LZ77 sheet 085E0090 (Marrow/OPUSB).

  render_a7k_fountain.py ROM OUTDIR

The sheet is LZ77UnCompWram'd to 0x02020000 (ending_star_rod_return.c:90, cutscene_main.c:98-99) with its palette 085E0070 in OBJ bank
13 (ending_star_rod_return.c:89 &gObjPaletteBank8[80]; cutscene tasks gObjPaletteBank13). FountainSpriteDraw
(cutscene_fountain_sprite_draw.c:31-133) runs on tasks with tileWord 0xD350: base = ((tileWord - 16) & 0xFFF) << 5, and per frame copies
sheet tiles with RequestCopy mode 4 (0x200-byte rows to dst + 0x200, stride 0x400, main_copy_queue.c) by the frame's s16 tile offset o:
  gFountainJetFrames  o = gUnk_08732190[frame]: [o, o+16) -> base+0x000, [o+16, o+30) -> base+0x400; sprites gUnk_087321C0[frame] at x-64
                      and x+64, gUnk_087321EC[frame] at x-96 and x+96 (y-7)
  gUnk_0875546C       o = gUnk_087321A6[frame]: [o+14, o+16) -> base+0x5C0, [o+16, o+32) -> base+0x800, [o+32, o+34) -> base+0xC00;
                      sprite gUnk_085E24D8
  gUnk_08755484       o = gUnk_087321B2[frame]: [o+2, o+16) -> base+0xC40, [o+16, o+32) -> base+0x1000, [o+32, o+48) -> base+0x1400;
                      sprite gUnk_085E26E8
Frames: the jet 0-10, the other two 0-5, the frames their tasks set (ending_star_rod_return.c:925-1080,
cutscene_fountain_power_orb_star_rod.c:480-660; gUnk_087321B2 holds a 7th offset no task uses). Every sprite queued with attributes 0x800 | tileWord (tile + 0x350, bank + 13 by BuildOam's relative add, main_build_oam.c:84-95). One
image per (animation, frame), the frame's sprites composed at their screen offsets. A piece is drawn only when every tile it reads was
copied in that frame (else skipped.tsv). Output form as render_a7k.py: OUTDIR/fountain/<sha1-16>.png + LAYOUT.tsv, index.tsv,
skipped.tsv, drawn_tiles.txt.
"""
import hashlib, os, struct, sys
import numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oam_layout import piece_cells, piece_image, raws_of

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
s16 = lambda a: struct.unpack_from('<h', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
SHAPE = {(0, 0): (1, 1), (0, 1): (2, 2), (0, 2): (4, 4), (0, 3): (8, 8), (1, 0): (2, 1), (1, 1): (4, 1), (1, 2): (4, 2), (1, 3): (8, 4),
         (2, 0): (1, 2), (2, 1): (1, 4), (2, 2): (2, 4), (2, 3): (4, 8)}
SHEET, PAL, TW = 0x085E0090, 0x085E0070, 0xD350


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


def lz77(at):
    at -= B; n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; o = bytearray(); ip = at + 4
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


def oam_entries(a):
    out = []
    for _ in range(128):
        a0, a1, a2 = u16(a), u16(a + 2), u16(a + 6)
        out.append((a0, a1, a2)); a += 8
        if a0 & 0x1000:
            return out
    return None


def emit(st, img, cells):
    """save img once (content-hash name) with LAYOUT rows at cells (each a full 8x8 block inside the image)"""
    im = Image.fromarray(img, 'RGBA')
    fn = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, st); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, fn)):
        im.save(os.path.join(d, fn))
        for x, y in cells:
            b8 = img[y:y + 8, x:x + 8].copy(); b8[b8[..., 3] == 0] = 0
            if b8.shape[:2] == (8, 8) and len({tuple(q) for q in b8.reshape(-1, 4)}) >= 2:
                layouts.append((st, fn, x, y, identity(b8.tobytes())))
    return fn


sheet = lz77(SHEET); base = ((TW - 16) & 0xFFF) << 5
pal = {16 * 13 + k: rgba(u16(PAL + 2 * k), k) for k in range(16)}
ANIMS = (('gFountainJetFrames', 0x08732190, 11, ((0, 0x000, 16), (16, 0x400, 14)),
          lambda f: [(u32(0x087321C0 + 4 * f), -64, 0), (u32(0x087321C0 + 4 * f), 64, 0), (u32(0x087321EC + 4 * f), -96, -7),
                     (u32(0x087321EC + 4 * f), 96, -7)]),
         ('gUnk_0875546C', 0x087321A6, 6, ((14, 0x5C0, 2), (16, 0x800, 16), (32, 0xC00, 2)), lambda f: [(0x085E24D8, 0, 0)]),
         ('gUnk_08755484', 0x087321B2, 6, ((2, 0xC40, 14), (16, 0x1000, 16), (32, 0x1400, 16)), lambda f: [(0x085E26E8, 0, 0)]))
layouts = []; index = []; skipped = []; drawn = set(); done = set(); laid = set()   # laid: tiles an emitted LAYOUT row keys
for name, otab, nframes, copies, sprites in ANIMS:
    for f in range(nframes):
        o = s16(otab + 2 * f)
        vram = bytearray(0x8000); ok = bytearray(1024); src_of = {}
        for add, off, ntiles in copies:                  # mode 4: the 0x200-byte rows go to dst + 0x200 (right half of the row)
            for k in range(ntiles):
                st = o + add + k; vt = (base + off + 0x200) // 32 + k
                if 0 <= st < len(sheet) // 32 and vt < 1024:
                    vram[32 * vt:32 * vt + 32] = sheet[32 * st:32 * st + 32]; ok[vt] = 1; src_of[vt] = st
        pieces = []; bad = ''
        for tmpl, sx, sy in sprites(f):
            ents = oam_entries(tmpl)
            if not ents:
                bad = 'template %08x does not end' % tmpl; break
            for a0, a1, a2 in ents:
                w, h = SHAPE.get((a0 >> 14, a1 >> 14), (0, 0))
                if not w or a0 & 0x2000 or a0 & 0x100 or (a0 & 0x300) == 0x200:
                    continue
                v = a2
                if ((v + (TW & 0xF000)) & 0xF000) >= (TW & 0xF000):          # 0x800 | tileWord: relative bank add
                    v = (v + (TW & 0xF000)) & 0xFFFF
                v = (v + (TW & 0x7FF)) & 0xFFFF
                x, y = a1 & 0x1FF, a0 & 0xFF
                x -= 512 if x >= 256 else 0; y -= 256 if y >= 128 else 0
                pieces.append((x + sx, y + sy, w, h, a1 & 0x1000, a1 & 0x2000, v & 0x3FF, v >> 12))
        if bad or not pieces:
            skipped.append((name, '%d' % f, bad or 'no drawable pieces')); continue
        key = (name, tuple(pieces), bytes(vram))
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
                        bad = 'piece names OBJ tile %d this frame never copies' % t; break
                    pend.append(bytes(vram[32 * t:32 * t + 32])); tg[cy][cx] = bytes(vram[32 * t:32 * t + 32]); d = np.frombuffer(bytes(vram[32 * t:32 * t + 32]), np.uint8)
                    blk[8 * cy:8 * cy + 8, 8 * cx:8 * cx + 8] = np.stack([d & 15, d >> 4], -1).reshape(8, 8)
                if bad:
                    break
            if bad:
                break
            if hf: blk = blk[:, ::-1]
            if vf: blk = blk[::-1, :]
            blkc = np.where(blk > 0, blk + 16 * bank, 0); parts.append((px - x0, py - y0, blkc, raws_of(tg, w, h, hf, vf)))
            sub = idx[py - y0:py - y0 + 8 * h, px - x0:px - x0 + 8 * w]
            idx[py - y0:py - y0 + 8 * h, px - x0:px - x0 + 8 * w] = np.where(sub > 0, sub, blkc)   # earlier sprite/piece on top
        if bad:
            skipped.append((name, '%d' % f, bad)); continue
        used = {u for u in np.unique(idx).tolist() if u % 16}
        if any(u not in pal for u in used):
            skipped.append((name, '%d' % f, 'uses colours outside bank 13: %s' % sorted(u for u in used if u not in pal)[:8])); continue
        lut = np.zeros((256, 4), np.uint8)
        for k, v in pal.items():
            lut[k] = v
        def rgba_of(b):
            o_ = lut[np.clip(b, 0, 255)]; o_[(b <= 0) | (b % 16 == 0)] = 0
            return o_
        img = rgba_of(idx)
        cells, occluded, lt = piece_cells(img, parts, rgba_of); laid.update(lt)   # LAYOUT at the true piece cells (Vellum gba #980)
        fn = emit('fountain', img, cells)
        drawn.update(pend)
        what = ('%s frame %d (sheet offset %d)' % (name, f, o), '%08x' % SHEET, '%08x -> bank 13' % PAL)
        index.append(('fountain',) + what + ('fountain/' + fn,))
        for n in occluded:                                           # a piece another sprite draws over: also alone
            pimg, pc, lt = piece_image(parts[n][2], parts[n][3], rgba_of); laid.update(lt)
            index.append(('fountain-piece',) + what + ('pieces/' + emit('pieces', pimg, pc),))
for st in ('fountain', 'pieces'):
    os.makedirs(os.path.join(OUT, st), exist_ok=True)
    with open(os.path.join(OUT, st, 'LAYOUT.tsv'), 'w') as fo:
        fo.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
        for s_, nm, x, y, k in layouts:
            if s_ == st:
                fo.write('%s\t%d\t%d\t%016x\n' % (nm, x, y, k))
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as fo:
    for t in sorted(drawn):
        fo.write(t.hex() + '\n')
with open(os.path.join(OUT, 'laid_tiles.txt'), 'w') as fo:      # tiles some emitted LAYOUT row keys (Vellum gba #980)
    for t in sorted(laid):
        fo.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as fo:
    fo.write('# kind\titem\ttiles\tpalette\tfile\n')
    for r in index:
        fo.write('\t'.join(r) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as fo:
    fo.write('# anim\tframe\treason\n')
    for r in skipped:
        fo.write('\t'.join(r) + '\n')
print('frames drawn', len(index), 'skipped', len(skipped), 'tiles drawn', len(drawn), skipped[:4])

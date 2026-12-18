#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: render the three sub-games' background screens from the ROM (Marrow/OPUSB). Same output form as render_bound.py.

  render_subgames.py ROM OUTDIR

Each sub-game's BG setup is one load function in katam src/subgames.c: the 256-colour BG palette at colour 0, the main tileset at char
block 0, then the language's tileset over part of it (the cart's gLanguage picks one; all six are drawn so the whole ROM is covered);
every map of the sub-game is a 32-wide text screen over that VRAM (CpuCopy32 / RLUnCompVram to screen blocks 0x0600E000-0x0600F800).
  Wave Ride      palette 083729E0, main 08372BE0, language set at +0x0000 (subgames.c:6870-6893); maps 08376854 08376054 08375B54
                 (:7044-7046) and the 12 bg0 tilemaps 08377254.. (INCBIN :5830-6237)
  Crackity Hack  palette 0836515C (gCrackityHackBgPalette, the bytes of the :2050 initializer), main 08365380, language set at +0x2000
                 (:3183-3205); maps 0836EEC8.. colosseum/underground/cracking-through bg0/bg1 (:2103-2108, :3422, :3660, :3815)
  Speed Eaters   palette 0837F4C4, main 0837F6C4, language set at +0x4000 (:10149-10172); RL maps 0838454C 083849B8 08384F18
                 083850A4 0838518C (:10003-10008, :10846, :11223)
A map is drawn when every tile it names exists in that VRAM; index 0 of each bank is transparent.
"""
import collections, hashlib, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1
LANGS = ('japanese', 'english', 'german', 'french', 'spanish', 'italian')
GAMES = {
    'wave_ride': (0x083729E0, 0x08372BE0, 0x0000, {'japanese': 0x083744AC, 'italian': 0x08374890, 'french': 0x08374C50, 'spanish': 0x08375064,
                  'english': 0x08375400, 'german': 0x08375798},
                  [('raw', a, n) for a, n in ((0x08376854, 0xA00), (0x08376054, 0x800), (0x08375B54, 0x500))]
                  + [('raw', 0x08377254 + 0xA00 * k, 0xA00) for k in range(12)]),
    'crackity_hack': (0x0836515C, 0x08365380, 0x2000, {'japanese': 0x0836C654, 'italian': 0x0836CCDC, 'french': 0x0836D33C, 'spanish': 0x0836D9F0,
                      'english': 0x0836E034, 'german': 0x0836E66C},
                      [('raw', 0x0836EEC8 + 0x800 * k, 0x800) for k in range(6)]),
    'speed_eaters': (0x0837F4C4, 0x0837F6C4, 0x4000, {'japanese': 0x083828DC, 'italian': 0x08382DB8, 'french': 0x0838326C, 'spanish': 0x08383774,
                     'english': 0x08383C0C, 'german': 0x08384098},
                     [('rl', a, 0) for a in (0x0838454C, 0x083849B8, 0x08384F18, 0x083850A4, 0x0838518C)]),
}


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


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


def rl(at):
    at -= B; n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; o = bytearray(); ip = at + 4
    while len(o) < n:
        f = rom[ip]; ip += 1
        if f & 0x80:
            o += bytes([rom[ip]]) * ((f & 0x7f) + 3); ip += 1
        else:
            k = (f & 0x7f) + 1; o += rom[ip:ip + k]; ip += k
    return bytes(o[:n])


layouts = []; index = []; skipped = []; drawn = set()
def save(img):
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'subgames'); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        for y in range(0, img.shape[0], 8):
            for x in range(0, img.shape[1], 8):
                blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
                if len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(blk.tobytes())))
    return name


for game, (pal_a, main_a, lang_off, langs, maps) in GAMES.items():
    pal = []
    for i in range(256):
        c = u16(pal_a + 2 * i); r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
        pal.append(((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i % 16 == 0 else 255))
    lut = np.array(pal, np.uint8)
    main = lz77(main_a)
    for lang in LANGS:
        ls = lz77(langs[lang])
        vram = bytearray(max(len(main), lang_off + len(ls)))
        vram[:len(main)] = main; vram[lang_off:lang_off + len(ls)] = ls
        nt = len(vram) // 32
        for kind, ma, size in maps:
            md = rl(ma) if kind == 'rl' else rom[ma - B:ma - B + size]
            v = np.frombuffer(md[:len(md) // 2 * 2], '<u2'); h = len(v) // 32
            idx = np.zeros((8 * h, 256), np.int16); bad = ''; pend = []
            for ty in range(h):
                for tx in range(32):
                    e = int(v[32 * ty + tx]); tn, bank = e & 0x3ff, e >> 12
                    if tn >= nt:
                        bad = 'map reaches tile %d of %d'; break
                    pend.append(bytes(vram[32 * tn:32 * tn + 32]))
                    d = np.frombuffer(bytes(vram[32 * tn:32 * tn + 32]), np.uint8)
                    blk = np.stack([d & 15, d >> 4], -1).reshape(8, 8).astype(np.int16)
                    if e & 0x400: blk = blk[:, ::-1]
                    if e & 0x800: blk = blk[::-1, :]
                    idx[8 * ty:8 * ty + 8, 8 * tx:8 * tx + 8] = np.where(blk > 0, blk + 16 * bank, 0)
                if bad:
                    break
            if bad:
                skipped.append((game, lang, '%08x' % ma, bad % (tn, nt))); continue
            img = lut[idx]; img[idx % 16 == 0] = 0
            name = save(img); drawn.update(pend)
            index.append(('subgame', '%s %s map %08x' % (game, lang, ma), '%08x;%08x@%x' % (main_a, langs[lang], lang_off), '%08x:256@0' % pal_a,
                          'subgames/' + name))
os.makedirs(os.path.join(OUT, 'subgames'), exist_ok=True)
with open(os.path.join(OUT, 'subgames', 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for r in layouts:
        f.write('%s\t%d\t%d\t%016x\n' % r)
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as f:
    for t in sorted(drawn):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\titem\ttiles (main;language@offset)\tpalette\tfile\n')
    for r in index:
        f.write('\t'.join(r) + '\n')
with open(os.path.join(OUT, 'skipped.tsv'), 'w') as f:
    f.write('# game\tlanguage\tmap\treason\n')
    for r in skipped:
        f.write('\t'.join(r) + '\n')
print('maps drawn', len(index), 'images', len({r[-1] for r in index}), 'skipped', len(skipped))

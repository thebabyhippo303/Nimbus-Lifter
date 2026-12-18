#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01: render the raw (uncompressed) HUD graphics as tile sheets, the way Taiketsu rendered its unreached regions
(static-decode/render_unreached.py: 4bpp sheets in the palettes that can address them). Marrow/OPUSB. Same output form as render_bound.py.

  render_raw.py ROM KATAM_SRC/hud.c rawgfx_ranges.tsv OUTDIR

  HUD tile sets (hud.c copies into BG char block 1; the HUD layer uses bank 15, which LoadGameplayHudGraphics fills with
    sHudPalettes[color], color = the local Kirby's colour, hud.c:66-72/114): each set is drawn under EVERY one of the 18 palettes
    (ROM 0x0834BB20, located by the exact bytes of the hud.c:1364 initializer), so every state the game can show is covered.
  ability icons (sAbilityIconGraphics[lang][k], hud.c:1751; palette sAbilityIconPalettes[k], hud.c:1741, loaded by
    LoadBgPaletteAndPaletteEffectSource(.., paletteId * 16, 16) at hud.c:1071): each icon in its own palette.
Sheets are in ROM order, 5 tiles wide for ability icons (hud.c:752-766), 8 for name plates (hud.c:836), else 16; index 0 transparent; content-hash PNGs; LAYOUT.tsv with FNV RGBA keys; index.tsv.
"""
import collections, hashlib, os, re, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); src = open(sys.argv[2]).read(); OUT = sys.argv[4]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
HUDPAL = 0x0834BB20
OFF, PR, MASK = 0xCBF29CE484222325, 0x100000001B3, (1 << 64) - 1


def identity(data):
    h = OFF
    for b in data:
        h = ((h ^ b) * PR) & MASK
    return h or 1


def rgba(c, i):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 0 if i == 0 else 255)


def table(name):
    m = re.search(r'\b' + name + r'\s*(?:\[[^\]]*\]\s*)+=\s*\{(.*?)\};', src, re.S)
    return [int(x, 16) for x in re.findall(r'\bgUnk_(08[0-9A-F]{6})\b', m.group(1))]


layouts = []; index = []; drawn = set()
def sheet(addr, nbytes, pal16, item, palname, width=16):
    nt = nbytes // 32
    if not nt:
        return
    w = min(width, nt); h = (nt + w - 1) // w
    idx = np.zeros((8 * h, 8 * w), np.uint8)
    for t in range(nt):
        d = np.frombuffer(rom[addr - B + 32 * t:addr - B + 32 * t + 32], np.uint8)
        idx[8 * (t // w):8 * (t // w) + 8, 8 * (t % w):8 * (t % w) + 8] = np.stack([d & 15, d >> 4], -1).reshape(8, 8)
    drawn.update(bytes(rom[addr - B + 32 * t:addr - B + 32 * t + 32]) for t in range(nt))   # every tile of a sheet is drawn
    lut = np.array([rgba(c, i) for i, c in enumerate(pal16)], np.uint8)
    img = lut[idx]; img[idx == 0] = 0
    im = Image.fromarray(img, 'RGBA')
    name = hashlib.sha1(img.tobytes() + bytes(str(im.size), 'ascii')).hexdigest()[:16] + '.png'
    d = os.path.join(OUT, 'hud'); os.makedirs(d, exist_ok=True)
    if not os.path.exists(os.path.join(d, name)):
        im.save(os.path.join(d, name))
        for y in range(0, img.shape[0], 8):
            for x in range(0, img.shape[1], 8):
                blk = img[y:y + 8, x:x + 8].copy(); blk[blk[..., 3] == 0] = 0
                if len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
                    layouts.append((name, x, y, identity(blk.tobytes())))
    index.append(('hud', item, '%08x+%d' % (addr, nbytes), palname, 'hud/' + name))


hud_pals = [[u16(HUDPAL + 32 * c + 2 * i) for i in range(16)] for c in range(18)]
icons = table('sAbilityIconGraphics'); icon_pals = table('sAbilityIconPalettes')
icon_pal_of = {}
for lang in range(len(icons) // 32):
    for k in range(32):
        icon_pal_of[icons[32 * lang + k]] = icon_pals[k]
n = collections.Counter()
for line in open(sys.argv[3]):
    if line.startswith('#'):
        continue
    f = line.rstrip('\n').split('\t'); a, size, cls, sym, ev = int(f[0], 16), int(f[1]), f[2], f[3], f[4]
    if cls != 'gfx-raw-tiles' or not ev.startswith('hud.c'):
        continue
    if a in icon_pal_of:
        p = icon_pal_of[a]
        # the HUD draws an icon 5 tiles wide, one row of 5 per line (hud.c:752-766)
        sheet(a, size, [u16(p + 2 * i) for i in range(16)], '%s (ability icon)' % sym, '%08x:16 (sAbilityIconPalettes, hud.c:1071)' % p, 5); n['icon'] += 1
    else:
        width = 8 if ev.startswith('hud.c:836') else 16          # enemy/area name plates are 8-tile strips (hud.c:836)
        for c in range(18):
            sheet(a, size, hud_pals[c], '%s (%s)' % (sym, ev), '%08x:16 (sHudPalettes[%d], player colour, hud.c:71)' % (HUDPAL + 32 * c, c), width)
        n['hud set x18'] += 1
os.makedirs(os.path.join(OUT, 'hud'), exist_ok=True)
with open(os.path.join(OUT, 'hud', 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for r in layouts:
        f.write('%s\t%d\t%d\t%016x\n' % r)
with open(os.path.join(OUT, 'drawn_tiles.txt'), 'w') as f:
    for t in sorted(drawn):
        f.write(t.hex() + '\n')
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\titem\ttiles (ROM+bytes)\tpalette\tfile\n')
    for r in index:
        f.write('\t'.join(r) + '\n')
print(dict(n), 'images', len({r[-1] for r in index}), 'rows', len(index))

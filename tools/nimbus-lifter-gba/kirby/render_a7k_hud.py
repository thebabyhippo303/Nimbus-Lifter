#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01: the gameplay HUD tiles and the level-name banners, from the ROM (Marrow/OPUSB, Vellum gba #1366, Tally #1338).

  render_a7k_hud.py ROM OUTDIR

Both are visible in every gameplay frame of the hubs and stages; the live 4-player state (quick-versus stage-4p.sgs, Orange Ocean hub)
showed them undrawn by the earlier sets (BG0 rows 18-19 bank 1 and rows 0-1 bank 10). HUD tiles 32-62 are left out: gameplay always
clears or overwrites them with the ability picture (src/mode_gfx_loaders.c:130-138).
  hud      TransferNode 08730A70 (knidl data/game_rodata.s:177-182): mode 2 colours 085A56D4 -> 03001290 = gBgPalette + 0x20 (BG bank 1,
           tools/split_config.json:5712), then 0x1000 bytes of tiles 085A56F4 -> 06000000 (BG char block 0, tiles 0-127). HudDrawTiles
           (src/hud_draw.c) places these tiles with bank 1 in rows 18-19. Drawn as one sheet: tile k at (k % 16, k // 16), bank 1.
  banner   HudLoadLevelName(a0) (src/mode_gfx_loaders.c:123-128): colours gHudLoadLevelNamePalette + 32 a0 (085A4904) -> BG bank 10,
           LZ77 gUnk_085A49E8 -> 02020000, then 0x800 bytes from + 0x800 a0 -> 06007800 (tiles 960-1023); HudDrawLevelName
           (src/hud_draw.c:40-44) draws gHudDrawLevelNameMap (085A5654, 64 entries) from (0, 0), 32 per row. One 256x16 picture per level
           a0 = 0..6 (the palette table holds 7).
Output (Kirby form): OUTDIR/hud/<sha1-16>.png + LAYOUT.tsv (FNV-1a 64 over each 8x8 RGBA block, transparent zeroed, blocks of fewer than
two colours skipped), index.tsv, drawn_tiles.txt / laid_tiles.txt (the 32-byte tiles drawn / keyed). Pictures are game data: OUTDIR
outside the tree.
"""
import hashlib, os, struct, sys
import numpy as np
from PIL import Image

B = 0x08000000
rom = open(sys.argv[1], 'rb').read(); OUT = sys.argv[2]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]


def rgba(c):
    r, g, b = c & 31, (c >> 5) & 31, (c >> 10) & 31
    return ((r << 3) | (r >> 2), (g << 3) | (g >> 2), (b << 3) | (b >> 2), 255)


def lz77(at):
    assert rom[at - B] == 0x10, 'not LZ77 at %08x' % at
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


def fnv(b):
    h = 0xCBF29CE484222325
    for x in b:
        h = ((h ^ x) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h or 1


drawn, laid, index, layout = set(), set(), [], []
os.makedirs(os.path.join(OUT, 'hud'), exist_ok=True)


def emit(what, src, cells_w, cells_h, cell):
    """cell(x, y) -> (32 tile bytes, 16 colours, hflip, vflip) or None; one picture, LAYOUT at every keyable cell"""
    img = np.zeros((8 * cells_h, 8 * cells_w, 4), np.uint8); used = []
    for y in range(cells_h):
        for x in range(cells_w):
            c = cell(x, y)
            if c is None:
                continue
            t, pal, hf, vf = c
            px = np.array([(t[i // 2] >> ((i & 1) * 4)) & 15 for i in range(64)]).reshape(8, 8)
            if hf: px = px[:, ::-1]
            if vf: px = px[::-1, :]
            blk = np.zeros((8, 8, 4), np.uint8)
            for i in range(1, 16):
                blk[px == i] = rgba(pal[i])
            img[8 * y:8 * y + 8, 8 * x:8 * x + 8] = blk; used.append((x, y, bytes(t)))
            drawn.add(bytes(t))
    name = hashlib.sha1(img.tobytes() + bytes(str((img.shape[1], img.shape[0])), 'ascii')).hexdigest()[:16] + '.png'
    Image.fromarray(img, 'RGBA').save(os.path.join(OUT, 'hud', name))
    for x, y, t in used:
        blk = img[8 * y:8 * y + 8, 8 * x:8 * x + 8].copy(); blk[blk[..., 3] == 0] = 0
        if len({tuple(q) for q in blk.reshape(-1, 4)}) >= 2:
            layout.append((name, 8 * x, 8 * y, fnv(blk.tobytes()))); laid.add(t)
    index.append(('hud', what, src, 'hud/' + name))


# the HUD node: check its two entries are what the header says
assert (u32(0x08730A70), u32(0x08730A74), u32(0x08730A78)) == (0x2002, 0x085A56D4, 0x03001290)
assert (u32(0x08730A7C), u32(0x08730A80), u32(0x08730A84)) == (0x100001, 0x085A56F4, 0x06000000)
hud_pal = [u16(0x085A56D4 + 2 * i) for i in range(16)]
hud_tiles = rom[0x085A56F4 - B:0x085A56F4 - B + 0x1000]
# tiles 32-62 (06000400, 0x3E0 bytes) are always cleared or replaced by the ability picture in gameplay (HudClearAbilityPicture /
# HudLoadAbilityPicture, src/mode_gfx_loaders.c:130-138): the node's own bytes there are overwritten (Vellum #1122) and not drawn.
HIDDEN = range(32, 63)
emit('HUD tiles 0-31, 63-127 (TransferNode 08730A70), BG bank 1', '085A56F4 / 085A56D4', 16, 8,
     lambda x, y: (hud_tiles[32 * (16 * y + x):32 * (16 * y + x) + 32], hud_pal, 0, 0)
     if 16 * y + x not in HIDDEN and any(hud_tiles[32 * (16 * y + x):32 * (16 * y + x) + 32]) else None)
names = lz77(0x085A49E8)
mp = [u16(0x085A5654 + 2 * i) for i in range(64)]
for a0 in range(7):
    pal = [u16(0x085A4904 + 32 * a0 + 2 * i) for i in range(16)]
    vram = bytearray(0x10000); vram[0x7800:0x8000] = names[0x800 * a0:0x800 * a0 + 0x800]
    def cell(x, y, vram=vram, pal=pal):
        e = mp[32 * y + x]; t = e & 1023
        assert e >> 12 == 10
        tb = vram[32 * t:32 * t + 32]
        return (tb, pal, (e >> 10) & 1, (e >> 11) & 1) if any(tb) else None
    emit('level name banner, level %d (HudLoadLevelName, BG bank 10)' % a0, '085A49E8+0x%x / 085A4904+%d' % (0x800 * a0, 32 * a0), 32, 2, cell)
with open(os.path.join(OUT, 'hud', 'LAYOUT.tsv'), 'w') as f:
    f.write('# name\tx\ty\ttile_key (FNV RGBA, transparent zeroed)\n')
    for r in layout:
        f.write('%s\t%d\t%d\t%016x\n' % r)
with open(os.path.join(OUT, 'index.tsv'), 'w') as f:
    f.write('# kind\titem\tsource\tfile\n')
    for r in index:
        f.write('\t'.join(r) + '\n')
for fn, s in (('drawn_tiles.txt', drawn), ('laid_tiles.txt', laid)):
    with open(os.path.join(OUT, fn), 'w') as f:
        for t in sorted(s):
            f.write(t.hex() + '\n')
print('%d pictures, %d LAYOUT rows, %d tiles drawn' % (len(index), len(layout), len(drawn)), file=sys.stderr)

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01: the pause screens as render_a7k_screens.py states, from their loader (Marrow/OPUSB).

  a7k_pause_spec.py ROM SPEC.tsv

PauseScreenLoadGraphics(a0, a1) (knidl src/mode_gfx_loaders.c:158-197) after LoadBgLayout(5) (src/mode_pause_boss_endurance.c:49), then
gPauseChoicePalettes[0] (22 bytes -> gBgPaletteBank9, :68; compressed_graphics.s:1703, ROM 0857121C):
  default (a0 = ability 0..26): gUnk_0857111C 0x100 B -> bank 8; LZ77 0857172C -> BG+0xE800; a1 ? (08571838, 08571BE0) : (08571D74,
    08572164) -> BG+0xF000 / +0xF800; Huffman+LZ77 gUnk_08731BA0[a0][0] -> BG+0x8000, 08571248 -> +0x9600, gUnk_08731BA0[a0][1] ->
    +0xB400; gAbilityPictures[a0][0] 32 B -> bank 10; gAbilityPictures[a0][1] 0x3E0 B -> BG+0xA800 (game_rodata.s:933 at 08731A90,
    :1002 gUnk_08731BA0)
  27 (no lives left): 0857111C 0x100 B -> bank 8; LZ77 08570F1C -> BG+0xF800; Huffman+LZ77 08570B28 -> BG+0x8000
  28 (Meta Knightmare): 0856F2A8 96 B -> bank 8; Huffman+LZ77 0856F308 -> BG+0x8800, 085707D4 -> BG+0x8000; a1 ? (0857014C, 085708A8)
    : (085704CC, 085709EC) -> BG+0xF000 / +0xF800
"""
import struct, sys
B = 0x08000000
rom = open(sys.argv[1], 'rb').read()
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
rows = []; CITE = 'mode_gfx_loaders.c:158-197; mode_pause_boss_endurance.c:49,68'


def state(name, loads):
    for k, (load, arg) in enumerate([('layout', '5')] + loads + [('palette', '0857121c:90:b')], 1):
        rows.append(('pause', name, str(k), load, arg, '', '', CITE))


for a0 in range(27):
    pic_pal, pic_tiles = u32(0x08731A90 + 8 * a0), u32(0x08731A90 + 8 * a0 + 4)
    h0, h1 = u32(0x08731BA0 + 8 * a0), u32(0x08731BA0 + 8 * a0 + 4)
    for a1, (m0, m1) in ((0, (0x08571D74, 0x08572164)), (1, (0x08571838, 0x08571BE0))):
        state('ability %d flag %d' % (a0, a1), [
            ('palette', '0857111c:80:80'), ('lz77', '0857172c:600e800'), ('lz77', '%08x:600f000' % m0), ('lz77', '%08x:600f800' % m1),
            ('huff', '%08x:6008000' % h0), ('huff', '08571248:6009600'), ('huff', '%08x:600b400' % h1),
            ('palette', '%08x:a0:10' % pic_pal), ('copy', '%08x:600a800:3e0' % pic_tiles)])
state('no lives left (27)', [('palette', '0857111c:80:80'), ('lz77', '08570f1c:600f800'), ('huff', '08570b28:6008000')])
for a1, (m0, m1) in ((0, (0x085704CC, 0x085709EC)), (1, (0x0857014C, 0x085708A8))):
    state('Meta Knightmare (28) flag %d' % a1, [('palette', '0856f2a8:80:30'), ('huff', '0856f308:6008800'), ('huff', '085707d4:6008000'),
                                                ('lz77', '%08x:600f000' % m0), ('lz77', '%08x:600f800' % m1)])
with open(sys.argv[2], 'w') as f:
    f.write('screen\tstate\tstep\tload\targ\tvalues\tdest\tfile_line\n')
    for r in rows:
        f.write('\t'.join(r) + '\n')
print('pause states', len({r[1] for r in rows}), 'loads', len(rows))

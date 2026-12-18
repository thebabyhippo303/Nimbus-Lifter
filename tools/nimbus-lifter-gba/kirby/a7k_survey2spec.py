#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01: turn the screen-load survey into render_a7k_screens.py's spec (Marrow/OPUSB).

  a7k_survey2spec.py ROM SURVEY.tsv SPEC.tsv

Kept, per (screen, state) in step order: layouts and gfx sets given as numbers or through the index tables (read from the ROM: knidl
data/game_rodata.s:1065 gUnk_08731CDC u8[10], :1093 gUnk_08731D58 u16[12], :1096 gMenuScreenTitleGfx u32[12]; late_game_rodata.s:88
gSubGameBgLayouts u32[3][2], :91 gSubGameGfxSets u16[6]); BG palette loads that name one gUnk_ source and a gBgPaletteBank<n> or
gBgPalette destination with a byte count; LZ77 loads to an explicit BG_VRAM offset. Dropped: OBJ loads, palette animations and
blends (a screen is drawn in its loaded state), and rows without a resolvable source. Loads already in the spec's form (lz77 / huff
src:dst, copy src:dst:bytes, palette src:colour:count, all hex) are kept as they are (survey round 2). A dropped load can only make a BG layer skip
(render_a7k_screens.py draws a layer only when every tile and colour it uses was loaded), never draw it wrong.
"""
import re, struct, sys
B = 0x08000000
rom = open(sys.argv[1], 'rb').read()
u8 = lambda a: rom[a - B]
u16 = lambda a: struct.unpack_from('<H', rom, a - B)[0]
u32 = lambda a: struct.unpack_from('<I', rom, a - B)[0]
TABLES = {'gUnk_08731CDC': lambda i: u8(0x08731CDC + i), 'gUnk_08731D58': lambda i: u16(0x08731D58 + 2 * i),
          'gMenuScreenTitleGfx': lambda i: u32(0x08731D70 + 4 * i), 'gSubGameGfxSets': lambda i: u16(0x087562C0 + 2 * i)}


def number(arg):
    m = re.match(r'\s*(0x[0-9A-Fa-f]+|\d+)\s*$', arg)
    if m:
        return int(m.group(1), 0)
    m = re.match(r'\s*(\w+)\[(\d+)\](?:\[(\d+)\])?', arg)
    if not m:
        return None
    name, i, j = m.group(1), int(m.group(2)), m.group(3)
    if name == 'gSubGameBgLayouts' and j is not None:
        return u32(0x087562A8 + 8 * i + 4 * int(j))
    if name in TABLES and j is None:
        return TABLES[name](i)
    return None


HEX = r'[0-9A-Fa-f]+'
SPEC_FORM = {'lz77': r'^%s:%s$' % (HEX, HEX), 'huff': r'^%s:%s$' % (HEX, HEX), 'copy': r'^%s:%s:%s$' % (HEX, HEX, HEX),
             'palette': r'^%s:%s:%s$' % (HEX, HEX, HEX)}
out = []; kept = dropped = 0
for line in open(sys.argv[2]):
    f = line.rstrip('\n').split('\t')
    if len(f) < 8 or f[0] == 'screen':
        continue
    screen, state, step, load, arg, values, dest, cite = f[:8]
    text = ' '.join((arg, values, dest))
    row = None
    if load in SPEC_FORM and re.match(SPEC_FORM[load], arg.strip()):
        row = (load, arg.strip())
    elif load in ('layout', 'gfxset') and 'OBJ' not in dest:
        n = number(arg)
        if n is not None and not (load == 'gfxset' and n == 0 and 'skipped if 0' in arg):
            row = (load, '%d' % n)
    elif load == 'palette' and 'OBJ' not in text:
        srcs = re.findall(r'\bgUnk_(08[0-9A-Fa-f]{6})\b', arg + ' ' + values)
        m = re.search(r'gBgPaletteBank(\d+)\b(?!\w)', dest) or re.search(r'BG bank (\d+)\b', dest)
        nb = re.search(r'(0x[0-9A-Fa-f]+|\d+) bytes', dest)
        if len(set(srcs)) == 1 and m and nb and not re.search(r'BlendColors|every frame|cycle|pulse|cursor', text, re.I):
            row = ('palette', '%s:%x:%x' % (srcs[0], 16 * int(m.group(1)), int(nb.group(1), 0) // 2))
    elif load == 'lz77' and 'OBJ' not in text:
        srcs = re.findall(r'\bgUnk_(08[0-9A-Fa-f]{6})\b', arg + ' ' + values)
        m = re.search(r'BG_VRAM(?:\s*\+\s*(0x[0-9A-Fa-f]+))?(?![\w+])', dest)
        if len(set(srcs)) == 1 and m:
            row = ('lz77', '%s:%x' % (srcs[0], 0x06000000 + (int(m.group(1), 16) if m.group(1) else 0)))
    if row:
        out.append((screen, state, step) + row + ('', '', cite)); kept += 1
    else:
        dropped += 1
with open(sys.argv[3], 'w') as fo:
    fo.write('screen\tstate\tstep\tload\targ\tvalues\tdest\tfile_line\n')
    for r in out:
        fo.write('\t'.join(r) + '\n')
print('kept', kept, 'dropped', dropped, 'states', len({(r[0], r[1]) for r in out}))

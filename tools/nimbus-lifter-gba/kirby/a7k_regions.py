#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A7KE01 byte-map regions from the knidl segment map (docs/analysis/segments.txt: contiguous 0x08000000-0x08800000, every segment
with its kind; the code and C-table segments are byte-matched by the knidl build). Writes --regions files:
  code.tsv       c_code / arm_code / thumb_code / pool -> code; c_data -> code-tables (C-defined tables: frame tables, RoomDefs ...)
  programs.tsv   the four separately linked programs (single-pak client and the three sub-games sent to other players)
  segdata.tsv    every other data segment outside the graphics and sound zones -> data-<segment> ; zero_padding -> padding-segment
  soundsec.tsv   the m4a segments -> sound-section (after the walker's tracks/samples/voices claim their bytes)
Graphics zones are left out on purpose: what no graphics decoder explains there stays unaccounted and is listed."""
import re, sys
segs = []
for l in open(sys.argv[1]):
    if l.startswith('#') or not l.strip():
        continue
    f = l.split(); segs.append((int(f[0], 16), int(f[1], 16), f[2], f[3]))
GFX = ('sprite_sheets', 'sprite_sheets_2', 'compressed_graphics', 'room_metatiles', 'room_bg3_maps', 'player_frame_records', 'room_bg_anims')
PROG = {'multiboot_program': 'singlepak-client', 'quick_draw_program': 'singlepak-subgame', 'bomb_rally_program': 'singlepak-subgame',
        'air_grind_program': 'singlepak-subgame'}
out = {k: open(k + '.tsv', 'w') for k in ('code', 'programs', 'segdata', 'soundsec')}
for a, b, kind, name in segs:
    if kind in ('c_code', 'arm_code', 'thumb_code', 'pool'):
        out['code'].write('%08x\t%d\tcode\n' % (a, b - a))
    elif kind == 'c_data':
        out['code'].write('%08x\t%d\tcode-tables\n' % (a, b - a))
    elif name in PROG:
        out['programs'].write('%08x\t%d\t%s\n' % (a, b - a, PROG[name]))
    elif name.startswith('m4a'):
        out['soundsec'].write('%08x\t%d\tsound-section\n' % (a, b - a))
    elif name == 'zero_padding':
        out['segdata'].write('%08x\t%d\tpadding-segment\n' % (a, b - a))
    elif not name.startswith(GFX) and name != 'rom_header':
        base = re.sub(r'_[0-9a-f]{8}$', '', name)
        out['segdata'].write('%08x\t%d\tdata-%s\n' % (a, b - a, base))
for f in out.values():
    f.close()

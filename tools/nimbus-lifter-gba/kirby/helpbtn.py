#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import struct, sys
# gHelpMenuButtonTileAddresses (pause_help.c:18-29,145): 4 x {const u32 *tiles; u32 *tilesVram}; CpuCopy32 0x400 bytes each
r = open(sys.argv[1], 'rb').read(); B = 0x08000000; t = 0x08D6113C
with open(sys.argv[2], 'w') as f:
    f.write('%08x\t32\tgfx-table\n' % t)
    for i in range(4):
        p, v = struct.unpack_from('<II', r, t - B + 8 * i)
        print('button %d tiles %08x vram %08x' % (i, p, v))
        f.write('%08x\t1024\tgfx-raw-tiles\n' % p)

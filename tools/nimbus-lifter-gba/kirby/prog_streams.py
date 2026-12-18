#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import struct, sys, collections
# streams inside a multiboot program image: words that are EWRAM addresses inside the image (load base + offset) and point at a
# (load base: the single-pak client runs at 0x02000000; the three sub-game programs link at 0x02004000, read from their ARM crt0
# literal pools, e.g. +0x308 = 0x020041b0 for the entry at +0x1b0, Vellum #823)
# BIOS LZ77/RL header that decodes; listed per program, never counted as tiles (tiles vs map is not proven without its code)
rom = open(sys.argv[1], 'rb').read(); B = 0x08000000
progs = [(int(l.split()[0], 16), int(l.split()[1]), l.split()[2]) for l in open(sys.argv[2]) if l.strip()]
def lz(img, at):
    n = img[at+1] | img[at+2] << 8 | img[at+3] << 16; out = 0; ip = at + 4
    if not n or n > 0x40000: return None
    try:
        while out < n:
            fl = img[ip]; ip += 1
            for b in range(8):
                if out >= n: break
                if fl & (0x80 >> b):
                    d = (((img[ip] & 15) << 8) | img[ip+1]) + 1
                    if d > out: return None
                    out += (img[ip] >> 4) + 3; ip += 2
                else:
                    out += 1; ip += 1
    except IndexError: return None
    return n, ip - at
def rl(img, at):
    n = img[at+1] | img[at+2] << 8 | img[at+3] << 16; out = 0; ip = at + 4
    if not n or n > 0x40000: return None
    try:
        while out < n:
            f = img[ip]; ip += 1
            if f & 0x80: out += (f & 0x7f) + 3; ip += 1
            else: out += (f & 0x7f) + 1; ip += (f & 0x7f) + 1
    except IndexError: return None
    return n, ip - at
with open(sys.argv[3], 'w') as fo:
    for a, n, kind in progs:
        img = rom[a - B:a - B + n]; found = {}
        for o in range(0, n - 3, 4):
            v = struct.unpack_from('<I', img, o)[0]
            t = v - (0x02004000 if kind == 'singlepak-subgame' else 0x02000000)
            if 0 <= t < n - 4 and t % 4 == 0 and img[t] in (0x10, 0x30) and t not in found:
                r = (lz if img[t] == 0x10 else rl)(img, t)
                if r and r[1] >= 16:
                    found[t] = ('lz77' if img[t] == 0x10 else 'rl', r[0], r[1])
        tot = sum(v[2] for v in found.values()); dec = sum(v[1] for v in found.values())
        print('%08x %-18s %7d B: %3d streams, %7d B in ROM, %7d B decoded' % (a, kind, n, len(found), tot, dec))
        for t, (k, d, l) in sorted(found.items()):
            fo.write('%08x\t%d\tsinglepak-program-stream\t%s\t%d\n' % (a + t, l, k, d))

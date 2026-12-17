#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""elfmpg.py ELF OUT.pkl: every VIF1 MPG (micro program upload) block in a PS2 boot ELF, grouped into the chains the game sends together.
OUT.pkl: list of chains; a chain is a list of (elf offset, VU1 load address, pair count, data offset, bytes). Only chains holding an end marker are kept."""
import pickle, struct, sys
import numpy as np
elf, out = sys.argv[1:3]
b = open(elf, 'rb').read(); a = np.frombuffer(b[:len(b) & ~3], dtype='<u4')
blks = []
for i in np.nonzero(((a >> 24) & 0x7F) == 0x4A)[0].tolist():
    w = int(a[i]); ad = w & 0xFFFF; n = (w >> 16) & 0xFF or 256
    if ad >= 0x800 or ad + n > 0x800: continue
    s = i + 1 + ((i + 1) % 2)
    if s + 2 * n > len(a): continue
    blks.append((i * 4, ad, n, s * 4, b[s * 4:s * 4 + 8 * n]))
blks.sort(); chains = []; cur = []
for x in blks:
    if cur and x[0] - (cur[-1][3] + 8 * cur[-1][2]) <= 48: cur.append(x)
    else:
        if cur: chains.append(cur)
        cur = [x]
if cur: chains.append(cur)
def has_end(x): return any(struct.unpack_from('<I', x[4], 8 * q + 4)[0] & 0x40000000 for q in range(x[2]))
real = [c for c in chains if any(has_end(x) for x in c)]
print('MPG headers', len(blks), 'pairs', sum(x[2] for x in blks), '| chains', len(chains), '| chains with an end marker', len(real), 'blocks', sum(len(c) for c in real), 'pairs', sum(x[2] for c in real for x in c))
print("unique blocks", len({(x[1], x[4]) for c in real for x in c}))
print('ELF span of real chains', hex(min(c[0][0] for c in real)), hex(max(c[-1][3] + 8 * c[-1][2] for c in real)) if real else '')
for c in real[:12]: print('chain @', hex(c[0][0]), 'blocks', len(c), 'load', ' '.join('%03x+%d' % (x[1], x[2]) for x in c[:9]))
pickle.dump(real, open(out, 'wb'))

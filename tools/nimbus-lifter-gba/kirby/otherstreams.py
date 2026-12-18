#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import sys, bisect, collections
# streams not claimed by the sprite/bg/sound/multiboot decoders, with the decomp label at their address
claimed = []
for path in sys.argv[3:]:
    for l in open(path):
        if l.startswith('#'): continue
        s, n, k = l.split()[:3]; claimed.append((int(s, 16), int(n)))
claimed.sort(); starts = [c[0] for c in claimed]
def inside(a):
    i = bisect.bisect_right(starts, a) - 1
    return i >= 0 and claimed[i][0] <= a < claimed[i][0] + claimed[i][1]
labels = dict((int(a, 16), n) for a, n in (l.split() for l in open(sys.argv[2])))
out = []
for l in open(sys.argv[1]):
    if l.startswith('#'): continue
    f = l.rstrip('\n').split('\t'); a = int(f[0], 16)
    if not inside(a):
        out.append((a, f[1], int(f[2]), int(f[3]), f[4], f[5], labels.get(a, '')))
print('streams not in a decoded table:', len(out), 'rom bytes', sum(o[3] for o in out))
c = collections.Counter((o[1], o[4].split(',')[0]) for o in out); print(dict(c))
print('with a label at the stream:', sum(1 for o in out if o[6]))
with open('other_streams.tsv', 'w') as fo:
    for o in out: fo.write('%08x\t%s\t%d\t%d\t%s\t%s\t%s\n' % o)

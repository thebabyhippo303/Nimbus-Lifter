#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import re, sys, struct, bisect, collections
rom = open(sys.argv[1], 'rb').read(); B = 0x08000000; n = len(rom)
labels = {int(a, 16): nm for a, nm in (l.split() for l in open(sys.argv[2]))}; la = sorted(labels); byname = {v: k for k, v in labels.items()}
def ext(a):
    i = bisect.bisect_right(la, a); return (la[i] if i < len(la) else B + n) - a
streams = {}
for l in open(sys.argv[4]):
    f = l.rstrip('\n').split('\t'); streams[int(f[0], 16)] = f
w = lambda a: struct.unpack_from('<I', rom, a - B)[0]
def reach(start, size, depth):
    found = set(); todo = [(start, size, depth)]; seen = set()
    while todo:
        a, sz, d = todo.pop()
        if (a, sz) in seen: continue
        seen.add((a, sz))
        for o in range(a - a % 4, min(a + sz, B + n - 3), 4):
            v = w(o)
            if v in streams: found.add(v)
            elif d > 0 and v in labels and v >= 0x0815BDD8: todo.append((v, min(ext(v), 0x4000), d - 1))
    return found
cls_of = collections.defaultdict(set); ev = collections.defaultdict(set)
for l in open(sys.argv[3]):
    loc, fn, cls, scope, syms, src, fname = l.rstrip('\n').split('\t')
    bare = re.sub(r'\([^()]*\)', '', src).strip()      # the argument with casts removed
    for s in syms.split():
        if s in byname:
            a = byname[s]
            # the symbol is the stream only when the argument is that symbol alone (an INCBIN label); else it is a table to walk
            hits = ({a} if a in streams else set()) if (scope == 'arg' and bare == s) else reach(a, min(ext(a), 0x10000), 2)
            hits = {h for h in hits if h >= 0x0815BDD8}
            for h in hits:
                cls_of[h].add(cls); ev[h].add(loc)
c = collections.Counter(); cb = collections.Counter()
for a, f in streams.items():
    k = '+'.join(sorted(cls_of[a])) if a in cls_of else ('unresolved-in-.text' if a < 0x0815BDD8 else 'unresolved')
    c[(k, f[1])] += 1; cb[(k, f[1])] += int(f[3])
for k in sorted(c, key=lambda k: -cb[k]): print('%4d %8d B  %-22s %s' % (c[k], cb[k], k[0], k[1]))
with open('stream_classes.tsv', 'w') as fo:
    for a, f in sorted(streams.items()):
        fo.write('%08x\t%s\t%s\t%s\t%s\t%s\n' % (a, f[1], f[2], f[3], '+'.join(sorted(cls_of[a])) or '-', ','.join(sorted(ev[a]))[:200]))

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import sys, bisect, collections
# other_streams.tsv: rom kind dec rb cls refs label ; code records -> which referrers lie in code (literal pools sit between functions,
# so 'in code' = the referrer word lies inside [first, last] of one function's record span is too strict; use: referrer within 1 KB after a code record)
code = []
for l in open(sys.argv[2]):
    f = l.split()
    if len(f) >= 2 and not l.startswith('#'):
        code.append(int(f[0], 16))
code.sort()
def near_code(a):
    i = bisect.bisect_right(code, a) - 1
    return i >= 0 and a - code[i] < 0x400
rows = [l.rstrip('\n').split('\t') for l in open(sys.argv[1])]
c = collections.Counter(); keep = []
for a, kind, dec, rb, cls, refs, lab in rows:
    a = int(a, 16)
    if a & 3:
        c['unaligned (not a BIOS source)'] += 1; continue
    rs = [int(x, 16) for x in refs.replace('...', '').split(',') if x]
    where = 'code-literal' if any(near_code(r) for r in rs) else 'data'
    c[(where, kind)] += 1; keep.append((a, kind, int(dec), int(rb), cls, where, lab, rs))
for k, v in sorted(c.items(), key=str): print(v, k)
print('aligned kept', len(keep), 'rom bytes', sum(k[3] for k in keep))
with open('other_streams_aligned.tsv', 'w') as f:
    for a, kind, dec, rb, cls, where, lab, rs in keep:
        f.write('%08x\t%s\t%d\t%d\t%s\t%s\t%s\t%s\n' % (a, kind, dec, rb, cls, where, lab, ','.join('%08x' % r for r in rs[:8])))

"""Carry a decomp-classified byte map from one cartridge (EU) to another (US) by content: large EU symbols found byte-exact in US are
anchors (searched near the expected shifted address first); the US bytes between consecutive anchors take the EU symbols between them."""
import sys, collections, bisect
eu = open(sys.argv[1], "rb").read(); us = open(sys.argv[2], "rb").read(); cl = sys.argv[3]; out = sys.argv[4]; B = 0x08000000
rows = [l.rstrip("\n").split("\t") for l in open(cl)]
rows = [(int(r[0], 16) - B, int(r[1]), r[2], r[3], r[4]) for r in rows]
anchors = []; delta = 0; miss = 0
for a, n, c, o, s in rows:
    if n < 64 or c == "code": continue
    pat = eu[a:a + n]
    if pat.count(pat[:1]) == len(pat): continue   # uniform fill: not an anchor
    exp = a + delta; best = None
    lo = max(0, exp - 0x40000); hi = min(len(us), exp + 0x40000 + n)
    i = us.find(pat, lo, hi)
    if i < 0: i = us.find(pat)
    if i < 0: miss += 1; continue
    if anchors and i < anchors[-1][1] + anchors[-1][2]:   # out of order: skip
        continue
    anchors.append((a, i, n, c, s)); delta = i - a
print("anchors", len(anchors), "bytes", sum(x[2] for x in anchors), "missed", miss)
# map EU rows to US: anchored rows exact; others between anchors in order
eu_idx = {(x[0]): x for x in anchors}
res = []; ai = 0
akeys = [x[0] for x in anchors]
gaps = []
prev_eu_end = 0; prev_us_end = 0
for k in range(len(anchors) + 1):
    if k < len(anchors): ea, ua, n, c, s = anchors[k]
    else: ea, ua, n = len(eu), len(us), 0
    # EU rows strictly between prev_eu_end and ea
    between = [r for r in rows if prev_eu_end <= r[0] < ea]
    eu_len = ea - prev_eu_end; us_len = ua - prev_us_end
    if eu_len or us_len:
        gaps.append((prev_us_end, us_len, prev_eu_end, eu_len, between))
    if k < len(anchors): res.append((ua, n, c, s, "anchor")); prev_eu_end = ea + n; prev_us_end = ua + n
same = sum(1 for g in gaps if g[1] == g[3]); diff = [g for g in gaps if g[1] != g[3]]
print("gaps", len(gaps), "same size", same, "different size", len(diff), "bytes in different-size gaps US", sum(g[1] for g in diff), "EU", sum(g[3] for g in diff))
with open(out, "w") as f:
    for ua, n, c, s, how in res: f.write("%08x\t%d\t%s\t%s\t%s\n" % (ua + B, n, c, s, how))
    for us0, ul, eu0, el, btw in gaps:
        if ul == el:   # same size: the EU rows map one to one at the same offsets
            for r in btw: f.write("%08x\t%d\t%s\t%s\tgap-same-size\n" % (us0 + (r[0] - eu0) + B, r[1], r[2], r[4]))
        else:
            cls = collections.Counter()
            for r in btw: cls[r[2]] += r[1]
            f.write("%08x\t%d\t%s\t%s\tgap-size-differs EU %08x+%d\n" % (us0 + B, ul, ("+".join(sorted(cls)) or "none"), ",".join(r[4] for r in btw[:4]) + ("..." if len(btw) > 4 else ""), eu0 + B, el))

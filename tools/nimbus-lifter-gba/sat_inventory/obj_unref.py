import sys, collections
G = sys.argv[1]; B = 0x08000000
cov = []
for l in open(G + "/walk2/tilemaps.tsv"):
    if l.startswith("#"): continue
    f = l.split("\t"); t = int(f[6], 16); span = int(f[8])
    if t: cov.append((t, t + span))
cov.sort()
def uncovered(a, n):
    out = []; cur = a
    for s, e in cov:
        if e <= cur or s >= a + n: continue
        if s > cur: out.append((cur, s))
        cur = max(cur, e)
    if cur < a + n: out.append((cur, a + n))
    return out
d8 = set(int(l.split("\t")[0], 16) for l in open(G + "/depth8.tsv"))
add = []; tot = 0
for l in open(G + "/gfx_items_main.tsv"):
    f, base, a, n, cls, kind, note = l.rstrip("\n").split("\t")
    if cls != "background tilesets": continue
    for s, e in uncovered(int(a, 16), int(n)):
        sz = 64 if kind == "tiles8" else 32
        add.append("bg-tiles-no-record\t%08x\t%d\traw %dbpp\t%d\t%d\tno table record names these tiles: palette not bound\t-\tcart bytes classed as background tiles (named asset; animated-frame or unused set)" % (s, e - s, 8 if kind == "tiles8" else 4, e - s, (e - s) // sz)); tot += e - s
open(G + "/objects.tsv", "a").write("\n".join(add) + ("\n" if add else ""))
print(G, "uncovered bg tile ranges", len(add), "bytes", tot)

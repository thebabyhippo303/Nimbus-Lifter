"""count.py ITEMS.tsv: items = image_file, image_base, addr, bytes, class, kind (tiles4|tiles8|palette|map|other), note
Per class: items, bytes, 8x8 tiles, distinct tiles (by bytes, within the class); totals and distinct over all tile classes."""
import sys, collections
imgs = {}
def img(f):
    if f not in imgs: imgs[f] = open(f, "rb").read()
    return imgs[f]
rows = [l.rstrip("\n").split("\t") for l in open(sys.argv[1]) if l.strip() and not l.startswith("#")]
per = collections.OrderedDict(); allu = {4: set(), 8: set()}; tot = collections.Counter()
for f, base, a, n, cls, kind, note in rows:
    base = int(base, 16); a = int(a, 16); n = int(n); d = img(f)[a - base:a - base + n]
    p = per.setdefault(cls, {"items": 0, "bytes": 0, "tiles": 0, "u": set(), "kind": collections.Counter(), "pal16": 0, "palu": set()})
    p["items"] += 1; p["bytes"] += n; p["kind"][kind] += 1
    if kind in ("tiles4", "tiles8"):
        sz = 32 if kind == "tiles4" else 64; dep = 4 if kind == "tiles4" else 8
        for i in range(0, n - n % sz, sz):
            t = d[i:i + sz]; p["tiles"] += 1; p["u"].add((dep, t)); allu[dep].add(t)
    if kind == "palette":
        for i in range(0, n - n % 32, 32): p["pal16"] += 1; p["palu"].add(d[i:i + 32])
for c, p in per.items():
    print("%-34s items %6d bytes %9d tiles %7d distinct %7d pal16 %5d distinct %5d  %s" % (c, p["items"], p["bytes"], p["tiles"], len(p["u"]), p["pal16"], len(p["palu"]), dict(p["kind"])))
print("ALL tile classes: tiles %d, distinct 4bpp %d + 8bpp %d = %d" % (sum(p["tiles"] for p in per.values()), len(allu[4]), len(allu[8]), len(allu[4]) + len(allu[8])))

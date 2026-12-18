"""table.py GAME: one table from GAME/gfx_items_{main,prog,tcg}.tsv: per class tiles (4bpp/8bpp), distinct, palettes (16-colour
banks, distinct), maps (count, bytes); totals over the game with distinct across classes."""
import sys, collections, os
G = sys.argv[1]; imgs = {}
def img(f):
    if f not in imgs: imgs[f] = open(f, "rb").read()
    return imgs[f]
rows = []
for part in ("main", "prog", "tcg"):
    p = "%s/gfx_items_%s.tsv" % (G, part)
    if os.path.exists(p): rows += [l.rstrip("\n").split("\t") for l in open(p) if l.strip()]
per = collections.OrderedDict(); U4 = set(); U8 = set(); PU = set(); T = collections.Counter()
for f, base, a, n, cls, kind, note in rows:
    base = int(base, 16); a = int(a, 16); n = int(n); d = img(f)[a - base:a - base + n]
    p = per.setdefault(cls, collections.Counter()); p.setdefault("u4", set()); p.setdefault("u8", set()); p.setdefault("pu", set())
    p["bytes"] += n; p["items"] += 1
    if kind == "tiles4":
        for i in range(0, n - n % 32, 32): p["t4"] += 1; p["u4"].add(d[i:i + 32]); U4.add(d[i:i + 32])
    elif kind == "tiles8":
        for i in range(0, n - n % 64, 64): p["t8"] += 1; p["u8"].add(d[i:i + 64]); U8.add(d[i:i + 64])
    elif kind == "palette":
        for i in range(0, n - n % 32, 32): p["pal"] += 1; p["pu"].add(d[i:i + 32]); PU.add(d[i:i + 32])
        if n % 32: p["pal_part"] += 1
    elif kind == "map":
        p["maps"] += 1; p["mapbytes"] += n
print("%-62s %9s %8s %8s %8s %7s %6s %6s %9s" % ("class", "bytes", "t4", "t8", "distinct", "pal16", "dpal", "maps", "mapbytes"))
for c, p in per.items():
    print("%-62s %9d %8d %8d %8d %7d %6d %6d %9d" % (c[:62], p["bytes"], p["t4"], p["t8"], len(p["u4"]) + len(p["u8"]), p["pal"], len(p["pu"]), p["maps"], p["mapbytes"]))
    for k in ("bytes", "t4", "t8", "pal", "maps", "mapbytes"): T[k] += p[k]
print("%-62s %9d %8d %8d %8d %7d %6d %6d %9d" % ("TOTAL", T["bytes"], T["t4"], T["t8"], len(U4) + len(U8), T["pal"], len(PU), T["maps"], T["mapbytes"]))
print("tiles total %d (4bpp %d + 8bpp %d), distinct %d (4bpp %d + 8bpp %d)" % (T["t4"] + T["t8"], T["t4"], T["t8"], len(U4) + len(U8), len(U4), len(U8)))

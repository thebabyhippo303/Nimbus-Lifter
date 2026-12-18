"""items.py GAME: graphics items of the cartridge itself from GAME/final_regions.tsv (+ depth sources), then the payload/program items.
Writes GAME/gfx_items.tsv for count.py (image, base, addr, bytes, class, kind, note)."""
import sys, os, re, struct, json, collections, bisect
sys.path.insert(0, "tools"); import agb_sat_inventory as q
G = sys.argv[1]; B = 0x08000000
ROM = "/home/charles-ruble/Games/GBA/%s/intake/x/rom.gba" % G; rom = open(ROM, "rb").read()
segs = [l.rstrip("\n").split("\t") for l in open(G + "/final_regions.tsv") if not l.startswith("#")]
segs = [(int(a, 16), int(n), c) for a, n, c in segs]
# depth 8 ranges
d8 = []
if G == "A2NE78":
    for l in open("A2NE78/decomp/classified.tsv"):
        f = l.rstrip("\n").split("\t")
        if f[5].endswith("8bpp"): d8.append((int(f[0], 16), int(f[1])))
if G == "ASOE78":
    eu8 = set()
    for l in open("ASOP6W/decomp/classified.tsv"):
        f = l.rstrip("\n").split("\t")
        if f[5].endswith("8bpp"): eu8.add(f[4])
    for l in open("ASOE78/labels.tsv"):
        a, t = l.rstrip("\n").split("\t", 1)
        m = re.match(r"EU (\w+) ", t)
        if m and m.group(1) in eu8:
            for l2 in open("ASOP6W/decomp/classified.tsv"):
                pass
    # sizes of those symbols at their US address: from regions_all rows with that label
    lab = collections.defaultdict(list)
    for l in open("ASOE78/labels.tsv"):
        a, t = l.rstrip("\n").split("\t", 1); lab[a].append(t)
    for l in open("ASOE78/regions_all.tsv"):
        a, n, c = l.rstrip("\n").split("\t")
        if any(re.match(r"EU (\w+) ", t) and re.match(r"EU (\w+) ", t).group(1) in eu8 for t in lab.get(a, [])): d8.append((int(a, 16), int(n)))
    d8.append((0x086c7dd0, 2368))   # USA-only screen: 37 8bpp tiles (map max index 36)
if G == "B3SE78":
    for l in open("B3SE78/decomp/assets_found.tsv"):
        f = l.rstrip("\n").split("\t")
        if f[2] == "8bpp": d8.append((int(f[0], 16), int(f[1])))
# 8bpp by the map test: a non-stage record (or a code-loaded tiles+map pair) whose map uses tile indices 0..N-1 with
# N = tile bytes / 64 exactly and no palette bits
WD = {"A2NE78": "A2NE78/walk2", "ASOE78": "ASOE78/walk2", "B3SE78": "B3SE78/walk2"}[G]
for l in open(WD + "/tilemaps.tsv"):
    if l.startswith("#"): continue
    f = l.rstrip("\n").split("\t"); x, y = int(f[1]), int(f[2]); t = int(f[6], 16); span = int(f[8]); m = int(f[12], 16); st = int(f[14])
    if st or not m or not t: continue
    try: v = struct.unpack_from("<%dH" % (x * y), rom, m - B)
    except Exception: continue
    if set(e >> 12 for e in v) == {0} and max(e & 0x3ff for e in v) + 1 == span // 64: d8.append((t, span))
if G == "ASOE78":
    rows = [l.rstrip("\n").split("\t") for l in open("ASOE78/regions_all.tsv")]
    T = sorted(set((int(a, 16), int(n)) for a, n, c in rows if c in ("direct-tiles", "ui-tiles", "direct-tiles-8bpp")))
    M = sorted(set((int(a, 16), int(n)) for a, n, c in rows if c == "direct-maps")); tk = [x[0] for x in T]
    for a, n in M:
        v = struct.unpack_from("<%dH" % (n // 2), rom, a - B); i = bisect.bisect_left(tk, a) - 1
        if i < 0: continue
        ta, tn = T[i]
        if set(e >> 12 for e in v) == {0} and max(e & 0x3ff for e in v) + 1 == tn // 64: d8.append((ta, tn))
# affine BG maps (one byte an entry: the walker clipped the map to xTiles*yTiles bytes): their tilesets are 8bpp by hardware
msz = {}
for l in open(WD + "/regions.tsv"):
    if l.startswith("#"): continue
    f = l.rstrip("\n").split("\t")
    if f[2] == "bg-maps": msz[int(f[0], 16)] = int(f[1])
for l in open(WD + "/tilemaps.tsv"):
    if l.startswith("#"): continue
    f = l.rstrip("\n").split("\t"); x, y = int(f[1]), int(f[2]); t = int(f[6], 16); span = int(f[8]); m = int(f[12], 16); st = int(f[14])
    if not st and m and t and msz.get(m) == x * y: d8.append((t, span))
if os.path.exists(G + "/depth8_extra.tsv"):   # 8bpp proven from a loader: BGxCNT bit 7 / its palette (evidence on each row)
    for l in open(G + "/depth8_extra.tsv"):
        f = l.rstrip("\n").split("\t"); d8.append((int(f[0], 16), int(f[1])))
open(G + "/depth8.tsv", "w").write("".join("%08x\t%d\n" % x for x in sorted(set(d8))))
def depth(a, n):
    return 8 if any(x <= a < x + m for x, m in d8) else 4
CL = {"sprite-tiles-4bpp": ("sprite tiles (SpriteTables)", "tiles4"), "sprite-tiles-8bpp": ("sprite tiles (SpriteTables)", "tiles8"),
      "sprite-palettes": ("sprite palettes (SpriteTables)", "palette"), "bg-tilesets": ("background tilesets", None),
      "bg-palettes": ("background palettes", "palette"), "bg-maps": ("background maps", "map"), "stage-metatiles": ("stage metatiles", "map"),
      "stage-layer-maps": ("stage layer maps", "map"), "code-loaded-tiles": ("code-loaded screens/UI: tiles", None),
      "code-loaded-palettes": ("code-loaded palettes", "palette"), "code-loaded-maps": ("code-loaded screens/UI: maps", "map"),
      "stage-palette-animations": ("stage palette animations", "palette")}
items = []
for a, n, c in segs:
    if c not in CL: continue
    cls, kind = CL[c]
    if kind is None:
        # split a tileset segment at the 8bpp ranges
        o = a
        while o < a + n:
            dp = depth(o, 0); e = o
            while e < a + n and depth(e, 0) == dp: e += 32
            e = min(e, a + n)
            items.append((ROM, "%08x" % B, "%08x" % o, str(e - o), cls, "tiles%d" % dp, ""))
            o = e
    else:
        items.append((ROM, "%08x" % B, "%08x" % a, str(n), cls, kind, ""))
open(G + "/gfx_items_main.tsv", "w").write("".join("\t".join(x) + "\n" for x in items))
print(G, "main items", len(items))

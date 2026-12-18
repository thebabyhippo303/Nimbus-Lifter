"""final.py GAME: resolve the claim-ordered regions byte by byte (first claim wins, as agb_rom_inventory.py), normalise the classes,
write GAME/final_regions.tsv and GAME/gfx_items_main.tsv (graphics items in the cartridge itself; payload/program items are added
from their own walks), and print bytes per category."""
import sys, collections, re, os
G = sys.argv[1]; B = 0x08000000
ROM = "/home/charles-ruble/Games/GBA/%s/intake/x/rom.gba" % G
rom = open(ROM, "rb").read(); N = len(rom)
if G == "A2NE78":
    regs = [l.rstrip("\n").split("\t") for l in open("A2NE78/decomp/classified2.tsv")]
    regs = [(int(a, 16), int(n), c, o + ":" + s) for a, n, c, o, s in regs]
else:
    lab = collections.defaultdict(list)
    for l in open(G + "/labels.tsv"):
        a, t = l.rstrip("\n").split("\t", 1); lab[int(a, 16)].append(t)
    regs = []; seen = collections.Counter()
    for l in open(G + "/regions_all.tsv"):
        a, n, c = l.rstrip("\n").split("\t"); a = int(a, 16)
        k = seen[a]; seen[a] += 1
        regs.append((a, int(n), c, lab[a][k] if k < len(lab[a]) else ""))
xr = [l.rstrip('\n').split('\t') for l in open(G + '/extra_regions.tsv')] if os.path.exists(G + '/extra_regions.tsv') else []
regs = [(int(a, 16), int(n), c, l) for a, n, c, l in xr] + regs
# overrides: symbol name (in the label) -> class, with the evidence line
OV = {}
for l in open(G + "/overrides.tsv") if os.path.exists(G + "/overrides.tsv") else []:
    if l.strip() and not l.startswith("#"):
        s, c, ev = l.rstrip("\n").split("\t"); OV[s] = c
XNAMES = set(re.findall(r"[A-Za-z_][A-Za-z0-9_]+", " ".join(l for a, n, c, l in xr)))
def placed_by_extra(label):
    # every graphics symbol of a size-differing gap that a decomp names was placed by an extra region (code-literal evidence)
    m = re.search(r"unmatched EU (.*)$", label)
    return bool(m)
def norm(c, label):
    m = re.search(r"\b(g[A-Za-z0-9_]+|s[A-Z][A-Za-z0-9_]+|[A-Z][A-Za-z0-9_]*_[0-9A-Fa-f]{6,8}\w*|Tile\w+|Palette\w+|Tilemap\w+)\b", label)
    for s in re.findall(r"[A-Za-z_][A-Za-z0-9_]+", label):
        if s in OV: return OV[s]
    if c.startswith("gap:"):
        parts = c[4:].split("+")
        gfx = [p for p in parts if p.startswith(("sprite", "bg-", "ui-", "direct-tiles", "direct-maps", "direct-palettes", "palettes", "chao", "singlepak", "multiboot", "stage-metatile"))]
        if gfx and placed_by_extra(label): return "game-data"
        return "UNRESOLVED-gap:" + c[4:] if gfx else "game-data"
    if "Metatiles_" in label and c.startswith("bg-maps"): return "stage-metatiles"
    c = c.split(":")[0]
    table = {
        "sprite-tiles": "sprite-tiles-4bpp", "sprite-tiles-4bpp": "sprite-tiles-4bpp", "sprite-tiles-8bpp": "sprite-tiles-8bpp",
        "sprite-palettes": "sprite-palettes", "sprite-frames": "sprite-frames+oam", "sprite-oam": "sprite-frames+oam",
        "sprite-scripts": "sprite-animation-scripts", "sprite-variant-arrays": "sprite-animation-scripts", "sprite-pointer-arrays": "sprite-animation-scripts",
        "sprite-tables": "sprite-animation-scripts", "sprite-tile-lists": "sprite-frames+oam",
        "bg-tilesets": "bg-tilesets", "asset-tiles-4bpp": "bg-tilesets", "asset-tiles-8bpp": "bg-tilesets",
        "bg-palettes": "bg-palettes", "asset-palette": "bg-palettes",
        "bg-maps": "bg-maps", "bg-maps-or-metatiles": "bg-maps", "asset-map": "bg-maps", "asset-map-u8": "bg-maps",
        "stage-metatiles": "stage-metatiles", "stage-metatile-maps": "stage-layer-maps",
        "tilemap-records": "bg-records", "tilemap-table": "bg-records", "tilemap-or-ui-records": "bg-records",
        "ui-tiles": "code-loaded-tiles", "direct-tiles": "code-loaded-tiles", "direct-tiles-8bpp": "code-loaded-tiles",
        "ui-palettes": "code-loaded-palettes", "direct-palettes": "code-loaded-palettes", "palettes-other": "code-loaded-palettes",
        "direct-maps": "code-loaded-maps", "stage-palette-animations": "stage-palette-animations",
        "chao-garden-program": "tiny-chao-garden-program", "chao-garden-programs": "tiny-chao-garden-program",
        "singlepak-multiboot": "multiboot-programs-and-payloads", "singlepak-collect-rings": "multiboot-programs-and-payloads",
        "multiboot-subgame-loader": "multiboot-programs-and-payloads", "multiboot-programs": "multiboot-programs-and-payloads",
        "code": "code", "cartridge-header": "cartridge-header", "padding": "padding", "padding-alignment": "padding", "build-info": "build-info",
        "stage-collision": "stage-collision", "stage-entities": "stage-entities", "special-stage-levels": "game-data", "demo-recordings": "game-data",
        "text": "text", "game-data": "game-data", "anim-info": "game-data", "undecoded-other": "game-data", "undecoded-no-use": "game-data",
        "direct-tiles?": "game-data", "undecoded-anim-info": "game-data", "undecoded-no-use": "game-data", "undecoded-tiles?": "game-data", "direct-palettes?": "game-data", "asset-bin": "stage-layer-maps",
    }
    if c.startswith("sound"): return "sound"
    if c.startswith("gap"):
        parts = c[4:].split("+")
        gfx = [p for p in parts if p.startswith(("sprite", "bg-", "ui-", "direct-tiles", "direct-maps", "direct-palettes", "palettes", "chao", "singlepak", "multiboot", "stage-metatile"))]
        return "UNRESOLVED-gap:" + c[4:] if gfx else "game-data"
    if c in table.values(): return c
    return table.get(c, "UNMAPPED:" + c)
cls = [None] * 0  # per byte class index
lab = bytearray(N); names = ["unclaimed"]; ix = {}
labels = [None] * len(regs)
owner = [0] * 1
seg_label = {}
own = [-1] * 0
claim = bytearray(N)   # 0 unclaimed; else category index
first = {}
for k, (a, n, c, l) in enumerate(regs):
    cat = norm(c, l)
    if cat not in ix: ix[cat] = len(names); names.append(cat)
    i = ix[cat]; o = a - B
    for j in range(max(0, o), min(N, o + n)):
        if not claim[j]:
            claim[j] = i; first[j] = k if j == max(0, o) else first.get(j, None)
# segments
segs = []; j = 0
while j < N:
    c = claim[j]; s = j
    while j < N and claim[j] == c: j += 1
    segs.append((s, j - s, names[c]))
tot = collections.Counter()
for s, n, c in segs: tot[c] += n
for c, v in sorted(tot.items(), key=lambda x: -x[1]): print("%-36s %10d" % (c, v))
print("sum", sum(tot.values()))
with open(G + "/final_regions.tsv", "w") as f:
    f.write("# rom\tbytes\tcategory\n")
    for s, n, c in segs: f.write("%08x\t%d\t%s\n" % (B + s, n, c))

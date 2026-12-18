"""pitems.py GAME: graphics items inside the cartridge's programs and payloads -> GAME/gfx_items_prog.tsv"""
import sys, json, os
G = sys.argv[1]; B = 0x08000000; S = {"ASOE78": "SA1", "A2NE78": "SA2", "B3SE78": "SA3"}[G]
MB = "scratch/multiboot/bin/"; items = []
def add(f, base, a, n, cls, kind, note=""): items.append((f, "%08x" % base, "%08x" % a, str(n), cls, kind, note))
img = {"SA1-P2": ("SA1_loader.bin", 0x0203b000), "SA2-P2": ("SA2_loader.bin", 0x0203b000), "SA2-P2b": ("SA2_loader.bin", 0x0203b000),
       "SA2-P3": ("SA2_client.bin", 0x02000000), "SA3-P13": ("SA3_client.bin", 0x02000000)}
for k in range(6): img["SA3-P%d" % (7 + k)] = ("SA3_loader%d.bin" % k, 0x02038000)
for l in open("multiboot/%s_graphics.tsv" % S):
    if l.startswith("#"): continue
    f = l.rstrip("\n").split("\t"); pid, pa, n, cls = f[0], int(f[1], 16), int(f[2]), f[5]
    fn, base = img[pid]; fn = MB + fn
    kind = "palette" if cls.startswith("palette") else "tiles4" if cls.startswith("tiles-4bpp") else "tiles8" if cls.startswith("tiles-8bpp") else "map" if cls.startswith("bg-map") else None
    if kind: add(fn, base, pa, n, "single-pak programs: " + {"palette": "palettes", "tiles4": "tiles", "tiles8": "tiles", "map": "maps"}[kind], kind, pid)
def walkdir_items(d, fn, label):
    s = json.load(open(d + "/summary.json")); sp = s["sprites"]; base = int(s["image"]["base"], 16)
    add(fn, base, int(sp["tiles_4bpp"], 16), 32 * sp["tiles4_bank_by_references"], "single-pak payloads: sprite tiles", "tiles4", label)
    add(fn, base, int(sp["palettes"], 16), 32 * sp["palettes_16"], "single-pak payloads: sprite palettes", "palette", label)
if S == "SA1":
    for k in (1, 2, 3): walkdir_items("multiboot/payload-walks/SA1_pl_a%d" % k, MB + "SA1_pl_a%d.bin" % k, "player %d" % k)
    add(MB + "SA1_pl_bgtiles.bin", 0, 0, 32768, "single-pak payloads: stage tileset (BG VRAM block, incl. 4 animation frames)", "tiles4", "D3")
    R = "/home/charles-ruble/Games/GBA/ASOE78/intake/x/rom.gba"
    for l in open("ASOE78/cr-tilemaps/regions.tsv"):
        if l.startswith("#"): continue
        a, n, c, o = l.rstrip("\n").split("\t"); A = int(a, 16) - 0x02033000 + 0x087d1d9c
        k = {"bg-tilesets": "tiles4", "bg-palettes": "palette", "bg-maps": "map", "stage-metatiles": "map", "stage-metatile-maps": "map"}.get(c)
        if k: add(R, B, A, int(n), "single-pak payloads: tilemaps blob " + c, k, o)
if S == "SA3":
    for k in (0, 1, 2): walkdir_items("multiboot/payload-walks/SA3_seg%d" % k, MB + "SA3_seg%d.bin" % k, "player %d" % (k + 1))
    # VRAM images split by the client's own BG control literals (SA3-P13 at 02000a88 0x1E08, 02000a90 0x5C0F, 02000f78 0x1F0C,
    # 02002094 0x1F0D, 0200b3c0 0x1F01, 0200b7e4 0x1D0A): char bases 0 (06000000), 2, 3 (0600C000); screen blocks 28-31
    # (0600E000-06010000); 06010000+ is OBJ character data
    add(MB + "SA3_seg3.bin", 0, 0, 32768, "single-pak payloads: BG character data (VRAM 06000000, char base 0)", "tiles4", "D3")
    for fn, tag in (("SA3_seg4.bin", "D4"), ("SA3_seg4jp.bin", "D4 JP")):
        n = os.path.getsize(MB + fn)
        add(MB + fn, 0, 0, 0x2000, "single-pak payloads: BG character data (VRAM 0600C000, char base 3)", "tiles4", tag)
        add(MB + fn, 0, 0x2000, 0x1000, "single-pak payloads: BG screen maps (VRAM 0600E000-06010000)", "map", tag + " screen blocks 28-29")
        add(MB + fn, 0, 0x3000, 0x800, "single-pak payloads: BG screen maps (VRAM 0600E000-06010000)", "map", tag + " screen block 30")
        add(MB + fn, 0, 0x3800, 0x800, "single-pak payloads: BG screen maps (VRAM 0600E000-06010000)", "map", tag + " screen block 31")
        add(MB + fn, 0, 0x4000, n - 0x4000, "single-pak payloads: OBJ character data (VRAM 06010000+)", "tiles4", tag)
if S == "SA2":
    for l in open("A2NE78/gfx_items.tsv"):
        f = l.rstrip("\n").split("\t")
        if "Collect the Rings" in f[4]:
            f[4] = f[4].replace("single-pak Collect the Rings:", "single-pak payloads:"); items.append(tuple(f))
open(G + "/gfx_items_prog.tsv", "w").write("".join("\t".join(x) + "\n" for x in items))
print(G, len(items))

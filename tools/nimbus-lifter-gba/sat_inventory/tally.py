"""tally.py GAME: GAME/tally.json + the radio table text (from the item files, final regions, walker summaries, ledger, unexplained)."""
import sys, json, collections, os
G = sys.argv[1]; B = 0x08000000
NAME = {"ASOE78": "Speedster Advance 1 (ASOE78, USA, sha1 d842afa7)", "A2NE78": "Speedster Advance 2 (A2NE78, USA, sha1 7bcd6a07)", "B3SE78": "Speedster Advance 3 (B3SE78, USA, sha1 30db467e)"}[G]
ROM = "/home/charles-ruble/Games/GBA/%s/intake/x/rom.gba" % G; rom = open(ROM, "rb").read()
# SA3: palette-like unexplained regions become palette items
if G == "B3SE78":
    extra = [l.rstrip("\n").split("\t") for l in open(G + "/unexplained.tsv") if "PALETTE-LIKE" in l]
    with open(G + "/gfx_items_content.tsv", "w") as f:
        for a, n, why, lab, chk in extra: f.write("%s\t08000000\t%s\t%s\tpalettes found by content (no loader traced)\tpalette\t%s\n" % (ROM, a, n, lab))
imgs = {}
def img(f):
    if f not in imgs: imgs[f] = open(f, "rb").read()
    return imgs[f]
GROUP = lambda c: ("sprites" if c.startswith("sprite") else "single-pak" if c.startswith("single-pak") else
                   "chao-composed" if c.startswith("Tiny Chao Garden: tiles composed") else "chao" if c.startswith("Tiny Chao") else
                   "code-loaded" if c.startswith(("code-loaded", "palettes found", "stage palette")) else "backgrounds")
per = collections.OrderedDict(); U = {4: set(), 8: set()}; PU = set(); tot = collections.Counter()
for part in ("main", "prog", "tcg", "content"):
    p = "%s/gfx_items_%s.tsv" % (G, part)
    if not os.path.exists(p): continue
    for l in open(p):
        f, base, a, n, cls, kind, note = l.rstrip("\n").split("\t")
        base = int(base, 16); a = int(a, 16); n = int(n); d = img(f)[a - base:a - base + n]
        g = per.setdefault(GROUP(cls), {"t4": 0, "t8": 0, "u4": set(), "u8": set(), "pal": 0, "pu": set(), "maps": 0, "bytes": 0})
        g["bytes"] += 0 if "composed" in cls else n   # composed tiles are built by code from glyphs already counted: no ROM bytes
        if kind == "tiles4":
            for i in range(0, n - n % 32, 32): g["t4"] += 1; g["u4"].add(d[i:i + 32]); U[4].add(d[i:i + 32])
        elif kind == "tiles8":
            for i in range(0, n - n % 64, 64): g["t8"] += 1; g["u8"].add(d[i:i + 64]); U[8].add(d[i:i + 64])
        elif kind == "palette":
            for i in range(0, n - n % 32, 32): g["pal"] += 1; g["pu"].add(d[i:i + 32]); PU.add(d[i:i + 32])
            if n % 32: g["pal"] += 1; g["pu"].add(d[n - n % 32:]); PU.add(d[n - n % 32:])
        elif kind == "map": g["maps"] += 1
w = json.load(open(G + "/walk2/summary.json")); sp = w["sprites"]; tm = w["tilemaps"]
inv = json.load(open(G + "/inv_final/summary.json"))
fb = collections.OrderedDict()
for l in open(G + "/final_bytes.txt"):
    k, v = l.split()[0], l.split()[-1]
    if k != "sum": fb[k] = int(v)
un = [l.rstrip("\n").split("\t") for l in open(G + "/unexplained.tsv") if not l.startswith("#")] if os.path.exists(G + "/unexplained.tsv") else []
unb = sum(int(x[1]) for x in un)
T4 = sum(g["t4"] for g in per.values()); T8 = sum(g["t8"] for g in per.values())
tally = {"game": NAME, "rom_bytes": len(rom), "unit": "8x8 tile; distinct = byte-identical", "classes": {k: {kk: (len(vv) if isinstance(vv, set) else vv) for kk, vv in g.items()} for k, g in per.items()},
         "sprites_structure": {k: sp[k] for k in ("sprite_tables", "animation_ids", "animation_ids_null", "variants", "scripts_distinct", "frames_referenced", "frame_records_distinct", "oam_pieces_distinct", "palettes_16", "script_error_count", "frames_bad_count")},
         "tilemaps_structure": tm, "tiles_total": T4 + T8, "tiles_4bpp": T4, "tiles_8bpp": T8, "tiles_4bpp_units_8bpp_as_2": T4 + 2 * T8,
         "tiles_distinct": len(U[4]) + len(U[8]), "palette_banks_16": sum(g["pal"] for g in per.values()), "palette_banks_distinct": len(PU),
         "hd_replaced": 0, "coverage_percent": 0.0, "byte_map": fb, "ledger_unaccounted_bytes": inv["unaccounted_bytes"],
         "unexplained_bytes": unb, "unexplained_regions": len(un)}
json.dump(tally, open(G + "/tally.json", "w"), indent=1)
print(json.dumps({k: v for k, v in tally.items() if k not in ("tilemaps_structure",)}, indent=0))

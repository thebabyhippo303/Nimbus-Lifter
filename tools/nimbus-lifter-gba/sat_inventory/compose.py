import json, sys
G = sys.argv[1]; t = json.load(open(G + "/tally.json")); c = t["classes"]; fb = t["byte_map"]; s = t["sprites_structure"]; tm = t["tilemaps_structure"]
f = lambda n: "{:,}".format(n)
GR = ("sprite-tiles-4bpp", "sprite-tiles-8bpp", "sprite-animation-scripts", "sprite-frames+oam", "sprite-palettes", "bg-tilesets", "bg-maps", "stage-metatiles",
      "stage-layer-maps", "bg-palettes", "bg-records", "code-loaded-tiles", "code-loaded-maps", "code-loaded-palettes", "stage-palette-animations")
grp = {"graphics": sum(fb.get(k, 0) for k in GR), "sound": fb.get("sound", 0), "single-pak programs and payloads": fb.get("multiboot-programs-and-payloads", 0),
       "Tiny Chao Garden program": fb.get("tiny-chao-garden-program", 0), "code": fb.get("code", 0),
       "level data (collision, entity layouts)": fb.get("stage-collision", 0) + fb.get("stage-entities", 0),
       "game tables and text": fb.get("game-data", 0) + fb.get("text", 0) + fb.get("build-info", 0), "headers": fb.get("cartridge-header", 0), "padding": fb.get("padding", 0)}
assert sum(grp.values()) == t["rom_bytes"], (sum(grp.values()), t["rom_bytes"])
def tiles(k): return c[k]["t4"] + c[k]["t8"], c[k]["u4"] + c[k]["u8"]
print("GAME", t["game"])
print("sprites", s, "tiles", tiles("sprites"), "pal", c["sprites"]["pal"], c["sprites"]["pu"])
print("bg", tm, "tiles", c["backgrounds"]["t4"], c["backgrounds"]["t8"], tiles("backgrounds"), "pal", c["backgrounds"]["pal"], c["backgrounds"]["pu"], "maps", c["backgrounds"]["maps"])
for k in ("code-loaded", "single-pak", "chao"):
    if k in c: print(k, c[k]["t4"], c[k]["t8"], tiles(k), "pal", c[k]["pal"], c[k]["pu"], "maps", c[k]["maps"])
print("TOTAL tiles", t["tiles_total"], t["tiles_4bpp"], t["tiles_8bpp"], "units", t["tiles_4bpp_units_8bpp_as_2"], "distinct", t["tiles_distinct"], "pal", t["palette_banks_16"], t["palette_banks_distinct"])
print("BYTES", {k: f(v) for k, v in grp.items()}, "unexplained", t["unexplained_bytes"], t["unexplained_regions"])

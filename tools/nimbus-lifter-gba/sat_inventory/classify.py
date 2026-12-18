import sys, collections, re
D = sys.argv[1]
rows = [l.rstrip("\n").split("\t") for l in open(D + "/symbols.tsv") if not l.startswith("#")]
def cls(a, n, sec, obj, sym, inc):
    ext = inc.split(";")[0].rsplit(".", 1)[-1] if inc else ""
    p = inc.split(";")[0]
    if sec == ".text": return "cartridge-header" if "rom_header" in obj else "code"
    if sec == "*fill*": return "padding-alignment"
    if obj.startswith("sound/") or "sound_data" in obj: return "sound"
    if "sprite_animation_data" in obj: return "sprite-tiles"
    if "sprite_palettes" in obj: return "sprite-palettes"
    if "animations/" in obj: return "sprite-scripts"
    if "sprite_dimensions" in obj: return "sprite-frames"
    if "sprite_oam_data" in obj: return "sprite-oam"
    if "sprite_tables" in obj: return "sprite-tables"
    if "multiboot_collect_rings" in obj: return "singlepak-collect-rings"
    if "multiboot_subgame_loader" in obj: return "multiboot-subgame-loader"
    if "compressed/roms" in obj: return "chao-garden-programs"
    if "compressed/entities" in obj: return "stage-entities"
    if ext in ("4bpp", "8bpp"): return "bg-tilesets"
    if ext in ("pal", "gbapal"): return "palettes-other" if "tilemap" not in obj else "bg-palettes"
    if ext in ("tilemap2", "tilemap1"): return "bg-maps-or-metatiles"
    if ext == "bin" and "/maps/" in p: return "stage-metatile-maps"
    if ext == "coll": return "stage-collision"
    if ext == "rl": return "stage-entities"
    if ext == "bin": return "data-bin:" + p
    if ext == "lz": return "lz:" + p
    if "tilemap_data" in obj: return "tilemap-records"
    if "tilemap_table" in obj: return "tilemap-table"
    if "recordings" in obj: return "demo-recordings"
    if "special_stage_levels" in obj: return "special-stage-levels"
    return "game-data"
tot = collections.Counter(); out = []
for r in rows:
    a, n = int(r[0], 16), int(r[1]); c = cls(a, n, *r[2:6]); tot[c] += n; out.append((a, n, c, r[3], r[4], r[5]))
for c, v in sorted(tot.items(), key=lambda x: -x[1]): print("%-32s %10d" % (c, v))
print("sum", sum(tot.values()))
with open(D + "/classified.tsv", "w") as o:
    for x in out: o.write("%08x\t%d\t%s\t%s\t%s\t%s\n" % x)

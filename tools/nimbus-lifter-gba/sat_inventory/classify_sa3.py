import sys, collections, re
D = sys.argv[1]
rows = [l.rstrip("\n").split("\t") for l in open(D + "/symbols.tsv") if not l.startswith("#")]
use = {}
for l in open(D + "/baserom_usage.tsv"):
    f = l.rstrip("\n").split("\t"); use[f[2]] = f[3]
init = set(l.split("\t")[0] for l in open(D + "/init.tsv"))
def cls(a, n, sec, obj, sym, inc):
    p = inc.split(";")[0]; ext = p.rsplit(".", 1)[-1] if p else ""
    if sec == ".text": return "cartridge-header" if "rom_header" in obj else "code"
    if sec == "*fill*": return "padding-alignment"
    if obj.startswith("sound/") or "sound_data" in obj or obj == "data/sound.o": return "sound"
    if sym in ("gObjTiles_4bpp","gObjTiles_8bpp"): return "sprite-tiles"
    if "notification" in obj: return "text"
    if "obj_palettes" in obj: return "sprite-palettes"
    if "animations/" in obj: return "sprite-scripts"
    if "sprite_dimensions" in obj: return "sprite-frames"
    if "sprite_oam_data" in obj: return "sprite-oam"
    if "sprite_tables" in obj: return "sprite-tables"
    if "data3" in obj: return "multiboot-programs"
    if "baserom" in p:
        k = use.get(sym, "")
        if "data3" in obj: return "multiboot-programs"
        return {"tiles": "direct-tiles", "tiles?": "direct-tiles?", "palette": "direct-palettes", "palette?": "direct-palettes?", "map": "direct-maps"}.get(k, "undecoded-" + (k or "other"))
    if ext in ("4bpp", "8bpp"):
        return "ui-tiles" if "/ui/" in p else "bg-tilesets"
    if ext in ("pal", "gbapal"): return "ui-palettes" if "/ui/" in p else "bg-palettes"
    if ext in ("tilemap2", "tilemap1"): return "bg-maps-or-metatiles"
    if ext == "bin" and "/maps/" in p: return "stage-metatile-maps"
    if ext == "coll": return "stage-collision"
    if ext == "rl": return "stage-entities"
    if sym in init: return "palettes-other"
    if "tilemap" in obj or "ui_graphics" in obj: return "tilemap-or-ui-records"
    if "entities" in obj: return "stage-entities"
    return "game-data"
tot = collections.Counter(); out = []
for r in rows:
    a, n = int(r[0], 16), int(r[1]); c = cls(a, n, *r[2:6]); tot[c] += n; out.append((r[0], r[1], c, r[3], r[4], r[5]))
for c, v in sorted(tot.items(), key=lambda x: -x[1]): print("%-28s %9d" % (c, v))
print("sum", sum(tot.values()))
open(D + "/classified.tsv", "w").write("".join("\t".join(x) + "\n" for x in out))

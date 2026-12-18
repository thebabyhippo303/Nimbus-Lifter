"""objects.py GAME: GAME/objects.tsv, one row per graphic with its palette/layout binding (Marrow's objects.tsv form + layout).
class rom rom_bytes format decoded_bytes tiles palette layout owner_evidence"""
import sys, json, collections, os, ast
G = sys.argv[1]; B = 0x08000000; S = {"ASOE78": "SA1", "A2NE78": "SA2", "B3SE78": "SA3"}[G]
W = G + "/walk2"; sm = json.load(open(W + "/summary.json"))["sprites"]
t4, t8, palb = int(sm["tiles_4bpp"], 16), int(sm["tiles_8bpp"], 16), int(sm["palettes"], 16)
rows = []; unb = collections.Counter()
def row(*x): rows.append("\t".join(str(v) for v in x))
# sprites: frames with their tile load, palette load and OAM layout
loads = collections.defaultdict(lambda: {"pal": set(), "anims": set(), "frames": 0})
anim_oam = {}
for l in open(W + "/anims.tsv"):
    if l.startswith("#"): continue
    f = l.split("\t"); anim_oam[int(f[0])] = f[5].strip()
anim_pals = collections.defaultdict(set)
for l in open(W + "/frames.tsv"):
    if l.startswith("#"): continue
    f = l.rstrip("\n").split("\t")
    if f[11] != "None":
        pl = ast.literal_eval(f[11]); anim_pals[int(f[0])].add("%08x (%d colours, insert %d)" % (palb + 32 * pl[0], pl[1], pl[2]))
for l in open(W + "/frames.tsv"):
    if l.startswith("#"): continue
    f = l.rstrip("\n").split("\t"); a = int(f[0]); fr = int(f[1]); rec = f[2]; oi, ns = int(f[4]), int(f[5])
    tl = ast.literal_eval(f[10]) if f[10] != "None" else None; pl = ast.literal_eval(f[11]) if f[11] != "None" else None
    oam = "%08x+%d pieces" % (int(anim_oam[a], 16) + 6 * oi, ns) if anim_oam.get(a) and anim_oam[a] != "00000000" else "-"
    if pl: pal = "%08x (%d colours, insert %d)" % (palb + 32 * pl[0], pl[1], pl[2])
    elif anim_pals.get(a): pal = " | ".join(sorted(anim_pals[a])) + " -- CANDIDATES from sibling variants of the same animation; which one is active is unproven: treat as unbound"; unb["sprite frames with candidate palettes only (unbound)"] += 1
    else: pal = "none in this animation (palette set by code)"; unb["sprite frames in animations that load no palette"] += 1
    if tl:
        dep, first, cnt = tl; ta = (t4 + 32 * first) if dep == 4 else (t8 + 64 * first)
        k = (dep, ta, cnt); loads[k]["pal"].add(pal); loads[k]["anims"].add(a); loads[k]["frames"] += 1
        row("sprite-frame", rec, 12, "frame record", 12, cnt, pal, "tiles %08x x%d %dbpp; OAM %s; %dx%d" % (ta, cnt, dep, oam, int(f[6]), int(f[7])), "anim %d frame %d" % (a, fr))
    else:
        unb["sprite frames with no tile load before them in the script"] += 1
        row("sprite-frame", rec, 12, "frame record", 12, 0, pal, "tiles: none loaded by the script before this frame; OAM %s" % oam, "anim %d frame %d" % (a, fr))
for (dep, ta, cnt), v in sorted(loads.items(), key=lambda x: x[0][1]):
    row("sprite-tiles" if dep == 4 else "sprite-tiles-8bpp", "%08x" % ta, cnt * (32 if dep == 4 else 64), "raw %dbpp" % dep, cnt * (32 if dep == 4 else 64), cnt,
        "; ".join(sorted(v["pal"]))[:300], "-", "%d frames of anims %s" % (v["frames"], ",".join(str(x) for x in sorted(v["anims"])[:8])))
row("sprite-palettes", "%08x" % palb, 32 * sm["palettes_16"], "BGR555", 32 * sm["palettes_16"], 0, "-", "-", "SpriteTables palettes (%d banks)" % sm["palettes_16"])
# backgrounds: records -> tileset, palette, map
d8 = set(int(l.split("\t")[0], 16) for l in open(G + "/depth8.tsv"))
rowsx = [l.rstrip("\n").split("\t") for l in open(W + "/tilemaps.tsv") if not l.startswith("#")]
by_idx = {int(r[15]): r for r in rowsx if int(r[15]) >= 0}; fg_pal_of = {}
for r in rowsx:
    i = int(r[15])
    if int(r[9], 16) == 0 and i >= 0:
        for j in (i - 1, i - 2):
            q = by_idx.get(j)
            if q and int(q[14]) and int(q[9], 16): fg_pal_of[r[0]] = (int(q[9], 16), int(q[10]), int(q[11]), q[0]); break
for l in open(W + "/tilemaps.tsv"):
    if l.startswith("#"): continue
    f = l.rstrip("\n").split("\t"); rec = f[0]; x, y = int(f[1]), int(f[2]); t = int(f[6], 16); span = int(f[8]); p = int(f[9], 16); po, pl = int(f[10]), int(f[11]); m = int(f[12], 16); mm = int(f[13], 16); st = int(f[14])
    dep = 8 if t in d8 else 4
    if not p and rec in fg_pal_of:
        fp, fpo, fpl, src = fg_pal_of[rec]; pal = "%08x (%d colours at palette index %d; the zone fg record %s's palette: this record's is NULL)" % (fp, fpl, fpo, src); p = fp
    else:
        pal = "%08x (%d colours at palette index %d)" % (p, pl, po) if p else "none in the record (set by code)"
    if not p: unb["background records without a palette"] += 1
    lay = ("stage layer: metatiles %08x, metatile map %08x" % (m, mm)) if st else ("map %08x %dx%d" % (m, x, y) if m else "no map in the record")
    if t: row("bg-tiles", "%08x" % t, span, "raw %dbpp" % dep, span, span // (32 if dep == 4 else 64), pal, lay, "Tilemap record %s (table index %s)" % (rec, f[15]))
    else: row("bg-record-tiles-elsewhere", rec, 28, "record", 28, 0, pal, lay, "tiles come from a VRAM block sent separately")
# everything else from the item lists (code-loaded, single-pak, Chao, content palettes)
for part in ("main", "prog", "tcg", "content"):
    p = "%s/gfx_items_%s.tsv" % (G, part)
    if not os.path.exists(p): continue
    for l in open(p):
        f, base, a, n, cls, kind, note = l.rstrip("\n").split("\t")
        if cls.startswith(("sprite", "background", "stage")): continue   # covered above
        loc = ("%s+%s" % (os.path.basename(f), a)) if not f.endswith("rom.gba") else a
        tiles = int(n) // (32 if kind == "tiles4" else 64) if kind.startswith("tiles") else 0
        pal = "-" if kind != "tiles4" and kind != "tiles8" else "see the program's loader / table row (helper TSVs) or the palette rows of the same screen"
        if kind.startswith("tiles") and cls.startswith("code-loaded"): unb["code-loaded tile sets bound by screen order only (palette, tiles, map)"] += 1
        row(cls, loc, n, kind, n, tiles, pal, "-", note or cls)
open(G + "/objects.tsv", "w").write("# %s graphics objects with bindings. class\trom\trom_bytes\tformat\tdecoded_bytes\ttiles\tpalette\tlayout\towner_evidence\n" % G + "\n".join(rows) + "\n")
print(G, len(rows), "rows;", dict(unb))

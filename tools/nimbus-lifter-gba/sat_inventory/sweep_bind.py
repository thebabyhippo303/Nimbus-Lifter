#!/usr/bin/env python3
"""sweep_bind.py GAME OUTDIR VIDEO_DIR [VIDEO_DIR ...]

Binding sweep, the owner's gba #834 rule: snapshots taken while playing from an unlocked save (agb_step --video: VRAM, palette RAM,
OAM, IO at a frame) are never harvested as textures; every tile on screen is matched by its bytes to the static inventory
(GAME/gfx_items_{main,prog,tcg}.tsv) and every 16-colour bank it is drawn with to the inventory's palettes. A match proves which
palette a ROM tile is drawn with; a non-blank tile that matches nothing is an inventory gap (listed, never counted).
  sprites  every enabled OAM entry on screen: shape/size, 4/8bpp, tile number under DISPCNT's 1D/2D OBJ mapping, palette bank
  BGs      every enabled text BG (mode 0 BG0-3, mode 1 BG0-1) and affine BG (mode 1 BG2, mode 2 BG2-3: u8 map, 8bpp, the cells
           its BGxPA-PD/BGxX/Y transform puts on screen, drawn unrotated); BGCNT char base, screen base, size, depth; the map cells on screen
           (240x160 through BGxHOFS/VOFS; cells off screen can hold stale VRAM pairings); a cell whose tile lies in an enabled
           BG's screen blocks reads map entries, and an 8bpp cell made of two inventory 4bpp tiles reads a set not
           yet loaded: both are skipped and counted, never gaps
Outputs OUTDIR/bindings.tsv (depth, tile sha1, palette sha1 (16 colours, or 256 for 8bpp), uses, first frame, where),
OUTDIR/gaps.tsv (non-blank tiles with no inventory match), OUTDIR/oam_objects.tsv (each distinct OAM object: its tiles as laid out,
its bank), OUTDIR/bg_screens.jsonl (on-screen BG cell grids with banks and flips, kept in frame order while each adds a tile/palette
pair), OUTDIR/summary.json. sweep_render.py draws the objects and screens in place from the inventory bytes (Vellum gba #882)."""
import glob, hashlib, json, os, struct, sys, collections

OBJ = {(0, 0): (1, 1), (0, 1): (2, 2), (0, 2): (4, 4), (0, 3): (8, 8), (1, 0): (2, 1), (1, 1): (4, 1), (1, 2): (4, 2), (1, 3): (8, 4),
       (2, 0): (1, 2), (2, 1): (1, 4), (2, 2): (2, 4), (2, 3): (4, 8)}
G, OUT = sys.argv[1], sys.argv[2]; dirs = sys.argv[3:]
h = lambda b: hashlib.sha1(b).hexdigest()
inv_t = {}; inv_p = {}; pal_items = {}
imgs = {}
for part in ("main", "prog", "tcg"):
    p = "%s/gfx_items_%s.tsv" % (G, part)
    if not os.path.exists(p): continue
    for l in open(p):
        f, base, a, n, cls, kind, note = l.rstrip("\n").split("\t")
        if f not in imgs: imgs[f] = open(f, "rb").read()
        base = int(base, 16); a = int(a, 16); n = int(n); d = imgs[f][a - base:a - base + n]
        if kind in ("tiles4", "tiles8"):
            sz = 32 if kind == "tiles4" else 64
            for i in range(0, n - n % sz, sz):
                inv_t.setdefault((4 if sz == 32 else 8, h(d[i:i + sz])), (cls, f, "%08x" % (a + i)))
        elif kind == "palette":
            for i in range(0, n - n % 32, 32):
                inv_p.setdefault(h(d[i:i + 32]), (cls, f, "%08x" % (a + i)))
            if n >= 512:
                for i in range(0, n - 511, 512):
                    inv_p.setdefault(h(d[i:i + 512]), (cls, f, "%08x" % (a + i)))
            if n >= 32 and len({d[j:j + 2] for j in range(0, n - 1, 2)}) >= 4:   # whole items, for palette RAM built from several loads
                pal_items.setdefault(d[:n - n % 2], "%s:%08x" % (os.path.basename(f), a))
blank = lambda raw: len(set(raw)) == 1 and raw[0] == 0
bind = collections.Counter(); first = {}; where = {}; gaps = collections.Counter(); gapwhere = {}; frames = 0
objs = {}; screens = []; covered = set(); mapcells = [0]; halves = [0]   # distinct OAM objects; BG screens kept while they add a (tile, palette) pair


span_cache = {}; composites = {}
def composite(dep, raw, ram, base):
    """palette RAM that is no single inventory palette: the inventory items found in it (512 B BG or OBJ RAM, at even offsets). When
    every colour the tile uses lies in a found item, the tile is bound to that composite of ROM items (key 'cmp:...'); else None"""
    rk = h(ram)
    if rk not in span_cache:
        sp = []
        for pb, w in pal_items.items():
            i = ram.find(pb)
            while i >= 0:
                if i % 2 == 0: sp.append((i // 2, len(pb) // 2, w))
                i = ram.find(pb, i + 1)
        span_cache[rk] = sp
    sp = span_cache[rk]
    need = ({b & 15 for b in raw} | {b >> 4 for b in raw}) - {0} if dep == 4 else set(raw) - {0}
    lo, n = (base, 16) if dep == 4 else (0, 256)
    use = [(st, ln, w, 0) for st, ln, w in sp if st < lo + n and st + ln > lo]
    if not all(any(st <= lo + c < st + ln for st, ln, w, o in use) for c in need):
        # a 4bpp bank loaded from inside one palette item: colours 1..hi of the bank are a contiguous run of that item at an even
        # offset (SA1 character select: gUiPaletteCharSelectZigZag + character*3, 8 bytes into OBJ bank 15, character_select.c:255)
        hi = max(need) if need else 0
        if dep != 4 or hi < 2: return None
        run = ram[2 * (lo + 1):2 * (lo + hi + 1)]; found = []
        for pb, w in pal_items.items():   # the smallest item holding the run names the table (a block can repeat the same colours)
            i = pb.find(run)
            while i >= 0 and i % 2: i = pb.find(run, i + 1)
            if i >= 0: found.append((len(pb), w, i // 2))
        if not found: return None
        ln_, w, o = min(found); use = [(lo + 1, hi, w, o)]
    key = "cmp:" + h(repr((dep, lo, sorted(use))).encode())[:24]
    composites[key] = (dep, lo, sorted(use)); return key


def cell(dep, raw, pal, fr, wh, ram=b"", base=0):
    """match one drawn tile: its inventory sha1 ('-' blank or gap) and the palette sha1; counts the binding"""
    if blank(raw): return "-", ""
    tk = (dep, h(raw))
    if tk not in inv_t:
        if dep == 8 and (4, h(raw[:32])) in inv_t and (4, h(raw[32:])) in inv_t:   # two 4bpp tiles under an 8bpp BG before its tiles load
            halves[0] += 1; return "-", ""
        gaps[tk] += 1; gapwhere.setdefault(tk, (fr, wh)); return "-", ""
    pk = h(pal)
    if pk not in inv_p and ram: pk = composite(dep, raw, ram, base) or pk
    bkey = (dep, tk[1], pk)
    bind[bkey] += 1; first.setdefault(bkey, fr); where.setdefault(bkey, wh)
    return tk[1], pk


for vd in dirs:
    for fp in sorted(glob.glob(os.path.join(vd, "video-*.bin"))):
        v = open(fp, "rb").read(); vram, pram, oam, io = v[:0x18000], v[0x18000:0x18400], v[0x18400:0x18800], v[0x18800:0x18c00]
        fr = "%s:%s" % (os.path.basename(vd.rstrip("/")), os.path.basename(fp)[6:-4]); frames += 1
        disp = struct.unpack_from("<H", io, 0)[0]; mode = disp & 7; obj1d = (disp >> 6) & 1
        if disp & 0x80: continue   # forced blank
        if disp & 0x1000:   # OBJ: each entry's tiles as laid out on screen (unflipped), one object
            for k in range(128):
                a0, a1, a2 = struct.unpack_from("<HHH", oam, 8 * k)
                if (a0 >> 8) & 3 == 2: continue   # disabled
                wt, ht = OBJ.get((a0 >> 14, a1 >> 14), (0, 0))
                if not wt: continue
                dbl = 2 if (a0 >> 8) & 3 == 3 else 1   # affine double-size box
                x, y = a1 & 0x1ff, a0 & 0xff
                if not ((x < 240 or x + 8 * wt * dbl > 512) and (y < 160 or y + 8 * ht * dbl > 256)): continue   # off screen
                e8 = (a0 >> 13) & 1; tn = a2 & 0x3ff; bank = a2 >> 12; dep = 8 if e8 else 4
                pal = pram[0x200:0x400] if e8 else pram[0x200 + bank * 32:0x200 + bank * 32 + 32]
                tks = []
                for ty in range(ht):
                    for tx in range(wt):
                        if obj1d: t = tn + (ty * wt + tx) * (2 if e8 else 1)
                        else: t = tn + ty * 32 + tx * (2 if e8 else 1)
                        off = 0x10000 + (t & 0x3ff) * 32
                        tks.append(cell(dep, vram[off:off + (64 if e8 else 32)], pal, fr, "obj", pram[0x200:0x400], 0 if e8 else bank * 16))
                pks = collections.Counter(p for t, p in tks if t != "-")
                if pks:   # the object's palette: the inventory or composite palette its tiles were bound to
                    pk = next((p for p, c in pks.most_common() if p in inv_p or p in composites), pks.most_common(1)[0][0])
                    key = (dep, wt, ht, pk, tuple(t for t, p in tks)); o = objs.setdefault(key, [0, fr]); o[0] += 1
        for b in {1: (2,), 2: (2, 3)}.get(mode, ()):   # affine BGs: u8 map, 8bpp, the cells the transform puts on screen
            if not disp & (0x100 << b): continue
            cnt = struct.unpack_from("<H", io, 8 + 2 * b)[0]; cb = (cnt >> 2) & 3; sb = (cnt >> 8) & 31; wrap = (cnt >> 13) & 1
            n = 16 << (cnt >> 14); pa, pb, pc, pd = struct.unpack_from("<4h", io, 0x20 + 0x10 * (b - 2))
            x0, y0 = (struct.unpack_from("<i", io, 0x28 + 0x10 * (b - 2))[0] << 4) >> 4, (struct.unpack_from("<i", io, 0x2c + 0x10 * (b - 2))[0] << 4) >> 4
            vis = set()
            for sy in range(0, 160, 4):
                for sx in range(0, 240, 4):
                    tx, ty = (x0 + pa * sx + pb * sy) >> 8, (y0 + pc * sx + pd * sy) >> 8
                    if wrap: tx, ty = tx % (8 * n), ty % (8 * n)
                    elif not (0 <= tx < 8 * n and 0 <= ty < 8 * n): continue
                    vis.add((tx // 8, ty // 8))
            if not vis: continue
            cx0, cy0 = min(c[0] for c in vis), min(c[1] for c in vis); W, H = max(c[0] for c in vis) - cx0 + 1, max(c[1] for c in vis) - cy0 + 1
            grid = []; new = False
            for my in range(cy0, cy0 + H):
                for mx in range(cx0, cx0 + W):
                    mo = sb * 0x800 + my * n + mx; off = cb * 0x4000 + vram[mo] * 64 if mo < 0x10000 else 0x10000
                    if (mx, my) not in vis or off + 64 > 0x10000: grid.append(("-", "", 0)); continue
                    tk, pk = cell(8, vram[off:off + 64], pram[0:0x200], fr, "bg%d affine" % b, pram[0:0x200])
                    grid.append((tk, pk, 0))
                    if tk != "-" and (8, tk, pk) not in covered: new = True
            if new:
                covered.update((8, t, p) for t, p, f in grid if t != "-")
                screens.append({"frame": fr, "bg": b, "depth": 8, "w": W, "h": H, "affine": [pa, pb, pc, pd], "cells": grid})
        nbg = {0: 4, 1: 2}.get(mode, 0)
        maps = []   # VRAM an enabled text BG uses as its map this frame: a cell whose tile lies there reads map entries, not graphics
        for b in range(nbg):
            if disp & (0x100 << b):
                c2 = struct.unpack_from("<H", io, 8 + 2 * b)[0]; maps.append((((c2 >> 8) & 31) * 0x800, ((c2 >> 8) & 31) * 0x800 + (1, 2, 2, 4)[c2 >> 14] * 0x800))
        for b in range(nbg):
            if not disp & (0x100 << b): continue
            cnt = struct.unpack_from("<H", io, 8 + 2 * b)[0]; cb = (cnt >> 2) & 3; sb = (cnt >> 8) & 31; e8 = (cnt >> 7) & 1; size = cnt >> 14
            bw, bh = (32, 64, 32, 64)[size], (32, 32, 64, 64)[size]; dep = 8 if e8 else 4
            hofs, vofs = struct.unpack_from("<HH", io, 0x10 + 4 * b); hofs &= 0x1ff; vofs &= 0x1ff
            W, H = (31 if hofs % 8 else 30), (21 if vofs % 8 else 20)
            grid = []; new = False
            for sy in range(H):   # only the cells on screen (240x160 through the scroll window), in screen order
                for sx in range(W):
                    mx, my = (hofs // 8 + sx) % bw, (vofs // 8 + sy) % bh
                    mo = (sb + mx // 32 + (my // 32) * (bw // 32)) * 0x800 + ((my % 32) * 32 + mx % 32) * 2
                    e = struct.unpack_from("<H", vram, mo)[0] if mo + 2 <= 0x10000 else 0
                    off = cb * 0x4000 + (e & 0x3ff) * (64 if e8 else 32)
                    if off + (64 if e8 else 32) > 0x10000: grid.append(("-", "", 0)); continue
                    if any(lo < off + (64 if e8 else 32) and off < hi for lo, hi in maps): mapcells[0] += 1; grid.append(("-", "", 0)); continue
                    pal = pram[0:0x200] if e8 else pram[(e >> 12) * 32:(e >> 12) * 32 + 32]
                    tk, pk = cell(dep, vram[off:off + (64 if e8 else 32)], pal, fr, "bg%d" % b, pram[0:0x200], 0 if e8 else (e >> 12) * 16)
                    grid.append((tk, pk, (e >> 10) & 3))
                    if tk != "-" and (dep, tk, pk) not in covered: new = True
            if new:
                covered.update((dep, t, p) for t, p, f in grid if t != "-")
                screens.append({"frame": fr, "bg": b, "depth": dep, "w": W, "h": H, "scroll": [hofs % 8, vofs % 8], "cells": grid})
os.makedirs(OUT, exist_ok=True)
with open(os.path.join(OUT, "bindings.tsv"), "w") as f:
    f.write("# depth\ttile_sha1\tpalette_sha1\tpalette_in_inventory\tuses\tfirst_frame\twhere\ttile_item\n")
    for (dep, tk, pk), n in sorted(bind.items()):
        pi = inv_p.get(pk); ti = inv_t[(dep, tk)]
        pw = ("%s %s" % (pi[0], pi[2])) if pi else ("composite of " + " + ".join("%s%s@%d" % (w, ("+%d" % o) if o else "", st) for st, ln, w, o in composites[pk][2])) if pk in composites else "-"
        f.write("%d\t%s\t%s\t%s\t%d\t%s\t%s\t%s\n" % (dep, tk, pk, pw, n, first[(dep, tk, pk)], where[(dep, tk, pk)], "%s %s" % (ti[0], ti[2])))
with open(os.path.join(OUT, "palettes_composite.tsv"), "w") as f:   # key, depth, first colour of the bank (4bpp) or 0, items: colour@item
    f.write("# key\tdepth\tbank_first_colour\tspans (first colour in RAM, colours, item file:address[, first colour taken from the item])\n")
    for k, (dep, lo, use) in sorted(composites.items()):
        f.write("%s\t%d\t%d\t%s\n" % (k, dep, lo, ";".join(("%d,%d,%s" % u[:3]) + ((",%d" % u[3]) if u[3] else "") for u in use)))
with open(os.path.join(OUT, "gaps.tsv"), "w") as f:
    f.write("# depth\ttile_sha1\tuses\tfirst_frame\twhere\n")
    for (dep, tk), n in gaps.most_common():
        f.write("%d\t%s\t%d\t%s\t%s\n" % (dep, tk, n, gapwhere[(dep, tk)][0], gapwhere[(dep, tk)][1]))
with open(os.path.join(OUT, "oam_objects.tsv"), "w") as f:   # one row per distinct object: tiles row-major, '-' = blank or not in inventory
    f.write("# depth\twidth_tiles\theight_tiles\tpalette_sha1\tuses\tfirst_frame\ttiles\n")
    for (dep, wt, ht, pk, tks), (n, fr) in sorted(objs.items(), key=lambda kv: kv[1][1]):
        f.write("%d\t%d\t%d\t%s\t%d\t%s\t%s\n" % (dep, wt, ht, pk, n, fr, ",".join(tks)))
with open(os.path.join(OUT, "bg_screens.jsonl"), "w") as f:   # BG screens in frame order, kept while each adds a (tile, palette) pair
    for sc in screens: f.write(json.dumps(sc) + "\n")
tiles_bound = set((d, t) for d, t, p in bind); pal_known = sum(1 for (d, t, p) in bind if p in inv_p or p in composites)
s = {"frames": frames, "tile_palette_pairs": len(bind), "pairs_with_palette_in_inventory": pal_known, "distinct_tiles_seen_in_inventory": len(tiles_bound),
     "gap_tiles": len(gaps), "cells_reading_map_vram": mapcells[0], "cells_8bpp_reading_two_4bpp_tiles": halves[0], "composite_palettes": len(composites), "oam_objects": len(objs), "bg_screens_kept": len(screens)}
json.dump(s, open(os.path.join(OUT, "summary.json"), "w"), indent=1); print(json.dumps(s))

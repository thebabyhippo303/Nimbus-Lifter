#!/usr/bin/env python3
"""sweep_render.py GAME BINDINGS_DIR OUTDIR

Draws what a binding sweep proved (sweep_bind.py) in place, from the static inventory's bytes (the ROM or the decoded payload/program),
never from the snapshot (Vellum gba #882: tiles sorted into strips by hash would put unrelated neighbours next to each other for the
upscaler):
  sweep-bg-screens   every kept BG screen (bg_screens.jsonl): the on-screen cell grid, each cell with its own bank and flips (a bank built
                     from several ROM palette items is rebuilt from those items); a cell
                     whose tile or palette is not in the inventory stays empty
  sweep-oam-objects  each OAM object (oam_objects.tsv) as laid out, unflipped, under its bank; largest first, drawn only while it adds
                     a tile/palette pair the screens and earlier objects did not draw
  sweep-composed     a set composed by code (tcgitems.py: one writer, its own VRAM slots) drawn whole under each palette proven on any
                     of its tiles: tile pairs (top over bottom, as written) as 8x16 columns 8 px apart, single tiles as below
  sweep-single-tiles 1x1 objects and single composed tiles, 16 a row under their palette (the Taiketsu tail form, single tiles only)
Outputs as render_bound.py (PNGs, index.tsv, LAYOUT.tsv, drawn_tiles.txt, skipped.tsv)."""
import os, sys, json, hashlib, collections
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import render_bound as rb

G, BD, OUT = sys.argv[1:4]
h = lambda b: hashlib.sha1(b).hexdigest()
imgs = {}; tiles = {}; pals = {}; families = []; items = {}   # families: (name, kind, [tile keys in written order])
for part in ("main", "prog", "tcg"):
    p = "%s/gfx_items_%s.tsv" % (G, part)
    if not os.path.exists(p): continue
    for l in open(p):
        f, base, a, n, cls, kind, note = l.rstrip("\n").split("\t")
        if f not in imgs: imgs[f] = open(f, "rb").read()
        base = int(base, 16); a = int(a, 16); n = int(n); d = imgs[f][a - base:a - base + n]
        if kind in ("tiles4", "tiles8"):
            sz = 32 if kind == "tiles4" else 64; dep = 4 if sz == 32 else 8
            for i in range(0, n - n % sz, sz):
                tiles.setdefault((dep, h(d[i:i + sz])), (d[i:i + sz], "%s %08x" % (cls, a + i)))
            if "composed by code" in cls:
                fam = [(dep, h(d[i:i + sz])) for i in range(0, n - n % sz, sz)]
                families.append((os.path.basename(f)[:-4], "pairs" if ("counter" in note or "glyphs" in note) else "single", fam))
        elif kind == "palette":
            items["%s:%08x" % (os.path.basename(f), a)] = d
            for i in range(0, n - n % 32, 32): pals.setdefault(h(d[i:i + 32]), (d[i:i + 32], "%s %08x" % (cls, a + i)))
            for i in range(0, n - 511, 512): pals.setdefault(h(d[i:i + 512]), (d[i:i + 512], "%s %08x" % (cls, a + i)))
# palette RAM built from several loads (sweep_bind.py palettes_composite.tsv): the colours come from the named items' bytes
cpath = os.path.join(BD, "palettes_composite.tsv")
for l in (open(cpath) if os.path.exists(cpath) else []):
    if l.startswith("#"): continue
    key, dep, lo, spans = l.rstrip("\n").split("\t"); dep, lo = int(dep), int(lo); n = 16 if dep == 4 else 256
    col = [None] * n; names = []
    for sp in spans.split(";"):
        f = sp.split(","); st, ln, w = int(f[0]), int(f[1]), f[2]; src = int(f[3]) if len(f) > 3 else 0; d = items[w]
        names.append("%s%s@%d" % (w, ("+%d" % src) if src else "", st))
        for c in range(ln):
            if lo <= st + c < lo + n: col[st + c - lo] = int.from_bytes(d[2 * (src + c):2 * (src + c) + 2], "little")
    pals[key] = (col, "composite " + " + ".join(names))
parr = {}
def palette(pk):
    if pk not in parr:
        pb = pals[pk][0]; vp = pb if isinstance(pb, list) else [int.from_bytes(pb[2 * j:2 * j + 2], "little") for j in range(len(pb) // 2)]
        parr[pk] = rb.palarr(vp + [None] * (256 - len(vp)))
    return parr[pk]
def pixels(dep, tk, flip=0):
    raw = tiles[(dep, tk)][0]; px = rb.tile8(raw) if dep == 8 else rb.tile4(raw)
    if flip & 1: px = px[:, ::-1]
    if flip & 2: px = px[::-1, :]
    return raw, px
out = rb.Out(OUT); drawn = set()   # drawn: (depth, tile sha1, palette sha1)


def put(img, X, Y, dep, tk, pk, flip=0):
    """one cell into an RGBA image; False when the tile uses a colour its palette does not define"""
    raw, px = pixels(dep, tk, flip); arr, ok = palette(pk); v = px > 0
    if not ok[px[v]].all(): return None
    blk = np.zeros((8, 8, 4), np.uint8); blk[v] = arr[px[v]]; img[Y:Y + 8, X:X + 8] = blk
    return raw


# 1. BG screens, in the frame order sweep_bind kept them
for l in open(os.path.join(BD, "bg_screens.jsonl")):
    sc = json.loads(l); W, H, dep = sc["w"], sc["h"], sc["depth"]
    img = np.zeros((H * 8, W * 8, 4), np.uint8); cells = []; pend = set(); bad = 0
    for j, (tk, pk, fl) in enumerate(sc["cells"]):
        if tk == "-" or pk not in pals or (dep, tk) not in tiles: continue
        X, Y = (j % W) * 8, (j // W) * 8; raw = put(img, X, Y, dep, tk, pk, fl)
        if raw is None: bad += 1; continue
        cells.append((X, Y)); pend.add((dep, raw)); drawn.add((dep, tk, pk))
    what = "sweep BG%d screen %s (%dx%d cells)" % (sc["bg"], sc["frame"], W, H)
    if not cells: out.skipped.append((what, "no cell with tile and palette in the inventory")); continue
    if bad: out.skipped.append((what, "%d cells use colours outside their palette (left empty)" % bad))
    out.drawn |= pend; out.save("sweep-bg-screens", img, cells, what)

# 2. OAM objects, largest first, while each adds a pair
objs = []
for l in open(os.path.join(BD, "oam_objects.tsv")):
    if l.startswith("#"): continue
    dep, wt, ht, pk, n, fr, tks = l.rstrip("\n").split("\t")
    objs.append((int(dep), int(wt), int(ht), pk, int(n), fr, tks.split(",")))
singles = collections.defaultdict(list)
for dep, wt, ht, pk, n, fr, tks in sorted(objs, key=lambda o: (-o[1] * o[2], o[5])):
    if pk not in pals: continue
    new = [t for t in tks if t != "-" and (dep, t) in tiles and (dep, t, pk) not in drawn]
    if not new: continue
    if wt * ht == 1: singles[(dep, pk)].append(tks[0]); continue
    img = np.zeros((ht * 8, wt * 8, 4), np.uint8); cells = []; pend = set(); bad = 0; pairs = set()
    for j, tk in enumerate(tks):
        if tk == "-" or (dep, tk) not in tiles: continue
        X, Y = (j % wt) * 8, (j // wt) * 8; raw = put(img, X, Y, dep, tk, pk)
        if raw is None: bad += 1; continue
        cells.append((X, Y)); pend.add((dep, raw)); pairs.add((dep, tk, pk))
    what = "sweep OAM object %dx%d %dbpp under %s (first %s)" % (wt, ht, dep, pals[pk][1], fr)
    if bad: out.skipped.append((what, "%d tiles use colours outside the palette (left empty)" % bad))
    if not cells: continue
    out.drawn |= pend; drawn |= pairs; out.save("sweep-oam-objects", img, cells, what)

# 3. sets composed by code, whole, under each palette proven on any of their tiles
proven = collections.defaultdict(set)
for l in open(os.path.join(BD, "bindings.tsv")):
    if l.startswith("#"): continue
    f = l.rstrip("\n").split("\t")
    if f[2] in pals: proven[(int(f[0]), f[1])].add(f[2])
for name, kind, fam in families:
    for pk in sorted(set().union(*[proven.get(k, set()) for k in fam])):
        if kind == "single":
            singles[(fam[0][0], pk)].extend(t for d, t in fam); continue
        npair = len(fam) // 2; cols = 16; rows = (npair + cols - 1) // cols
        img = np.zeros((rows * 24, cols * 16, 4), np.uint8); cells = []; pend = set(); bad = 0; pairs = set()
        for i in range(npair):
            X, Y = (i % cols) * 16, (i // cols) * 24
            for half in (0, 1):
                dep, tk = fam[2 * i + half]; raw = put(img, X, Y + 8 * half, dep, tk, pk)
                if raw is None: bad += 1; continue
                cells.append((X, Y + 8 * half)); pend.add((dep, raw)); pairs.add((dep, tk, pk))
        what = "composed set %s (%d tile pairs as written, top over bottom) under %s" % (name, npair, pals[pk][1])
        if bad: out.skipped.append((what, "%d tiles use colours outside the palette" % bad)); continue
        out.drawn |= pend; drawn |= pairs; out.save("sweep-composed", img, cells, what)

# 4. single tiles, 16 a row under their palette
for (dep, pk), tks in sorted(singles.items()):
    tks = [t for t in dict.fromkeys(tks) if (dep, t) in tiles and (dep, t, pk) not in drawn]
    if not tks: continue
    w = 16; hh = (len(tks) + w - 1) // w; img = np.zeros((hh * 8, w * 8, 4), np.uint8); cells = []; pend = set(); bad = 0
    for k, tk in enumerate(tks):
        X, Y = (k % w) * 8, (k // w) * 8; raw = put(img, X, Y, dep, tk, pk)
        if raw is None: bad += 1; continue
        cells.append((X, Y)); pend.add((dep, raw)); drawn.add((dep, tk, pk))
    what = "single tiles x%d under %s" % (len(tks), pals[pk][1])
    if bad: out.skipped.append((what, "%d tiles use colours outside the palette" % bad))
    if cells: out.drawn |= pend; out.save("sweep-single-tiles", img, cells, what)
out.close(); print("images", dict(out.written), "tiles drawn", len(out.drawn), "tile/palette pairs", len(drawn), "skipped", len(out.skipped))

import sys, hashlib, os, collections, glob
G = sys.argv[1]
drawn = set()
for f in glob.glob(G + "/render*/**/drawn_tiles.txt", recursive=True) + glob.glob(G + "/render*/drawn_tiles.txt"):
    for l in open(f):
        d, h = l.split(); drawn.add((int(d), h))
imgs = {}
inv = {}; cls_of = collections.defaultdict(set)
for part in ("main", "prog", "tcg"):
    p = "%s/gfx_items_%s.tsv" % (G, part)
    if not os.path.exists(p): continue
    for l in open(p):
        f, base, a, n, cls, kind, note = l.rstrip("\n").split("\t")
        if kind not in ("tiles4", "tiles8"): continue
        if f not in imgs: imgs[f] = open(f, "rb").read()
        base = int(base, 16); a = int(a, 16); n = int(n); d = imgs[f][a - base:a - base + n]
        dep = 4 if kind == "tiles4" else 8; sz = 32 if dep == 4 else 64
        for i in range(0, n - n % sz, sz):
            raw = d[i:i + sz]
            if dep == 4: px = set(b & 15 for b in raw) | set(b >> 4 for b in raw)
            else: px = set(raw)
            k = (dep, hashlib.sha1(raw).hexdigest()); inv[k] = len(px) == 1; cls_of[k].add(cls.split(":")[0])
nonu = [k for k, u in inv.items() if not u]; uni = [k for k, u in inv.items() if u]
hit = [k for k in nonu if k in drawn]
miss = collections.Counter()
for k in nonu:
    if k not in drawn: miss[sorted(cls_of[k])[0]] += 1
print("%s distinct tiles %d = non-uniform %d + uniform %d (blank or one colour: never keyed); drawn non-uniform %d = %.4f%%" % (G, len(inv), len(nonu), len(uni), len(hit), 100.0 * len(hit) / len(nonu)))
for c, v in miss.most_common(12): print("   missing %6d  %s" % (v, c))

# --cells OUT: which inventory tile each emitted LAYOUT cell shows, for measuring a built pack against the inventory (a tile is
# HD-replaced when the pack answers the key of a cell that shows it). The renders keep no per-cell source, so it is recovered by
# structure: a cell's colour partition (transparent pixels, then pixels grouped by equal RGBA) must equal a drawn tile's index partition
# (index 0, then pixels grouped by equal index) under one of the four flips. Cells with several candidates are written with all of them
# and counted; a cell with no exact match is tried against tiles whose index classes each show one colour (a palette with repeated
# colours); cells with none (another piece overlaps it) are counted.
if "--cells" in sys.argv:
    import numpy as np
    from PIL import Image
    out_p = sys.argv[sys.argv.index("--cells") + 1]
    raw_of = {}
    for part in ("main", "prog", "tcg"):
        p = "%s/gfx_items_%s.tsv" % (G, part)
        if not os.path.exists(p): continue
        for l in open(p):
            f, base, a, n, cls, kind, note = l.rstrip("\n").split("\t")
            if kind not in ("tiles4", "tiles8"): continue
            base = int(base, 16); a = int(a, 16); n = int(n); d = imgs[f][a - base:a - base + n]; sz = 32 if kind == "tiles4" else 64
            for i in range(0, n - n % sz, sz): raw_of.setdefault((4 if sz == 32 else 8, hashlib.sha1(d[i:i + sz]).hexdigest()), d[i:i + sz])
    def sig(vals, zero):   # first-occurrence relabelling, the zero class kept apart
        lab = {}; s = []
        for v in vals:
            if v == zero: s.append(-1)
            else: s.append(lab.setdefault(v, len(lab)))
        return tuple(s)
    def tile_px(dep, raw):
        if dep == 8: return np.frombuffer(raw, np.uint8).reshape(8, 8)
        b = np.frombuffer(raw, np.uint8); return np.stack([b & 15, b >> 4], 1).reshape(8, 8)
    by_sig = collections.defaultdict(set); flips_of = {}
    for k in drawn:
        if k not in raw_of: continue
        px = tile_px(k[0], raw_of[k]); fl4 = []
        for fl in range(4):
            q = px[:, ::-1] if fl & 1 else px
            q = q[::-1, :] if fl & 2 else q
            by_sig[sig(q.reshape(-1).tolist(), 0)].add(k); fl4.append(q.reshape(-1).astype(np.int64))
        flips_of[k] = fl4
    rows = []; pending = []; matched = set()   # pass 1: exact partitions
    for lay in sorted(glob.glob(G + "/render*/**/LAYOUT.tsv", recursive=True)):
        ims = {}
        for l in open(lay):
            if l.startswith("#"): continue
            name, x, y, key = l.rstrip("\n").split("\t"); x, y = int(x), int(y)
            ip = os.path.join(os.path.dirname(lay), name)
            if ip not in ims: ims[ip] = np.asarray(Image.open(ip).convert("RGBA"))
            blk = ims[ip][y:y + 8, x:x + 8].reshape(-1, 4)
            cand = by_sig.get(sig([tuple(p) if p[3] else None for p in blk], None), set())
            matched |= cand; rows.append([os.path.relpath(ip, G), x, y, key, cand])
            if not cand: pending.append((len(rows) - 1, blk.copy()))
    # pass 2: a cell no tile matches exactly, against the tiles no cell matched (a palette with repeated colours: each index class of
    # the tile need only show one colour)
    masks = collections.defaultdict(list)
    for k in drawn:
        if k in flips_of and k not in matched:
            for q in flips_of[k]: masks[(q == 0).tobytes()].append((k, q))
    masks = {m: (np.stack([q for k, q in v]), [k for k, q in v]) for m, v in masks.items()}
    n_coarse = 0
    for r, blk in pending:
        m = (blk[:, 3] == 0).tobytes()
        if m not in masks: continue
        Q, ks = masks[m]
        col = blk.astype(np.int64) @ np.array([1 << 24, 1 << 16, 1 << 8, 1], np.int64)
        pair = np.sort(Q * (1 << 32) + col[None, :], 1); idx = np.sort(Q, 1)
        ok = (1 + (np.diff(pair, axis=1) != 0).sum(1)) == (1 + (np.diff(idx, axis=1) != 0).sum(1))
        cand = {ks[j] for j in np.nonzero(ok)[0]}
        if cand: rows[r][4] = cand; n_coarse += 1
    n_cells = len(rows); n_one = sum(len(r[4]) == 1 for r in rows); n_many = sum(len(r[4]) > 1 for r in rows); n_none = sum(not r[4] for r in rows)
    with open(out_p, "w") as fo:
        fo.write("# image (relative to %s)\tx\ty\ttile_key\tcandidates (depth:sha1, ...)\n" % G)
        for ip, x, y, key, cand in rows: fo.write("%s\t%d\t%d\t%s\t%s\n" % (ip, x, y, key, ",".join("%d:%s" % c for c in sorted(cand))))
    mapped = set().union(*[r[4] for r in rows]) if rows else set()
    print("drawn tiles %d, shown by a cell %d, by none %d" % (len(drawn), len(mapped & drawn), len(drawn - mapped)))
    print("cells %d: one tile %d, several %d, none %d (matched with repeated colours %d) -> %s" % (n_cells, n_one, n_many, n_none, n_coarse, out_p))

# --pack PACK_BIN CELLS.tsv: HD coverage of a built tile pack against the whole static inventory (owner gba #599/#603): a distinct
# inventory tile is HD-replaced when the pack answers the key of a cell that shows it (CELLS.tsv from --cells; the pack read by
# tools/texpack/gba_packbin.py). 'certain' counts a tile only when it is the sole candidate of an answered cell or every cell that may
# show it is answered; 'any' when some answered cell may show it. Per class: distinct tiles, replaced, % of the class.
if "--pack" in sys.argv:
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "texpack"))
    import gba_packbin
    pk_path, cells_p = sys.argv[sys.argv.index("--pack") + 1], sys.argv[sys.argv.index("--pack") + 2]
    plain = gba_packbin.read_pack(pk_path)["plain"]
    any_cov, sole_cov, seen_unans = set(), set(), set(); n_c = n_a = 0
    for l in open(cells_p):
        if l.startswith("#"): continue
        ip, x, y, key, cand = l.rstrip("\n").split("\t")
        ans = int(key, 16) in plain; n_c += 1; n_a += ans
        cs = [(int(c.split(":")[0]), c.split(":")[1]) for c in cand.split(",")] if cand else []
        for c in cs:
            (any_cov if ans else seen_unans).add(c)
        if ans and len(cs) == 1: sole_cov.add(cs[0])
    certain = sole_cov | (any_cov - seen_unans)
    cls1 = lambda k: sorted(cls_of[k])[0]
    tot = collections.Counter(cls1(k) for k in inv); rep_c = collections.Counter(cls1(k) for k in certain if k in inv)
    rep_a = collections.Counter(cls1(k) for k in any_cov if k in inv)
    print("pack %s: %d plain keys; LAYOUT cells answered %d of %d" % (pk_path, len(plain), n_a, n_c))
    print("class\tdistinct\tnon-uniform\tHD-replaced (certain)\t%\tHD-replaced (any)")
    for c in sorted(tot, key=lambda c: -tot[c]):
        nu = sum(1 for k in nonu if cls1(k) == c)
        print("%s\t%d\t%d\t%d\t%.2f%%\t%d" % (c, tot[c], nu, rep_c[c], 100.0 * rep_c[c] / tot[c], rep_a[c]))
    rc, ra = sum(rep_c.values()), sum(rep_a.values())
    print("TOTAL\t%d\t%d\t%d\t%.4f%% of all distinct (%.4f%% of non-uniform)\t%d" % (len(inv), len(nonu), rc, 100.0 * rc / len(inv), 100.0 * rc / len(nonu), ra))

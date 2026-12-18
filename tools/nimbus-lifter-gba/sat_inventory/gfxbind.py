"""gfxbind.py: SA1 code-loaded screens bound through the loader's struct, read in the reference source (src/game/sa1/**.c): within one
function, VAR.tiles = T is drawn with the VAR.palette in effect at that point (set in the block, or earlier in the same function: the
struct is a reused local) and the block's VAR.layout (+ layoutSize). EU symbols -> USA addresses through the content transfer labels.
Writes ASOE78/gfxbind.tsv in litbind.tsv form (tiles, bytes, palette, palette_bytes, map:WxH, evidence)."""
import os, re, collections
root = "/home/charles-ruble/sat-r-src/sa2/src/game/sa1"
# EU symbol -> USA address and size
us = {}
lab = collections.defaultdict(list)
for l in open("ASOE78/labels.tsv"):
    a, t = l.rstrip("\n").split("\t", 1); lab[a].append(t)
size = {}
for l in open("ASOE78/regions_all.tsv"):
    a, n, c = l.rstrip("\n").split("\t"); size.setdefault(a, int(n))
for a, ts in lab.items():
    for t in ts:
        m = re.match(r"EU (\w+) \(", t)
        if m: us.setdefault(m.group(1), (int(a, 16), size.get(a, 0)))
out = []; stat = collections.Counter()
for d, _, fs in os.walk(root):
    for f in fs:
        if not f.endswith(".c"): continue
        p = os.path.join(d, f); L = open(p, errors="replace").read().split("\n")
        pal = {}; 
        for i, l in enumerate(L):
            if re.match(r"^\w[\w\s\*]*\(.*\)\s*$", l) or l.startswith("{") and i and re.match(r"^\w", L[i - 1]):
                pal = {}   # a new function: no palette in effect
            m = re.search(r"(\w+)\.palette\s*=\s*&?(\w+)(?:\[0\])?\s*;", l)
            if m: pal[m.group(1)] = (m.group(2), i + 1)
            m = re.search(r"(\w+)\.tiles\s*=\s*(?:\(\w+\s*\*\))?\s*&?(\w+)(?:\[0\])?\s*;", l)
            if not m: continue
            var, tsym = m.group(1), m.group(2)
            lay = None; lsz = None
            for j in range(i, min(len(L), i + 12)):
                mm = re.search(r"%s\.layout\s*=\s*&?(\w+)(?:\[0\])?\s*;" % var, L[j])
                if mm: lay = mm.group(1)
                mm = re.search(r"%s\.palette\s*=\s*&?(\w+)(?:\[0\])?\s*;" % var, L[j])
                if mm and j > i: pal[var] = (mm.group(1), j + 1)
                if re.search(r"sub_80528AC|\bsub_\w+\(&?%s\)" % var, L[j]): break
            if var not in pal:
                stat["no palette in effect"] += 1; continue
            psym, pline = pal[var]
            if tsym not in us or psym not in us:
                stat["symbol not placed in the USA cart"] += 1; continue
            ta, tn = us[tsym]; pa, pn = us[psym]
            mp = "-"
            if lay and lay in us:
                la, ln = us[lay]; mp = "%08x" % la + (":32x%d" % (ln // 64) if ln % 64 == 0 else (":30x%d" % (ln // 60) if ln % 60 == 0 else ""))
            out.append("%08x\t%d\t%08x\t%d\t%s\tsource %s:%d (palette from line %d)" % (ta, tn, pa, pn, mp, os.path.relpath(p, root), i + 1, pline))
            stat["bound"] += 1
uniq = sorted(set(out))
open("ASOE78/gfxbind.tsv", "w").write("# tiles\tbytes\tpalette\tpalette_bytes\tmap\tevidence\n" + "\n".join(uniq) + "\n")
print(dict(stat), "unique rows", len(uniq))

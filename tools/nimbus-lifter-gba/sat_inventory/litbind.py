"""litbind.py GAME CODE_END: bind code-loaded tiles to a palette and a map named next to them: in one code literal pool
(words within 32 bytes) or in one data-table row (words within 16 bytes). Output GAME/litbind.tsv."""
import sys, struct, collections
G, CE = sys.argv[1], int(sys.argv[2], 16); B = 0x08000000
r = open("/home/charles-ruble/Games/GBA/%s/intake/x/rom.gba" % G, "rb").read()
rows = [l.rstrip("\n").split("\t") for l in open(G + "/regions_all.tsv")]
kind = {}
for a, n, c in rows:
    A = int(a, 16); N = int(n)
    if c in ("direct-tiles", "ui-tiles", "direct-tiles-8bpp", "code-loaded-tiles"): kind.setdefault(A, ("T", N))
    elif c in ("direct-palettes", "ui-palettes", "code-loaded-palettes", "palettes-other"): kind.setdefault(A, ("P", N))
    elif c in ("direct-maps", "code-loaded-maps"): kind.setdefault(A, ("M", N))
for l in open(G + "/extra_regions.tsv") if __import__("os").path.exists(G + "/extra_regions.tsv") else []:
    f = l.split("\t"); k = {"code-loaded-palettes": "P", "direct-palettes": "P", "direct-tiles-8bpp": "T", "direct-maps": "M"}.get(f[2])
    if k: kind.setdefault(int(f[0], 16), (k, int(f[1])))
words = struct.unpack_from("<%dI" % (len(r) // 4), r)
pos = collections.defaultdict(list)
for i, w in enumerate(words):
    if w in kind: pos[w].append(4 * i)
def mapdims(n):
    # a text-BG map is copied whole into 32-entry screen rows (bytes/64 rows), or row by row 30 entries wide (SA1 loaders: CpuSet 30 hw)
    if n % 64 == 0: return "32x%d" % (n // 64)
    if n % 60 == 0: return "30x%d" % (n // 60)
    return ""
out = []; stat = collections.Counter()
for t, (k, n) in sorted(kind.items()):
    if k != "T": continue
    best = None
    for p in pos.get(t, []):
        win = 32 if p < CE - B else 16
        near = [(words[j // 4], j) for j in range(max(0, p - win), min(len(r) - 3, p + win + 4), 4) if words[j // 4] in kind and j != p]
        P = sorted(set(w for w, j in near if kind[w][0] == "P")); M = sorted(set(w for w, j in near if kind[w][0] == "M"))
        if len(P) == 1 and len(M) <= 1:
            best = (P[0], M[0] if M else 0, p, "code literal pool" if p < CE - B else "data table row"); break
    if best:
        stat["bound"] += 1
        out.append("%08x\t%d\t%08x\t%d\t%s\t%s at %08x" % (t, n, best[0], kind[best[0]][1], (("%08x" % best[1]) + ((":" + mapdims(kind[best[1]][1])) if mapdims(kind[best[1]][1]) else "")) if best[1] else "-", best[3], B + best[2]))
    else:
        stat["unbound"] += 1
open(G + "/litbind.tsv", "w").write("# tiles\tbytes\tpalette\tpalette_bytes\tmap\tevidence\n" + "\n".join(out) + "\n")
print(G, dict(stat))

"""unexpl.py GAME: split the final game-data bytes by provenance; write GAME/unexplained.tsv (Marrow's standard: no decoder reached
them; named by a reference label only)."""
import sys, collections, re
G = sys.argv[1]; B = 0x08000000
N = {"ASOE78": 8388608, "B3SE78": 16777216, "A2NE78": 16777216}[G]
fin = [l.rstrip("\n").split("\t") for l in open(G + "/final_regions.tsv") if not l.startswith("#")]
gd = bytearray(N)
for a, n, c in fin:
    if c in ("game-data", "text"): gd[int(a, 16) - B:int(a, 16) - B + int(n)] = b"\1" * int(n)
# provenance: first claim among regions_all rows (+ extra) for each byte
lab = collections.defaultdict(list)
for l in open(G + "/labels.tsv"):
    a, t = l.rstrip("\n").split("\t", 1); lab[a].append(t)
seen = collections.Counter(); prov = {}
IDENT = {  # blobs with no code use that were identified by content and the table that points at them
    "ASOE78": {"gUnknown_08487358", "gUnknown_08487BBC", "gUnknown_0848872C", "gUnknown_08489308", "gUnknown_08489F5C", "gUnknown_0848ADB4", "gUnknown_0848BA80"},
    "B3SE78": {"gUnknown_080DC4B4", "gUnknown_080DD164", "gUnknown_080DDEF4", "gUnknown_080DEDD4", "gUnknown_080DFC64", "gUnknown_080E0D94", "gUnknown_080E1E04"}}.get(G, set())
out = collections.Counter(); rows = []
claimed = bytearray(N)
import os
if os.path.exists(G + "/extra_regions.tsv"):   # extra regions claim first, as in final.py
    for l in open(G + "/extra_regions.tsv"):
        f = l.rstrip("\n").split("\t"); A = int(f[0], 16) - B
        for j in range(max(0, A), min(N, A + int(f[1]))): claimed[j] = 1
for l in open(G + "/regions_all.tsv"):
    a, n, c = l.rstrip("\n").split("\t"); k = seen[a]; seen[a] += 1; t = lab[a][k] if k < len(lab[a]) else ""
    A = int(a, 16) - B; n = int(n)
    m = re.search(r"EU (\w+)", t); sym = m.group(1) if m else ""
    if c.startswith("gap:"): kind = "size-differing gap leftover"
    elif c == "undecoded-no-use" and sym not in IDENT: kind = "label only, no code use"
    else: kind = None
    for j in range(max(0, A), min(N, A + n)):
        if claimed[j]: continue
        claimed[j] = 1
        if gd[j] and kind:
            out[kind] += 1; rows.append((j, kind, sym or t[:60]))
# merge rows into regions
reg = []
for j, kind, s in rows:
    if reg and reg[-1][0] + reg[-1][1] == j and reg[-1][2] == kind and reg[-1][3] == s: reg[-1][1] += 1
    else: reg.append([j, 1, kind, s])
open(G + "/unexplained.tsv", "w").write("# rom\tbytes\twhy\tlabel\n" + "".join("%08x\t%d\t%s\t%s\n" % (B + a, n, k, s) for a, n, k, s in reg))
print(G, dict(out), "regions", len(reg), "total", sum(out.values()))

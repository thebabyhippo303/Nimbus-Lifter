import sys, os, re, collections
root, D = sys.argv[1], sys.argv[2]
syms = [l.rstrip("\n").split("\t") for l in open(D + "/symbols.tsv") if not l.startswith("#")]
want = {s[4]: s for s in syms if "baserom" in s[5]}
files = []
for sub in ("src", "asm", "include"):
    for d, _, fs in os.walk(os.path.join(root, sub)):
        for f in fs:
            if f.endswith((".c", ".h", ".s", ".inc")) and "/sa2/" not in os.path.join(d, f).replace(root, ""):
                files.append(os.path.join(d, f))
uses = collections.defaultdict(list)
rx = re.compile(r"\b(gUnknown_[0-9A-Fa-f]{8}|g[A-Za-z0-9_]+|s[A-Z][A-Za-z0-9_]+)\b")
for p in files:
    try: L = open(p, errors="replace").read().split("\n")
    except: continue
    for i, l in enumerate(L):
        for m in rx.finditer(l):
            n = m.group(1)
            if n in want and "extern" not in l and not l.strip().startswith((".global", "C_DECL")) and not re.match(r"^\s*(C_DECL\()?%s\)?:" % n, l):
                ctx = " | ".join(x.strip() for x in L[max(0, i - 2):i + 3])
                uses[n].append((os.path.relpath(p, root), i + 1, l.strip(), ctx))
def cls(n):
    u = uses.get(n, [])
    s = " ".join(x[2] for x in u)
    if not u: return "no-use"
    if re.search(r"CopyObjPalette\w*\(\s*&?" + n + r"|CopyPalette\w*\(\s*&?" + n + r"|\.palette\s*=\s*&?" + n + r"|pal\w*\s*=\s*&?" + n + r"\b(?!\[)|DmaCopy\w*\([^,]*,\s*&?" + n + r"[^,]*,\s*[^,]*PLTT", s): return "palette"
    if re.search(r"(?:\.|->)tiles\s*=\s*&?" + n + r"|tiles\s*=\s*&?" + n + r"\b|gfx\w*(?:\.|->)src\s*=\s*&?" + n + r"|graphics(?:\.|->)src\s*=\s*&?" + n + r"|DmaCopy\w*\([^,]*,\s*&?" + n + r"[^,]*,\s*[^,]*(VRAM|BG_CHAR|OBJ_VRAM)", s): return "tiles"
    if re.search(r"\.(layout|map)\s*=\s*&?" + n + r"|BG_SCREEN|tilemap\s*=\s*&?" + n, s): return "map"
    if re.search(r"\.anim\b|\.variant\b|numTiles|anim\s*=|variant\s*=", s): return "anim-info"
    return "other"
with open(D + "/baserom_usage.tsv", "w") as o:
    c = collections.Counter(); cb = collections.Counter()
    for n, s in sorted(want.items(), key=lambda x: x[1][0]):
        k = cls(n); c[k] += 1; cb[k] += int(s[1])
        u = uses.get(n, [])
        o.write("%s\t%s\t%s\t%s\t%s\t%s\n" % (s[0], s[1], n, k, s[3], " || ".join("%s:%d %s" % (x[0], x[1], x[2][:120]) for x in u[:3])))
for k in c: print("%-10s %4d %8d" % (k, c[k], cb[k]))

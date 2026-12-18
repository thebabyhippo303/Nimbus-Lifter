import re, sys, collections
m = open(sys.argv[1]).read().split("\n")
rows = []; inrom = False
pend = None
for i, l in enumerate(m):
    if l.startswith("ROM "): inrom = True; continue
    if not inrom: continue
    if l.startswith("/DISCARD/") or (l and not l.startswith(" ") and not l.startswith("ROM")) and inrom and rows: 
        if l.strip().startswith(".") or l.startswith("OUTPUT"): break
    mm = re.match(r"^ (\.\S+|\*fill\*|COMMON)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s*(.*)$", l)
    if not mm:
        mm2 = re.match(r"^ (\.\S+)$", l)
        if mm2: pend = mm2.group(1); continue
        mm3 = re.match(r"^\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S.*)$", l)
        if pend and mm3: rows.append((pend, int(mm3.group(1),16), int(mm3.group(2),16), mm3.group(3))); pend=None
        continue
    pend = None
    rows.append((mm.group(1), int(mm.group(2),16), int(mm.group(3),16), mm.group(4)))
rows = [r for r in rows if 0x08000000 <= r[1] < 0x0a000000 and r[2] > 0]
rows.sort(key=lambda r: r[1])
tot = collections.Counter()
for s, a, n, f in rows: tot[s] += n
print(len(rows), dict(tot), sum(tot.values()), "%08x" % (rows[-1][1]+rows[-1][2]))
# gaps/overlaps
end = 0x08000000; gaps = 0
for s, a, n, f in rows:
    if a > end: gaps += a - end
    end = max(end, a + n)
print("gaps", gaps)
with open(sys.argv[2], "w") as o:
    for r in rows: o.write("%08x\t%d\t%s\t%s\n" % (r[1], r[2], r[0], r[3]))

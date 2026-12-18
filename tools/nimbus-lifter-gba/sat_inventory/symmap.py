import sys, collections, bisect, os
D = sys.argv[1]
secs = [l.rstrip("\n").split("\t") for l in open(D + "/sections.tsv")]
secs = [(int(a,16), int(n), s, f) for a, n, s, f in secs]
syms = []
for l in open(D + "/sa2.nm"):
    p = l.split()
    if not p[0].startswith("08") or len(p[0]) != 8: continue
    a = int(p[0],16)
    if len(p) == 4: syms.append((a, int(p[1],16), p[2], p[3]))
    else: syms.append((a, None, p[1], p[2]))
syms.sort(key=lambda x: (x[0], x[3]))
keys = [x[0] for x in syms]
inc = collections.defaultdict(list)
for l in open(D + "/incbins.tsv"):
    n, m, path = l.rstrip("\n").split("\t"); inc[n].append(path)
# per section: symbols inside, extents to the next symbol (or the size given), leftover bytes
rows = []
for a, n, s, f in secs:
    i = bisect.bisect_left(keys, a); j = bisect.bisect_left(keys, a + n)
    inside = [x for x in syms[i:j] if not x[3].startswith("$")]
    # dedupe same address: keep the one with a size, else first
    byaddr = collections.OrderedDict()
    for x in inside:
        if x[0] not in byaddr or (byaddr[x[0]][1] is None and x[1] is not None): byaddr[x[0]] = x
    lst = list(byaddr.values())
    cur = a
    for k, (sa, sz, t, nm) in enumerate(lst):
        if sa > cur: rows.append((cur, sa - cur, s, f, "(no symbol)", ""))
        end = lst[k+1][0] if k + 1 < len(lst) else a + n
        rows.append((sa, end - sa, s, f, nm, ";".join(inc.get(nm, []))))
        cur = end
    if cur < a + n: rows.append((cur, a + n - cur, s, f, "(no symbol)", ""))
with open(D + "/symbols.tsv", "w") as o:
    o.write("# rom_address\tbytes\tsection\tobject\tsymbol\tincbin\n")
    for r in rows: o.write("%08x\t%d\t%s\t%s\t%s\t%s\n" % r)
print(len(rows), sum(r[1] for r in rows))

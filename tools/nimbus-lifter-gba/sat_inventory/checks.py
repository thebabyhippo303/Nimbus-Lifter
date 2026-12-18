import sys, struct, collections, math
G = sys.argv[1]; B = 0x08000000
r = open("/home/charles-ruble/Games/GBA/%s/intake/x/rom.gba" % G, "rb").read()
words = collections.Counter(struct.unpack_from("<%dI" % (len(r) // 4), r))
rows = [l.rstrip("\n").split("\t") for l in open(G + "/unexplained.tsv") if not l.startswith("#")]
out = []; flag = 0
for a, n, why, lab in rows:
    A = int(a, 16); n = int(n); d = r[A - B:A - B + n]
    hw = struct.unpack_from("<%dH" % (n // 2), d) if n >= 2 else ()
    b15 = sum(1 for x in hw if not x & 0x8000) / len(hw) if hw else 0
    c = collections.Counter(d); ent = -sum(v / n * math.log2(v / n) for v in c.values()) if n else 0
    refs = sum(v for w, v in words.items() if A <= w < A + n)
    palish = n >= 32 and n % 2 == 0 and b15 == 1.0 and ent > 3.0
    if palish: flag += 1
    out.append("%s\t%d\t%s\t%s\tbit15-clear %.2f, entropy %.2f, ROM words pointing in %d%s\n" % (a, n, why, lab, b15, ent, refs, ", PALETTE-LIKE" if palish else ""))
open(G + "/unexplained.tsv", "w").write("# rom\tbytes\twhy\tlabel\tchecks\n" + "".join(out))
print(G, len(out), "palette-like", flag)
for l in out:
    if "PALETTE-LIKE" in l: print("  ", l.rstrip())

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Report for psp_sampler.c: samples per module and top symbols (nm of each module; no game bytes are read).
usage: psp_sampler_report.py SAMPLES [TOP]"""
import bisect, collections, struct, subprocess, sys

def main(path, top=40):
    raw = open(path, "rb").read()
    n = struct.unpack_from("<Q", raw, 0)[0]
    pcs = struct.unpack_from("<%dQ" % n, raw, 8)
    maps = []
    for l in open(path + ".maps"):
        f = l.split()
        if len(f) >= 6 and "x" in f[1]:
            lo, hi = (int(x, 16) for x in f[0].split("-"))
            maps.append((lo, hi, int(f[2], 16), f[5]))
    maps.sort()
    syms = {}
    def symtab(mod):
        if mod not in syms:
            out = subprocess.run(["nm", "-C", "--defined-only", mod], capture_output=True, text=True).stdout
            t = sorted((int(a, 16), s) for a, _k, s in (l.split(None, 2) for l in out.splitlines() if len(l.split(None, 2)) == 3))
            syms[mod] = ([a for a, _ in t], [s for _, s in t])
        return syms[mod]
    bymod, bysym = collections.Counter(), collections.Counter()
    starts = [m[0] for m in maps]
    for pc in pcs:
        k = bisect.bisect(starts, pc) - 1
        if k < 0 or pc >= maps[k][1]:
            bymod["?"] += 1; continue
        lo, hi, off, mod = maps[k]
        bymod[mod] += 1
        # file offset -> symbol value: works for the usual PIE/.so layouts where vaddr == file offset in text
        a = pc - lo + off
        addrs, names = symtab(mod)
        j = bisect.bisect(addrs, a) - 1
        bysym[(mod.split("/")[-1], names[j] if j >= 0 else "?")] += 1
    print("samples", n)
    for m, c in bymod.most_common():
        print("%6.2f%% %s" % (100.0 * c / n, m))
    for (m, s), c in bysym.most_common(top):
        print("%6.2f%% %-28s %s" % (100.0 * c / n, m, s))

if __name__ == "__main__":
    main(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 40)

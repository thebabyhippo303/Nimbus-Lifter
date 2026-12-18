#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Census over main .text + overlays.  Emits derived text only.

  census_all.py EBOOT ISO OVERLAYS.tsv OUTDIR
Writes OUTDIR/census.txt, vfpu_words.tsv, unknown_words.tsv, hazards.txt.
"""
import os
import sys
from collections import Counter, defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import allegrex as A  # noqa: E402
import extract_code  # noqa: E402


def main(eboot, iso, tsv, outdir, scope="all"):
    os.makedirs(outdir, exist_ok=True)
    ranges = extract_code.load_ranges(eboot, iso, tsv)
    if scope != "all":
        ranges = [r for r in ranges if r[0].startswith(scope)]
    kinds, mns = Counter(), Counter()
    vwords = {}      # word -> [first pc, count, regions set]
    uwords = {}
    cop0, sysc = [], []
    haz = Counter()
    hz_ex = defaultdict(list)
    lwlr = Counter()
    total = 0
    for label, base, data in ranges:
        insns = list(A.decode_blob(data, base))
        total += len(insns)
        prev = None
        for k, ins in enumerate(insns):
            kinds[ins.kind] += 1
            mns[ins.mnemonic] += 1
            if (ins.kind == "vfpu" and ins.mnemonic == "UNKNOWN-VFPU") or ins.kind == "unknown":
                d = vwords if ins.kind == "vfpu" else uwords
                e = d.get(ins.word)
                if e is None:
                    d[ins.word] = [ins.pc, 1, {label}, ins.extra.get("why", "")]
                else:
                    e[1] += 1
                    e[2].add(label)
            if ins.kind in ("cop0",) or ins.mnemonic in ("syscall", "break"):
                (sysc if ins.kind == "syscall" else cop0).append((label, ins.pc, ins.text))
            if ins.likely:
                haz["branch_likely"] += 1
            if ins.delay_slot:
                haz["branch_or_jump_total"] += 1
                if k + 1 < len(insns):
                    ds = insns[k + 1]
                    if ds.delay_slot:
                        haz["delayslot_is_branch_or_jump"] += 1
                        hz_ex["ds_branch"].append((label, ins.pc))
                    if ds.mnemonic in ("jr", "jal", "jalr", "j"):
                        haz["delayslot_is_jump"] += 1
                    if ds.kind == "unknown" or ds.kind == "vfpu":
                        haz["delayslot_is_unknown_or_vfpu"] += 1
                    if ds.kind == "mem" and ds.is_load:
                        haz["delayslot_is_load"] += 1
                    if ds.kind == "syscall":
                        haz["delayslot_is_syscall"] += 1
                    if ins.likely and ds.kind != "nop":
                        haz["likely_with_nonnop_slot"] += 1
                    if ds.kind == "nop":
                        haz["delayslot_nop"] += 1
            if ins.mnemonic in ("lwl", "lwr", "swl", "swr"):
                lwlr[ins.mnemonic] += 1
                if prev is not None and {prev.mnemonic, ins.mnemonic} == (
                        {"lwl", "lwr"} if ins.mnemonic in ("lwl", "lwr") else {"swl", "swr"}) \
                        and prev.rs == ins.rs and prev.rt == ins.rt \
                        and abs((prev.imm or 0) - (ins.imm or 0)) == 3:
                    haz["pair_" + ins.mnemonic[1:]] += 1
            prev = ins
    with open(os.path.join(outdir, "census.txt"), "w") as f:
        p = lambda *a: print(*a, file=f)
        p("ranges:")
        for l, b, d in ranges:
            p("  %-14s base=0x%08x words=%d" % (l, b, len(d) // 4))
        p("total words: %d" % total)
        p("\n== class counts ==")
        for k, n in kinds.most_common():
            p("%-10s %9d %6.2f%%" % (k, n, 100.0 * n / total))
        p("\n== mnemonic histogram ==")
        for k, n in mns.most_common():
            p("%-14s %9d" % (k, n))
        p("\n== hazards/density ==")
        for k, n in sorted(haz.items()):
            p("%-34s %9d" % (k, n))
        p("lwl/lwr/swl/swr: " + str(dict(lwlr)))
        p("\n== syscall/break ==")
        for x in sysc:
            p("  %s 0x%08x %s" % x)
        p("\n== cop0 / system ==")
        for x in cop0:
            p("  %s 0x%08x %s" % x)
        p("\nunknown distinct=%d total=%d" % (len(uwords), sum(v[1] for v in uwords.values())))
        p("vfpu distinct=%d total=%d" % (len(vwords), sum(v[1] for v in vwords.values())))
    for name, d in (("vfpu_words.tsv", vwords), ("unknown_words.tsv", uwords)):
        with open(os.path.join(outdir, name), "w") as f:
            f.write("word\tfirst_pc\tcount\tregions\twhy\n")
            for w, (pc, n, rg, _t) in sorted(d.items(), key=lambda kv: -kv[1][1]):
                f.write("0x%08x\t0x%08x\t%d\t%s\t%s\n" % (w, pc, n, ",".join(sorted(rg)), _t))
    with open(os.path.join(outdir, "hazards.txt"), "w") as f:
        for k, v in hz_ex.items():
            for x in v[:200]:
                f.write("%s %s 0x%08x\n" % (k, x[0], x[1]))


if __name__ == "__main__":
    main(*sys.argv[1:6])

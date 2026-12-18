#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""VFPU evidence harvest over main .text + overlays; derived text only.

  vfpu_evidence.py EBOOT ISO OVERLAYS.tsv OUTDIR
Writes OUTDIR/vfpu_mnemonics.tsv, vfpu_histogram.tsv, vfpu_checks.txt,
vfpu_gaps.tsv.
"""
import os
import sys
from collections import Counter, defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import allegrex as A  # noqa: E402
import extract_code  # noqa: E402

DATA_OPS = None


def is_vfpu(i):
    return "vfpu" in i.extra and not i.extra["vfpu"].get("unknown")


def main(eboot, iso, tsv, out):
    os.makedirs(out, exist_ok=True)
    ranges = extract_code.load_ranges(eboot, iso, tsv)
    mn = Counter()
    mn_run = Counter()     # in a run of >=3 consecutive decoded VFPU insns
    mn_first = {}
    mn_text = {}
    invalid = Counter()
    hist = Counter()       # (op, bits25..21) -> n
    words_by_op = Counter()
    unk = {}
    pfx = Counter()
    pfx_followed = Counter()
    pfx_spare = Counter()
    wb = Counter()
    ccreg = Counter()
    mem_align = Counter()
    pfx_pending = []
    total_v = 0
    for label, base, data in ranges:
        ins = list(A.decode_blob(data, base))
        flags = [is_vfpu(i) for i in ins]
        for k, i in enumerate(ins):
            w = i.word
            op = w >> 26
            if op in A.VFPU_SLOTS:
                total_v += 1
                words_by_op[op] += 1
                hist[(op, (w >> 21) & 31)] += 1
            if i.extra.get("vfpu", {}).get("unknown"):
                e = unk.get(w)
                if e is None:
                    unk[w] = [i.pc, 1, label]
                else:
                    e[1] += 1
                continue
            if not flags[k]:
                continue
            m = i.mnemonic
            mn[m] += 1
            mn_first.setdefault(m, i.pc)
            mn_text.setdefault(m, i.text)
            lo, hi = max(0, k - 2), min(len(ins), k + 3)
            # run: this insn plus >=2 VFPU neighbours in window
            if sum(flags[lo:hi]) >= 3:
                mn_run[m] += 1
            vi = i.extra["vfpu"]
            for o in vi["operands"]:
                if not o["valid"]:
                    invalid[(m, o["role"])] += 1
            if m in ("vpfxs", "vpfxt", "vpfxd"):
                p = vi["prefix"]
                pfx[m] += 1
                if p["spare"]:
                    pfx_spare[m] += 1
                nxt = None
                for j in range(k + 1, min(len(ins), k + 5)):
                    if flags[j] and ins[j].mnemonic not in ("vpfxs", "vpfxt", "vpfxd"):
                        nxt = ins[j].mnemonic
                        break
                pfx_followed[m + (" ->vfpu-op" if nxt else " ->none")] += 1
            if m == "sv.q":
                wb[vi["fields"]["wb"]] += 1
            if m in ("mfvc", "mtvc"):
                ccreg[(m, vi["ccreg"])] += 1
            if i.is_load or i.is_store:
                mem_align[(m, (i.imm or 0) & (i.mem_size - 1))] += 1
    with open(os.path.join(out, "vfpu_mnemonics.tsv"), "w") as f:
        f.write("mnemonic\tcount\tcount_in_vfpu_runs\tfirst_pc\texample\n")
        for m, n in mn.most_common():
            f.write("%s\t%d\t%d\t0x%08x\t%s\n" % (m, n, mn_run[m], mn_first[m], mn_text[m]))
    with open(os.path.join(out, "vfpu_histogram.tsv"), "w") as f:
        f.write("major_op\tbits25_21\tcount\n")
        for (op, s), n in sorted(hist.items()):
            f.write("0x%02x\t%d\t%d\n" % (op, s, n))
    with open(os.path.join(out, "vfpu_gaps.tsv"), "w") as f:
        f.write("word\tpc\tcount\tfirst_pc\tregion\n")
        for w, (pc, n, lab) in sorted(unk.items(), key=lambda kv: -kv[1][1]):
            f.write("0x%08x\t0x%08x\t%d\t0x%08x\t%s\n" % (w, pc, n, pc, lab))
    with open(os.path.join(out, "vfpu_checks.txt"), "w") as f:
        p = lambda *a: print(*a, file=f)
        p("vfpu-slot words total: %d" % total_v)
        p("decoded: %d  unknown: %d (%d distinct)" %
          (sum(mn.values()), sum(v[1] for v in unk.values()), len(unk)))
        p("by major opcode: " + " ".join("0x%02x:%d" % kv for kv in sorted(words_by_op.items())))
        p("\ninvalid-alignment operands (mnemonic, role): %d" % sum(invalid.values()))
        for k, n in invalid.most_common(40):
            p("  %s %s %d" % (k[0], k[1], n))
        p("\nprefix counts: %s" % dict(pfx))
        p("prefix spare (reserved) bits non-zero: %s" % dict(pfx_spare))
        p("prefix followed within 4 insns by a vfpu op: %s" % dict(pfx_followed))
        p("\nsv.q wb flag values: %s" % dict(wb))
        p("\nmfvc/mtvc ccreg values:")
        for k, n in sorted(ccreg.items()):
            p("  %s %d: %d" % (k[0], k[1], n))
        p("\nmemory offset misalignment (mnemonic, off mod size): %s" %
          {k: v for k, v in mem_align.items() if k[1]})
        al = {k[0]: v for k, v in mem_align.items() if not k[1]}
        p("aligned memory ops: %s" % al)


if __name__ == "__main__":
    main(*sys.argv[1:5])

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Instruction census for a raw little-endian Allegrex code blob.

  python3 census.py BLOB --base 0x08804000 [--offset N] [--length N]
                    [--gaps VFPU_GAPS.tsv] [--top 40]
  python3 census.py --synth 200000 --base 0x08800000     # generated corpus

Prints: instruction class counts, mnemonic histogram, unknown-opcode list
(top N words by count) and a VFPU opcode histogram (major opcode / group,
sub-field).  VFPU words are also written to the gaps TSV (word, pc, count)
because their sub-encodings are not yet decoded.
"""
import argparse
import os
import random
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import allegrex as A  # noqa: E402


def synth(n, seed=1):
    """Generated corpus: random words biased toward plausible code."""
    rng = random.Random(seed)
    ops = [0, 0, 0, 8, 9, 9, 9, 0xC, 0xD, 0xF, 0x23, 0x23, 0x2B, 0x2B, 0x20,
           0x24, 0x28, 0x4, 0x5, 0x2, 0x3, 0x11, 0x31, 0x39, 0x1F, 0x32,
           0x36, 0x3A, 0x3E, 0x18, 0x19, 0x1B, 0x34, 0x37, 0x3C, 0x3F]
    out = bytearray()
    for _ in range(n):
        w = (rng.getrandbits(26)) | (rng.choice(ops) << 26)
        out += w.to_bytes(4, "little")
    return bytes(out)


def run(data, base, top, gaps_path, out=sys.stdout):
    kinds, mns, unk, vf = Counter(), Counter(), Counter(), Counter()
    gaplog = {}
    total = 0
    for ins in A.decode_blob(data, base):
        total += 1
        kinds[ins.kind] += 1
        mns[ins.mnemonic] += 1
        if ins.kind == "unknown":
            unk[ins.word] += 1
        elif ins.kind == "vfpu":
            v = ins.extra["vfpu"]
            vf[(v.get("base", "-"), ins.mnemonic, ins.word >> 26)] += 1
            if ins.mnemonic == "UNKNOWN-VFPU":
                A.record_vfpu_gap(ins.word, ins.pc, gaplog)
    p = lambda *a: print(*a, file=out)
    p("instructions: %d (%d bytes)" % (total, total * 4))
    p("\n== class counts ==")
    for k, n in kinds.most_common():
        p("%-10s %9d  %5.1f%%" % (k, n, 100.0 * n / max(total, 1)))
    p("\n== mnemonic histogram ==")
    for k, n in mns.most_common():
        p("%-12s %9d" % (k, n))
    p("\n== unknown opcodes: %d distinct words, %d total ==" %
      (len(unk), sum(unk.values())))
    by_op = Counter()
    for w, n in unk.items():
        by_op[w >> 26] += n
    p("by major opcode: " + " ".join("%02x:%d" % kv for kv in sorted(by_op.items())))
    for w, n in unk.most_common(top):
        p("  0x%08x  x%d  op=%02x" % (w, n, w >> 26))
    p("\n== VFPU histogram (base, mnemonic, major opcode) ==")
    for (c, m, s), n in sorted(vf.items(), key=lambda kv: -kv[1]):
        p("%-10s %-14s op=%02x %9d" % (c, m, s, n))
    if gaps_path:
        A.write_vfpu_gaps(gaps_path, gaplog)
        p("\nwrote %d VFPU gap words -> %s" % (len(gaplog), gaps_path))
    return total


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("blob", nargs="?")
    ap.add_argument("--base", default="0x08804000")
    ap.add_argument("--offset", type=lambda s: int(s, 0), default=0)
    ap.add_argument("--length", type=lambda s: int(s, 0), default=None)
    ap.add_argument("--synth", type=int, default=0)
    ap.add_argument("--gaps", default=None)
    ap.add_argument("--top", type=int, default=40)
    a = ap.parse_args(argv)
    base = int(a.base, 0)
    if a.synth:
        data = synth(a.synth)
    elif a.blob:
        with open(a.blob, "rb") as fh:
            fh.seek(a.offset)
            data = fh.read(a.length)
    else:
        ap.error("need BLOB or --synth N")
    run(data, base, a.top, a.gaps)


if __name__ == "__main__":
    main()

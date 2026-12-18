#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Turn runtime NO_ENTRY traps from host boot logs into strong discovery seeds (the relift loop).

The generated dispatcher calls nimbus_psp_trap(c, NIMBUS_PSP_TRAP_NO_ENTRY, target, c->r[31]); the host logs it as
  LOUD TRAP kind 5 (NO_ENTRY) pc <target> word <ra> image <region> ... ra <ra> ...
This script appends one line per new (region, target) to the seeds TSV used by `lift.py --seeds`:
  <address>\t<region>\thost-missing-entry\t<note>
Existing seeds are kept; a seed that is already present is reported (it means discovery accepted the seed but the
entry is still missing: a lifter bug, not a discovery gap).  Exit code 0 = new seeds added, 1 = nothing new.

Relift loop (mini PC; every step deterministic):
  1. boot:     CORE=<core.so> host-n6/psp_tools/boot-psp.sh OUT 600 [--pad ...]
  2. seeds:    python3 -I MASTER-TOOL-MIRROR/tools/psprecomp/seeds_from_log.py MASTER-TOOL-MIRROR/tools/psprecomp/seeds/ULUS10537.tsv OUT/boot.log
  3. re-lift:  python3 -I MASTER-TOOL-MIRROR/tools/psprecomp/lift.py --main ... --iso ... --overlays-tsv ... --out LIFT --tus 64 \\
                 --seeds MASTER-TOOL-MIRROR/tools/psprecomp/seeds/ULUS10537.tsv
  4. build:    MASTER-TOOL-MIRROR/tools/psprecomp/build_lifted.sh LIFT/split -O1 LIFT/build-O1
  5. repeat from 1 with the new core until step 2 adds nothing (MASTER-TOOL-MIRROR/tools/psprecomp/relift_loop.sh does 1-5).
usage: seeds_from_log.py SEEDS.tsv BOOT.log [BOOT.log ...]
"""
import re
import sys

TRAP = re.compile(r"LOUD TRAP kind 5 \(NO_ENTRY\) pc ([0-9a-fA-F]{8}) word ([0-9a-fA-F]{8})(?: \(= caller r31\))? image (\S+)")


def norm(region):
    """ov_0053b000 (ADR-4 name) and ov53b000 (image name, as the host logs it) are the same region."""
    if region.startswith("ov_"):
        return "ov%x" % int(region[3:], 16)
    return region


def main(argv):
    if len(argv) < 3:
        sys.exit(__doc__)
    seeds_path = argv[1]
    have = set()
    try:
        for l in open(seeds_path):
            f = l.rstrip("\n").split("\t")
            if l.startswith("#") or len(f) < 2:
                continue
            if len(f[0]) == 8:
                have.add((norm(f[1]), f[0].lower()))
            else:
                have.add((norm(f[0]), f[1].lower()))
    except FileNotFoundError:
        open(seeds_path, "w").write("#address\tregion\tkind\tnote\n")
    new = []
    for log in argv[2:]:
        for l in open(log, errors="replace"):
            m = TRAP.search(l)
            if not m:
                continue
            pc, ra, region = m.group(1).lower(), m.group(2).lower(), norm(m.group(3))
            if (region, pc) in have:
                print("already seeded and still missing: %s %s (ra %s) -> lifter problem" % (region, pc, ra))
                continue
            have.add((region, pc))
            new.append("%s\t%s\thost-missing-entry\tNO_ENTRY at runtime (%s), ra %s\n" % (pc, region, log, ra))
    with open(seeds_path, "a") as fh:
        fh.writelines(new)
    for n in new:
        print("new seed: " + n.rstrip())
    return 0 if new else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))

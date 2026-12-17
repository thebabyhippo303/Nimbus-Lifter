#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""gp_writers_scan.py FUNCS_DIR [--check PROFILE_WRITERS.txt] > WRITERS.txt

Static list of the generated functions whose stores can reach hardware registers at a compile-time address: every
function (func_X / loop_X / func_X_orig body) whose code forms a 0xCC00xxxx / 0xCC01xxxx constant (lis 0xCC00 / 0xCC01,
printed -13312 / -13311; the gather pipe is 0xCC010000 - 0x8000) or holds a gpbatch block (sagas_gp_buf). gpprof.py keeps the gather-pipe check
in the files that define one of them and drops it everywhere else.

Sagas made this list from a training run instead (SAGAS_FM_DIAG=1: every faulting store counted by site,
tools/cg/gp_writers_GZEE70.txt). A store through a pointer loaded at run time is not visible here: it faults and the
host emulates it exactly, and with Direct GX the gate's FIFO-byte count names any such gather-pipe store. --check
prints how a profile list compares (recall of the static scan) to stderr.
"""
import argparse, os, re, sys

ap = argparse.ArgumentParser()
ap.add_argument('funcs'); ap.add_argument('--check')
a = ap.parse_args()
DEF = re.compile(r'^(?:static )?(?:inline )?(?:__attribute__\(\([^)]*\)\) )*(?:void|int) ((?:func|loop)_[0-9A-F]{8}\w*)\(CPUState\* (?:__restrict )?ctx\) \{', re.M)
# 0xCC00xxxx / 0xCC01xxxx as a constant, or the high half formed by lis (DolRecomp prints its operand signed:
# 0xCC00 = -13312, 0xCC01 = -13311; C form ((u32)(s32)(-13311) << 16))
HW = re.compile(r'0x[Cc][Cc]0[01][0-9A-Fa-f]{4}u?\b|: lis\s+r\d+, -1331[12]\b|\(u32\)\(s32\)\(-1331[12]\) << 16')
out = set()
for f in sorted(os.listdir(a.funcs)):
    if not (f.startswith('func_') and f.endswith('.c')):
        continue
    t = open(os.path.join(a.funcs, f), errors='surrogateescape').read()
    defs = [(m.start(), m.group(1)) for m in DEF.finditer(t)]
    for i, (at, name) in enumerate(defs):
        body = t[at:defs[i + 1][0] if i + 1 < len(defs) else len(t)]
        if HW.search(body) or 'sagas_gp_buf' in body:
            out.add(name)
for n in sorted(out):
    print(n)
if a.check:
    prof = {w.strip() for w in open(a.check) if w.strip()}
    where = {}                                  # function / loop body -> the file that defines it
    for f in sorted(os.listdir(a.funcs)):
        if f.startswith('func_') and f.endswith('.c'):
            for m in DEF.finditer(open(os.path.join(a.funcs, f), errors='surrogateescape').read()):
                where.setdefault(m.group(1), f)
    static_files = {where[n] for n in out if n in where}
    miss = sorted(p for p in prof if where.get(p) not in static_files)
    print(f'gp_writers_scan: {len(out)} static writers in {len(static_files)} files; profile list {len(prof)}: '
          f'{len(prof) - len(miss)} defined in a statically found file, {len(miss)} not: '
          + ' '.join(f'{p}({where.get(p, "no file")})' for p in miss), file=sys.stderr)

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""dtk_to_hymap.py SYMBOLS.txt [--extra MAP]... [--report] > GAME.map

Writes the function map hy_emit reads ("ADDR SIZE NAME" per line, hex, sorted) from a dtk symbols.txt: every
`type:function` symbol in an executable section (.init, .text) with its size. Names are dtk's (sig_name.py's
where it named them); a name hy_emit cannot use as a C macro suffix is made safe (non-word characters -> _).

--extra MAP adds the ranges of another map (same format, e.g. the old function-scanner map) that no dtk function
overlaps, so the new map covers at least what the old one did. A range that overlaps a dtk function is dropped (dtk's
boundary wins) and counted. --report prints the coverage summary to stderr.

Game-agnostic: nothing here names a game. Used for GZ3E70 (2026-10-29): with the scanner map, 111 functions (57,828
bytes) had no boundaries of their own - hy_emit emitted each of the 29 gap ranges as one multi-function chunk, which no
direct call, inlining or per-function pass can target; Sagas's raw tree has 8 gap chunks of 660 bytes in all.
"""
import argparse, re, sys

ap = argparse.ArgumentParser()
ap.add_argument('symbols')
ap.add_argument('--extra', action='append', default=[])
ap.add_argument('--report', action='store_true')
a = ap.parse_args()

SYM = re.compile(r'^(\S+) = \.(init|text):0x([0-9A-Fa-f]+); // type:function size:0x([0-9A-Fa-f]+)', re.M)
fns = {}
for m in SYM.finditer(open(a.symbols).read()):
    addr, size = int(m.group(3), 16), int(m.group(4), 16)
    if size == 0:
        continue
    name = re.sub(r'\W', '_', m.group(1))
    if addr in fns and fns[addr][0] != size:
        sys.exit(f'{a.symbols}: two sizes for {addr:08X}')
    fns[addr] = (size, name)

starts = sorted(fns)
def overlaps(lo, hi):
    import bisect
    i = bisect.bisect_right(starts, lo) - 1
    for j in (i, i + 1):
        if 0 <= j < len(starts):
            s = starts[j]; e = s + fns[s][0]
            if s < hi and lo < e:
                return True
    # a dtk function wholly inside [lo, hi)
    k = bisect.bisect_left(starts, lo)
    return k < len(starts) and starts[k] < hi

added = dropped = 0
for path in a.extra:
    for line in open(path):
        p = line.split()
        if len(p) < 2 or not re.fullmatch(r'[0-9A-Fa-f]{8}', p[0]):
            continue
        lo = int(p[0], 16); hi = lo + int(p[1], 16)
        if hi <= lo:
            continue
        if overlaps(lo, hi):
            dropped += 1
            continue
        fns[lo] = (hi - lo, f'func_{lo:08X}'); added += 1
    starts = sorted(fns)

prev_end = None; overlap = 0
for addr in sorted(fns):
    size, name = fns[addr]
    if prev_end is not None and addr < prev_end:
        overlap += 1
    prev_end = max(prev_end or 0, addr + size)
    print(f'{addr:08X} {size:08X} {name}')
if overlap:
    sys.exit(f'{overlap} overlapping functions in the output map')
if a.report:
    print(f'dtk_to_hymap: {len(fns) - added} dtk functions + {added} extra ranges ({dropped} extra ranges overlapped '
          f'a dtk function and were dropped); {sum(s for s, _ in fns.values())} bytes', file=sys.stderr)

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""yield_reach.py FUNCS_DIR YIELD_ADDR... [--game ID] > dc_yield_reach.h

The bridge's dc_yield_reach list (c16-inline-overlay/dc_yield_reach.h for Sagas): the generated functions that can
reach a bridge yield point OR any indirect call (bctrl / blrl: a data-dependent target that may yield) through
direct calls (bl). Reverse reachability over the C16 tree's function files (Sagas: tree-c16g2) from the yield-point
functions plus every function containing an indirect call. The bridge keeps these callees off its in-place path from
matched C (dc_reaches_yield). The direct-call edges are the `// ADDR: bl 0xT` lines of each function file (DolRecomp
prints one per guest bl); an indirect call is a `// ADDR: bctrl|blrl|bcctrl|bclrl` line (bctr is a jump).
"""
import argparse, os, re, sys

ap = argparse.ArgumentParser()
ap.add_argument('funcs'); ap.add_argument('yields', nargs='+'); ap.add_argument('--game', default='?')
a = ap.parse_args()
BL = re.compile(r'^\s*// [0-9A-F]{8}: bl\s+0x([0-9A-F]{8})\b', re.M)
IND = re.compile(r'^\s*// [0-9A-F]{8}: (?:bctrl|blrl|bcctrl|bclrl)\b', re.M)   # calls only: bctr / bcctr are jumps (switch tables)
callers = {}; ind = set(); funcs = set()
for f in sorted(os.listdir(a.funcs)):
    m = re.fullmatch(r'func_([0-9A-F]{8})\.c', f)
    if not m:
        continue
    fa = int(m.group(1), 16); funcs.add(fa)
    t = open(os.path.join(a.funcs, f), errors='replace').read()
    for c in set(BL.findall(t)):
        callers.setdefault(int(c, 16), set()).add(fa)
    if IND.search(t):
        ind.add(fa)
seed = {int(y, 16) for y in a.yields} | ind
reach, stack = set(seed), list(seed)
while stack:
    t = stack.pop()
    for c in callers.get(t, ()):
        if c not in reach:
            reach.add(c); stack.append(c)
reach &= funcs | {int(y, 16) for y in a.yields}
print(f'/* dc_yield_reach.h: {a.game} functions that can reach a bridge yield point OR any indirect call (bctrl/blrl)\n'
      f'   through direct calls (bl). Reverse reachability over the C16 tree from the {len(a.yields)} yield-point functions plus\n'
      f'   the {len(ind)} functions containing an indirect call (kit/chain/yield_reach.py). Sorted; used by the bridge. */')
print(f'static const u32 dc_yield_reach[{len(reach)}] = {{' + ','.join(f'0x{x:08X}u' for x in sorted(reach)) + '};')
print(f'yield_reach: {len(reach)} functions ({len(ind)} with an indirect call, {len(a.yields)} yield points)', file=sys.stderr)

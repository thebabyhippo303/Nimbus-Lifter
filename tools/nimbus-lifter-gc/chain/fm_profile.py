#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""fm_profile.py LOG [LOG ...] --core CORE.so --out PROFILE.txt [--title TEXT]: stage_cg12.py's input from NIMBUS_FM_DIAG=1 runs of a game.

The host's exit report lists the top fault sites as `[fastmem] site SYMBOL+0xOFF (module+0x...): COUNT` (dladdr on the
core). Each site's core symbol names its guest function: func_XXXXXXXX, its plain body func_XXXXXXXX_orig, its loop
helpers loop_XXXXXXXX (mmiofirst.py names those func_X too) and the dl2 / dl3 thunks or bridges that carry a guest
address. dladdr sees exported symbols only, so every site is resolved again from its module offset with the core's own
symbol table (--core: the .so the runs loaded; nm, local symbols included); sites with no guest address either way are
counted apart and left out. Counts are summed per guest
function over every site and every LOG; functions are written busiest first, one "func_XXXXXXXX COUNT" per line, after
'#' header lines (the runs, the region totals). Game-agnostic: everything comes from the logs."""
import argparse, bisect, collections, re, subprocess, sys
from pathlib import Path

ap = argparse.ArgumentParser()
ap.add_argument('logs', nargs='+'); ap.add_argument('--out', required=True); ap.add_argument('--core', required=True); ap.add_argument('--title', default='')
a = ap.parse_args()
SITE = re.compile(r'^\[fastmem\] site (\S+)\+0x[0-9a-f]+ \(module\+0x([0-9a-f]+)\): (\d+)$')
REG = re.compile(r'^\[fastmem\] region ([0-9a-f]{2})000000: (\d+) faults$')
ADDR = re.compile(r'(?:^|_)([0-9A-F]{8})(?:_|$)')
syms = []
for l in subprocess.run(['nm', '-n', '--defined-only', a.core], capture_output=True, text=True, check=True).stdout.splitlines():
    f = l.split()
    if len(f) == 3 and f[1] in 'tTwW':
        syms.append((int(f[0], 16), f[2]))
keys = [v for v, _ in syms]
def core_sym(off):
    i = bisect.bisect_right(keys, off) - 1
    return syms[i][1] if i >= 0 else '?'
per = collections.Counter(); region = collections.Counter(); skipped = collections.Counter(); nsite = 0
for lg in a.logs:
    for l in Path(lg).read_text(errors='replace').splitlines():
        m = REG.match(l)
        if m:
            region[m.group(1)] += int(m.group(2)); continue
        m = SITE.match(l)
        if not m:
            continue
        nsite += 1; n = int(m.group(3)); sym = m.group(1) if m.group(1) != '?' else core_sym(int(m.group(2), 16))
        g = ADDR.search(sym) if sym != '?' else None
        if not g:
            skipped[sym] += n; continue
        per['func_' + g.group(1)] += n
if not per:
    sys.exit('no resolvable fastmem sites (was NIMBUS_FM_DIAG=1 set, and did the run reach its exit report?)')
hdr = [f'# {a.title}' if a.title else '# fastmem fault profile',
       f'# from NIMBUS_FM_DIAG=1 runs: {", ".join(Path(x).name for x in a.logs)} (kit/chain/fm_profile.py)',
       '# regions: ' + ', '.join(f'{r}000000 {n:,}' for r, n in sorted(region.items())),
       f'# {nsite} top sites, {len(per)} functions; left out (no guest address): ' + (', '.join(f'{s} {n:,}' for s, n in skipped.most_common()) or 'none')]
Path(a.out).parent.mkdir(parents=True, exist_ok=True)
Path(a.out).write_text('\n'.join(hdr + [f'{f} {n}' for f, n in per.most_common()]) + '\n')
print(f'fm_profile: {len(per)} functions, {sum(per.values()):,} faults resolved, {sum(skipped.values()):,} left out -> {a.out}')

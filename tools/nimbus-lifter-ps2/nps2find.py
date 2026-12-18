#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""nps2find.py: search EE RAM across several NPS2 save states for addresses whose values obey a condition (a RAM-diff search).

Written for Nimbus 2.2 (lane NET) to find Ultimate Ninja 5's match result in RAM, the way Infinite World's win counters were found in 1.8
(RAM diffs of a P1-wins and a P2-wins duel). Reads only; it never starts a game. Needs numpy. Run with `python3 -I`.

  nps2find.py --state pre=A.nps2 --state p1=B.nps2 --state p2=C.nps2 --width 1 --where "(pre==pre2) & (p1!=p2) & (p1<4) & (p2<4)" [--range 100000:2000000] [--max 200]

Each --state NAME=PATH binds NAME to that state's RAM viewed as unsigned integers of --width bytes (1, 2 or 4; aligned). --where is a numpy
expression over the names (& | ~ == != < > and so on); `np` is numpy. Output: one line per hit, the address and every state's value (hex).
--space spr|vum searches the scratchpad or VU memory instead. The state reader is nps2ram.py (same folder).
"""
import argparse, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from nps2ram import State, SPACES


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--state', action='append', required=True, help='NAME=PATH (repeat)')
    ap.add_argument('--width', type=int, default=1, choices=(1, 2, 4))
    ap.add_argument('--where', required=True)
    ap.add_argument('--range', default=None, help='LO:HI hex addresses (RAM: physical, kseg mirrors masked)')
    ap.add_argument('--space', default='ram', choices=sorted(SPACES))
    ap.add_argument('--max', type=int, default=200)
    a = ap.parse_args()
    dt = {1: np.uint8, 2: np.uint16, 4: np.uint32}[a.width]
    names, arrs, frames = [], {}, {}
    _, _, mask, base = SPACES[a.space]
    for s in a.state:
        n, p = s.split('=', 1)
        if not n.isidentifier() or n == 'np':
            raise SystemExit('nps2find: bad state name %r' % n)
        st = State(p)
        buf, _, _ = st.space(a.space)
        arrs[n] = np.frombuffer(buf, dtype=dt)
        frames[n] = st.frame
        names.append(n)
    lo, hi = 0, len(next(iter(arrs.values()))) * a.width
    if a.range:
        l, h = a.range.split(':')
        lo, hi = int(l, 16), int(h, 16)
        if a.space == 'ram':
            lo &= 0x1FFFFFFF; hi &= 0x1FFFFFFF
        else:
            lo -= base; hi -= base
        hi = min(hi, mask + 1)
        if not 0 <= lo < hi:
            raise SystemExit('nps2find: empty or bad --range')
    li, hi_i = lo // a.width, (hi + a.width - 1) // a.width
    view = {n: v[li:hi_i] for n, v in arrs.items()}
    view['np'] = np
    sel = eval(a.where, {'__builtins__': {}}, view)   # the expression is the caller's own command line
    idx = np.nonzero(sel)[0]
    print('# states: ' + ' '.join('%s=frame %d' % (n, frames[n]) for n in names) + '; width %d; %d hits' % (a.width, len(idx)))
    for i in idx[:a.max]:
        addr = (li + int(i)) * a.width + (0 if a.space == 'ram' else base)
        print('%08x  ' % addr + '  '.join('%s=%0*x' % (n, 2 * a.width, int(arrs[n][li + int(i)])) for n in names))
    if len(idx) > a.max:
        print('# ... %d more (raise --max)' % (len(idx) - a.max))


if __name__ == '__main__':
    main()

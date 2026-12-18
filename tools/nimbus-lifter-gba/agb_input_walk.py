#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Human-like GBA input scripts: random presses at uneven times, the way a player walks menus and plays, for native and oracle runs.

  agb_input_walk.py OUT.in --seed N [--frames F] [--start LO:HI] [--phase UNTIL:KEY,KEY,...]... [--gap LO:HI] [--hold LO:HI]

A scripted route presses keys at the frames its author found; a player presses earlier, later, twice, or the wrong key, and so
reaches code a route never runs (B8KE01 r5: a menu callback the route skipped, found by seed 2 at field 915 and missed by every
scripted run). This writes one script in the oracle/native format ("FIRST LAST KEY[+KEY...]", agb_step, cov_trace --input,
the native host --input), the same for the same arguments:
  - START once at a random frame in --start (default 600:1000), held for a random 6-14 frames;
  - then one press after another, each after a random gap from --gap (default 6:80 frames) and held a random --hold (default
    4:40 frames), the key drawn from the current phase's list (repeat a key in the list to weight it), until --frames.
--phase UNTIL:KEYS sets the keys used before frame UNTIL; phases are taken in order and the last one runs to the end. Default:
menus (A heavy, START, the d-pad, B) to 2600, then play (A, B, the d-pad, DOWN+A, RIGHT+A, START, L, R, SELECT).
--start NONE only leaves out that START press; to idle on a title into its demo, give --start a late frame (e.g. 5000:5000).

Taught by KirBA B8KE01 (Marrow/OPUSB, GBA sweep 2026-12-01); asked for as a shared tool by Tern (OPUSA, radio gba #421).
"""
import argparse, random, sys

KEYS = {'A', 'B', 'SELECT', 'START', 'RIGHT', 'LEFT', 'UP', 'DOWN', 'R', 'L'}
DEFAULT_PHASES = ['2600:A,A,A,START,A,DOWN,UP,B,RIGHT,LEFT',
                  '0:A,RIGHT,RIGHT,B,LEFT,DOWN+A,UP,A,RIGHT+A,START,R,L,SELECT']


def span(text, name):
    try:
        lo, hi = (int(v) for v in text.split(':'))
    except ValueError:
        sys.exit(f'agb_input_walk: {name} must be LO:HI, got {text!r}')
    if lo < 0 or hi < lo:
        sys.exit(f'agb_input_walk: {name} {text!r}: need 0 <= LO <= HI')
    return lo, hi


def phases(items):
    out = []
    for item in items:
        until, _, keys = item.partition(':')
        try:
            until = int(until)
        except ValueError:
            sys.exit(f'agb_input_walk: --phase {item!r}: UNTIL must be a frame number')
        names = [k for k in keys.split(',') if k]
        for k in names:
            if not set(k.split('+')) <= KEYS:
                sys.exit(f'agb_input_walk: --phase {item!r}: {k!r} is not a GBA key (A B SELECT START RIGHT LEFT UP DOWN R L, joined by +)')
        if not names:
            sys.exit(f'agb_input_walk: --phase {item!r} has no keys')
        out.append((until, names))
    return out


def walk(seed, frames, start, plan, gap, hold):
    """The script lines for these arguments (deterministic)."""
    r = random.Random(seed)
    lines = []
    t = 0
    if start is not None:
        t = r.randint(*start)
        lines.append((t, t + r.randint(6, 14), 'START'))
    while True:
        t += r.randint(*gap)
        if t >= frames:
            break
        keys = next((k for until, k in plan if t < until), plan[-1][1])
        lines.append((t, min(frames - 1, t + r.randint(*hold)), r.choice(keys)))
    return lines


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('out')
    ap.add_argument('--seed', type=int, required=True)
    ap.add_argument('--frames', type=int, default=9000)
    ap.add_argument('--start', default='600:1000', help="LO:HI frame for the one START press, or NONE")
    ap.add_argument('--phase', action='append', help='UNTIL:KEY,KEY,... (in order; the last runs to the end)')
    ap.add_argument('--gap', default='6:80')
    ap.add_argument('--hold', default='4:40')
    a = ap.parse_args()
    start = None if a.start.upper() == 'NONE' else span(a.start, '--start')
    plan = phases(a.phase or DEFAULT_PHASES)
    gap = span(a.gap, '--gap')
    if gap[1] < 1:
        sys.exit('agb_input_walk: --gap needs an upper bound of at least 1 frame (0:0 never advances)')
    lines = walk(a.seed, a.frames, start, plan, gap, span(a.hold, '--hold'))
    with open(a.out, 'w') as f:
        f.write(f'# agb_input_walk.py --seed {a.seed} --frames {a.frames} --start {a.start} --gap {a.gap} --hold {a.hold} '
                + ' '.join(f'--phase {p}' for p in (a.phase or DEFAULT_PHASES)) + '\n')
        for first, last, key in lines:
            f.write(f'{first} {last} {key}\n')
    print(f'{a.out}: {len(lines)} presses to frame {a.frames} (seed {a.seed})')


if __name__ == '__main__':
    main()

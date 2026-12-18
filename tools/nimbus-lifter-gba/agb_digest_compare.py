#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compare per-frame per-region digests of the native stack against the reference oracle.

Line format (both files): FRAME EWRAM IWRAM(0..0x7D00) IWRAM_TOP(0x7D00..) VRAM PALETTE OAM BACKUP R0..R15 CPSR [extra]
iwram_top holds the stacks and the BIOS work area; it is reported but differs by construction (different SWI wrappers).
Reports, per region, the first frame that differs and how many frames differ; r15 is informational
(the two machines report PC with different pipeline conventions) and is not compared.
Exit status 0 when every compared region matches on every common frame, 1 otherwise.
usage: agb_digest_compare.py REFERENCE NATIVE [--frames N] [--show K]
"""
import argparse, sys
REGIONS = ['ewram', 'iwram', 'iwram_top', 'vram', 'palette', 'oam', 'backup'] + [f'r{i}' for i in range(16)] + ['cpsr']

def load(path):
    rows = {}
    for line in open(path):
        parts = line.split()
        if len(parts) < 1 + len(REGIONS) or not parts[0].isdigit(): continue
        rows[int(parts[0])] = parts[1:1 + len(REGIONS)]
    return rows

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('reference'); p.add_argument('native'); p.add_argument('--frames', type=int, default=0); p.add_argument('--show', type=int, default=8)
    a = p.parse_args()
    ref, nat = load(a.reference), load(a.native)
    frames = sorted(set(ref) & set(nat))
    if a.frames: frames = [f for f in frames if f < a.frames]
    if not frames: sys.exit('no common frames')
    bad = False; firsts = []
    pc = REGIONS.index('r15')
    # Registers are only meaningful when both machines sit in game code at the sample point: the reference executes
    # BIOS code (IntrWait/IRQ wrappers) in place, the native stack runs owned firmware and parks on a continuation token.
    def in_game(f):
        r, n = int(ref[f][pc], 16), int(nat[f][pc], 16)
        # the reference may sit on the SWI vector (pc 8) when sampling at a wait: r0..r12 are still the game's
        return (0x08000000 <= r < 0x0e000000 or r == 8) and 0x08000000 <= n < 0x0e000000
    reg_frames = [f for f in frames if in_game(f)]
    print(f'{len(frames)} common frames; registers compared on {len(reg_frames)} frames where both are in game code')
    for k, name in enumerate(REGIONS):
        if name == 'r15': continue
        if name == 'iwram_top':
            diff = [f for f in frames if ref[f][k] != nat[f][k]]
            print(f'{name:8s} (stacks/BIOS area, informational) differs in {len(diff)}/{len(frames)} frames'); continue
        if name in ('r13', 'r14', 'cpsr') and any(int(ref[f][pc], 16) == 8 for f in reg_frames):
            print(f'{name:8s} (mode-banked at the SWI vector, informational)'); continue
        pool = reg_frames if name.startswith('r') or name == 'cpsr' else frames
        diff = [f for f in pool if ref[f][k] != nat[f][k]]
        if diff:
            bad = True; firsts.append((diff[0], name))
            print(f'{name:8s} differs in {len(diff)}/{len(pool)} frames, first at frame {diff[0]} (ref {ref[diff[0]][k]} native {nat[diff[0]][k]})')
        else:
            print(f'{name:8s} equal on {len(pool)} frames')
    if firsts:
        first = min(firsts)[0]
        print(f'first divergence: frame {first}: ' + ', '.join(n for f, n in sorted(firsts) if f == first))
        if first > 0: print(f'last fully equal frame: {first - 1}')
        for f in frames[max(0, frames.index(first) - 1):frames.index(first) + a.show]:
            flags = ''.join('x' if ref[f][k] != nat[f][k] and REGIONS[k] not in ('r15', 'iwram_top') else '.' for k in range(len(REGIONS)))
            print(f'  frame {f:5d} {flags}  pc ref {ref[f][REGIONS.index("r15")]} native {nat[f][REGIONS.index("r15")]}')
    else:
        print(f'ALL compared regions equal on {len(frames)} frames ({frames[0]}..{frames[-1]})')
    sys.exit(1 if bad else 0)

if __name__ == '__main__':
    main()

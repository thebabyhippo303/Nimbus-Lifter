#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""mk_c17g_hdr.py BASE_sagas_dc.h OUT [--variant V | --steps S,...] [--check TREE_HEADER]: C17-G's sagas_dc.h changes as an
anchored patch (Opus 2026-10-24), so they apply onto another copy of the header (C17-E's c17e/sagas_dc_v4.h) the way
mk_lean.py does. Every step asserts its anchor and fails loudly if the base differs. Also importable: patch(text, steps).

Steps (in this order, as the tree pipeline applies them; the function files change as the passes' docstrings say):
  fpfast  fpfast.py add_header: fpfast.h appended before the header's last `#endif` (cgf_* / cgfv_* helpers)
  tie     fmatie.py: in cg_fma (base header) and cgfv_fma (fpfast.h) the tie test comes before the FPSCR[RN] load
          (anchor: the `(cpu->fpscr & 3u) == 0 && <tie>` expression, once in the base, twice after fpfast)
  fmb     fmb.py's cgfv_fmb appended (cheaper fused-op guard)
  f32     f32bits.py add_header: cgs_f32_from_bits / cgs_f32_to_bits appended
  f32int  as f32 with #define CGS_LFS_INT 1 (integer-only lfs widening)
  dcreg   dcreg.py add_header: the CG_DCV / CG_DCE sync macros appended
Variants (= the trees): ni = fpfast,tie (tree-c17g-ni); nib = fpfast,tie,fmb (tree-c17g-nib); dc = dcreg (tree-c17g-dc2);
fb = f32 (tree-c17g-fb*); fbi = f32int (tree-c17g-fbi); all = fpfast,tie,f32,dcreg (tree-c17g-all2);
allb = fpfast,tie,fmb,f32,dcreg (tree-c17g-allb2); alli = fpfast,tie,f32int,dcreg (tree-c17g-alli).
(* tree-c17g-fb, -all, -allb, -alli were generated before f32bits.py gained the inert #ifdef CGS_LFS_INT block: their
headers lack it. All2/allb2/ni/nib/fbi/dc2 reproduce byte for byte.)
--check compares the result with a tree's header (exit 1 if different)."""
import argparse, os, sys
H = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, H)
import dcreg, f32bits, fmb

VARIANTS = {'ni': 'fpfast,tie', 'nib': 'fpfast,tie,fmb', 'dc': 'dcreg', 'fb': 'f32', 'fbi': 'f32int',
            'all': 'fpfast,tie,f32,dcreg', 'allb': 'fpfast,tie,fmb,f32,dcreg', 'alli': 'fpfast,tie,f32int,dcreg'}
ORDER = ['fpfast', 'tie', 'fmb', 'f32', 'f32int', 'dcreg']
TIE_OLD = '(cpu->fpscr & 3u) == 0 && (cg_bits(r) & 0x000000001FFFFFFFull) == 0x0000000010000000ull'
TIE_NEW = '(cg_bits(r) & 0x000000001FFFFFFFull) == 0x0000000010000000ull && (cpu->fpscr & 3u) == 0'


def append_before_last_endif(t, block):
    at = t.rfind('#endif'); assert at > 0, 'no #endif'
    return t[:at] + block + '\n' + t[at:]


def patch(s, steps):
    steps = [x for x in ORDER if x in steps]
    for mark in ('tools/cg/fpfast.py: FP fast paths', f32bits.MARK, dcreg.MARK, 'cgfv_fmb'):
        assert mark not in s, 'base already has ' + mark
    assert 'cg_fmuls' in s and s.count(TIE_OLD) == 1, 'base: cg_fp.h part (cg_fma tie anchor) not found exactly once'
    for st in steps:
        if st == 'fpfast':
            s = append_before_last_endif(s, open(os.path.join(H, 'fpfast.h')).read())
        elif st == 'tie':
            n = s.count(TIE_OLD); assert n == (2 if 'fpfast' in steps else 1), n
            s = s.replace(TIE_OLD, TIE_NEW)
        elif st == 'fmb':
            assert 'cgf_fma(' in s, 'fmb needs fpfast'; s = append_before_last_endif(s, fmb.HDR)
        elif st in ('f32', 'f32int'):
            s = append_before_last_endif(s, f32bits.HDR.replace('tools/cg/f32bits.py: single <-> double bit moves', f32bits.MARK))
            if st == 'f32int':
                m = '/* ---- tools/cg/f32bits.py'; assert s.count(m) == 1
                s = s.replace(m, '#define CGS_LFS_INT 1\n' + m, 1)
        elif st == 'dcreg':
            s = append_before_last_endif(s, dcreg.HDR.replace('tools/cg/dcreg.py: downcount in a register', dcreg.MARK))
    return s


if __name__ == '__main__':
    ap = argparse.ArgumentParser(); ap.add_argument('base'); ap.add_argument('out')
    ap.add_argument('--variant', choices=sorted(VARIANTS)); ap.add_argument('--steps'); ap.add_argument('--check')
    a = ap.parse_args()
    steps = (a.steps or VARIANTS[a.variant or 'all']).split(',')
    bad = set(steps) - set(ORDER)
    if bad: raise SystemExit('unknown steps: %s' % ','.join(sorted(bad)))
    s = patch(open(a.base).read(), steps)
    open(a.out, 'w').write(s)
    print('mk_c17g_hdr (%s): %s -> %s' % (','.join(x for x in ORDER if x in steps), a.base, a.out))
    if a.check:
        ok = open(a.check).read() == s
        print('check vs %s: %s' % (a.check, 'IDENTICAL' if ok else 'DIFFERENT')); sys.exit(0 if ok else 1)

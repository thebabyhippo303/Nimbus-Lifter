#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""fmb.py FUNCS_DIR: C17-G item 1b (Opus 2026-10-24), the cheaper fused-op guard in versioned functions.
Run after `fpfast.py --only ni,fma,ver` (+ fmatie.py). fpfast's `ver` turns every cg_fma/cgf_fma of a versioned func_X
into cgfv_fma, which tests a, b and c for Inf/NaN up front (12 instructions) like cg_fma. cgfv_fmb is fpfast.h's cgf_fma
with the play-mode flag known to be set (as cgfv_fma is cg_fma): single forms need a normal-or-zero multiplier up front
(force_25_bit; also excludes a NaN/Inf c), then a finite result implies finite a, b, c (an Inf or NaN operand always gives
an Inf or NaN result), and a non-finite result is accepted only when all three are finite (overflow), exactly cg_fma's
accept set; same arithmetic and tie handling, so the same results. Rewrites cgfv_fma( -> cgfv_fmb( in func files and
appends cgfv_fmb to the tree's sagas_dc.h."""
import os, re, sys
HDR = r'''
/* ---- tools/cg/fmb.py: cgf_fma without the play-mode flag test (versioned functions) ---- */
CGF_AI bool cgfv_fmb(CPUState* cpu, f64 a, f64 c, f64 b, bool single, bool subtract, bool negative, f64* output) {
    const u64 E = 0x7FF0000000000000ull, cb = cg_bits(c);
    if (!single || __builtin_expect((cb & E) - 0x0010000000000000ull < 0x7FE0000000000000ull, 1) || (cb << 1) == 0) {
        const f64 rc = single ? cg_val((cb & 0xFFFFFFFFF8000000ull) + (cb & 0x0000000008000000ull)) : c;
        f64 r = __builtin_fma(a, rc, subtract ? -b : b);
        const u64 rb = cg_bits(r);
        if (__builtin_expect((rb & E) != E, 1) ||
            ((cg_bits(a) & E) != E && (cg_bits(b) & E) != E && (cb & E) != E)) {
            if (single) {
                if (__builtin_expect((rb & 0x000000001FFFFFFFull) == 0x0000000010000000ull, 0) && (cpu->fpscr & 3u) == 0)
                    return ppc_fma_ool(cpu, a, c, b, single, subtract, negative, output);
                r = (f64)(f32)r;
            }
            *output = negative ? -r : r;
            return true;
        }
    }
    return ppc_fma_ool(cpu, a, c, b, single, subtract, negative, output);
}
'''


def main():
    d = sys.argv[1]; h = os.path.join(d, 'sagas_dc.h'); s = open(h).read()
    if 'cgfv_fmb' in s: raise SystemExit('fmb: already applied')
    if 'cgf_fma(' not in s: raise SystemExit('fmb: run fpfast.py first')
    at = s.rfind('#endif'); open(h, 'w').write(s[:at] + HDR + '\n' + s[at:])
    n = 0; files = 0
    for f in sorted(os.listdir(d)):
        if not (f.startswith('func_') and f.endswith('.c')): continue
        p = os.path.join(d, f); t = open(p).read(); k = t.count('cgfv_fma(ctx, ')
        if k: open(p, 'w').write(t.replace('cgfv_fma(ctx, ', 'cgfv_fmb(ctx, ')); n += k; files += 1
    print('fmb: %d sites in %d files; header appended' % (n, files))


if __name__ == '__main__':
    main()

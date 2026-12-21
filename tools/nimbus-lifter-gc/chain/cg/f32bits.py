#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""f32bits.py FUNCS_DIR [--only lfs,stfs]: C17-G item 3 (Opus 2026-10-24), cheaper exact single <-> double bit moves.

lfs  sagas_f32_from_bits(b) -> cgs_f32_from_bits(b). sagas_f32_from_bits widens a normal single inline and calls
     dolrecomp_f32_from_bits for everything else; the compiler outlines that one (276 copies), and ±0 (about a quarter
     of all lfs words in gameplay) took the call: dolrecomp_f32_from_bits was 1.9% of the CPU thread in the R7 profile.
     cgs_f32_from_bits widens normal singles and ±0 inline (cvtss2sd: exact for both, also under MXCSR DAZ, which
     the game's FPSCR[NI] turns on); denormals, Inf and NaN still go to dolrecomp_f32_from_bits (DAZ would flush a
     denormal, and cvtss2sd would quiet a signalling NaN). Test: a = b << 1; a - 0x01000000 < 0xFE000000 (exponent
     field 1..254) or a == 0.
stfs dolrecomp_f32_to_bits(v) -> cgs_f32_to_bits(v). The original tests `exp > 896 || |v| == 0` (the compiler makes
     the zero test a ucomisd + setp/setne/or), then `exp >= 874`; cases 1 and 3 compute the same truncation formula,
     so it is that formula unless 874 <= exp <= 896 (such a value is never zero), which is the original's middle case,
     copied verbatim. One range test instead of three.
Only func_X / loop_X / func_X_cg / func_X_nopc bodies (never func_X_orig) are rewritten; the helpers are appended to
the tree's sagas_dc.h.
"""
import argparse, collections, os, re

HEAD = re.compile(r'^(static )?(__attribute__\(\([^)]*\)\) )?void ((?:func|loop)_[0-9A-F]{8}\w*)\(CPUState\* ctx\) \{$')
MARK = 'tools/cg/f32bits.py: single <-> double bit moves'
HDR = r'''
/* ---- tools/cg/f32bits.py: single <-> double bit moves (C17-G item 3) ---------------------------------------------
   cgs_f32_from_bits == dolrecomp_f32_from_bits and cgs_f32_to_bits == dolrecomp_f32_to_bits for every input (see
   f32bits.py; exhaustive/structured checks in c17g-work/f32bits_test.c). */
static __attribute__((noinline, cold)) f64 cgs_f32_from_bits_slow(u32 bits) { return dolrecomp_f32_from_bits(bits); }
static inline __attribute__((always_inline)) f64 cgs_f32_from_bits(u32 bits) {
    const u32 a = bits << 1;   /* the exponent field is the top byte */
    if (__builtin_expect(a - 0x01000000u < 0xFE000000u, 1) || a == 0u) { float f; memcpy(&f, &bits, 4); return (f64)f; }
    return cgs_f32_from_bits_slow(bits);
}
#ifdef CGS_LFS_INT
/* variant (coordinator idea a): integer-only widening, no cvtss2sd: a normal single's double is
   sign | ((bits & 0x7FFFFFFF) << 29) + (896 << 52) (= dolrecomp_f32_from_bits' normal case), ±0 is the sign alone */
static inline __attribute__((always_inline)) f64 cgs_f32_from_bits_int(u32 bits) {
    const u32 a = bits << 1;
    u64 r;
    if (__builtin_expect(a - 0x01000000u < 0xFE000000u, 1))
        r = ((u64)(bits & 0x80000000u) << 32) | (((u64)(bits & 0x7FFFFFFFu) << 29) + 0x3800000000000000ull);
    else if (a == 0u) r = (u64)(bits & 0x80000000u) << 32;
    else return cgs_f32_from_bits_slow(bits);
    f64 v; memcpy(&v, &r, 8); return v;
}
#define cgs_f32_from_bits(b) cgs_f32_from_bits_int(b)
#endif
static inline __attribute__((always_inline)) u32 cgs_f32_to_bits(f64 value) {
    u64 bits;
    memcpy(&bits, &value, sizeof(bits));
    const u32 exp = (u32)(bits >> 52) & 0x7FFu;
    if (__builtin_expect(exp - 874u <= 22u, 0)) {   /* dolrecomp_f32_to_bits' denormal-single case, verbatim */
        u32 result = (u32)(0x80000000u | ((bits & 0x000FFFFFFFFFFFFFull) >> 21));
        result >>= 905 - exp;
        result |= (u32)((bits >> 32) & 0x80000000u);
        return result;
    }
    return (u32)(((bits >> 32) & 0xC0000000u) | ((bits >> 29) & 0x3FFFFFFFu));
}
'''


def process(path, on, cnt):
    src = open(path).read(); L = src.split('\n'); out = []; in_fn = False; changed = False
    for l in L:
        m = HEAD.match(l)
        if m:
            in_fn = not m.group(3).endswith('_orig'); out.append(l); continue
        if l == '}':
            in_fn = False; out.append(l); continue
        if in_fn:
            if 'lfs' in on and 'sagas_f32_from_bits(' in l:
                l2, k = re.subn(r'\bsagas_f32_from_bits\(', 'cgs_f32_from_bits(', l); cnt['lfs'] += k
                changed |= l2 != l; l = l2
            if 'stfs' in on and 'dolrecomp_f32_to_bits(' in l:
                l2, k = re.subn(r'\bdolrecomp_f32_to_bits\(', 'cgs_f32_to_bits(', l); cnt['stfs'] += k
                changed |= l2 != l; l = l2
        out.append(l)
    if changed:
        open(path, 'w').write('\n'.join(out)); cnt['files_changed'] += 1


def add_header(d):
    h = os.path.join(d, 'sagas_dc.h'); s = open(h).read()
    if MARK in s: return False
    at = s.rfind('#endif')
    open(h, 'w').write(s[:at] + HDR.replace('tools/cg/f32bits.py: single <-> double bit moves', MARK) + '\n' + s[at:])
    return True


_F32_ON = set()


def _f32_one(path):
    c = collections.Counter()
    process(path, _F32_ON, c)
    return dict(c)


if __name__ == '__main__':
    import sys
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import par
    ap = argparse.ArgumentParser(); ap.add_argument('funcs'); ap.add_argument('--only', default='lfs,stfs'); ap.add_argument('--lfs-int', action='store_true', help='define CGS_LFS_INT in the header (integer widening variant)')
    a = ap.parse_args(); on = set(a.only.split(','))
    _F32_ON = on
    cnt = collections.Counter()
    files = sorted(f for f in os.listdir(a.funcs) if f.startswith('func_') and f.endswith('.c'))
    for d in par.par_map(_f32_one, [os.path.join(a.funcs, f) for f in files]):
        cnt.update(d)
    hdr = add_header(a.funcs)
    if a.lfs_int:
        h = os.path.join(a.funcs, 'sagas_dc.h'); t = open(h).read(); m = '/* ---- tools/cg/f32bits.py'
        assert '#define CGS_LFS_INT' not in t; open(h, 'w').write(t.replace(m, '#define CGS_LFS_INT 1\n' + m, 1))
    print('f32bits (%s): %d files, %d changed; %s; header %s' % (','.join(sorted(on)), len(files), cnt.pop('files_changed', 0),
          ' '.join('%s=%d' % kv for kv in sorted(cnt.items())), 'appended' if hdr else 'already present'))

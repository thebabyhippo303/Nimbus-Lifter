#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""FP fast-path pass (WP-FP / WP3 fcmp part). Rewrites regalloc'd function bodies (func_X and loop_X, never
func_X_orig) of a funcs dir IN PLACE and appends fpfast.h to the tree's sagas_dc.h. Run after regalloc.py;
it composes with cr0.py in either order and with loopbudget.py.

Transformations (all bit-exact; each accepted case computes what cpu.c computes, everything else runs the
original code):
  ni     cg_fadds/cg_fsubs/cg_fmuls -> cgf_*: the cg_fp.h fast paths refuse whenever FPSCR[NI] is set, and the
         game runs with NI=1 (OSInit calls PPCSetFpNonIEEEMode; gameplay FPSCR 0x82004004). cgf_* accept both
         NI settings (cpu.c single_result_nostatus) and read FPSCR only for results below 2^-126.
  fma    (opt-in, not default) cg_fma -> cgf_fma: same accept set, result-finiteness test instead of three
         input tests; measured 0-6% SLOWER than cg_fma on the hot FP functions, kept only for experiments.
  fcmp   { ctx->cr = r_CR; ppc_fcmp(ctx, n, A, B, o); r_CR = ctx->cr; } -> ppc_fcmp_fast_'s body on the locals
         (non-NaN operands: FPCC into FPSCR, the compare nibble into r_CR); NaN operands take the original
         block. Field 0 uses the exact cr0 template line, so cr0.py (before or after) turns it into
         r_CR0 = cr_bits. The cr0.py form of the block is recognised too.
  lfs    sagas_f32_from_bits -> cgf_f32_from_bits: +-0 on the fast path (gameplay gcov: 26% of the 5.25 G lfs
         widenings miss sagas_f32_from_bits' normal-only test), denormal/Inf/NaN out of line
         (-DCGF_LFS_INLINE_SLOW keeps that path inline).
  fctiwz ppc_fctiw(ctx, X, true, &result) -> cgf_fctiwz(ctx, X, &result) (falls back to ppc_fctiw).
  fdivs  ppc_fdivs(ctx, d, a, b) -> cgf_fdivs (same signature and memory effects; finite quotient inline).
  ver    (opt-in) func_X bodies that have a func_X_orig start with
         `if (!sagas_fp_fast) { func_X_orig(ctx); return; }` (the original handles every pc, and exact FP
         status mode is not a speed path), so their fast paths drop the per-op sagas_fp_fast test
         (cgfv_fadds/fsubs/fmuls, cgfv_fma). loop_X bodies keep the test: func_X_orig calls them too.

usage: fpfast.py FUNCS_DIR [--only ni,fcmp,lfs,fctiwz,fdivs(default)|+fma] [--files func_X.c,...]
"""
import os, re, sys, argparse

ALL = ('ni', 'fma', 'fcmp', 'lfs', 'fctiwz', 'fdivs', 'ver')
DEFAULT = ('ni', 'fcmp', 'lfs', 'fctiwz', 'fdivs')   # fma measured slower than cg_fma: opt-in only
HEAD = re.compile(r'^(static )?(__attribute__\(\([^)]*\)\) )?void ((?:func|loop)_\w+)\(CPUState\* ctx\) \{$')
MARK = 'tools/cg/fpfast.py: FP fast paths'
FCMP_A = re.compile(r'^(\s*)\{ ctx->cr = r_CR; ppc_fcmp\(ctx, (\d), (r_F\d+), (r_F\d+), (true|false)\); r_CR = ctx->cr; \}$')
FCMP_B = re.compile(r'^(\s*)\{ ctx->cr = \(\(r_CR & 0x0FFFFFFFu\) \| \(r_CR0 << 28\)\); ppc_fcmp\(ctx, (\d), (r_F\d+), (r_F\d+), (true|false)\); '
                    r'r_CR = ctx->cr; r_CR0 = r_CR >> 28; \}$')
FCTIW = re.compile(r'\bppc_fctiw\(ctx, ([^,()]+), true, &result\)')


def fcmp_block(m, cr0form):
    ind, crf, a, b = m.group(1), int(m.group(2)), m.group(3), m.group(4)
    orig = m.group(0).strip()
    sh = 4 * (7 - crf)
    if crf == 0 and cr0form:
        ins = 'r_CR0 = cr_bits;'
    elif crf == 0:
        ins = 'r_CR = (r_CR & ~(0xFu << 28)) | (cr_bits << 28);'   # cr0.py's template (-> r_CR0 = cr_bits;)
    else:
        ins = 'r_CR = (r_CR & ~0x%08Xu) | (cr_bits << %d);' % (0xF << sh, sh)
    i2 = ind + '    '
    return [ind + '{ /* fpfast: fcmp */',
            i2 + 'if (__builtin_expect(%s == %s && %s == %s, 1)) {' % (a, a, b, b),
            i2 + '    u32 cr_bits = %s < %s ? 8u : %s > %s ? 4u : 2u;' % (a, b, a, b),
            i2 + '    ctx->fpscr = (ctx->fpscr & ~0x0000F000u) | (cr_bits << 12);',
            i2 + '    ' + ins,
            i2 + '} else ' + orig,
            ind + '}']


def rewrite_body_line(l, on, cnt):
    if 'ni' in on:
        for op in ('fadds', 'fsubs', 'fmuls'):
            k = l.count('cg_%s(ctx, ' % op)
            if k:
                l = l.replace('cg_%s(ctx, ' % op, 'cgf_%s(ctx, ' % op); cnt['ni_' + op] += k
    if 'fma' in on and 'cg_fma(ctx, ' in l:
        cnt['fma'] += l.count('cg_fma(ctx, '); l = l.replace('cg_fma(ctx, ', 'cgf_fma(ctx, ')
    if 'lfs' in on and 'sagas_f32_from_bits(' in l:
        cnt['lfs'] += l.count('sagas_f32_from_bits('); l = re.sub(r'\bsagas_f32_from_bits\(', 'cgf_f32_from_bits(', l)
    if 'fctiwz' in on and 'ppc_fctiw(' in l:
        l, k = FCTIW.subn(r'cgf_fctiwz(ctx, \1, &result)', l); cnt['fctiwz'] += k
    if 'fdivs' in on and 'ppc_fdivs(ctx, ' in l:
        cnt['fdivs'] += l.count('ppc_fdivs(ctx, '); l = re.sub(r'\bppc_fdivs\(ctx, ', 'cgf_fdivs(ctx, ', l)
    return l


def process(path, on, cnt):
    src = open(path).read()
    lines = src.split('\n'); out = []; in_fn = False; changed = False; ver = False
    origs = set(re.findall(r'^static __attribute__\(\(noinline, cold\)\) void (func_\w+)_orig\(CPUState\* ctx\) \{$', src, re.M))
    for l in lines:
        m = HEAD.match(l)
        if m:
            in_fn = not m.group(3).endswith('_orig')
            ver = 'ver' in on and in_fn and m.group(3) in origs and not m.group(1) and '/* fpfast: ver */' not in src
            out.append(l)
            if ver:
                out.append('    if (__builtin_expect(!sagas_fp_fast, 0)) { %s_orig(ctx); return; }   /* fpfast: ver */' % m.group(3))
                cnt['ver'] += 1; changed = True
            continue
        if l == '}':
            in_fn = False; out.append(l); continue
        if not in_fn:
            out.append(l); continue
        if 'fcmp' in on and 'ppc_fcmp(' in l:
            mm = FCMP_A.match(l); cr0form = False
            if not mm:
                mm = FCMP_B.match(l); cr0form = bool(mm)
            if mm:
                out.extend(fcmp_block(mm, cr0form)); cnt['fcmp'] += 1; changed = True
                continue
            cnt['fcmp_other'] += 1
        l2 = rewrite_body_line(l, on, cnt)
        if ver:
            for op in ('fadds', 'fsubs', 'fmuls'):
                l2 = l2.replace('cgf_%s(ctx, ' % op, 'cgfv_%s(ctx, ' % op).replace('cg_%s(ctx, ' % op, 'cgfv_%s(ctx, ' % op)
            if 'cg_fma(ctx, ' in l2 or 'cgf_fma(ctx, ' in l2:
                cnt['ver_fma'] += 1; l2 = l2.replace('cg_fma(ctx, ', 'cgfv_fma(ctx, ').replace('cgf_fma(ctx, ', 'cgfv_fma(ctx, ')
        changed |= l2 != l
        out.append(l2)
    if changed:
        open(path, 'w').write('\n'.join(out)); cnt['files_changed'] += 1


def add_header(d):
    h = os.path.join(d, 'sagas_dc.h'); s = open(h).read()
    if MARK in s: return False
    if 'cg_fmuls' not in s:
        raise SystemExit('fpfast: %s has no cg_fp.h (run regalloc.py first)' % h)
    at = s.rfind('#endif')
    hdr = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fpfast.h')).read()
    open(h, 'w').write(s[:at] + hdr + '\n' + s[at:])
    return True


_FP_ON = set()


def _fpfast_one(path):
    import collections
    c = collections.Counter()
    process(path, _FP_ON, c)
    return dict(c)


if __name__ == '__main__':
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import collections, par
    ap = argparse.ArgumentParser()
    ap.add_argument('funcs')
    ap.add_argument('--only', default=','.join(DEFAULT))
    ap.add_argument('--files', default='')
    a = ap.parse_args()
    on = set(x for x in a.only.split(',') if x)
    bad = on - set(ALL)
    if bad: raise SystemExit('fpfast: unknown transformation(s) %s' % ','.join(sorted(bad)))
    _FP_ON = on
    cnt = collections.Counter()
    files = [f + ('' if f.endswith('.c') else '.c') for f in a.files.split(',') if f] or \
            sorted(f for f in os.listdir(a.funcs) if f.startswith('func_') and f.endswith('.c'))
    for d in par.par_map(_fpfast_one, [os.path.join(a.funcs, f) for f in files]):
        cnt.update(d)
    hdr = add_header(a.funcs)
    print('fpfast (%s): %d files, %d changed; %s; header %s' % (','.join(sorted(on)), len(files), cnt.pop('files_changed', 0),
          ' '.join('%s=%d' % kv for kv in sorted(cnt.items())), 'appended' if hdr else 'already present'))

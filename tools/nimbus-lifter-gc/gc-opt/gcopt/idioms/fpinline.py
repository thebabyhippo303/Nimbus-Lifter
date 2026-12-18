# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""fp-inline: inline fast paths of the CPU runtime's FP helpers + dead FPSCR[FPCC] elimination.

Origin: Sagas C15 "FPSCR pass" (tree-hot-nimbus-fpscr/nimbus/fpscr_pass.py): 1,323 functions, all passed difftest
(seed 101 x 300, seed 202 x 1000) against cg13. Ported unchanged as a gc-opt idiom.
fpscr_pass.py IN.c OUT.c  -- cg13 FP helper inlining + dead FPSCR[FPCC] elimination (source to source).

Rewrites, each bit-exact with the cpu.c helper it replaces:
  ppc_fcmp(ctx,N,a,b,o)  -> inline compare (no NaN); FPCC write kept unless proven dead; NaN -> ppc_fcmp
  ppc_fdivs(ctx,d,a,b)   -> v=a/b finite -> ppc_single_result_ (cpu.h's exact binary_single tail); else ppc_fdivs
  ppc_frsp(ctx,d,b)      -> b not NaN -> ppc_single_result_; else ppc_frsp
  ppc_fsub(ctx,d,a,b)    -> finite and not (NI && subnormal) -> fpr[d]=v, FPRF=classify_f64; else ppc_fsub
Dead FPCC (FPSCR bits 12-15): an fcmp's FPCC write is dead when every path from it reaches another fcmp
(which always overwrites FPCC, fast or slow path) before any possible reader. Readers (conservative):
return / switch / dispatch / calls of anything not on a whitelist of helpers known not to read FPSCR[FPCC]
(mffs, mcrfs, mtfs*, callees, cp_icall, SAGAS_DC_TRY, unknown functions all count as reads),
unresolvable gotos. Only the main (hot) function is analysed; other copies keep every write.
Exactness: each macro computes the helper's own result on its fast path (finite / non-NaN operands) and calls the
helper otherwise; the FPCC write is dropped only where a later fcmp overwrites it on every path before any reader.
"""
import re

NAME = 'fp-inline'
SAFE = set('''cg_fmuls cg_fadds cg_fsubs cg_fma cg_single cg_bits cg_val sagas_f32_from_bits dolrecomp_f32_from_bits
dolrecomp_f64_from_bits dolrecomp_f64_to_bits mem_read8 mem_read16 mem_read32 mem_read64 mem_write8 mem_write16
mem_write32 mem_write64 cg_inl_read32 cg_inl_read16 cg_inl_read8 cg_inl_write32 cg_inl_write16 cg_inl_write8
ppc_fmuls ppc_fadds ppc_fsubs ppc_fdivs ppc_frsp ppc_fsub ppc_fcmp ppc_fp_available_inline ppc_single_result_
__builtin_expect __builtin_fabs __builtin_fma memcpy sizeof if while for PPC_BSWAP16 PPC_BSWAP32 PPC_BE32 PPC_BE16
sagas_f32_to_bits dolrecomp_f32_to_bits ppc_classify_f32_ ppc_classify_f64_ CG_FINITE'''.split())
HDR = r'''
#ifndef NIM_FP_INLINE_H
#define NIM_FP_INLINE_H
/* nimbus fpscr_pass: inline fast paths of cpu.c helpers, bit-exact (see tools fpscr_pass.py) */
#define NIM_FCMP(c, N, X, Y, O, LIVE) do { const f64 a_ = (X), b_ = (Y); \
    if (__builtin_expect(a_ == a_ && b_ == b_, 1)) { const u32 k_ = a_ < b_ ? 8u : a_ > b_ ? 4u : 2u; \
        if (LIVE) (c)->fpscr = ((c)->fpscr & ~(0xFu << 12)) | (k_ << 12); \
        (c)->cr = ((c)->cr & ~(0xFu << (4u * (7u - (N))))) | (k_ << (4u * (7u - (N)))); } \
    else ppc_fcmp((c), (N), a_, b_, (O)); } while (0)
#define NIM_FDIVS(c, D, A, B) do { const f64 v_ = (c)->fpr[A] / (c)->fpr[B]; \
    if (__builtin_expect((ppc_f64_bits_(v_) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull, 1)) ppc_single_result_((c), (D), v_); \
    else ppc_fdivs((c), (D), (A), (B)); } while (0)
#define NIM_FRSP(c, D, B) do { const f64 v_ = (c)->fpr[B]; \
    if (__builtin_expect(v_ == v_, 1)) ppc_single_result_((c), (D), v_); else ppc_frsp((c), (D), (B)); } while (0)
#define NIM_FSUB(c, D, A, B) do { const f64 v_ = (c)->fpr[A] - (c)->fpr[B]; const u64 vb_ = ppc_f64_bits_(v_); \
    if (__builtin_expect((vb_ & 0x7FF0000000000000ull) != 0x7FF0000000000000ull && \
                         ((vb_ & 0x7FF0000000000000ull) != 0 || (vb_ & 0x000FFFFFFFFFFFFFull) == 0 || !((c)->fpscr & 0x4u)), 1)) { \
        (c)->fpr[D] = v_; (c)->fpscr = ((c)->fpscr & ~(0x1Fu << 12)) | (ppc_classify_f64_(v_) << 12); } \
    else ppc_fsub((c), (D), (A), (B)); } while (0)
#endif
'''


def transform_text(src):
    FN = re.search(r'^void (func_[0-9A-F]{8})\(CPUState\* ctx\) \{', src, re.M)
    main_at = src.rfind('\nvoid %s(CPUState* ctx) {' % FN.group(1)) + 1 if FN else len(src)

    # (ppc_fmuls/fadds/fsubs/fdivs/frsp/fsub write FPRF on some paths but never read FPCC; mem slow paths do not touch FPSCR)
    main = src[main_at:]
    parts = re.split(r'^(    // [0-9A-F]{8}: .*)$', main, flags=re.M)
    # blocks: (comment, body); labels that precede a block map to its index
    blocks = []; lab = {}
    pending = re.findall(r'^(label_[0-9A-F_]+):', parts[0], re.M)
    for i in range(1, len(parts), 2):
        body = parts[i + 1]
        for l in pending: lab[l] = len(blocks)
        cut = re.search(r'^label_[0-9A-F_]+:', body, re.M)
        blocks.append((parts[i], body if not cut else body[:cut.start()]))
        pending = re.findall(r'^(label_[0-9A-F_]+):', body, re.M)
        if cut and body[:cut.start()].strip() == '': pass
    def kind(b):
        c, body = blocks[b]
        if re.search(r': fcmp[uo]\b', c): return 'kill'
        if re.search(r'\breturn\b|\bswitch\b|return_dispatch', body): return 'read'
        for f in re.findall(r'\b([A-Za-z_]\w*)\s*\(', body):
            if f not in SAFE and not f.startswith(('r_', 'u', 's', 'f6', 'f3')): return 'read'
        if re.search(r': (mffs|mcrfs|mtfs)', c): return 'read'
        return 'pass'
    def succs(b):
        c, body = blocks[b]
        t = re.findall(r'goto (label_[0-9A-F_]+);', body)
        if any(x not in lab for x in t): return None
        out = [lab[x] for x in t]
        last = [l for l in body.strip().split('\n') if l.strip()]
        uncond = bool(last) and re.match(r'^    goto label_[0-9A-F_]+;$', last[-1]) is not None
        if not uncond and b + 1 < len(blocks): out.append(b + 1)
        return out
    memo = {}
    def dead_after(b):   # every path from the end of block b reaches a kill before any read
        if b in memo: return memo[b]
        memo[b] = False   # cycles: conservative
        s = succs(b)
        if s is None or not s: r = False
        else:
            r = True
            for t in s:
                k = kind(t)
                if k == 'kill': continue
                if k == 'read' or not dead_after(t): r = False; break
        memo[b] = r; return r
    dead = set()
    for b, (c, body) in enumerate(blocks):
        if re.search(r': fcmp[uo]\b', c) and 'ppc_fcmp(' in body:
            # the compare's own block must not contain other readers after the call
            if dead_after(b): dead.add(c)
    stats = {'fcmp': 0, 'fcmp_dead': 0, 'fdivs': 0, 'frsp': 0, 'fsub': 0}
    def rw(text, use_dead):
        out = []
        for seg in re.split(r'^(    // [0-9A-F]{8}: .*)$', text, flags=re.M):
            live = not (use_dead and seg in dead)
            out.append(seg)
        return out
    # apply: walk main with the comment lines to know which fcmp is dead
    def apply(text, analysed):
        pieces = re.split(r'^(    // [0-9A-F]{8}: .*)$', text, flags=re.M)
        cur = None; res = []
        for p in pieces:
            if re.match(r'^    // [0-9A-F]{8}: ', p): cur = p; res.append(p); continue
            live = '0' if (analysed and cur in dead) else '1'
            def fc(m):
                stats['fcmp'] += 1
                if live == '0': stats['fcmp_dead'] += 1
                return 'NIM_FCMP(%s, %s, %s, %s, %s, %s);' % (m.group(1), m.group(2), m.group(3), m.group(4), m.group(5), live)
            p = re.sub(r'\bppc_fcmp\((ctx), (\d+), ([^,]+), ([^,]+), (true|false)\);', fc, p)
            def fd(m): stats['fdivs'] += 1; return 'NIM_FDIVS(ctx, %s, %s, %s);' % m.groups()
            p = re.sub(r'\bppc_fdivs\(ctx, (\d+), (\d+), (\d+)\);', fd, p)
            def fr(m): stats['frsp'] += 1; return 'NIM_FRSP(ctx, %s, %s);' % m.groups()
            p = re.sub(r'\bppc_frsp\(ctx, (\d+), (\d+)\);', fr, p)
            def fs(m): stats['fsub'] += 1; return 'NIM_FSUB(ctx, %s, %s, %s);' % m.groups()
            p = re.sub(r'\bppc_fsub\(ctx, (\d+), (\d+), (\d+)\);', fs, p)
            res.append(p)
        return ''.join(res)
    out = apply(src[:main_at], False) + apply(main, True)
    inc = re.search(r'^#include "[^"]*sagas_dc\.h"\n', out, re.M)
    if any(stats.values()):
        out = out[:inc.end()] + HDR + out[inc.end():] if inc else HDR + out
    recs = [dict(stats, status='applied')] if any(stats.values()) else []
    return out, recs

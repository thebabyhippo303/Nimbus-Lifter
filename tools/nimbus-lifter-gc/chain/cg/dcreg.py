#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""dcreg.py FUNCS_DIR [--files func_X.c,...] [--check]: C17-G item 2 (Opus 2026-10-24), the cycle counter in a register.

Every block of a regalloc'd body starts with `ctx->downcount -= N;`. Each guest load/store is an asm goto whose slow
path calls out of line with ctx, so the compiler must keep CPUState.downcount current in memory at every access: one
memory read-modify-write per block (R7 profile: 3.4% of the CPU thread). This pass keeps the counter in a local, r_DC,
and writes it back only where something outside the function body can observe it.

Who reads or writes CPUState.downcount (checked 2026-10-24): the function bodies themselves; the direct-call protocol
(sagas_dc_try / cp_icall / cp_dc_try_r / sagas_dc_hy_call / sagas_dc_leaf_call: callee slices, budget tests); every
guest function (func_X, func_X_orig, loop_X, nim_*); the bridge and hy_rt (matched C, call_hook, host_service); the
host after a dispatch returns and in host_sc_hle (through the module pointer sagas_sc_hle). cpu.c (FP helpers, memory
slow paths, SPR/exception helpers) never touches it, and the host's MMIO/SPR/cache/fallback hooks do not either (the
only host accesses are the dispatch loop, host_service and host_sc_hle).

So, in each regalloc'd body (func_X, loop_X, func_X_cg, func_X_nopc; first line = register declarations, no
#define/#undef/#include lines; gpbatch.py's #ifdef blocks are fine):
  * `s64 r_DC = ctx->downcount;` is the first statement (after fpfast's `ver` line, which runs before any change);
  * every `ctx->downcount` in the body becomes `r_DC` (block charges, loop-budget and inline-gate tests, the cg-inline
    callee slices `s64 cg_dc_X = ctx->downcount; ctx->downcount = 0; ... ctx->downcount += cg_dc_X;`);
  * every call of anything not on the PURE list below is wrapped: CG_DCV(call) in statement position, CG_DCE(call)
    as a value: `ctx->downcount = r_DC;` before the call, `r_DC = ctx->downcount;` after it (the callee may charge,
    reset or service: a fiber switch, a host service or an event run inside it is then picked up);
  * every `return;` becomes `{ ctx->downcount = r_DC; return; }`, and the body ends with `ctx->downcount = r_DC;`
    (an exit that runs off the closing brace: every loop_X body exits that way).
Every point outside the body that reads the counter therefore sees exactly the value it saw before, and every change
made outside is seen by the body. Names that are neither PURE nor known calls stop the pass (review them first).
PURE = inline helpers and cpu.c functions without guest calls: memory accessors, FP helpers, bit helpers, cg_bail_*
(register stores only), nimc_* (func_802D0320's file-local paired-single helpers, no counter access).
"""
import argparse, collections, os, re, sys

HEAD = re.compile(r'^(static )?(__attribute__\(\([^)]*\)\) )?void ((?:func|loop)_[0-9A-F]{8}(?:_cg|_nopc)?)\(CPUState\* ctx\) \{$')
DECL = re.compile(r'^    (u32|f64|s64|u64|bool) r_\w+;')
MARK = 'tools/cg/dcreg.py: downcount in a register'
KW = {'if', 'for', 'while', 'switch', 'return', 'sizeof', 'do', 'else', '__typeof__', 'typeof', '__auto_type'}
PURE_PREFIX = ('mem_', 'cg_inl_', 'cgf_', 'cgfv_', 'cgs_', 'dolrecomp_', '__builtin_', 'NIM_F', 'PPC_BE', 'bswap',
               'cg_bail_', 'nimc_', '_mm')
PURE = {'sagas_f32_from_bits', 'cg_fadds', 'cg_fsubs', 'cg_fmuls', 'cg_fma', 'cg_bits', 'cg_val', 'cg_single',
        'CG_FINITE', 'memcpy', 'ppc_fp_available_inline', 'ppc_fadds', 'ppc_fsubs', 'ppc_fmuls', 'ppc_fma', 'ppc_fcmp',
        'ppc_fcmp_fast_', 'ppc_fdivs', 'ppc_fadd', 'ppc_fsub', 'ppc_fmul', 'ppc_fdiv', 'ppc_frsp', 'ppc_fctiw',
        'ppc_fres', 'ppc_frsqrte', 'ppc_fpscr_updated', 'ppc_psq_load_inline', 'ppc_psq_store_inline',
        'ppc_memory_fence', 'sagas_cp44'}
# kit (2026-10-29, Budokai 2): helpers Sagas's register-form bodies never contained by C17-G (its few paired-single
# sites were inside functions replaced by natives), reviewed against nimbus-cpu r2 (src/nimbus_cpu.c: the helper and
# every function it calls) - none reads or writes the downcount, pc or exception state: the paired-single arithmetic
# (PAIRED_BINARY / write_pair / lane_result*: fpr, ps1 and FPSCR only), ppc_trap_condition (a compare of its
# arguments), and gc-opt cp-run's gcopt_ram_span (an address-range test) and GCOPT_PROBE (no-op outside difftest).
PURE |= {'ppc_ps_add_op', 'ppc_ps_sub_op', 'ppc_ps_mul_op', 'ppc_ps_div_op', 'ppc_ps_madd_op', 'ppc_ps_muls0',
         'ppc_ps_muls1', 'ppc_ps_madds0', 'ppc_ps_madds1', 'ppc_ps_sum0', 'ppc_ps_sum1', 'ppc_ps_res_op',
         'ppc_ps_rsqrte_op', 'ppc_trap_condition', 'gcopt_ram_span', 'GCOPT_PROBE'}
# Ultimate Spider-Man: arithmetic with the overflow bit (addo, subfo). Reviewed the same way: ppc_add_overflowed compares its arguments,
# ppc_set_xer_ov writes ctx->xer only, and the register pass writes every register back before a helper it does not know.
PURE |= {'ppc_add_overflowed', 'ppc_set_xer_ov'}
# calls that are wrapped (anything else that is not PURE stops the pass)
WRAP_PREFIX = ('func_', 'loop_', 'nim_', 'hot_')
WRAP = {'SAGAS_DC_TRY', 'CP_DC_TRY_R', 'cp_icall', 'sagas_sc_hle', 'ppc_fallback_instruction', 'ppc_rfi', 'ppc_tlbie',
        'ppc_mftb', 'ppc_mfspr', 'ppc_mtspr', 'ppc_system_call_exception', 'ppc_dcbz_l', 'ppc_cache_control',
        'ppc_host_call', 'ppc_eciwx', 'ppc_ecowx', 'ppc_lswx', 'ppc_mtfsb0_op', 'ppc_mtfsb1_op',
        'ppc_fpscr_control_updated', 'ppc_stwcx_op', 'ppc_program_exception', 'ppc_take_exception', 'ppc_dsi_exception',
        'ppc_alignment_exception', 'ppc_psq_load', 'ppc_psq_store', 'ppc_fp_available'}
HDR = r'''
/* ---- tools/cg/dcreg.py: downcount in a register (C17-G item 2) ------------------------------------------------
   Regalloc'd bodies keep CPUState.downcount in the local r_DC; it is written back before every call that can observe
   it and before every return, and read back after the call (see dcreg.py). */
#define CG_DCV(call) do { ctx->downcount = r_DC; call; r_DC = ctx->downcount; } while (0)
#define CG_DCE(call) ({ ctx->downcount = r_DC; __auto_type cg_dce_ = (call); r_DC = ctx->downcount; cg_dce_; })
'''
IDENT = re.compile(r'\b([A-Za-z_]\w*)\s*\(')


def mask_comments(s):
    """the code part of a line and a parallel string with comments blanked (same length)"""
    out = list(s); i = 0; n = len(s)
    while i < n:
        if s.startswith('//', i):
            for k in range(i, n): out[k] = ' '
            break
        if s.startswith('/*', i):
            j = s.find('*/', i + 2); j = n if j < 0 else j + 2
            for k in range(i, j): out[k] = ' '
            i = j; continue
        if s[i] in '"\'':
            raise ValueError('string/char literal in body: ' + s.strip()[:80])
        i += 1
    return ''.join(out)


def match_paren(m, i):
    """index of the ')' matching the '(' at i in masked line m"""
    d = 0
    for k in range(i, len(m)):
        if m[k] == '(': d += 1
        elif m[k] == ')':
            d -= 1
            if d == 0: return k
    raise ValueError('unbalanced call: ' + m.strip()[:100])


def stmt_context(m, start, end):
    """True if the call m[start:end+1] is a whole expression statement"""
    after = m[end + 1:].lstrip()
    if not after.startswith(';'): return False
    before = m[:start].rstrip()
    if not before: return True
    if before[-1] in '{;}': return True
    if before.endswith(':') and not before.endswith('::'):
        return True   # label or case/default (a ?: would not be followed by a statement end here)
    if before.endswith('else'): return True
    if before[-1] == ')':
        # `if (...) call;` / `for (...) call;` / `while (...) call;`: the ')' closes a control header
        d = 0
        for k in range(len(before) - 1, -1, -1):
            if before[k] == ')': d += 1
            elif before[k] == '(':
                d -= 1
                if d == 0:
                    kw = re.search(r'(\w+)\s*$', before[:k])
                    return bool(kw and kw.group(1) in ('if', 'for', 'while'))
        return False
    return False


def classify(name):
    if name in KW: return None
    if name in PURE or name.startswith(PURE_PREFIX): return 'pure'
    if name in WRAP or name.startswith(WRAP_PREFIX): return 'wrap'
    return 'unknown'


def rewrite_line(l, cnt, unknown):
    m = mask_comments(l)
    # 1) calls (right to left, so earlier offsets stay valid; nested wrapped calls are wrapped inside out)
    sites = []
    for mm in IDENT.finditer(m):
        name = mm.group(1); kind = classify(name)
        if kind is None or kind == 'pure': continue
        if kind == 'unknown': unknown[name] += 1; continue
        # `sagas_sc_hle && sagas_sc_hle(ctx, ...)`: only the call (an identifier directly followed by '(')
        p = m.index('(', mm.start(1) + len(name)); e = match_paren(m, p)
        sites.append((mm.start(1), e, name))
    for s1, e1, n1 in sites:   # a wrapped call inside another one's arguments: not expected, not handled
        if any(s1 < s2 <= e1 for s2, _, _ in sites):
            raise ValueError('nested wrapped calls: ' + l.strip()[:120])
    for start, e, name in sorted(sites, key=lambda t: -t[0]):
        m = mask_comments(l)
        if stmt_context(m, start, e):
            l = l[:start] + 'CG_DCV(' + l[start:e + 1] + ')' + l[e + 1:]; cnt['wrap_stmt'] += 1
        else:
            l = l[:start] + 'CG_DCE(' + l[start:e + 1] + ')' + l[e + 1:]; cnt['wrap_value'] += 1
        cnt['call_' + re.sub(r'_[0-9A-F]{8}.*$', '_X', name)] += 1
    # 2) returns and 3) the counter itself, outside comments
    m = mask_comments(l)
    pieces = []; last = 0
    for mm in re.finditer(r'\breturn\s*;|ctx->downcount\b', m):
        pieces.append(l[last:mm.start()])
        if mm.group(0).startswith('return'):
            pieces.append('{ ctx->downcount = r_DC; return; }'); cnt['return'] += 1
        else:
            pieces.append('r_DC'); cnt['dc_ref'] += 1
        last = mm.end()
    pieces.append(l[last:])
    return ''.join(pieces)


def process(path, cnt, unknown, check):
    src = open(path).read()
    if MARK in src or 'r_DC' in src:
        raise SystemExit('dcreg: %s already has r_DC' % path)
    L = src.split('\n'); out = []; i = 0; changed = False
    while i < len(L):
        hm = HEAD.match(L[i])
        if not hm:
            out.append(L[i]); i += 1; continue
        j = i + 1
        while j < len(L) and L[j] != '}': j += 1
        body = L[i + 1:j]
        k0 = 1 if body and '/* fpfast: ver */' in body[0] else 0
        # conditionals (gpbatch.py's #ifdef SAGAS_GP_TRY) are fine; a body that defines macros is hand-written
        pp = any(re.match(r'#\s*(define|undef|include)\b', b) for b in body)
        if len(body) <= k0 or not DECL.match(body[k0]) or pp:
            cnt['skip_' + ('pp' if pp else 'noreg')] += 1
            out.extend(L[i:j + 1]); i = j + 1; continue
        out.append(L[i]); out.extend(body[:k0])
        out.append('    s64 r_DC = ctx->downcount;   /* dcreg */')
        for b in body[k0:]:
            nb = rewrite_line(b, cnt, unknown)
            changed |= nb != b
            out.append(nb)
        # the fall-through exit: loop_X bodies (and some others) end by running off the closing brace, with no return
        # statement (C17-G bug in the first c17-cgallm: loop_8016F394's charges were lost there)
        out.append('    ctx->downcount = r_DC;   /* dcreg: end of body */')
        out.append(L[j]); cnt['bodies'] += 1; i = j + 1; changed = True
    if changed and not check:
        open(path, 'w').write('\n'.join(out)); cnt['files_changed'] += 1


def _dcreg_transform_one(path):
    cnt = collections.Counter(); unknown = collections.Counter()
    L = open(path).read().split('\n'); out = []; i = 0; changed = False
    while i < len(L):
        hm = HEAD.match(L[i])
        if not hm:
            out.append(L[i]); i += 1; continue
        j = i + 1
        while j < len(L) and L[j] != '}': j += 1
        body = L[i + 1:j]
        k0 = 1 if body and '/* fpfast: ver */' in body[0] else 0
        pp = any(re.match(r'#\s*(define|undef|include)\b', b) for b in body)
        if len(body) <= k0 or not DECL.match(body[k0]) or pp:
            cnt['skip_' + ('pp' if pp else 'noreg')] += 1
            out.extend(L[i:j + 1]); i = j + 1; continue
        out.append(L[i]); out.extend(body[:k0])
        out.append('    s64 r_DC = ctx->downcount;   /* dcreg */')
        for b in body[k0:]:
            nb = rewrite_line(b, cnt, unknown)
            changed |= nb != b
            out.append(nb)
        out.append('    ctx->downcount = r_DC;   /* dcreg: end of body */')
        out.append(L[j]); cnt['bodies'] += 1; i = j + 1; changed = True
    if changed:
        cnt['files_changed'] += 1
    return (path, ('\n'.join(out) if changed else None), dict(cnt), dict(unknown))


def _dcreg_write_one(item):
    path, text = item
    open(path, 'w').write(text)


def add_header(d):
    h = os.path.join(d, 'sagas_dc.h'); s = open(h).read()
    if MARK in s: return False
    at = s.rfind('#endif')
    open(h, 'w').write(s[:at] + HDR.replace('tools/cg/dcreg.py: downcount in a register', MARK) + '\n' + s[at:])
    return True


if __name__ == '__main__':
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import par
    ap = argparse.ArgumentParser()
    ap.add_argument('funcs'); ap.add_argument('--files', default=''); ap.add_argument('--check', action='store_true')
    a = ap.parse_args()
    cnt = collections.Counter(); unknown = collections.Counter()
    files = [f + ('' if f.endswith('.c') else '.c') for f in a.files.split(',') if f] or \
            sorted(f for f in os.listdir(a.funcs) if f.startswith('func_') and f.endswith('.c'))
    paths = [os.path.join(a.funcs, f) for f in files]
    # Single-pass parallel transform: validate zero unknown calls before writing anything!
    results = par.par_map(_dcreg_transform_one, paths)
    to_write = []
    for path, new_text, c_d, u_d in results:
        cnt.update(c_d)
        unknown.update(u_d)
        if new_text is not None:
            to_write.append((path, new_text))
    if unknown:
        raise SystemExit('dcreg: unknown calls in bodies (add to PURE or WRAP after review): ' +
                         ', '.join('%s=%d' % kv for kv in unknown.most_common()))
    if a.check:
        print('dcreg --check: %d files, no unknown calls' % len(files)); sys.exit(0)
    par.par_map(_dcreg_write_one, to_write)
    hdr = add_header(a.funcs)
    print('dcreg: %d files, %d changed; %s; header %s' % (len(files), cnt.pop('files_changed', 0),
          ' '.join('%s=%d' % kv for kv in sorted(cnt.items())), 'appended' if hdr else 'already present'))

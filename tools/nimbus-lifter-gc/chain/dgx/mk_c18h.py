#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import hashlib, json, os, re, subprocess, sys
from collections import Counter
from pathlib import Path
SRC, DST = map(Path, sys.argv[1:3])
_CFG = json.load(open(os.environ['NIMBUS_DGX_CONFIG']))
GAME = True
if GAME:   # no matched C: an empty replacement table; the game's yield points
    tab, addrs, has_calls = [], [], []
    hy_index = {}
    yield_points = {int(x, 16) for x in _CFG['yield']}
    print(f'replacements 0 (no matched C), yield points {len(yield_points)}')
def hyword(i):  # sagas_dc_leaf.c sagas_dc_hy_fill: (i + 1) | (has calls ? 0x8000 : 0)
    return (i + 1) | (0x8000 if has_calls[i] == '1' else 0)

# ---- 1. the tree: hard-link copy, unity repointed ----
subprocess.run(['cp', '-al', str(SRC), str(DST)], check=True)
leaf_batch = None
for b in sorted((DST / 'unity').glob('*.c')):
    t = b.read_text(errors='surrogateescape')
    t = t.replace(str(SRC), str(DST))
    m = re.search(r'^#include "([^"]*/funcs/sagas_dc_leaf\.c)"\n', t, re.M)
    if m:
        assert leaf_batch is None, 'sagas_dc_leaf.c in one batch'
        leaf_batch = b.name
        thunks_inc = m.group(1).replace('sagas_dc_leaf.c', 'sagas_dc_thunks.c')
        t = t.replace(m.group(0), m.group(0) + f'#include "{thunks_inc}"   /* Nimbus dl2: per-callee call thunks (mk_c18h.py) */\n', 1)
    os.unlink(b); b.write_text(t, errors='surrogateescape')
assert leaf_batch, 'the batch with sagas_dc_leaf.c'

# ---- 2. call sites -> thunks ----
SITE = re.compile(r'SAGAS_DC_TRY\(ctx, 0x([0-9A-F]{8})u, func_([0-9A-F]{8}), 0x([0-9A-F]{8})u\)')
used = {}; kinds = Counter(); rows = []; changed = 0
for f in sorted((DST / 'funcs').glob('func_*.c')):
    t = f.read_text(errors='surrogateescape')
    here = set()
    def sub(m):
        T, R = int(m.group(1), 16), m.group(3)
        assert m.group(1) == m.group(2), (f.name, m.group(0))
        if T in yield_points:
            kinds['yield-point-kept'] += 1; return m.group(0)
        k = 'hy' if T in hy_index else 'gen'
        used[T] = k; here.add(T); kinds[f'site-{k}'] += 1
        rows.append((f'funcs/{f.name}', T, k))
        return f'sagas_dct_{T:08X}(ctx, 0x{R}u)'
    u = SITE.sub(sub, t)
    left = len(re.findall(r'SAGAS_DC_TRY\(', u)) - kinds['yield-point-kept'] * 0
    if u != t:
        inc = '#include "sagas_dc.h"\n'
        assert u.count(inc) == 1, f.name
        u = u.replace(inc, inc + '/* Nimbus dl2: per-callee call thunks (funcs/sagas_dc_thunks.c) */\n'
                      + ''.join(f'int sagas_dct_{a:08X}(CPUState*, u32);\n' for a in sorted(here)), 1)
        os.unlink(f); f.write_text(u, errors='surrogateescape'); changed += 1
total_sites = sum(v for k, v in kinds.items())
assert GAME or total_sites == 79964, (total_sites, dict(kinds))

# the thunks
th = ['/* Copyright (c) 2026 The Nimbus Project. All rights reserved.',
      ' * sagas_dc_thunks.c - Nimbus dl2 (tools/dgx/mk_c18h.py): one noinline thunk per direct-call callee. A call site',
      ' * is `sagas_dct_T(ctx, R)`; the thunk keeps the callee\'s dc-site verdict and runs its protocol (sagas_dc.h',
      ' * sagas_dct_gen / sagas_dct_hy). Included in the unity batch after sagas_dc_leaf.c. */']
for T in sorted(used):
    if used[T] == 'gen':
        th.append(f'extern void func_{T:08X}(CPUState*);')
        th.append(f'__attribute__((noinline)) int sagas_dct_{T:08X}(CPUState* ctx, u32 ret) {{ static sagas_dc_site_t s; return sagas_dct_gen(ctx, 0x{T:08X}u, func_{T:08X}, ret, &s); }}')
    else:
        i = hy_index[T]
        th.append(f'extern void func_{T:08X}(CPUState*); extern int hy_{T:08X}(CPUState*);')
        th.append(f'__attribute__((noinline)) int sagas_dct_{T:08X}(CPUState* ctx, u32 ret) {{ static sagas_dc_site_t s; return sagas_dct_hy(ctx, 0x{T:08X}u, func_{T:08X}, hy_{T:08X}, {i}, 0x{hyword(i):04X}u, ret, &s); }}')
(DST / 'funcs/sagas_dc_thunks.c').write_text('\n'.join(th) + '\n')
kinds['thunks-gen'] = sum(1 for v in used.values() if v == 'gen'); kinds['thunks-hy'] = sum(1 for v in used.values() if v == 'hy')

# ---- 3. sagas_dc.h: thunk protocols, cold path, indirect-call verdict with the replacement index ----
h = DST / 'funcs/sagas_dc.h'; hs = h.read_text()
anchor = '#define SAGAS_DC_TRY(ctx, target, fn, ret) ({ static sagas_dc_site_t sagas_dc_site__; sagas_dc_try_s((ctx), (target), (fn), (ret), &sagas_dc_site__); })\n'
assert hs.count(anchor) == 1
hs = hs.replace(anchor, anchor + r'''
/* ---- Nimbus dl2 (2026-10-28, tools/dgx/mk_c18h.py): per-callee thunks ----------------------------------------------
   A direct call site is `sagas_dct_T(ctx, R)` (funcs/sagas_dc_thunks.c). The thunk keeps the callee's verdict (the
   dc-site verdict, a pure function of the callee and the tables) and runs, inline, the protocol of the verdict the
   callee has in practice; any other verdict (stale, or a table refill that changed it) runs sagas_dc_try_s, out of
   line in sagas_dc_leaf.c. Effects are exactly those of sagas_dc_try_s for the same verdict. */
int sagas_dispatch(CPUState* ctx, u32 address);
int sagas_dc_try_cold(CPUState* ctx, u32 target, void (*fn)(CPUState*), u32 ret, sagas_dc_site_t* s);
int sagas_hybrid_dc_call_r(CPUState* ctx, u32 pc, int r, int (*fn)(CPUState*));
/* a generated callee: sagas_dc_try_s's SDC_GEN path */
static inline __attribute__((always_inline)) int sagas_dct_gen(CPUState* ctx, u32 target, void (*fn)(CPUState*), u32 ret, sagas_dc_site_t* s) {
    if (__builtin_expect(s->ver == sagas_dc_ver && s->h == (SDC_GEN << 16), 1)) {
        if (sagas_dc_depth >= SAGAS_DC_MAX_DEPTH || ctx->downcount <= -(s64)SAGAS_DC_BUDGET) return 0;
        s64 before = ctx->downcount;
        ctx->downcount = 0;                /* the callee's loops get their own slice, as from the dispatcher */
        sagas_dc_depth++;
        if (sagas_dc_hook) sagas_dc_hook(ctx, target);
        fn(ctx);
        sagas_dc_depth--;
        ctx->downcount += before;
        return ctx->pc == ret && !ctx->exception && ctx->downcount > -(s64)SAGAS_DC_BUDGET;
    }
    return sagas_dc_try_cold(ctx, target, fn, ret, s);
}
/* a replacement callee (hyfn = hy_fn_table[idx], hyword = its sagas_dc_hy word): the SDC_HY verdict runs
   sagas_dc_hy_call's protocol with the adapter called by symbol; SDC_LEAF (a replacement the bridge leaves out of
   sagas_dc_hy) runs sagas_dc_leaf_call's with the replacement lookup already done */
static inline __attribute__((always_inline)) int sagas_dct_hy(CPUState* ctx, u32 target, void (*fn)(CPUState*), int (*hyfn)(CPUState*),
                                                             int idx, unsigned hyword, u32 ret, sagas_dc_site_t* s) {
    if (__builtin_expect(s->ver == sagas_dc_ver, 1)) {
        const u32 h = s->h;
        if (h == ((SDC_HY << 16) | hyword)) {
            @@RSC@@
            if (sagas_dc_depth >= SAGAS_DC_MAX_DEPTH || ctx->downcount <= -(s64)SAGAS_DC_BUDGET) return 0;
            if ((hyword & 0x8000u) && hy_depth >= 8) return 0;
            s64 before = ctx->downcount;
            ctx->downcount = 0;
            sagas_dc_depth++;
            ctx->pc = target;
            int ran = hyfn(ctx) || sagas_dispatch(ctx, target);
            sagas_dc_depth--;
            ctx->downcount += before;
            if (!ran) { ctx->pc = target; return 0; }
            return ctx->pc == ret && !ctx->exception && ctx->downcount > -(s64)SAGAS_DC_BUDGET;
        }
        if (h == (SDC_LEAF << 16)) {
            if (sagas_dc_depth >= SAGAS_DC_MAX_DEPTH || ctx->downcount <= -(s64)SAGAS_DC_BUDGET) return 0;
            s64 before = ctx->downcount;
            ctx->downcount = 0;
            sagas_dc_depth++;
            int ran = sagas_hybrid_dc_call_r(ctx, target, idx, hyfn);
            sagas_dc_depth--;
            ctx->downcount += before;
            if (!ran) { ctx->pc = target; return 0; }
            return ctx->pc == ret && !ctx->exception && ctx->downcount > -(s64)SAGAS_DC_BUDGET;
        }
    }
    return sagas_dc_try_cold(ctx, target, fn, ret, s);
}
'''.replace('            @@RSC@@\n', '' if GAME else '            if (target == 0x80240FFCu && sagas_rsc_noop(ctx, hyword, ret)) return 1;\n'), 1)
old_ic = '''        if (sagas_dc_allow[w]) { ic->h = SDC_GEN << 16; (void)cp_icall_miss(target, ic); }   /* sets ic->t and ic->f */
        else { ic->t = target; ic->f = 0; ic->h = sagas_dc_leaf[w] ? (SDC_LEAF << 16) : (SDC_NONE << 16); }
        ic->ver = sagas_dc_ver;
    }
    if (__builtin_expect((ic->h >> 16) != SDC_GEN, 0))
        return (ic->h >> 16) == SDC_LEAF ? sagas_dc_leaf_call(ctx, target, ret) : 0;'''
assert hs.count(old_ic) == 1
hs = hs.replace(old_ic, '''        if (sagas_dc_allow[w]) { ic->h = SDC_GEN << 16; (void)cp_icall_miss(target, ic); }   /* sets ic->t and ic->f */
        else {   /* Nimbus dl2: a replacement callee's raw index rides with the verdict (h low half = index + 1) */
            ic->t = target; ic->f = 0;
            if (sagas_dc_leaf[w]) { const int r = sagas_bridge_replacement ? sagas_bridge_replacement(target) : -1; ic->h = (SDC_LEAF << 16) | (u32)(r + 1); }
            else ic->h = SDC_NONE << 16;
        }
        ic->ver = sagas_dc_ver;
    }
    if (__builtin_expect((ic->h >> 16) != SDC_GEN, 0)) {
        if ((ic->h >> 16) != SDC_LEAF) return 0;
        const int r = (int)(ic->h & 0xFFFFu) - 1;
        if (r < 0 || !hy_fn_table) return sagas_dc_leaf_call(ctx, target, ret);
        /* sagas_dc_leaf_call, the replacement lookup done */
        if (sagas_dc_depth >= SAGAS_DC_MAX_DEPTH || ctx->downcount <= -(s64)SAGAS_DC_BUDGET) return 0;
        s64 lbefore = ctx->downcount;
        ctx->downcount = 0;
        sagas_dc_depth++;
        int ran = sagas_hybrid_dc_call_r(ctx, target, r, hy_fn_table[r]);
        sagas_dc_depth--;
        ctx->downcount += lbefore;
        if (!ran) { ctx->pc = target; return 0; }
        return ctx->pc == ret && !ctx->exception && ctx->downcount > -(s64)SAGAS_DC_BUDGET;
    }''', 1)
anchor2 = 'void (*cp_icall_miss(u32 target, cp_ic_t* ic))(CPUState*);\n'
assert hs.count(anchor2) == 1
hs = hs.replace(anchor2, anchor2 + 'extern int sagas_bridge_replacement(u32 pc) __attribute__((weak));   /* Nimbus dl2 (bridge): raw replacement index, -1 */\n'
                'int sagas_hybrid_dc_call_r(CPUState* ctx, u32 pc, int r, int (*fn)(CPUState*));\n', 1)
os.unlink(h); h.write_text(hs)

# ---- 4. sagas_dc_leaf.c: the cold path; misses resolved through the dispatcher's O(1) table ----
lf = DST / 'funcs/sagas_dc_leaf.c'; ls = lf.read_text()
old = '    void (*fn)(CPUState*) = sagas_dc_allow[w] ? dolrecomp_find_original(pc) : 0;'
assert ls.count(old) == 1
ls = ls.replace(old, '    void (*fn)(CPUState*) = sagas_dc_allow[w] ? sagas_dc_resolve(pc) : 0;', 1)
old = '''void (*cp_icall_miss(u32 target, cp_ic_t* ic))(CPUState*) {
    DolRecompFunction fn = dolrecomp_find_original(target);'''
assert ls.count(old) == 1
ls = ls.replace(old, '''void (*cp_icall_miss(u32 target, cp_ic_t* ic))(CPUState*) {
    DolRecompFunction fn = (DolRecompFunction)sagas_dc_resolve(target);''', 1)
anchor = '/* core-opt cg13 (#4): the generated function the dispatcher would run for pc'
assert ls.count(anchor) == 1
ls = ls.replace(anchor, r'''/* Nimbus dl2: the function dolrecomp_find_original(pc) returns, from the dispatcher's word table (sd_fn, checked
   against dolrecomp_find_original for every word when it was built) in O(1); the run-list walk only where the table
   has nothing for pc */
extern void (*sagas_dispatch_lookup(u32 address))(CPUState*) __attribute__((weak));
static void (*sagas_dc_resolve(u32 pc))(CPUState*) {
    void (*fn)(CPUState*) = sagas_dispatch_lookup ? sagas_dispatch_lookup(pc) : 0;
    return fn ? fn : (void (*)(CPUState*))dolrecomp_find_original(pc);
}
/* Nimbus dl2: the thunks' cold path (sagas_dc.h sagas_dct_gen / sagas_dct_hy): any verdict, as a site did */
__attribute__((noinline, cold)) int sagas_dc_try_cold(CPUState* ctx, u32 target, void (*fn)(CPUState*), u32 ret, sagas_dc_site_t* s) {
    return sagas_dc_try_s(ctx, target, fn, ret, s);
}
''' + anchor, 1)
os.unlink(lf); lf.write_text(ls)
man = json.loads((SRC / 'MANIFEST.json').read_text())
man['c18h'] = dict(funcs_changed=changed,site_kinds=dict(kinds),thunk_batch=leaf_batch)
os.unlink(DST / 'MANIFEST.json'); (DST / 'MANIFEST.json').write_text(json.dumps(man, indent=1))
with open(DST / 'C18H_SITES.tsv', 'w') as w:
    w.write('file\tcallee\tkind\n')
    for r in rows: w.write(f'{r[0]}\t{r[1]:08X}\t{r[2]}\n')
print(f'tree {DST}: {changed} funcs rewritten; {dict(kinds)}; thunks in {leaf_batch}')

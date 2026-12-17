#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Call-protocol pass (PLAN.md WP7, calls.md P4/P6). Rewrites a regalloc'd funcs dir IN PLACE; run after
regalloc.py (composes with cr0.py / loopbudget.py). func_X_orig copies are never touched; icall/hub/entry
work on the main func_X only. Each rewrite is exact, and each can be switched off:

 icall  blrl/bctrl/bcctrl/bclrl in the main function. Today `ctx->pc = target; <edge fixup>; goto
        return_dispatch_X;` always returns to the dispatcher: the whole DC chain unwinds, the dispatcher
        runs the target, its blr comes back to the dispatcher, which resumes every unwound frame through
        its pc switch. Now, when the target is not one of the hub's own cases (a range test), the site
        stores the hub's dirty set (the hub default body, which is what the original path stores before
        returning) and calls the target through the DC protocol (cp_icall in callproto.h: the same
        allow/leaf/depth/budget/hook/downcount/return checks as SAGAS_DC_TRY, the function found with
        dolrecomp_find_original behind a per-site inline cache). Success continues at label_RET with the
        loads of RET's TRUE-entry stub (what every SAGAS_DC_TRY success edge does); anything else returns to
        the dispatcher with the state the callee left, exactly as a failed SAGAS_DC_TRY. Targets inside the
        hub's case range take the original path. Same contract as a direct `bl`: the callee runs the code the
        dispatcher would run; dispatcher visits happen per SAGAS_DC_BUDGET instead of per call.
 hub    return_dispatch_X: a pc outside [min case, max case] is not a case, so the budget check and the
        switch both end in the default body; test the range first and take the default body at once
        (the budget-exit body equals the default body; checked, else the hub is left alone).
 entry  main pc switch with >= --start-min (3) cases: test the function start first (DC calls and
        dispatcher calls enter there), then the switch (the start case stays in it, unreachable).
 leaf   (opt-in, --leaf) SAGAS_DC_TRY to an address of the --repl hint (the core's hybrid replacements; default
        cgopp/calls/repl.json) becomes CP_DC_TRY_R: the allow byte is expected 0 and sagas_dc_leaf.c's
        sagas_dc_leaf_call is inlined (callproto.h). The hint only changes code layout: every byte
        combination takes exactly SAGAS_DC_TRY's path. Applied only when the tree's sagas_dc_leaf.c has
        the expected sagas_dc_leaf_call body. Main and loop_ functions; _orig copies are left alone.
 hook   sagas_dc.h gets `#ifdef CG_DC_NO_HOOK / #define sagas_dc_hook 0` right after the hook's
        declaration (cp_icall's test is also under #ifndef CG_DC_NO_HOOK): default builds are unchanged,
        a play-only build (the standalone host never sets sagas_dc_hook; only the hy_boot chassis does, in
        trace mode) may define it. sagas_dc_try's own text is left alone (dcmerge.py compares it).
 Refuses (exit 1, nothing changed) a dir without sagas_dc.h's sagas_dc_try or (icall on) sagas_dc_leaf.c.

usage: callproto.py FUNCS_DIR [--no-icall] [--no-hub] [--no-entry] [--leaf] [--start-min N] [--expect]
                              [--repl FILE.json|FILE.txt]
"""
import os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEF_REPL = os.path.expanduser('~/agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021/cgopp/calls/repl.json')
LEAF_CALL_BODY = """int sagas_dc_leaf_call(CPUState* ctx, u32 target, u32 ret) {
    if (sagas_dc_depth >= SAGAS_DC_MAX_DEPTH || ctx->downcount <= -(s64)SAGAS_DC_BUDGET) return 0;
    s64 before = ctx->downcount;
    ctx->downcount = 0;
    sagas_dc_depth++;
    int ran = sagas_hybrid_dc_call(ctx, target);
    sagas_dc_depth--;
    ctx->downcount += before;
    if (!ran) { ctx->pc = target; return 0; }
    return ctx->pc == ret && !ctx->exception && ctx->downcount > -(s64)SAGAS_DC_BUDGET;
}"""
HOOK_DECL = 'extern void (*sagas_dc_hook)(CPUState* ctx, u32 target);'
HOOK_OFF = ('#ifdef CG_DC_NO_HOOK   /* tools/cg/callproto.py: play-only builds may drop the trace hook (the standalone\n'
            '                          host never sets it; the hy_boot chassis / tools/gate.py do, in trace mode) */\n'
            '#define sagas_dc_hook ((void (*)(CPUState*, u32))0)\n'
            '#endif\n')
DCTRY = re.compile(r'SAGAS_DC_TRY\(ctx, 0x([0-9A-F]{8})u, func_[0-9A-F]{8}, 0x[0-9A-F]{8}u\)')
HDR_MARK = '/* ---- tools/cg/callproto.py'
RT_MARK = '/* tools/cg/callproto.py runtime */'
RT_SRC = r"""/* indirect-call inline cache miss: the generated function the dispatcher runs for target
   (sagas_dispatch: sd_fn[w], built from and checked against dolrecomp_find_original) */
void (*cp_icall_miss(u32 target, cp_ic_t* ic))(CPUState*) {
    DolRecompFunction fn = dolrecomp_find_original(target);
    ic->t = target; ic->f = fn;
    return fn;
}
int cp_icall_do(CPUState* ctx, u32 target, u32 ret, cp_ic_t* ic) { return cp_icall_body(ctx, target, ret, ic); }
"""
FUNC_HDR = re.compile(r'^(static )?(__attribute__\(\([^)]*\)\) )?void ((?:func|loop)_\w+)\(CPUState\* ctx\) \{$')
CASE = re.compile(r'^    case 0x([0-9A-F]{8})u: (.*)$')
BUDGET = re.compile(r'^    if \(ctx->downcount <= -\(s64\)\w+\) (.*)$')
ICALL = re.compile(r'^    // ([0-9A-F]{8}): (blrl|bctrl|bcctrl|bclrl)\b')
RETSET = re.compile(r'^\s*(?:r_LR|ctx->lr) = 0x([0-9A-F]{8})u;$')


def split_exit(body):
    """'return;' -> '' ; '{ S; return; }' -> 'S; ' ; else None"""
    if body == 'return;': return ''
    m = re.match(r'^\{ (.*)return; \}$', body)
    if m and 'return' not in m.group(1) and 'goto' not in m.group(1): return m.group(1)
    return None


def parse_switch(L, i):
    """L[i] == '    switch (ctx->pc) {'. -> (cases {pc: body}, default body, index of closing '    }')"""
    cases = {}; dflt = None; j = i + 1
    while L[j] != '    }':
        m = CASE.match(L[j])
        if m: cases[int(m.group(1), 16)] = m.group(2)
        elif L[j].startswith('    default: '): dflt = L[j][len('    default: '):]
        else: return None
        j += 1
    return cases, dflt, j


def process_func(L, a, b, name, opt, st):
    """main function lines L[a..b] (header .. closing brace). Returns list of (index, action, payload)."""
    fpc = int(name[5:13], 16)
    edits = []
    # main pc switch
    k = a + 1
    if k <= b and re.match(r'^    (u32|f64|u64|s64) r_', L[k]): k += 1
    main = parse_switch(L, k) if L[k] == '    switch (ctx->pc) {' else None
    mcases = main[0] if main else {}
    # hub
    hub = None
    for h in range(b, a, -1):
        if L[h] == 'return_dispatch_%s:' % name[5:]:
            m = BUDGET.match(L[h + 1])
            if m and L[h + 2] == '    switch (ctx->pc) {':
                sw = parse_switch(L, h + 2)
                if sw and sw[1] is not None and sw[1] == m.group(1) and split_exit(sw[1]) is not None:
                    hub = dict(label=h, cases=sw[0], body=sw[1])
            if hub is None: st['hub_irregular'] += 1
            break
    # entry: start first
    if opt['entry'] and main and fpc in mcases and len(mcases) >= opt['start_min']:
        cond = '__builtin_expect(ctx->pc == 0x%08Xu, 1)' % fpc if opt['expect'] else 'ctx->pc == 0x%08Xu' % fpc
        edits.append((k, 'before', '    if (%s) %s' % (cond, mcases[fpc])))
        st['entry'] += 1
    # hub: range first
    if opt['hub'] and hub and hub['cases']:
        lo, hi = min(hub['cases']), max(hub['cases'])
        edits.append((hub['label'], 'after', '    if ((u32)(ctx->pc - 0x%08Xu) > 0x%Xu) %s' % (lo, hi - lo, hub['body'])))
        st['hub'] += 1
    # icall sites
    if opt['icall']:
        for i in range(a, b):
            m = ICALL.match(L[i])
            if not m: continue
            st['icall_seen'] += 1
            blk = range(i + 1, min(i + 14, b))
            ret = None; pcl = None
            for j in blk:
                mm = RETSET.match(L[j])
                if mm: ret = int(mm.group(1), 16)
                if L[j].strip() == 'ctx->pc = target;': pcl = j; break
            if pcl is None or ret is None or ret != int(m.group(1), 16) + 4:
                st['icall_skip_form'] += 1; continue
            if not re.match(r'^        u32 target = \S+ & ~3u;$', L[i + 2]):
                st['icall_skip_form'] += 1; continue
            if ret not in mcases:
                st['icall_skip_noentry'] += 1; continue
            stub = mcases[ret]
            nxt = L[pcl + 1]
            ind = re.match(r'^(\s*)', nxt).group(1)
            g = 'goto return_dispatch_%s;' % name[5:]
            ic = '{ static cp_ic_t cp_ic; if (cp_icall(ctx, target, 0x%08Xu, &cp_ic)) %s }' % (ret, stub)
            if nxt.strip() == g or (nxt.strip().startswith('{ ') and nxt.strip().endswith(' ' + g + ' }')):
                # hub path: guard on the hub's case range, store the hub default set, call
                if hub is None: st['icall_skip_hub'] += 1; continue
                stores = split_exit(hub['body'])
                if hub['cases']:
                    lo, hi = min(hub['cases']), max(hub['cases'])
                    guard = '(u32)(target - 0x%08Xu) > 0x%Xu' % (lo, hi - lo)
                else:
                    guard = '1'
                new = 'if (__builtin_expect(%s, 1)) { %s%s return; } %s' % (guard, stores, ic, g)
                line = nxt.replace(g, new, 1) if nxt.strip() != g else ind + new
            else:
                inner = nxt.strip()
                stores = split_exit(inner)
                if stores is None: st['icall_skip_form'] += 1; continue
                line = ind + '{ %s%s return; }' % (stores, ic)
            edits.append((pcl + 1, 'replace', line))
            st['icall'] += 1
    return edits


def process(path, opt, st):
    L = open(path).read().split('\n')
    edits = []
    i = 0
    while i < len(L):
        m = FUNC_HDR.match(L[i])
        if not m: i += 1; continue
        j = i + 1
        while L[j] != '}': j += 1
        name = m.group(3)
        if not m.group(1) and name.startswith('func_') and not name.endswith('_orig'):
            edits += process_func(L, i, j, name, opt, st)
        if opt['repl'] and not name.endswith('_orig'):
            for k in range(i, j):
                if 'SAGAS_DC_TRY(' not in L[k]: continue
                def sub(mm):
                    if int(mm.group(1), 16) in opt['repl']:
                        st['leaf'] += 1
                        return 'CP_DC_TRY_R' + mm.group(0)[len('SAGAS_DC_TRY'):]
                    return mm.group(0)
                nl = DCTRY.sub(sub, L[k])
                if nl != L[k]: edits.append((k, 'replace_leaf', nl))
        i = j + 1
    if not edits: return False
    for k, act, txt in sorted(edits, key=lambda e: -e[0]):
        if act == 'replace_leaf':
            L[k] = txt
        elif act == 'replace': L[k] = txt
        elif act == 'before': L.insert(k, txt)
        elif act == 'after': L.insert(k + 1, txt)
    open(path, 'w').write('\n'.join(L))
    return True


def main():
    a = sys.argv[1:]
    d = a[0]
    opt = dict(icall='--no-icall' not in a, hub='--no-hub' not in a, entry='--no-entry' not in a,
               expect='--expect' in a, start_min=int(a[a.index('--start-min') + 1]) if '--start-min' in a else 3,
               repl=set())
    import collections
    st = collections.Counter(); changed = 0; n = 0
    r = os.path.join(d, 'sagas_dc_leaf.c')
    # fail closed before touching any file: only a Sagas DC tree (sagas_dc.h with sagas_dc_try, and the
    # sagas_dc_leaf.c that receives cp_icall_do) can take the rewrite (PLAN G10: no-op elsewhere)
    h = os.path.join(d, 'sagas_dc.h')
    hs = open(h).read() if os.path.exists(h) else ''
    if 'int sagas_dc_try(CPUState* ctx' not in hs or HOOK_DECL not in hs or (opt['icall'] and not os.path.exists(r)):
        sys.exit('callproto: %s is not a Sagas direct-call tree (sagas_dc.h with sagas_dc_try, sagas_dc_leaf.c); '
                 'nothing changed' % d)
    if '--leaf' in a:
        rp = a[a.index('--repl') + 1] if '--repl' in a else DEF_REPL
        if not os.path.exists(r) or LEAF_CALL_BODY not in open(r).read():
            print('callproto: sagas_dc_leaf.c lacks the expected sagas_dc_leaf_call, leaf rewrite off')
        elif not os.path.exists(rp):
            print('callproto: no replacement hint %s, leaf rewrite off' % rp)
        else:
            t = open(rp).read()
            if rp.endswith('.json'):
                import json
                opt['repl'] = set(json.loads(t)['addrs'])
            else:
                opt['repl'] = {int(x, 16) for x in t.split()}
    for f in sorted(os.listdir(d)):
        if f.startswith('func_') and f.endswith('.c'):
            n += 1
            changed += process(os.path.join(d, f), opt, st)
    s = open(h).read()
    if HDR_MARK not in s:
        # -DCG_DC_NO_HOOK: a macro right after the declaration folds every `if (sagas_dc_hook)` test.
        # sagas_dc_try's text stays as it is (dcmerge.py's DC_TRY_REF check compares it verbatim).
        if 'CG_DC_NO_HOOK' not in s:
            e = s.index('\n', s.index(HOOK_DECL)) + 1
            s = s[:e] + HOOK_OFF + s[e:]
        at = s.rfind('#endif')
        s = s[:at] + open(os.path.join(HERE, 'callproto.h')).read() + '\n' + s[at:]
        open(h, 'w').write(s)
    if os.path.exists(r):
        s = open(r).read()
        if RT_MARK not in s:
            open(r, 'w').write(s + '\n' + RT_MARK + '\n' + RT_SRC)
    print('callproto: %d files, %d changed; %s' % (n, changed, ' '.join('%s=%d' % kv for kv in sorted(st.items()))))


if __name__ == '__main__':
    main()

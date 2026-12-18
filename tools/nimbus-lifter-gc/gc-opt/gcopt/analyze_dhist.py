# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Dispatcher histogram analyzer: why does execution leave native code?

Input: host logs with SAGAS_DISPATCH_HIST=1 lines
    [dhist] total N, budget-length M          (M: dispatches that ran >= 4096 guest cycles, i.e. ended on a budget)
    [dhist] <pc> <count>                      (top 60 dispatch targets)
and the tree the core was built from (plus the core's sources for its replacement table and bridge tokens).

Every target pc is classified from code patterns and the core's own tables, never from addresses:
  bridge-token   pc in [TOKEN_BASE, TOKEN_BASE + 4*MAX_FIBERS): a guest callee of matched C returned to its
                 fiber's continuation token through the dispatcher (bridge source #define TOKEN_BASE)
  cold-gate      pc is T or R of a cg-inline site whose gate can never pass (kind=gen of a function in the core's
                 replacement table, or kind=repl of one that is not): every call and return leaves
  sc-return      pc is right after an `sc`: the exception's rfi lands there through the dispatcher
  unwind         pc is the return address of `bl T` and a hotter-or-equal target deeper in T's call tree explains
                 it: the host call chain was unwound below (chain is followed to its root)
  yield          pc is a bridge yield point (tree runtime yield[] list) or the return from one
  repl-return    return address of `bl T`, T a replacement, nothing deeper explains it
  dc-unwind      return address of `bl T`, T generated, nothing deeper in this log explains it: the direct call
                 came back after the budget ran out (sagas_dc_try returns 0 when the chain used > SAGAS_DC_BUDGET)
                 or T left native code (task switch, exception)
  icall-return   return address of an indirect call (blrl/bctrl) that did not complete in place
  idle-loop / spin-loop / loop-budget
                 pc is a loop header with a budget exit; tiny load/compare/branch loops are spin loops
                 (r13-relative flag poll = the OS idle loop the host idle-skips)
  jump-table     a no-fall-through entry of a function with a computed bctr: a switch case the bctr reaches
                 through the dispatcher
  call-entry     a function entry reached through the dispatcher (indirect callers, matched C, failed DC tries)
  other          anything else (resume after an interrupt/exception, mid-function entry)
Then entries are grouped by root cause into a ranked lead list with suggested fixes.
"""
import collections
import os
import re

from . import tree as T

HIST = re.compile(r'^\[dhist\] ([0-9a-fA-F]{8}) (\d+)\s*$')
TOTAL = re.compile(r'^\[dhist\] total (\d+), budget-length (\d+)')
BRANCH_MN = re.compile(r'^b(?:c|eq|ne|lt|gt|le|ge|dnz|dz|ns|so)?[+-]?$')
STORE_MN = re.compile(r'^(st|psq_st|dcb)')

FIX = {
    'cold-gate': 'retag the inline sites to the kind the core table says (gcopt idiom inline-kind; automatic, exact)',
    'sc': 'system-call HLE: the sc function calls the host hook in place (gcopt idiom sc-hle) and the host runs the '
          '0xC00 handler effects (host_sc_hle; check the handler words of this SDK)',
    'bridge-token': 'matched-C callers whose guest callees come back through the dispatcher: extend direct-link '
                    '(hy_call -> callee in place) / bridge service for the hot callers; check what the callee did '
                    '(budget expiry inside call_hook, exception, yield)',
    'yield': 'by design (the bridge parks/swaps fibers there); cost is per yield call: reduce calls or HLE the '
             'thread switch only with a verifier',
    'repl': 'replacement called/returning through the dispatcher: enable it in sagas_dc_hy (with_calls) or direct-link it',
    'dc-unwind': 'the direct-call chain below came back after the budget ran out (or left native code): resume in place '
                 'with a host service hook when the callee returned to RET (as the bridge does at -1024), or make the '
                 'callee cheaper; see budget-length',
    'icall': 'indirect call that did not complete in place: callproto icall coverage / inline cache for that site',
    'idle-loop': 'expected: OS idle loop; make sure the host idle-skips it (SAGAS_IDLE_PC / SDA offset)',
    'spin-loop': 'polling loop that exits on budget: HLE the polled device flag or idle-skip it like the OS idle loop',
    'loop-budget': 'loop budget exits (expected; adaptive budget was a measured dead end on Sagas)',
    'call': 'function entry via the dispatcher: who calls it? indirect callers -> callproto; matched-C callers -> '
            'direct-link; failed DC tries -> budget/depth',
    'jump-table': 'switch jump table: the bctr leaves to the dispatcher for every case (and the function then returns '
                  'through the dispatcher, unwinding its callers): add the table targets to the function\'s return_dispatch '
                  'hub so the bctr stays in the function (the hub is the function\'s own pc switch: exact)',
    'other': 'read the code at pc: resumes after interrupts / exceptions / task switches',
}


def parse_log(path):
    total = budget = None
    hist = []
    for l in open(path, errors='replace'):
        m = TOTAL.match(l)
        if m:
            total, budget = int(m.group(1)), int(m.group(2))
            hist = []          # the last histogram in the log wins
            continue
        m = HIST.match(l)
        if m:
            hist.append((int(m.group(1), 16), int(m.group(2))))
    return total, budget, hist


class Ctx:
    def __init__(self, tree_root, core_sources):
        root, funcs, _ = _dirs(tree_root)
        self.funcs = funcs
        self.idx = T.TreeIndex(funcs)
        self.repl = T.core_replacements(core_sources)
        self.yields = T.yield_points(funcs)
        tb, nmax = T.token_base(core_sources)
        self.token_src = 'core sources' if tb is not None else 'default'
        self.tb, self.tmax = (tb if tb is not None else 0xF1000000), nmax
        idx = self.idx
        self.cold_T = collections.defaultdict(list)
        self.cold_R = {}
        self.sc_after = {}
        self.budget_targets = collections.defaultdict(list)
        for a in idx.starts:
            inf = idx.info(a)
            for site, t, r, kind, arr in inf['inline']:
                want = 'repl' if t in self.repl else 'gen'
                if self.repl and (kind != want or (arr and arr != {'gen': 'sagas_dc_allow', 'repl': 'sagas_dc_leaf'}[kind])):
                    self.cold_T[t].append((a, site, r, kind))
                    self.cold_R[r] = (a, site, t, kind)
            for s in idx.own(a, ('sc',)):
                self.sc_after[s + 4] = a
            for t, mac in inf['budget']:
                self.budget_targets[t].append((a, mac))
        self._fwd = {}
        self._spin = {}

    def is_spin(self, q):
        if q not in self._spin:
            sh = loop_shape(self, q) if q in self.budget_targets else None
            self._spin[q] = bool(sh and sh[0] <= 6 and not sh[1])
        return self._spin[q]

    def sc_auto(self, f):
        """does gcopt's sc-hle signature (sc; blr) match an sc of function f"""
        from .idioms import schle
        p = self.idx.path.get(f)
        return bool(p and schle.sc_sites(T.read(p), 'func_%08X' % f))

    def callees(self, f):
        if f not in self._fwd:
            self._fwd[f] = {t for _, t in self.idx.bl_sites(f)}
        return self._fwd[f]

    def depth(self, t, g, limit=8):
        """bl call depth from function t to function g (0: g is t), None if g is not reached within limit"""
        if t == g:
            return 0
        seen = {t}
        fr = [t]
        for k in range(1, limit + 1):
            nxt = []
            for f in fr:
                for c in self.callees(f):
                    if c == g:
                        return k
                    if c not in seen:
                        seen.add(c)
                        nxt.append(c)
            fr = nxt
            if not fr:
                break
        return None


def _dirs(root):
    root = os.path.abspath(root)
    if os.path.isdir(os.path.join(root, 'funcs')):
        return root, os.path.join(root, 'funcs'), None
    return os.path.dirname(root), root, None


def loop_shape(c, pc):
    """(n insns, has store/call, r13 load) of a loop whose header is pc and whose back branch targets pc; None"""
    f = c.idx.func_of(pc)
    if f is None:
        return None
    text = T.read(c.idx.path[f])
    ins = {}
    for m in re.finditer(r'^    // ([0-9A-F]{8}): (\S+)\s*(.*?)\s*$', text, re.M):
        a = int(m.group(1), 16)
        if pc <= a < pc + 4 * 12 and a not in ins:
            ins[a] = (m.group(2), m.group(3))
    seq = []
    a = pc
    while a in ins and len(seq) < 12:
        mn, ops = ins[a]
        seq.append((a, mn, ops))
        if BRANCH_MN.match(mn.rstrip('+-')) or mn.startswith('b'):
            if ('0x%08X' % pc).lower() in ops.lower():
                body = seq
                bad = any(STORE_MN.match(x[1]) or x[1] in ('bl', 'sc') for x in body)
                r13 = any(x[1].startswith('l') and '(r13)' in x[2] for x in body)
                return len(body), bad, r13
            if mn in ('b', 'blr', 'bctr'):
                return None
        a += 4
    return None


def classify(c, pc, hist_map):
    idx = c.idx
    d = {'pc': '%08X' % pc}
    if c.tb <= pc < c.tb + 4 * c.tmax and not (pc & 3):
        d.update(cls='bridge-token', root=('bridge-token', None), why='bridge continuation token of fiber %d (TOKEN_BASE %08X, %s)' % ((pc - c.tb) // 4, c.tb, c.token_src))
        return d
    f = idx.func_of(pc)
    d['func'] = '%08X' % f if f is not None else None
    if f is None:
        d.update(cls='other', root=('other', pc), why='outside the tree')
        return d
    if pc in c.yields:
        d.update(cls='yield', root=('yield', pc), why='bridge yield point (tree runtime yield[] list)')
        return d
    if pc in c.cold_T:
        sites = c.cold_T[pc]
        fs = collections.Counter('%08X' % s[0] for s in sites)
        d.update(cls='cold-gate', root=('cold-gate', pc),
                 why='target of %d always-cold cg-inline gates (kind=%s, %s the core replacement table) in %s'
                 % (len(sites), sites[0][3], 'in' if pc in c.repl else 'not in', ', '.join('func_%s x%d' % kv for kv in fs.items())))
        return d
    if pc in c.cold_R:
        a, site, t, kind = c.cold_R[pc]
        d.update(cls='cold-gate', root=('cold-gate', t), why='return of the always-cold cg-inline site %08X (T=%08X kind=%s) in func_%08X' % (site, t, kind, a))
        return d
    if pc in c.sc_after:
        d.update(cls='sc-return', root=('sc', c.sc_after[pc]), why='right after `sc` in func_%08X: the system-call exception returns through the dispatcher' % c.sc_after[pc])
        return d
    if pc in c.budget_targets:
        sh = loop_shape(c, pc)
        mac = c.budget_targets[pc][0][1]
        if sh and sh[0] <= 6 and not sh[1]:
            k = 'idle-loop' if sh[2] else 'spin-loop'
            d.update(cls=k, root=(k, pc), why='%d-instruction load/compare loop%s, exits on %s' % (sh[0], ' polling an r13 (SDA) flag' if sh[2] else '', mac))
            return d
    t = idx.bl_at(pc - 4)
    if t is not None and t in c.yields:
        d.update(callee='%08X' % t, cls='yield', root=('yield', t), why='return from the yield point %08X' % t)
        return d
    if t is not None:
        d['callee'] = '%08X' % t
        cnt = hist_map[pc]
        best = None       # (depth, -count, q): the nearest deeper target first, then the hottest
        for q, n in hist_map.items():
            if q == pc or q == t or n < 0.5 * cnt or c.is_spin(q) or c.tb <= q < c.tb + 4 * c.tmax:
                continue      # idle/spin loops and bridge tokens run in their own thread / fiber, not under this call
            fq = idx.func_of(q)
            dq = c.depth(t, fq) if fq is not None else None
            if dq is not None:
                k = (dq, -n, q)
                if best is None or k < best:
                    best = k
        best = best[2] if best else None
        if best is not None:
            d.update(cls='unwind', via='%08X' % best, why='return of bl %08X; unwound from %08X (%d) deeper in its call tree' % (t, best, hist_map[best]))
            return d
        if t in c.repl:
            d.update(cls='repl-return', root=('repl', t), why='return of bl %08X (matched-C replacement) through the dispatcher' % t)
            return d
        if pc in c.budget_targets:
            d.update(cls='loop-budget', root=('loop-budget', pc), why='loop header after bl %08X, budget exit (%s)' % (t, c.budget_targets[pc][0][1]))
            return d
        d.update(cls='dc-unwind', root=('dc-unwind', t), why='return of bl %08X (generated): the direct call came back after the budget ran out or the callee left native code' % t)
        return d
    prev = idx.insn_text(pc - 4) or ''
    if re.match(r'^(blrl|bctrl|bcctrl|bclrl)\b', prev):
        d.update(cls='icall-return', root=('icall', pc), why='return of the indirect call `%s` at %08X' % (prev, pc - 4))
        return d
    if pc in c.budget_targets:
        d.update(cls='loop-budget', root=('loop-budget', pc), why='loop header, budget exit (%s)' % c.budget_targets[pc][0][1])
        return d
    if pc == f:
        callers = c.idx.callers().get(pc, [])
        if pc in c.repl:
            d.update(cls='call-entry', root=('repl', pc), why='entry of a matched-C replacement reached through the dispatcher (%d static bl callers)' % len(callers))
        else:
            d.update(cls='call-entry', root=('call', pc), why='function entry through the dispatcher (%d static bl callers%s)' % (len(callers), '; only indirect/matched-C callers' if not callers else ''))
        return d
    bctr = idx.own(f, ('bctr', 'bcctr'))
    if bctr and re.match(r'^(b|bctr|blr) ', prev + ' ') and pc in (idx.info(f).get('entries') or []):
        d.update(cls='jump-table', root=('jump-table', f),
                 why='entry of func_%08X after `%s` (no fall-through) in a function with a computed bctr at %s: a jump-table target the bctr reaches through the dispatcher'
                 % (f, prev, ' '.join('%08X' % x for x in bctr[:3])))
        return d
    d.update(cls='other', root=('other', pc), why='mid-function entry after `%s`' % prev)
    return d


def analyze(logs, tree_root, core_sources, top=60):
    c = Ctx(tree_root, core_sources)
    out = {'tree': c.funcs, 'core_sources': core_sources, 'repl_count': len(c.repl), 'yields': sorted('%08X' % y for y in c.yields),
           'cold_gate_targets': {('%08X' % k): len(v) for k, v in c.cold_T.items()}, 'logs': []}
    for lp in logs:
        total, budget, hist = parse_log(lp)
        hist = hist[:top]
        hm = dict(hist)
        ents = [dict(classify(c, pc, hm), count=n) for pc, n in hist]
        byp = {e['pc']: e for e in ents}

        def root(e, seen=()):
            if e.get('via'):
                q = byp.get(e['via'])
                if q is not None and e['via'] not in seen:
                    return root(q, seen + (e['pc'],))
            return tuple(e.get('root') or ('other', e['pc']))
        leads = collections.OrderedDict()
        for e in ents:
            r = root(e)
            e['root_key'] = '%s %s' % (r[0], ('%08X' % r[1]) if isinstance(r[1], int) else (r[1] or ''))
            L = leads.setdefault(e['root_key'], {'kind': r[0], 'key': e['root_key'], 'count': 0, 'entries': []})
            L['count'] += e['count']
            L['entries'].append(e['pc'])
        ll = sorted(leads.values(), key=lambda x: -x['count'])
        for L in ll:
            k = L['kind']
            L['fix'] = FIX.get(k, FIX['other'])
            L['share'] = round(100.0 * L['count'] / total, 2) if total else None
            L['auto'] = k == 'cold-gate' or (k == 'sc' and c.sc_auto(int(L['key'].split()[1], 16)))
        out['logs'].append({'log': lp, 'total': total, 'budget_length': budget, 'entries': ents, 'leads': ll,
                            'listed': sum(n for _, n in hist)})
    return out


def render(res):
    L = ['gc-opt dhist: tree %s, core table %d replacements, %d always-cold gate targets in the tree'
         % (res['tree'], res['repl_count'], len(res['cold_gate_targets']))]
    for lg in res['logs']:
        L.append('')
        L.append('== %s' % lg['log'])
        if lg['total'] is None:
            L.append('   no [dhist] lines (run with SAGAS_DISPATCH_HIST=1)')
            continue
        L.append('   %d dispatcher entries, %d (%.1f%%) ran into the 4096-cycle budget; top %d targets cover %.1f%%'
                 % (lg['total'], lg['budget_length'], 100.0 * lg['budget_length'] / max(1, lg['total']), len(lg['entries']),
                    100.0 * lg['listed'] / max(1, lg['total'])))
        L.append('   %-9s %10s  %-12s %s' % ('pc', 'count', 'class', 'why'))
        for e in lg['entries'][:30]:
            L.append('   %-9s %10d  %-12s %s' % (e['pc'], e['count'], e['cls'], e['why']))
        if len(lg['entries']) > 30:
            L.append('   ... %d more in the JSON' % (len(lg['entries']) - 30))
        L.append('   leads (grouped by root cause, ranked by dispatcher entries):')
        for i, ld in enumerate(lg['leads'][:15], 1):
            L.append('   %2d. %-22s %10d (%5.2f%%) %s entries [%s]' % (i, ld['key'], ld['count'], ld['share'] or 0,
                                                                 len(ld['entries']), ' '.join(ld['entries'][:8])))
            L.append('       fix: %s%s' % (ld['fix'], '  [gc-opt applies this automatically]' if ld['auto'] else ''))
    return '\n'.join(L)

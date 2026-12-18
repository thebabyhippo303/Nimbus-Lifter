# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""gcopt scan: dry run of the idioms on a tree (nothing is written)."""
import collections
import os

from . import idioms, tree
from .pipeline import apply_one, tree_dirs


def scan(a):
    root, funcs, unity = tree_dirs(a.tree)
    active = idioms.by_name(a.idioms.split(',') if a.idioms else None)
    ctx = {'repl': tree.core_replacements(a.core_sources), 'yields': tree.yield_points(funcs), 'hook': a.sc_hook}
    from .idioms import mmioio
    ctx['io_funcs'] = mmioio.load_sites(a.io_sites) if getattr(a, 'io_sites', None) else {}
    active = [i for i in active if all(ctx.get(k) for k in i.needs)]
    recs = {}
    for addr, p in tree.list_funcs(funcs):
        f = 'func_%08X' % addr
        _, r = apply_one(tree.read(p), f, ctx, active)
        if r:
            recs[f] = r
    other_sc = []
    idx = None
    for addr, p in tree.list_funcs(funcs):
        t = tree.read(p)
        if ': sc' in t and not any(x['status'] == 'applied' for x in recs.get('func_%08X' % addr, {}).get('sc-hle', ())):
            other_sc.append('func_%08X' % addr)
    return {'tree': funcs, 'idioms': [i.name for i in active], 'repl_count': len(ctx['repl']), 'records': recs,
            'sc_not_matched': other_sc}


def render(res):
    L = ['gc-opt scan of %s (core table %d replacements)' % (res['tree'], res['repl_count'])]
    for name in res['idioms']:
        fs = {f: r[name] for f, r in res['records'].items() if name in r}
        app = collections.Counter(x['status'] for rs in fs.values() for x in rs)
        L.append('  %-12s %s in %d functions' % (name, ', '.join('%s %d' % kv for kv in sorted(app.items())) or 'nothing', len(fs)))
        if name == 'inline-kind':
            c = collections.Counter((f, x['target'], x['kind'], x.get('new_kind'), x['status']) for f, rs in fs.items() for x in rs)
            for (f, t, k, nk, st), n in sorted(c.items()):
                L.append('      %s: %d sites T=%s kind=%s -> %s (%s)' % (f, n, t, k, nk, st))
        if name == 'sc-hle':
            for f, rs in fs.items():
                for x in rs:
                    L.append('      %s %s %s' % (x['func'], x['status'], x.get('resume', x.get('why', ''))))
        if name == 'cp-run':
            inl = collections.Counter()
            fn = collections.defaultdict(set)
            for f, rs in fs.items():
                for x in rs:
                    if x['status'] == 'applied' and x.get('inline_callee'):
                        inl[x['inline_callee']] += 1
                        fn[x['inline_callee']].add(f)
            for t, n in inl.most_common():
                L.append('      inline callee %s: %d sites in %d functions (%s)' % (t, n, len(fn[t]), ' '.join(sorted(x[5:] for x in fn[t]))))
            body = [x for rs in fs.values() for x in rs if x['status'] == 'applied' and not x.get('inline_callee')]
            L.append('      function bodies: %d runs in %d functions' % (len(body), len({x['func'][:13] for x in body})))
    if res['sc_not_matched']:
        L.append('  other functions with sc (not PPCSync-shaped, not changed): %s' % ' '.join(res['sc_not_matched']))
    return '\n'.join(L)

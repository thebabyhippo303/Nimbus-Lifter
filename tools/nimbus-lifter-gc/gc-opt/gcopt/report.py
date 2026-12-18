# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Markdown report of a gcopt run (DST/GCOPT_REPORT.md); the JSON next to it has everything."""
import collections


def _applied(recs):
    return [r for r in recs if r.get('status') == 'applied']


def markdown(rep):
    L = ['# gc-opt run', '',
         '- source tree: `%s`' % rep['src'], '- output tree: `%s`' % rep['dst'],
         '- core sources: `%s` (%d replacement addresses); yield points %s; sc hook `%s`'
         % (rep['core_sources'], rep['repl_count'], ', '.join(rep['yields']) or 'none', rep['hook']),
         '- idioms: %s' % ', '.join(rep['idioms']),
         '- gate: %s' % ('production difftest, seeds %s x %d cases, both modes, --real-callees --dispatcher-model'
                         % ('/'.join(map(str, rep['seeds'])), rep['cases']) if rep['difftest'] else 'not run (--difftest not given)'),
         '- elapsed: %d s' % rep['elapsed_s'], '']
    recs = rep['records']
    gate = rep['gate']
    rej = rep['rejected']
    # per idiom summary
    L += ['## Found and applied', '', '| idiom | sites applied | functions | sites reported only | kept after gate |', '|---|---|---|---|---|']
    for name in rep['idioms']:
        fs = [f for f in recs if name in recs[f]]
        app = sum(len(_applied(recs[f][name])) for f in fs)
        other = sum(len(recs[f][name]) - len(_applied(recs[f][name])) for f in fs)
        afs = [f for f in fs if _applied(recs[f][name])]
        if rep['difftest']:
            kept = [f for f in afs if f not in rej or name in rej[f]['kept']]
            ks = '%d / %d functions' % (len(kept), len(afs))
        else:
            ks = 'n/a'
        L.append('| %s | %d | %d | %d | %s |' % (name, app, len(afs), other, ks))
    L.append('')
    # details
    for name in rep['idioms']:
        fs = sorted(f for f in recs if name in recs[f])
        if not fs:
            continue
        L += ['### %s' % name, '']
        if name == 'inline-kind':
            c = collections.Counter()
            for f in fs:
                for r in recs[f][name]:
                    c[(f, r['target'], r['kind'], r.get('new_kind', '-'), r['status'])] += 1
            L += ['| function | target | kind | new kind | status | sites |', '|---|---|---|---|---|---|']
            for (f, t, k, nk, st), n in sorted(c.items()):
                L.append('| %s | %s | %s | %s | %s | %d |' % (f, t, k, nk, st, n))
        elif name == 'sc-hle':
            L += ['| function | copy | status | resumes with |', '|---|---|---|---|']
            for f in fs:
                for r in recs[f][name]:
                    L.append('| %s | %s | %s | `%s` |' % (f, r['func'], r['status'], r.get('resume', r.get('why', ''))))
        elif name == 'cp-run':
            inl = collections.defaultdict(list)
            body = []
            for f in fs:
                for r in recs[f][name]:
                    if r['status'] != 'applied':
                        body.append((f, r))
                    elif r.get('inline_callee'):
                        inl[r['inline_callee']].append((f, r))
                    else:
                        body.append((f, r))
            L += ['Inline sites (cg-inline bodies), by inlined callee:', '', '| callee | sites | functions | copies per site |', '|---|---|---|---|']
            for t, lst in sorted(inl.items(), key=lambda kv: -len(kv[1])):
                L.append('| %s | %d | %d (%s) | %s |' % (t, len(lst), len({f for f, _ in lst}), ' '.join(sorted({f[5:] for f, _ in lst})),
                                                     '/'.join(map(str, sorted({r['copies'] for _, r in lst})))))
            app = [x for x in body if x[1]['status'] == 'applied']
            L += ['', 'Function bodies: %d runs in %d functions (copies per run: %s).' % (
                len(app), len({f for f, _ in app}),
                ', '.join('%dx%d' % (k, v) for k, v in sorted(collections.Counter(r['copies'] for _, r in app).items())))]
            sk = [x for x in body if x[1]['status'] != 'applied']
            if sk:
                L += ['', 'Not applied: ' + '; '.join('%s %s (%s)' % (f, r['addr'], r.get('why')) for f, r in sk)]
        L.append('')
    if rep['difftest']:
        L += ['## Gate', '']
        st = collections.Counter(g['status'] for g in gate.values())
        L.append('Functions tested: %d; %s.' % (len(gate), ', '.join('%s %d' % kv for kv in sorted(st.items()))))
        pr = [(f, g['probe']) for f, g in gate.items() if g.get('probe')]
        reached = [f for f, p in pr if p['probe_runs']]
        fp = [f for f in gate if any(n == 'cp-run' for n in recs.get(f, {}))]
        L.append('cp-run fast paths taken by random difftest states (probe): %d of %d functions (%d DST runs took one).'
                 % (len([f for f in reached if f in fp]), len(fp), sum(p['probe_runs'] for f, p in pr)))
        dm = [(f, g['probe']['dm_src']) for f, g in gate.items() if g.get('model') and g.get('probe')]
        for f, v in dm:
            L.append('Dispatcher model on %s: %d SRC gate exits played as dispatcher DC calls, %d came back in place.' % (f, v[0], v[1]))
        L.append('')
        if rej:
            L += ['### Rejected', '', '| function | kept | reverted | gate | detail |', '|---|---|---|---|---|']
            for f, r in sorted(rej.items()):
                d = (r['why'].get('detail') or '').replace('\n', ' ').replace('|', '/')[:240]
                L.append('| %s | %s | %s | %s %s | %s |' % (f, ', '.join(r['kept']) or '-', ', '.join(r['dropped']),
                                                           r['why']['status'], r['why'].get('bisect', ''), d))
            L.append('')
        else:
            L += ['No change was rejected.', '']
    if rep['notes']:
        L += ['## Notes', ''] + ['- ' + n for n in rep['notes']] + ['']
    return '\n'.join(L)

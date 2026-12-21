"""Whole-tree call summaries for the calls/ABI lens (reads tree-opt5, writes summary.json).
Per generated function (func_X with its loop_ helpers):
  n_insn, reads, writes (guest regs, lmw/stmw expanded), dc targets, indirect calls (blrl/bctrl/bctr),
  helper barriers (non-DC calls through ctx), leaf (no calls of any kind).
"""
import os, re, sys, json, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # kit: ir.py next to this file
import ir
import par
D = sys.argv[1]
DC = re.compile(r'SAGAS_DC_TRY\(ctx, 0x([0-9A-F]+)u, func_[0-9A-F]+, 0x([0-9A-F]+)u\)')
MW = re.compile(r'^(stmw|lmw)\s+r(\d+),')


def _summarize_one(f):
    parts = ir.parse_file(open(os.path.join(D, f)).read())
    fn = f[5:13]
    s = dict(n_insn=0, reads=set(), writes=set(), dc=[], indirect=0, helpers=collections.Counter(), loops=0, mw=0, blr=0)
    for p in parts:
        if not isinstance(p, ir.Function): continue
        for it in p.items:
            if it.kind not in ('insn', 'tail') or it.eff is None: continue
            t = '\n'.join(it.lines)
            if it.kind == 'insn':
                s['n_insn'] += 1
                mn = it.text.split()[0]
                if mn in ('blrl', 'bctrl', 'bcctrl', 'bclrl') or (mn in ('bctr',) ): s['indirect'] += 1
                if mn in ('blr', 'bclr'): s['blr'] += 1
                m = MW.match(it.text)
                if m:
                    s['mw'] += 1
                    rng = {'G%d' % r for r in range(int(m.group(2)), 32)}
                    s['reads'] |= {'G1'} | (rng if m.group(1) == 'stmw' else set())
                    if m.group(1) == 'lmw': s['writes'] |= rng
                    continue
            for m in DC.finditer(t): s['dc'].append(m.group(1))
            if re.search(r'\bloop_[0-9A-F]+\(ctx\)', t): s['loops'] += 1
            s['reads'] |= it.eff.reads; s['writes'] |= it.eff.writes
            if it.eff.barrier:
                hs = [c for c in it.eff.calls if c not in ir.SAFE_CALLS and c not in ir.FP3 and c != 'SAGAS_DC_TRY' and not c.startswith('loop_')]
                if not hs and 'SAGAS_DC_TRY' not in it.eff.calls and not re.search(r'\bloop_', t): hs = ['ctxref']
                for h in hs: s['helpers'][h] += 1
    s['reads'] = sorted(s['reads']); s['writes'] = sorted(s['writes'])
    s['leaf'] = not s['dc'] and not s['indirect'] and not s['helpers']
    s['helpers'] = dict(s['helpers'])
    return fn, s


files = [f for f in sorted(os.listdir(D)) if f.startswith('func_') and f.endswith('.c')]
out = dict(par.par_map(_summarize_one, files))
json.dump(out, open(sys.argv[2], 'w'))
n = len(out); leaf = sum(v['leaf'] for v in out.values())
print('functions', n, 'leaf', leaf, 'with indirect', sum(1 for v in out.values() if v['indirect']), 'with helpers', sum(1 for v in out.values() if v['helpers']))
h = collections.Counter()
for v in out.values(): h.update(v['helpers'])
print(h.most_common(15))

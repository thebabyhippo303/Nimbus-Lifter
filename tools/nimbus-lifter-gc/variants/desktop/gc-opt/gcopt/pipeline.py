"""gcopt run: copy a generated tree, apply the idioms, gate every changed function with the production difftest,
keep only the passing changes, write a report.

    python3 -m gcopt run --tree SRC_TREE --out DST_TREE --core-sources DIR [--difftest] [--idioms a,b] [--only F,..]

SRC_TREE is a tree root (funcs/ + unity/) or a funcs dir. DST_TREE must not exist (or --force). SRC is never
written: DST is a full copy; unity batches are re-pointed at DST/funcs.
"""
import collections
import hashlib
import json
import os
import shutil
import time

from . import config, dtgate, idioms, tree

HERE = os.path.dirname(os.path.abspath(__file__))
RT_H = os.path.join(HERE, 'rt', 'gcopt_rt.h')


def tree_dirs(root):
    root = os.path.abspath(root)
    if os.path.isdir(os.path.join(root, 'funcs')):
        return root, os.path.join(root, 'funcs'), (os.path.join(root, 'unity') if os.path.isdir(os.path.join(root, 'unity')) else None)
    return os.path.dirname(root), root, (os.path.join(os.path.dirname(root), 'unity') if os.path.isdir(os.path.join(os.path.dirname(root), 'unity')) else None)


def copy_tree(src_root, src_funcs, src_unity, dst_root, log):
    os.makedirs(dst_root)
    dst_funcs = os.path.join(dst_root, 'funcs')
    t0 = time.time()
    shutil.copytree(src_funcs, dst_funcs, symlinks=False)
    # the funcs' sibling files (DolRecomp layout: generated.h, generated_symbols.h, ranges.tsv) come along, so
    # `#include "../generated.h"` resolves and the output tree builds on its own (plain cores, new games)
    for f in sorted(os.listdir(src_root)):
        p = os.path.join(src_root, f)
        if os.path.isfile(p) and not os.path.exists(os.path.join(dst_root, f)):
            shutil.copy2(p, os.path.join(dst_root, f))
    dst_unity = None
    if src_unity:
        dst_unity = os.path.join(dst_root, 'unity')
        os.makedirs(dst_unity)
        variants = {src_funcs, os.path.realpath(src_funcs)}
        ws = os.path.realpath('/workspace') if os.path.exists('/workspace') else None
        if ws:
            for v in list(variants):
                if v.startswith(ws + '/'):
                    variants.add('/workspace' + v[len(ws):])
        for f in sorted(os.listdir(src_unity)):
            t = tree.read(os.path.join(src_unity, f))
            for v in sorted(variants, key=len, reverse=True):
                t = t.replace('"%s/' % v, '"%s/' % dst_funcs)
            open(os.path.join(dst_unity, f), 'w').write(t)
    log('[gcopt] copied %s -> %s (%.0f s)' % (src_root, dst_root, time.time() - t0))
    return dst_funcs, dst_unity


def add_header(text, sha):
    line = '#include "gcopt_rt.h"  /* gc-opt runtime %s */' % sha
    if '#include "gcopt_rt.h"' in text:
        return text
    import re
    m = re.search(r'^#include "sagas_dc\.h"$', text, re.M) or re.search(r'^#include .*generated\.h"$', text, re.M)
    return text[:m.end()] + '\n' + line + text[m.end():]


def apply_one(text, fname, ctx, active):
    """apply the active idioms in registry order; returns (text, {idiom: [recs]})"""
    out = {}
    for idm in active:
        if not all(s in text for s in idm.prefilter):
            continue
        t2, recs = idm.apply(text, fname, ctx)
        if recs:
            out[idm.name] = recs
        if t2 != text:
            text = t2
    return text, out


def symlink_farm(src_dir, dst_dir):
    os.makedirs(dst_dir, exist_ok=True)
    for f in os.listdir(src_dir):
        p = os.path.join(dst_dir, f)
        if not os.path.lexists(p):
            os.symlink(os.path.join(src_dir, f), p)


def model_dirs(work, src_funcs, dst_funcs, changed, recs_by_fn):
    """difftest copies: symlink farms of SRC/DST with the dt_model instrumentation of every idiom that has one
    (both sides, same sites). Files are replaced, never written through a link."""
    need = {}
    for f in changed:
        for name, recs in recs_by_fn[f].items():
            idm = next(i for i in idioms.REGISTRY if i.name == name)
            if idm.dt_model and any(r['status'] == 'applied' for r in recs):
                need.setdefault(f, []).append(idm)
    if not need:
        return src_funcs, dst_funcs, {}
    ms, md = os.path.join(work, 'model-src'), os.path.join(work, 'model-dst')
    for d in (ms, md):
        if os.path.isdir(d):
            shutil.rmtree(d)
    symlink_farm(src_funcs, ms)
    symlink_farm(dst_funcs, md)
    for f, ids in need.items():
        for base, d in ((src_funcs, ms), (dst_funcs, md)):
            t = tree.read(os.path.join(base, f + '.c'))
            for idm in ids:
                t = idm.dt_model(t)
            tree.write_atomic(os.path.join(d, f + '.c'), t)
    return ms, md, {f: [i.name for i in ids] for f, ids in need.items()}


def run(a, log=print):
    t_start = time.time()
    src_root, src_funcs, src_unity = tree_dirs(a.tree)
    dst_root = os.path.abspath(a.out)
    if os.path.exists(dst_root):
        if not a.force:
            raise SystemExit('%s exists (use --force to replace it)' % dst_root)
        if os.path.realpath(dst_root) in (os.path.realpath(src_root), os.path.realpath(src_funcs)):
            raise SystemExit('refusing: --out is the source tree')
        shutil.rmtree(dst_root)
    active = idioms.by_name(a.idioms.split(',') if a.idioms else None)
    ctx = {'repl': tree.core_replacements(a.core_sources), 'yields': tree.yield_points(src_funcs), 'hook': a.sc_hook}
    from .idioms import mmioio
    ctx['io_funcs'] = mmioio.load_sites(a.io_sites) if getattr(a, 'io_sites', None) else {}
    log('[gcopt] core replacement table: %d addresses (%s); yield points: %d; sc hook: %s'
        % (len(ctx['repl']), a.core_sources, len(ctx['yields']), ctx['hook']))
    for idm in list(active):
        if any(not ctx.get(k) for k in idm.needs):
            log('[gcopt] idiom %s disabled: needs %s' % (idm.name, ', '.join(idm.needs)))
            active.remove(idm)
    dst_funcs, dst_unity = copy_tree(src_root, src_funcs, src_unity, dst_root, log)
    work = os.path.join(dst_root, 'gcopt-work')
    os.makedirs(work)
    rt_text = open(RT_H).read()
    rt_sha = hashlib.sha1(rt_text.encode()).hexdigest()[:12]
    only = set(x if x.startswith('func_') else 'func_' + x.upper() for x in a.only.split(',')) if a.only else None

    # ---------------------------------------------------------------- 1. scan + apply
    recs_by_fn = {}
    changed = []
    orig = {}
    for addr, p in tree.list_funcs(dst_funcs):
        fname = 'func_%08X' % addr
        if only and fname not in only:
            continue
        text = tree.read(p)
        new, recs = apply_one(text, fname, ctx, active)
        if recs:
            recs_by_fn[fname] = recs
        if new != text:
            if any(idm.header and idm.name in recs for idm in active):
                new = add_header(new, rt_sha)
            orig[fname] = text
            tree.write_atomic(p, new)
            changed.append(fname)
    applied_ids = {n for r in recs_by_fn.values() for n, rs in r.items() if any(x['status'] == 'applied' for x in rs)}
    if any(i.header and i.name in applied_ids for i in active):
        open(os.path.join(dst_funcs, 'gcopt_rt.h'), 'w').write(rt_text)
    notes = []
    for idm in active:
        if idm.extra and idm.name in applied_ids:
            notes.append(idm.extra(dst_funcs, dst_unity, ctx))
    log('[gcopt] %d functions changed: %s' % (len(changed), ', '.join('%s %d' % (k, v) for k, v in sorted(collections.Counter(
        n for f in changed for n, rs in recs_by_fn[f].items() if any(x['status'] == 'applied' for x in rs)).items()))))

    # ---------------------------------------------------------------- 2. compile check + gate
    gate = {}
    rejected = {}
    if changed and not a.no_compile_check:
        errs = compile_check(dst_funcs, changed, a.jobs, log)
        for f, e in errs.items():
            tree.write_atomic(os.path.join(dst_funcs, f + '.c'), orig[f])
            rejected[f] = {'kept': [], 'dropped': list(recs_by_fn[f]), 'why': {'status': 'compile_error', 'detail': e}}
            log('[gcopt] %s: clang syntax check failed, reverted' % f)
        changed = [f for f in changed if f not in errs]
    if a.difftest and changed:
        hooks = [ctx['hook']] if schle_applied(recs_by_fn) else []
        ms, md, modeled = model_dirs(work, src_funcs, dst_funcs, changed, recs_by_fn)
        gate = dtgate.run(ms, md, changed, os.path.join(work, 'difftest'), seeds=a.seeds, cases=a.cases, jobs=a.jobs,
                          hooks=hooks, extra_cflags='-DGCOPT_PROBE_DT', log=log)
        for f, m in modeled.items():
            gate[f]['model'] = m
        bad = [f for f in changed if gate[f]['status'] != 'pass']
        if bad:
            log('[gcopt] %d functions failed the gate: %s' % (len(bad), ', '.join(bad[:20])))
            bisect(a, bad, orig, recs_by_fn, ctx, active, src_funcs, dst_funcs, work, gate, rejected, rt_sha, hooks, log)
        stats = probe_stats(os.path.join(work, 'difftest'), a.seeds)
        for f in changed:
            if f in stats:
                gate[f]['probe'] = stats[f]
    report = {'src': src_root, 'dst': dst_root, 'core_sources': a.core_sources, 'idioms': [i.name for i in active],
              'repl_count': len(ctx['repl']), 'yields': sorted('%08X' % y for y in ctx['yields']), 'hook': ctx['hook'],
              'changed': changed, 'records': recs_by_fn, 'gate': gate, 'rejected': rejected, 'notes': notes,
              'difftest': bool(a.difftest), 'seeds': list(a.seeds), 'cases': a.cases,
              'elapsed_s': round(time.time() - t_start)}
    json.dump(report, open(os.path.join(dst_root, 'gcopt_report.json'), 'w'), indent=1)
    from . import report as rep
    open(os.path.join(dst_root, 'GCOPT_REPORT.md'), 'w').write(rep.markdown(report))
    log('[gcopt] report: %s' % os.path.join(dst_root, 'GCOPT_REPORT.md'))
    return report


def compile_check(funcs_dir, funcs, jobs, log):
    """clang -fsyntax-only of each changed file with the core's language flags; {func: error text}"""
    import concurrent.futures as cf
    import subprocess
    if not shutil.which(config.CLANG):
        log('[gcopt] %s not found: compile check skipped' % config.CLANG)
        return {}
    cmd0 = [config.CLANG, '-fsyntax-only'] + config.COMPILE_FLAGS + ['-DDOLRECOMP_CPU_HEADER="%s"' % config.CPU_HEADER] + \
        ['-I' + d for d in config.COMPILE_INCLUDES]

    def one(f):
        r = subprocess.run(['nice', '-n', '10'] + cmd0 + [os.path.join(funcs_dir, f + '.c')], capture_output=True, text=True)
        return f, (r.stderr[-2000:] if r.returncode else None)
    t0 = time.time()
    with cf.ThreadPoolExecutor(max(1, jobs)) as pool:
        res = dict(pool.map(one, funcs))
    errs = {f: e for f, e in res.items() if e}
    log('[gcopt] clang syntax check: %d files, %d errors (%.0f s)' % (len(funcs), len(errs), time.time() - t0))
    return errs


def schle_applied(recs_by_fn):
    return any(any(x['status'] == 'applied' for x in r.get('sc-hle', ())) for r in recs_by_fn.values())


def probe_stats(dt_dir, seeds):
    out = {}
    for s in seeds:
        p = os.path.join(dt_dir, 'seed%d' % s, 'summary.json')
        if not os.path.exists(p):
            continue
        for f, r in json.load(open(p)).get('functions', {}).items():
            st = r.get('stats') or {}
            o = out.setdefault(f, {'probe_runs': 0, 'probe_hits': 0, 'cases': 0, 'dm_src': [0, 0, 0], 'dm_dst': [0, 0, 0]})
            o['probe_runs'] += st.get('probe_runs', 0)
            o['probe_hits'] += st.get('probe_hits', 0)
            o['cases'] += r.get('cases', 0) or 0
            for k, key in (('dm_src', 'icall_src'), ('dm_dst', 'icall_dst')):
                v = st.get(key) or [0, 0, 0]
                o[k] = [x + y for x, y in zip(o[k], v)]
    return out


def bisect(a, bad, orig, recs_by_fn, ctx, active, src_funcs, dst_funcs, work, gate, rejected, rt_sha, hooks, log):
    """a failing function is retried with each of its idioms alone; the passing ones are kept (combined only if
    the combination passes too); everything else is reverted to the source text"""
    singles = {}
    for f in bad:
        ids = [i for i in active if i.name in recs_by_fn[f] and any(x['status'] == 'applied' for x in recs_by_fn[f][i.name])]
        if len(ids) > 1:
            singles[f] = ids
    kept = {}
    for idm in active:
        fs = [f for f, ids in singles.items() if idm in ids]
        if not fs:
            continue
        d = os.path.join(work, 'bisect-%s' % idm.name)
        vd = os.path.join(d, 'dst')
        symlink_farm(dst_funcs, vd)   # rt header etc. come from DST
        for f in fs:
            t, _ = apply_one(orig[f], f, ctx, [idm])
            if idm.header:
                t = add_header(t, rt_sha)
            tree.write_atomic(os.path.join(vd, f + '.c'), t)
        ms, md, _ = model_dirs(d, src_funcs, vd, fs, {f: {idm.name: recs_by_fn[f][idm.name]} for f in fs})
        g = dtgate.run(ms, md, fs, os.path.join(d, 'difftest'), seeds=a.seeds, cases=a.cases, jobs=a.jobs,
                       hooks=hooks, extra_cflags='-DGCOPT_PROBE_DT', log=log)
        for f in fs:
            gate[f].setdefault('bisect', {})[idm.name] = g[f]['status']
            if g[f]['status'] == 'pass':
                kept.setdefault(f, []).append(idm)
    for f in bad:
        keep = kept.get(f, [])
        if len(keep) > 1:
            keep = keep[:1]     # conservative: the combination already failed with every idiom; keep the first passing one
        if keep:
            t, _ = apply_one(orig[f], f, ctx, keep)
            if any(i.header for i in keep):
                t = add_header(t, rt_sha)
            tree.write_atomic(os.path.join(dst_funcs, f + '.c'), t)
            dropped = [n for n in recs_by_fn[f] if n not in {i.name for i in keep}]
            rejected[f] = {'kept': [i.name for i in keep], 'dropped': dropped, 'why': gate[f]}
        else:
            tree.write_atomic(os.path.join(dst_funcs, f + '.c'), orig[f])
            rejected[f] = {'kept': [], 'dropped': list(recs_by_fn[f]), 'why': gate[f]}
        log('[gcopt] %s: kept %s, reverted %s' % (f, [i.name for i in keep] or 'nothing', rejected[f]['dropped']))

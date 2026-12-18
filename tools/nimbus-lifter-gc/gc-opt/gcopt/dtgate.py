# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Gate: the production difftest (seeds 101 and 202 x 2000 cases, both FP modes, --real-callees,
--dispatcher-model, fast header + fastmem adapter) on a list of functions, SRC tree vs DST tree.

The harness is run as an external program from its own directory; gc-opt only gives it its own --out and
--cache directories (scratch), so the production copy's cache and `out/latest` are not touched.
"""
import json
import os
import subprocess
import time
from pathlib import Path

from . import config

STUBS = r'''
/* gc-opt difftest stubs: symbols the generated trees reference that the difftest runtime does not define */
unsigned short sagas_dc_hy[1 << 22];
int sagas_dc_hy_call(void* ctx, unsigned target, unsigned h, unsigned ret) { (void)ctx; (void)target; (void)h; (void)ret; return 0; }
'''


def build_stubs(work, hooks=()):
    """compile the difftest link stubs (hy_stub as /tmp/hy_stub.c had it, plus NULL hook pointers)"""
    os.makedirs(work, exist_ok=True)
    src = STUBS + ''.join('int (*%s)(void* ctx, unsigned cia);\n' % h for h in hooks)
    c = os.path.join(work, 'gcopt_dt_stubs.c')
    o = c[:-2] + '.o'
    if not (os.path.exists(c) and open(c).read() == src and os.path.exists(o)):
        open(c, 'w').write(src)
        subprocess.run(['gcc', '-O2', '-fPIC', '-c', c, '-o', o], check=True)
    return o


def run(src, dst, funcs, out_dir, seeds=config.SEEDS, cases=config.CASES, jobs=2, hooks=(), extra_cflags='',
        log=print, timeout_fn=600):
    """returns {func: {'status': overall, 'seeds': {seed: status}, 'detail': str}}"""
    os.makedirs(out_dir, exist_ok=True)
    lst = os.path.join(out_dir, 'funcs.txt')
    open(lst, 'w').write('\n'.join(sorted(funcs)) + '\n')
    stub = build_stubs(os.path.join(config.SCRATCH, 'stubs'), hooks)
    ld = ' '.join([stub, config.FASTMEM_ADAPTER, config.WRAP_FLAGS])
    res = {f: {'status': None, 'seeds': {}, 'detail': ''} for f in funcs}
    harness = config.DIFFTEST
    cpu_header = config.CPU_HEADER
    manifest = Path(dst).parent / 'manifest.json'
    if manifest.is_file() and json.loads(manifest.read_text()).get('ir_backend') == 'clang':
        # Nimbus records entry addresses explicitly; its IR printer has no legacy C grammar.
        nimbus = Path.home() / 'nimbus'
        harness = str(nimbus / 'MASTER-TOOL-MIRROR/tools/recomp/tests/production_adapter.py')
        include = nimbus / 'runtime/nimbus-cpu/include'
        cpu_header = str(include / 'cpu/cpu.h')
        extra_cflags = ('-I' + str(include) + ' -include ' + str(nimbus / 'MASTER-TOOL-MIRROR/tools/recomp/tests/observe.h') +
                        ' -DNIMBUS_TEST_INDIRECT=dt_icall_mark ' + extra_cflags)
    for seed in seeds:
        o = os.path.join(out_dir, 'seed%d' % seed)
        cmd = ['python3', harness, '--src', src, '--dst', dst, '--funcs', '@' + lst,
               '--cases', str(cases), '--seed', str(seed), '--modes', 'both', '--real-callees', '--dispatcher-model',
               '--cpu-header', cpu_header, '--cpu-obj', config.CPU_OBJ, '--extra-ldflags=' + ld,
               '--out', o, '--cache', config.CACHE, '--jobs', str(jobs), '--compile-jobs', str(jobs),
               '--timeout', str(timeout_fn), '-q']
        if extra_cflags:
            cmd.append('--extra-cflags=' + extra_cflags)
        t0 = time.time()
        log('[gcopt] difftest seed %d: %d functions (%s)' % (seed, len(funcs), o))
        with open(os.path.join(out_dir, 'seed%d.log' % seed), 'w') as lf:
            lf.write(' '.join(cmd) + '\n')
            lf.flush()
            r = subprocess.run(cmd, stdout=lf, stderr=subprocess.STDOUT, cwd=out_dir)
        summ = os.path.join(o, 'summary.json')
        if not os.path.exists(summ):
            for f in funcs:
                res[f]['seeds'][seed] = 'harness_error'
                res[f]['detail'] = 'no summary (exit %d, see %s)' % (r.returncode, os.path.join(out_dir, 'seed%d.log' % seed))
            continue
        s = json.load(open(summ))
        fn = s.get('functions', {})
        for f in funcs:
            rec = fn.get(f) if isinstance(fn, dict) else None
            if rec is None and isinstance(fn, list):
                rec = next((x for x in fn if x.get('func') == f), None)
            st = rec.get('status') if rec else 'missing'
            res[f]['seeds'][seed] = st
            if st != 'pass' and rec:
                d = rec.get('detail') or rec.get('fail_kinds') or rec.get('first_fail') or ''
                res[f]['detail'] = (str(d)[:400] + ' [seed %d]' % seed)
        log('[gcopt] difftest seed %d done in %.0f s: %s' % (seed, time.time() - t0, s.get('totals')))
    for f in funcs:
        sts = set(res[f]['seeds'].values())
        res[f]['status'] = 'pass' if sts == {'pass'} else sorted(sts - {'pass'})[0] if sts - {'pass'} else 'pass'
    return res

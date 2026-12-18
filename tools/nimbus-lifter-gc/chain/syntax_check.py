#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""syntax_check.py PLAN.json [--cflags "..."] [--jobs 6]: clang -fsyntax-only over every compile job of a kit/chain game
plan (the batches with the r2-prelude generated.h prepended, as build_game.py compiles them; the runtime sources), with
build_game.py's flags. Local and quick: it finds every compile error before a remote build, which reports only the
first failing job. Arguments go to clang as a list (a shell or xargs would strip the quotes of -D...="...").
Exit 1 when any job fails; prints each failing job's first errors.
"""
import argparse, concurrent.futures, json, os, subprocess, sys, tempfile
from pathlib import Path

ap = argparse.ArgumentParser()
ap.add_argument('plan'); ap.add_argument('--cflags', default=''); ap.add_argument('--jobs', type=int, default=6)
a = ap.parse_args()
P = json.loads(Path(a.plan).read_text())
W = Path.home() / 'sagas-gpu-test/llvm-core-20261022'
SG = '/home/charles-ruble/agentlab/luna-01-disk/workspace/dbzsagas/experiments/dolrecomp_hybrid_20261019/store/dolrecomp_static/pf-20261019T0702-492c899d/generated'
incs = [P['generated'] if d == SG else d for d in json.loads((W / 'PLAN.json').read_text())['include_dirs']]
R2 = Path.home() / 'nimbus/runtime/nimbus-cpu-r2'
fl = ['-std=gnu11', '-fPIC', '-march=x86-64-v3', '-fno-strict-aliasing', '-ffp-contract=off', '-fno-fast-math', '-w', '-DNDEBUG',
      '-DDOLRECOMP_ENABLE_REPLACEMENTS', '-DSAGAS_TREE_FUNCTIONS=%d' % P['tree_functions'], '-DSAGAS_TREE_ID="%s"' % P['tree_id'],
      '-I' + str(W / 'sources/support')] + ['-I' + d for d in incs] + \
     ['-DDOLRECOMP_CPU_HEADER="%s"' % (R2 / 'include/cpu/cpu.h')] + a.cflags.split()
tmp = Path(tempfile.mkdtemp(prefix='syncheck-'))
cmds = []
for j in P['jobs']:
    if j['kind'] == 'batch':
        src = tmp / (j['batch'] + '.c')
        src.write_text('#pragma GCC visibility push(default)\n#include "%s"\n%s\n#pragma GCC visibility pop\n'
                       % (P['nprelude'], Path(j['source']).read_text()))
        cmds.append(['clang-20', *fl, '-fsyntax-only', str(src)])
    elif j['kind'] == 'native':
        cpp = j['source'].endswith('.cpp')
        f2 = [x for x in fl if not x.startswith('-std=')] + ['-std=c++17', '-fno-exceptions', '-fno-rtti'] if cpp else fl
        rt = ['-iquote', str(R2 / 'include'), '-iquote', str(R2 / 'src')] if j['source'].endswith('nimbus_cpu.c') else []
        cmds.append(['clang++-20' if cpp else 'clang-20', *f2, *rt, '-fsyntax-only', j['source']])
def run(c):
    r = subprocess.run(c, capture_output=True, text=True, timeout=1800)
    return c[-1], r.returncode, [l for l in r.stderr.splitlines() if ': error' in l][:5]
bad = []
with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
    for src, rc, errs in ex.map(run, cmds):
        if rc or errs:
            bad.append((src, rc, errs))
for src, rc, errs in bad:
    print(os.path.basename(src), 'exit', rc); [print('   ', e) for e in errs]
print(f'syntax check: {len(cmds)} jobs, {len(bad)} failing')
sys.exit(1 if bad else 0)

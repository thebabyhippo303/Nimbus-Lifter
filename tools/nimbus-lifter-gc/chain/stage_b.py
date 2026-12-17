#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""stage_b.py OPT5 OUT [--config chain.json]: Sagas's tools/cg pass chain (tree-opt5 -> tree-cg11) for any game.

Source transform only, no build. OPT5 is a stage-A tree (stage_a.py); OUT/funcs and OUT/unity are written (OUT must not
exist); the intermediate inline tree goes to OUT/work-inline. The steps and their order are the commands that made
Sagas's tree-cg9 and tree-cg10 (2026-10-22 04:47 and 05:05; cg11 = cg10 with the NI-aware cg_fp.h, which is the
cg_fp.h regalloc.py appends now):

  0. summary.py OPT5/funcs -> CALLS/summary.json   (per game; skipped for Sagas, whose summary.json the originals used)
  1. inline.py OPT5/funcs OUT/work-inline          leaf inlining pre-pass
  2. regalloc.py OUT/work-inline OUT/funcs         guest registers in C locals; appends cg_fp.h to sagas_dc.h
  3. loopbudget.py OUT/funcs                       loops exit after CG_LOOP_BUDGET (= SAGAS_DC_BUDGET); yield fns keep 256
  4. cr0.py OUT/funcs                              CR field 0 in its own local
  5. sagas_dc_leaf.c: + `unsigned char* sagas_vmem;` after sagas_gp_direct, + fastmem_rt.c
  6. gpbatch.py OUT/funcs --report OUT/GPBATCH_SITES.json   batched gather-pipe stores
  7. callproto.py OUT/funcs                        indirect calls in place, hub / entry range tests (no --leaf, as cg10)
  unity: OPT5's batches with the include paths moved to OUT.

The passes are the kit copies in kit/chain/cg; chaincfg.py holds their per-game constants (yield points, call data,
Sagas-only checks). Without --config they are Sagas's, and the passes are byte for byte the originals.
"""
import argparse, json, os, re, shutil, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
CG = HERE / 'cg'
ap = argparse.ArgumentParser()
ap.add_argument('opt5'); ap.add_argument('out'); ap.add_argument('--config')
a = ap.parse_args()
src, out = Path(a.opt5).resolve(), Path(a.out).resolve()
if out.exists():
    sys.exit(f'{out} exists')
env = dict(os.environ)
if a.config:
    env['NIMBUS_CHAIN_CONFIG'] = str(Path(a.config).resolve())
else:
    env.pop('NIMBUS_CHAIN_CONFIG', None)
cfg = json.loads(subprocess.run([sys.executable, '-c', 'import sys, json; sys.path.insert(0, %r); import chaincfg; '
                                 'print(json.dumps(chaincfg.CFG))' % str(CG)], env=env, capture_output=True,
                                text=True, check=True).stdout)
log = []
def run(*cmd):
    t = time.time()
    r = subprocess.run([str(c) for c in cmd], env=env, capture_output=True, text=True)
    tail = (r.stdout + r.stderr).strip().splitlines()[-4:]
    line = f'{Path(str(cmd[1])).name} ({time.time() - t:.0f} s): ' + ' | '.join(tail)
    print(line, flush=True); log.append(line)
    if r.returncode:
        sys.exit(f'FAILED: {" ".join(map(str, cmd))}\n{r.stdout[-3000:]}\n{r.stderr[-3000:]}')

out.mkdir(parents=True)
calls = Path(cfg['calls_dir'])
if a.config:
    calls.mkdir(parents=True, exist_ok=True)
    run(sys.executable, CG / 'summary.py', src / 'funcs', calls / 'summary.json')
    for name, empty in (('repl_eff.json', {}), ('dyn.json', {'tgt': {}})):
        if not (calls / name).exists():
            (calls / name).write_text(json.dumps(empty) + '\n')
inl = out / 'work-inline'
run(sys.executable, CG / 'inline.py', src / 'funcs', inl)
run(sys.executable, CG / 'regalloc.py', inl, out / 'funcs')
run(sys.executable, CG / 'loopbudget.py', out / 'funcs')
run(sys.executable, CG / 'cr0.py', out / 'funcs')
leaf = out / 'funcs/sagas_dc_leaf.c'
s = leaf.read_text()
assert s.count('\nint sagas_gp_direct;\n') == 1, 'sagas_dc_leaf.c: sagas_gp_direct not found once'
s = s.replace('\nint sagas_gp_direct;\n', '\nint sagas_gp_direct;\nunsigned char* sagas_vmem;\n')
leaf.write_text(s + (CG / 'fastmem_rt.c').read_text())
run(sys.executable, CG / 'gpbatch.py', out / 'funcs', '--report', out / 'GPBATCH_SITES.json')
run(sys.executable, CG / 'callproto.py', out / 'funcs')
(out / 'unity').mkdir()
INC = re.compile(r'#include "([^"]*)/funcs/([^"/]+)"')
for b in sorted((src / 'unity').iterdir()):
    def repl(m):
        if not (out / 'funcs' / m.group(2)).is_file():
            sys.exit(f'{b}: {m.group(2)} is not in {out}/funcs')
        return f'#include "{out}/funcs/{m.group(2)}"'
    t, n = INC.subn(repl, b.read_text())
    if not n:
        sys.exit(f'{b}: no funcs include')
    (out / 'unity' / b.name).write_text(t)
nf = sum(1 for f in os.listdir(out / 'funcs') if f.startswith('func_'))
(out / 'MANIFEST.json').write_text(json.dumps({
    'stage': 'B (Sagas tools/cg chain: tree-opt5 -> tree-cg11)', 'tool': 'kit/chain/stage_b.py',
    'when': time.strftime('%Y-%m-%d %H:%M'), 'parent': str(src), 'game': cfg['game'], 'functions': nf,
    'yield_points': cfg['yield'], 'calls_dir': cfg['calls_dir'],
    'gcov_profile': (calls / 'gcall/out').is_dir(), 'steps': log}, indent=1) + '\n')
print(f'stage B: {nf} functions -> {out}')

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""stage_cg12.py CG11 OUT --profile PROFILE.txt: Sagas's cg12 step (tree-cg11 -> tree-cg12) for any game.

The MMIO-first pass (cg/mmiofirst.py = Sagas's tools/cg/mmiofirst.py, unchanged) over the functions a fastmem fault
profile names: a NIMBUS_FM_DIAG=1 run of this game, its top fault sites resolved to guest functions
(games/ID/chain-data/mmio/profile.txt, one "func_XXXXXXXX COUNT" per line). In those functions guest memory accesses use
the nimbus-cpu r2 header's mem_*_io accessors, which check the hardware-register region first instead of faulting under
fastmem; every other function keeps the one-instruction fastmem access. The same slow accessor the fault handler runs,
so guest behaviour is unchanged (gate: the game's replay stays exact).

Source transform only. OUT (must not exist) gets funcs/ (hard links to CG11's files, except the files mmiofirst rewrites,
which are real copies: it writes in place, and a shared inode would change CG11 too), unity/ (CG11's batches re-pointed
at OUT/funcs) and MANIFEST.json. Next: stage_c.py OUT ... (stage C reads funcs/ and unity/ only)."""
import argparse, json, os, re, shutil, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ap = argparse.ArgumentParser()
ap.add_argument('cg11'); ap.add_argument('out'); ap.add_argument('--profile', required=True)
a = ap.parse_args()
src, out, prof = Path(a.cg11).resolve(), Path(a.out).resolve(), Path(a.profile).resolve()
if out.exists():
    sys.exit(f'{out} exists')
names = [l.split()[0] for l in prof.read_text().splitlines() if l.strip() and not l.startswith('#')]
# the files mmiofirst rewrites: those defining a listed function (or its loop_ helper), found as mmiofirst finds them
DEF = re.compile(r'^(?:static )?void (?:func|loop)_([0-9A-F]{8})\(CPUState', re.M)
where = {}
for f in sorted(os.listdir(src / 'funcs')):
    if f.startswith('func_') and f.endswith('.c'):
        for m in DEF.finditer((src / 'funcs' / f).read_text()):
            where.setdefault('func_' + m.group(1), f)
touched = {where[n] for n in names if n in where}
(out / 'funcs').mkdir(parents=True)
for f in os.listdir(src / 'funcs'):
    s, t = src / 'funcs' / f, out / 'funcs' / f
    if s.is_dir():
        shutil.copytree(s, t)
    elif f in touched:
        shutil.copy2(s, t)
    else:
        os.link(s, t)
r = subprocess.run([sys.executable, str(HERE / 'cg/mmiofirst.py'), str(out / 'funcs'), str(prof)], capture_output=True, text=True)
if r.returncode:
    sys.exit(f'mmiofirst failed:\n{r.stdout}\n{r.stderr}')
report = r.stdout.strip()
(out / 'unity').mkdir()
INC = re.compile(r'#include "([^"]*)/funcs/([^"/]+)"')
for b in sorted((src / 'unity').iterdir()):
    t, n = INC.subn(lambda m: f'#include "{out}/funcs/{m.group(2)}"', b.read_text())
    if not n:
        sys.exit(f'{b}: no funcs include')
    (out / 'unity' / b.name).write_text(t)
nf = sum(1 for f in os.listdir(out / 'funcs') if f.startswith('func_'))
(out / 'MANIFEST.json').write_text(json.dumps({
    'stage': 'cg12 (Sagas tools/cg/mmiofirst.py: tree-cg11 -> tree-cg12)', 'tool': 'kit/chain/stage_cg12.py',
    'when': time.strftime('%Y-%m-%d %H:%M'), 'parent': str(src), 'profile': str(prof), 'functions': nf,
    'profile_functions': len(names), 'files_rewritten': sorted(touched),
    'not_found': [n for n in names if n not in where], 'mmiofirst': report}, indent=1) + '\n')
print(f'stage cg12: {report}; {len(touched)} files copied and rewritten, {nf} functions -> {out}')

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""stage_f.py C18E1 OUTDIR --dgx dgx.json: Sagas's tree-c18e1 -> tree-c18f1 -> tree-c18h1 -> tree-c18i1 for any game.

Source transform only, no build. Writes OUTDIR/c18f1, OUTDIR/c18h1, OUTDIR/c18i1 (none may exist).
c18f1  Nimbus dc-site (2026-10-27, a hand edit of funcs/sagas_dc.h and funcs/sagas_dc_leaf.c in Sagas, no function file
       changed): Sagas's tree-c18e1 -> tree-c18f1 edit of both files, its Sagas-only pieces removed on both sides
       (sagas_only.py: the RenderState no-op, sqrtf's matched C), merged onto this tree's files (git merge-file; a
       conflict stops). The copyright comment lines that appended kit files left inside these two files are dropped
       first (Sagas's files have none there; they are comments).
c18h1  kit/chain/dgx/mk_c18h.py (dl2: per-callee thunks, cp_icall replacement index, the dispatcher's O(1) lookup)
c18i1  kit/chain/dgx/mk_c18i.py (dl3: two verdicts per indirect-call site, GXLoadTexMtxImm's constant-size copy)
"""
import argparse, json, os, re, shutil, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import sagas_only  # noqa: E402
SAGAS_E = Path.home() / 'agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021'
CR = '// Copyright (c) 2026 The Nimbus Project. All rights reserved.\n'
ap = argparse.ArgumentParser()
ap.add_argument('c18e1'); ap.add_argument('outdir'); ap.add_argument('--dgx', required=True)
a = ap.parse_args()
src, od, dgx = Path(a.c18e1).resolve(), Path(a.outdir).resolve(), Path(a.dgx).resolve()
T = {n: od / n for n in ('c18f1', 'c18h1', 'c18i1')}
for p in T.values():
    if p.exists():
        sys.exit(f'{p} exists')
log = []
def note(s):
    print(s, flush=True); log.append(s)

# c18f1: hard-link copy (only the two runtime files change; they are unlinked and written new)
d = T['c18f1']
subprocess.run(['cp', '-al', str(src), str(d)], check=True)
INC = re.compile(r'#include "([^"]*)/funcs/([^"/]+)"')
for b in sorted((d / 'unity').iterdir()):
    t = INC.sub(lambda m: f'#include "{d}/funcs/{m.group(2)}"', b.read_text())
    os.unlink(b); b.write_text(t)
work = od / 'c18f1-merge'; work.mkdir(exist_ok=True)
for name in ('sagas_dc.h', 'sagas_dc_leaf.c'):
    base, mod = work / f'sagas-c18e1-{name}', work / f'sagas-c18f1-{name}'
    base.write_text(sagas_only.strip((SAGAS_E / 'tree-c18e1/funcs' / name).read_text(), name))
    mod.write_text(sagas_only.strip((SAGAS_E / 'tree-c18f1/funcs' / name).read_text(), name))
    lines = (d / 'funcs' / name).read_text().splitlines(True)
    mine = work / f'game-{name}'
    mine.write_text(lines[0] + ''.join(l for l in lines[1:] if l != CR))
    dropped = sum(1 for l in lines[1:] if l == CR)
    r = subprocess.run(['git', 'merge-file', '-q', str(mine), str(base), str(mod)], capture_output=True, text=True)
    if r.returncode:
        sys.exit(f'c18f1 {name}: {r.returncode} merge conflicts ({mine})')
    os.unlink(d / 'funcs' / name); shutil.copy2(mine, d / 'funcs' / name)
    note(f'c18f1 {name}: Sagas dc-site edit merged (0 conflicts; {dropped} copyright comment lines dropped)')
man = json.loads((src / 'MANIFEST.json').read_text()) if (src / 'MANIFEST.json').exists() else {}
man.update(tree=str(d), parent=str(src), dcsite='Sagas tree-c18e1 -> tree-c18f1 runtime edit, merged (kit/chain/stage_f.py)')
os.unlink(d / 'MANIFEST.json'); (d / 'MANIFEST.json').write_text(json.dumps(man, indent=1) + '\n')

env = dict(os.environ, NIMBUS_DGX_CONFIG=str(dgx))
for tool, s, t in (('mk_c18h.py', T['c18f1'], T['c18h1']), ('mk_c18i.py', T['c18h1'], T['c18i1'])):
    r = subprocess.run([sys.executable, str(HERE / 'dgx' / tool), str(s), str(t)], env=env, capture_output=True, text=True)
    if r.returncode:
        sys.exit(f'{tool} failed:\n{r.stdout[-3000:]}\n{r.stderr[-3000:]}')
    note(f'{tool}: ' + ' | '.join(r.stdout.strip().splitlines()[-3:]))
print('stage F ->', ', '.join(str(p) for p in T.values()))

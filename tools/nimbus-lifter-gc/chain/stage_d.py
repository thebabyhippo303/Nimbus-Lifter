#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import argparse, json, os, re, shutil, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
CG, ST, RT = HERE / 'cg', HERE / 'sagas-tools', HERE / 'sagas-orig/rt'
sys.path.insert(0, str(CG))
import par  # noqa: E402
src, od = map(Path, sys.argv[1:3])
T = {n: od / n for n in ('c17g-all2', 'c18i', 'c18p', 'c18s')}
for p in T.values():
    if p.exists():
        sys.exit(f'{p} exists')
log = []
def note(s):
    print(s, flush=True); log.append(s)
def run(*cmd):
    r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if r.returncode:
        sys.exit(f'FAILED {" ".join(map(str, cmd))}\n{r.stdout[-2000:]}\n{r.stderr[-2000:]}')
    note(f'{Path(str(cmd[1])).name}: ' + ' | '.join((r.stdout + r.stderr).strip().splitlines()[-2:]))
INC = re.compile(r'#include "([^"]*)/funcs/([^"/]+)"')
_CP_SRC = None
_CP_DST = None


def _cp_one(name):
    shutil.copy2(_CP_SRC / name, _CP_DST / name)


def copy_tree(s, d):
    global _CP_SRC, _CP_DST
    (d / 'funcs').mkdir(parents=True, exist_ok=True)
    _CP_SRC, _CP_DST = s / 'funcs', d / 'funcs'
    par.par_map(_cp_one, sorted(os.listdir(_CP_SRC)))
    (d / 'unity').mkdir()
    for b in sorted((s / 'unity').iterdir()):
        (d / 'unity' / b.name).write_text(INC.sub(lambda m: f'#include "{d}/funcs/{m.group(2)}"', b.read_text()))
# c17g-all2
d = T['c17g-all2']; copy_tree(src, d)
natives = {}
hdr_c16g2 = (d / 'funcs/sagas_dc.h').read_text()
F = d / 'funcs'
run(sys.executable, CG / 'fpfast.py', F, '--only', 'ni,ver')
run(sys.executable, CG / 'fmatie.py', F)
run(sys.executable, CG / 'f32bits.py', F)
run(sys.executable, CG / 'dcreg.py', F)
run(sys.executable, CG / 'inlguard.py', F)
sys.path.insert(0, str(CG))
import mk_c17g_hdr  # noqa: E402
want = mk_c17g_hdr.patch(hdr_c16g2, mk_c17g_hdr.VARIANTS['all'].split(','))
if (F / 'sagas_dc.h').read_text() != want:
    sys.exit('c17g-all2: sagas_dc.h is not the c16g2 header + the C17-G "all" steps')
note('c17g-all2: sagas_dc.h = c16g2 header + C17-G steps ' + mk_c17g_hdr.VARIANTS['all'])

# c18i (mk_c17int.py --fmbase, no game natives)
d = T['c18i']; copy_tree(T['c17g-all2'], d); F = d / 'funcs'
lf = F / 'sagas_dc_leaf.c'; s = lf.read_text()
old = 'const unsigned long long sagas_fastmem_base = 0x7C0000000000ull;'
if s.count(old) != 1:
    sys.exit(f'{lf}: no single "{old}"')
lf.write_text(s.replace(old, 'const unsigned long long sagas_fastmem_base = SAGAS_FM_BASE;   /* C18: follows the fast header (inc-opt14: 1 GiB) */'))
_FM_RE = re.compile(r'0x7[cC]0000000000|%\[b\],')


def _fmbase_one(f):
    t = f.read_text(errors='surrogateescape')
    k = t.count('(%[b],%[a])')
    if k:
        t = t.replace('(%[b],%[a])', '%c[b](%[a])')
        f.write_text(t, errors='surrogateescape')
    bad = f.name if _FM_RE.search(t) else None
    return k, bad


fm_targets = [f for f in sorted(F.iterdir()) if f.suffix in ('.c', '.inc', '.h')]
fm_res = par.par_map(_fmbase_one, fm_targets)
fmb = sum(x[0] for x in fm_res)
left = [x[1] for x in fm_res if x[1] is not None]
if left:
    sys.exit(f'fmbase: old base or (%[b],..) templates left in {left[:5]}')
note(f'c18i: fmbase, {fmb} asm template sites')

reps = []
run(sys.executable, ST / 'prelude_rename.py', T['c18i'], T['c18p'], *sum((['--replace', x] for x in reps), []))

# c18s (crtern)
d = T['c18s']; copy_tree(T['c18p'], d)
run(sys.executable, CG / 'crtern.py', d / 'funcs')

for n, p in T.items():
    (p / 'MANIFEST.json').write_text(json.dumps({'stage': f'D ({n})', 'tool': 'kit/chain/stage_d.py',
        'when': time.strftime('%Y-%m-%d %H:%M'), 'parent': str(src), 'natives': natives, 'steps': log}, indent=1) + '\n')
print(f'stage D -> {", ".join(str(p) for p in T.values())}')

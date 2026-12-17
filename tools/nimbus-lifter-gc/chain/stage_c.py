#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import argparse, hashlib, json, os, re, shutil, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
RT = HERE / 'sagas-orig/rt'
ST = HERE / 'sagas-tools'
src, out, config = map(Path, sys.argv[1:4])
cfg = json.loads(config.read_text())
sys.path.insert(0, str(HERE.parent / 'gc-opt'))
from gcopt.idioms import schle, copyrun          # noqa: E402
from gcopt import pipeline as gpipe               # noqa: E402
log = []
def note(s):
    print(s, flush=True); log.append(s)
# 0. copy (unity re-pointed)
shutil.copytree(src / 'funcs', out / 'funcs')
(out / 'unity').mkdir()
INC = re.compile(r'#include "([^"]*)/funcs/([^"/]+)"')
for b in sorted((src / 'unity').iterdir()):
    (out / 'unity' / b.name).write_text(INC.sub(lambda m: f'#include "{out}/funcs/{m.group(2)}"', b.read_text()))
F = out / 'funcs'
shutil.copyfile(RT / 'cg15_sagas_dc.nimbus.h', F / 'sagas_dc.h')
template = (RT / 'cg15_sagas_dc_leaf.c').read_text()
points = '{' + ','.join('0x'+v+'u' for v in cfg['yield']) + '}'
(F / 'sagas_dc_leaf.c').write_text(template.replace('@NIMBUS_YIELDS@',points))
natives = {}
skip = {f'func_{v}.c' for v in natives.values()}

# FPSCR pass, then sc-hle and cp-run, over the func files
nfp = nsc = ncp = 0
hook = 'sagas_sc_hle'
fpscr_file = ST/'fpscr_pass.py'
fpscr = compile(fpscr_file.read_bytes(), str(fpscr_file), 'exec')
import contextlib, io
for f in sorted(os.listdir(F)):
    if not (f.startswith('func_') and f.endswith('.c')) or f in skip:
        continue
    p = F / f
    t0 = p.read_text(errors='surrogateescape')
    saved_args = sys.argv
    try:
        sys.argv = [str(fpscr_file), str(p), str(p)+'.fp']
        with contextlib.redirect_stdout(io.StringIO()):
            exec(fpscr, {'__file__':str(fpscr_file), '__name__':'__main__'})
    finally:
        sys.argv = saved_args
    t = Path(str(p) + '.fp').read_text(errors='surrogateescape'); os.unlink(str(p) + '.fp')
    nfp += t != t0
    t2, recs = schle.transform_text(t, f[:-2], hook)
    nsc += sum(r['status'] == 'applied' for r in recs)
    t3, recs = copyrun.transform_text(t2)
    if any(r.get('status') == 'applied' for r in recs):
        ncp += sum(r.get('status') == 'applied' for r in recs)
        t3 = gpipe.add_header(t3, hashlib.sha256((HERE.parent / 'gc-opt/gcopt/rt/gcopt_rt.h').read_bytes()).hexdigest()[:12])
    if t3 != t0:
        p.write_text(t3, errors='surrogateescape')
if ncp:
    shutil.copy2(HERE.parent / 'gc-opt/gcopt/rt/gcopt_rt.h', F / 'gcopt_rt.h')
note(f'cg15: fpscr_pass changed {nfp} files; sc-hle {nsc} sites ({schle.ensure_definition(str(F), str(out / "unity"), hook)}); cp-run {ncp} runs')

# cg16s / c16: stackstore (in place via a temp tree), c16g2: gpprof with the static writer list
def tree_tool(tool, *extra):
    tmp = out.with_name(out.name + '.tmp')
    if tmp.exists():
        shutil.rmtree(tmp)
    r = subprocess.run([sys.executable, str(ST / tool), str(out), str(tmp), *map(str, extra)], capture_output=True, text=True)
    if r.returncode:
        sys.exit(f'{tool}: {r.stderr[-2000:]}')
    for f in os.listdir(tmp / 'funcs'):
        (tmp / 'funcs' / f).replace(F / f)
    shutil.rmtree(tmp)
    note(r.stdout.strip().replace(str(tmp), str(out)))
tree_tool('stackstore.py')
w = subprocess.run([sys.executable, str(HERE / 'gp_writers_scan.py'), str(F)], capture_output=True, text=True, check=True)
(out / 'GP_WRITERS.txt').write_text(w.stdout)
note(f'gp_writers_scan: {len(w.stdout.split())} writers')
tree_tool('gpprof.py', out / 'GP_WRITERS.txt')

nf = sum(1 for f in os.listdir(F) if f.startswith('func_') and f.endswith('.c'))
(out / 'MANIFEST.json').write_text(json.dumps({
    'stage': 'C (Sagas tree-cg11 -> tree-c16g2)', 'tool': 'kit/chain/stage_c.py', 'when': time.strftime('%Y-%m-%d %H:%M'),
    'parent': str(src), 'game': cfg['game'], 'functions': nf, 'natives': natives,
    'deferred': ['cg12 mmiofirst (fault profile)', 'gpprof profile writer list (static list used)'],
    'steps': log}, indent=1) + '\n')
print(f'stage C: {nf} functions -> {out}')

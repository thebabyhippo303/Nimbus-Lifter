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
sys.path.insert(0, str(HERE / 'cg'))
import par                                       # noqa: E402
hook = 'sagas_sc_hle'
fpscr_file = ST/'fpscr_pass.py'
fpscr = compile(fpscr_file.read_bytes(), str(fpscr_file), 'exec')
rt_hash = hashlib.sha256((HERE.parent / 'gc-opt/gcopt/rt/gcopt_rt.h').read_bytes()).hexdigest()[:12]
import contextlib, io

def _stage_c_one(f):
    p = F / f
    t0 = p.read_text(errors='surrogateescape')
    if 'ppc_fcmp(' in t0 or 'ppc_fdivs(' in t0 or 'ppc_frsp(' in t0 or 'ppc_fsub(' in t0:
        tmp_fp = f'{p}.{os.getpid()}.fp'
        saved_args = sys.argv
        try:
            sys.argv = [str(fpscr_file), str(p), tmp_fp]
            with contextlib.redirect_stdout(io.StringIO()):
                exec(fpscr, {'__file__': str(fpscr_file), '__name__': '__main__'})
        finally:
            sys.argv = saved_args
        t = Path(tmp_fp).read_text(errors='surrogateescape'); os.unlink(tmp_fp)
    else:
        t = t0
    fp_hit = int(t != t0)
    t2, recs = schle.transform_text(t, f[:-2], hook)
    sc_hit = sum(r['status'] == 'applied' for r in recs)
    t3, recs = copyrun.transform_text(t2)
    cp_hit = 0
    if any(r.get('status') == 'applied' for r in recs):
        cp_hit = sum(r.get('status') == 'applied' for r in recs)
        t3 = gpipe.add_header(t3, rt_hash)
    if t3 != t0:
        p.write_text(t3, errors='surrogateescape')
    return fp_hit, sc_hit, cp_hit

c_files = [f for f in sorted(os.listdir(F)) if f.startswith('func_') and f.endswith('.c') and f not in skip]
c_res = par.par_map(_stage_c_one, c_files)
nfp = sum(x[0] for x in c_res)
nsc = sum(x[1] for x in c_res)
ncp = sum(x[2] for x in c_res)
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

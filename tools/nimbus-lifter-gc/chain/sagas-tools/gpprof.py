#!/usr/bin/env python3
"""gpprof.py SRC_TREE DST_TREE WRITERS.txt: profile-guided gather-pipe check removal. WRITERS.txt lists the host
functions (func_/loop_/..._orig symbols) whose stores reached the gather pipe in a training run (SAGAS_FM_DIAG=1 with
a core whose stores skip the GP check: the GP stores fault and are counted by site). Every store in a file that defines
none of them uses mem_writeN_nogp (cpu.h inc-opt11). Exact by construction: an untrained GP store through a converted
site faults and the host emulates it exactly (only slower). Copies funcs/ and unity/ (include paths moved to DST)."""
import os, re, sys
src, dst, wfile = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), sys.argv[3]
writers = {w.strip() for w in open(wfile) if w.strip()}
DEF = re.compile(r'\b((?:func|loop)_[0-9A-Fa-f]{8}\w*)\(CPUState\* ctx\) \{')
STORE = re.compile(r'\b(?:mem_write|cg_inl_write)(8|16|32|64)\(ctx, ')
os.makedirs(dst + '/funcs', exist_ok=True); os.makedirs(dst + '/unity', exist_ok=True)
files = sites = kept = 0
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'cg'))
import par

def _gpprof_one(name):
    text = open(f'{src}/funcs/{name}', errors='surrogateescape').read()
    kept = files = sites = 0
    if writers & set(DEF.findall(text)):
        kept = 1
    else:
        text, n = STORE.subn(lambda m: f'mem_write{m[1]}_nogp(ctx, ', text)
        sites = n; files = int(bool(n))
    open(f'{dst}/funcs/{name}', 'w', errors='surrogateescape').write(text)
    return files, sites, kept

gp_res = par.par_map(_gpprof_one, sorted(os.listdir(src + '/funcs')))
files = sum(x[0] for x in gp_res); sites = sum(x[1] for x in gp_res); kept = sum(x[2] for x in gp_res)
srcw = src.replace(os.path.expanduser('~/agentlab/luna-01-disk'), '')
dstw = dst.replace(os.path.expanduser('~/agentlab/luna-01-disk'), '')
for name in sorted(os.listdir(src + '/unity')):
    t = open(f'{src}/unity/{name}').read().replace(srcw + '/', dstw + '/').replace(src + '/', dst + '/')
    open(f'{dst}/unity/{name}', 'w').write(t)
print(f'gpprof: {sites} stores in {files} files -> {dst}; {kept} files keep the check')

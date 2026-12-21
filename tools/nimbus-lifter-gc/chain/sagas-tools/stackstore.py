#!/usr/bin/env python3
"""stackstore.py SRC_TREE DST_TREE: stores whose address is based on r1 (stack), r2 or r13 (small-data areas) use
mem_writeN_nogp (no gather-pipe address check; cpu.h inc-opt11). Those registers never point at the gather pipe
(0xCC008000); even if one did, the fastmem store faults and the host's fault handler emulates it exactly, so the
transform is exact by construction. Copies funcs/ (rewritten) and unity/ (include paths moved to DST)."""
import os, re, sys
src, dst = map(os.path.abspath, sys.argv[1:3])
BASE = re.compile(r'^\s*u32 ea = (?:r_G(?:1|2|13)|ctx->gpr\[(?:1|2|13)\]) [+-] ')
STORE = re.compile(r'\b(?:mem_write|cg_inl_write)(8|16|32|64)\(ctx, ea,')
os.makedirs(dst + '/funcs', exist_ok=True); os.makedirs(dst + '/unity', exist_ok=True)
files = sites = 0
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'cg'))
import par

def _stackstore_one(name):
    lines = open(f'{src}/funcs/{name}', errors='surrogateescape').read().split('\n')
    changed = 0
    for i, line in enumerate(lines):
        if not BASE.match(line):
            continue
        # the store sits on the next line(s) of the same { } block, before any new ea or block end
        for j in range(i + 1, min(i + 4, len(lines))):
            if 'u32 ea =' in lines[j] or lines[j].strip().startswith('}'):
                break
            new = STORE.sub(lambda m: f'mem_write{m[1]}_nogp(ctx, ea,', lines[j])
            if new != lines[j]:
                lines[j] = new; changed += 1
    open(f'{dst}/funcs/{name}', 'w', errors='surrogateescape').write('\n'.join(lines))
    return bool(changed), changed

ss_res = par.par_map(_stackstore_one, sorted(os.listdir(src + '/funcs')))
files = sum(x[0] for x in ss_res); sites = sum(x[1] for x in ss_res)
srcw = src.replace(os.path.expanduser('~/agentlab/luna-01-disk'), '')  # unity batches use the /workspace path
dstw = dst.replace(os.path.expanduser('~/agentlab/luna-01-disk'), '')
for name in sorted(os.listdir(src + '/unity')):
    t = open(f'{src}/unity/{name}').read().replace(srcw + '/', dstw + '/').replace(src + '/', dst + '/')
    open(f'{dst}/unity/{name}', 'w').write(t)
print(f'stackstore: {sites} stores in {files} files -> {dst}')

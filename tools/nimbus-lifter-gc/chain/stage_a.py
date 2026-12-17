#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import argparse, hashlib, json, os, re, shutil, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
BATCH_BYTES = 600000
raw, out, config = map(Path, sys.argv[1:4])
yields = [(v,int(v,16)) for v in json.loads(config.read_text())['yield']]
SAGAS_YIELD = '@NIMBUS_YIELDS@'
# 1. xform_tree.py direct
r = subprocess.run([sys.executable, str(HERE / 'xform_tree.py'), str(raw), str(out), 'direct', '--all'],
                   capture_output=True, text=True)
if r.returncode:
    sys.exit(r.stdout + r.stderr)
xform_line = r.stdout.strip()

# 2. cache ops, 3. lfs widening (func files only, as tree-dcx / tree-opt4 did)
CACHE = re.compile(r'ppc_fallback_instruction\(ctx, 0x([0-9A-F]+)u, 0x[0-9A-F]+u\);\n(\s*)return;\n')
ncache = nf32 = 0
def cache_repl(m):
    global ncache
    raw_op = int(m.group(1), 16)
    if raw_op >> 26 == 31 and ((raw_op >> 1) & 0x3ff) in (54, 86, 470):
        ncache += 1
        return m.group(2) + '/* cache op: no-op */\n'
    return m.group(0)
funcs = sorted(f for f in os.listdir(out / 'funcs') if f.startswith('func_') and f.endswith('.c'))
for f in funcs:
    p = out / 'funcs' / f
    s = p.read_text()
    t = CACHE.sub(cache_repl, s)
    nf32 += t.count('dolrecomp_f32_from_bits(')
    t = t.replace('dolrecomp_f32_from_bits(', 'sagas_f32_from_bits(')
    if t != s:
        p.write_text(t)

# 4. runtime files
shutil.copy2(HERE / 'sagas-orig/opt5_sagas_dc.h', out / 'funcs/sagas_dc.h')
leaf = (HERE / 'sagas-orig/opt5_sagas_dc_leaf.c').read_text()
assert leaf.count(SAGAS_YIELD) == 1, 'opt5 leaf file changed'
arr = ','.join(f'0x{v:08X}u' for _, v in yields)
leaf = leaf.replace(SAGAS_YIELD, '{' + arr + '}')
leaf = leaf.replace('    /* the hybrid bridge\'s yield points always go through the dispatcher */',
                    '    /* the hybrid bridge\'s yield points always go through the dispatcher: '
                    + ', '.join(n for n, _ in yields) + ' (by name, kit/chain/stage_a.py) */')
(out / 'funcs/sagas_dc_leaf.c').write_text(leaf)

# unity batches (SagasTree.cmake rule, sizes of the raw files)
(out / 'unity').mkdir()
batches, cur, size = [], [], 0
for f in sorted(x for x in os.listdir(raw / 'funcs') if x.endswith('.c')):
    cur.append(f); size += (raw / 'funcs' / f).stat().st_size
    if size >= BATCH_BYTES:
        batches.append(cur); cur, size = [], 0
if cur:
    batches.append(cur)
if sorted(sum(batches, [])) != funcs:
    sys.exit('unity: the raw and transformed function lists differ')
for i, b in enumerate(batches):
    lines = [f'/* unity batch {i:04d} of {raw} (kit/chain/stage_a.py, the cmake/SagasTree.cmake rule) */']
    lines += [f'#include "{out}/funcs/{f}"' for f in b]
    if i == 0:
        lines.append(f'#include "{out}/funcs/sagas_dc_leaf.c"')
    (out / 'unity' / f'batch_{i:04d}.c').write_text('\n'.join(lines) + '\n')

def sha(p): return hashlib.sha256(Path(p).read_bytes()).hexdigest()
man = {'stage': 'A (Sagas tree-opt5)', 'tool': 'kit/chain/stage_a.py', 'when': time.strftime('%Y-%m-%d %H:%M'),
       'raw': str(raw), 'generated_h_sha256': sha(raw / 'generated.h'), 'functions': len(funcs),
       'xform': xform_line, 'cache_ops_noop': ncache, 'f32_loads': nf32, 'unity_batches': len(batches),
       'yield_points': {n: f'{v:08X}' for n, v in yields},
       'inputs_sha256': {'xform_tree.py': sha(HERE / 'xform_tree.py'),
                         'opt5_sagas_dc.h': sha(HERE / 'sagas-orig/opt5_sagas_dc.h'),
                         'opt5_sagas_dc_leaf.c': sha(HERE / 'sagas-orig/opt5_sagas_dc_leaf.c')}}
(out / 'MANIFEST.json').write_text(json.dumps(man, indent=1) + '\n')
print(f'stage A: {len(funcs)} functions; {xform_line}; {ncache} cache ops; {nf32} f32 loads; {len(batches)} unity batches '
      f'-> {out}')

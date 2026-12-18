#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""game_runtime.py --game ID --dol MAIN.dol --generated RAW_GEN --tree TREE --chain chain.json --out RUNTIME_DIR

C19B's runtime for a game without matched C (source generation only, no build). The sources are the ones C19B's plain
parent (c18l1p) actually compiled - build.py's exposed copies, fetched from the desk build mirror into
kit/chain/c19-runtime (compile_sources/opus-276726d50ce6), plus the overlay files that replaced some of them there
(dcsite/bridge_fcontext_dl3.c for the bridge) - with only the game's values changed:

  module.c               the module descriptor: game id, DOL entry point, every chunk of ranges.tsv (gap chunks too,
                         as Sagas's) with its FNV-1a 64 hash; the Sagas movie hook (sagas_movie_interval_sync,
                         movie_interval.c) left out
  replacements.c         the replacement table with no entries (hy_repl_count 0) and the game's chunk starts
                         (hy_range_starts); the dispatch switch has only its default
  hy_fn_table.c          the adapter table, empty
  bridge_fcontext.c      the dl3 bridge (fibers, strands, direct links, dispatcher entry cache): the game's yield points,
                         sagas_hybrid_has_calls empty, the game's dc_yield_reach.h (kit/chain/yield_reach.py)
  hy_rt.c (+ hy_rt.h)    the hybrid call runtime; its FP-claim helper names a guest `stfs f0,d(r3); blr` function, which
                         only matched C ever needs: 0 = none (the claim is then skipped, as without a bridge)
  sagas_tree_dispatch.c  the dispatcher (dc-site + dl2 O(1) lookup): unchanged but for the generated.h include
  mixed_calls.c, mesh_publish.c, context_boost.cpp, nimbus_cpu.c   unchanged
  generated-nprelude-r2.h  prelude_swap.py of the game's generated.h with the r2 prelude (what C19B's batches include)
Not taken (Sagas-only): matched C (store D adapters, NativeLibC, LibC, Task, ...), native_* / new_* / refresh_* / Bink
units, movie_interval.c and its two batch hooks, core_modules.c (the solved-function registry: no runtime user).
Writes RUNTIME_DIR/src/, RUNTIME_DIR/generated-nprelude-r2.h, RUNTIME_DIR/PLAN.json, RUNTIME_DIR/MANIFEST.json.
"""
import argparse, hashlib, json, os, re, shutil, struct, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
C19 = HERE / 'c19-runtime'
R2 = Path.home() / 'nimbus/runtime/nimbus-cpu-r2'
SAGAS_GEN_INC = re.compile(r'#include "[^"]*/sources/deps/(?:d09f80048ab0|5172656c6f7d)/generated\.h"')
ap = argparse.ArgumentParser()
for k in ('game', 'dol', 'generated', 'tree', 'chain', 'out'):
    ap.add_argument('--' + k, required=True)
a = ap.parse_args()
gen, tree, out = Path(a.generated).resolve(), Path(a.tree).resolve(), Path(a.out).resolve()
src = out / 'src'
if src.exists():
    sys.exit(f'{src} exists')
src.mkdir(parents=True)
# the runtime headers the sources include by path, copied next to them: a remote build mirrors only ~/nimbus,
# ~/sagas-gpu-test and ~/agentlab/luna-01-disk, and the kit lives elsewhere (~/gc-port-kit)
inc = out / 'include'; (inc / 'dl3').mkdir(parents=True, exist_ok=True)
for name in ('hy_rt_fast.h', 'dl3/hy_dl3.h', 'fastdeps/274a4f35bdf7/hy_rt.h'):
    shutil.copy2(C19 / name, inc / ('hy_rt.h' if name.endswith('hy_rt.h') else name))
chain = json.load(open(a.chain))
yields = [y for y, n in zip(chain['yield'], chain['yield_names']) if 'idle' not in n]
notes = []
def note(s):
    print(s, flush=True); notes.append(s)
def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def put(name, text):
    (src / name).write_text(text); return src / name

# DOL bytes, chunk ranges
d = open(a.dol, 'rb').read()
offs = struct.unpack('>18I', d[0:72]); addrs = struct.unpack('>18I', d[72:144]); sizes = struct.unpack('>18I', d[144:216])
entry = struct.unpack('>I', d[0xE0:0xE4])[0]
def dol(at, n):
    for i in range(18):
        if sizes[i] and addrs[i] <= at and at + n <= addrs[i] + sizes[i]:
            return d[offs[i] + at - addrs[i]:offs[i] + at - addrs[i] + n]
    sys.exit(f'{at:08X}+{n:X} not in the DOL')
def fnv1a64(b):
    h = 0xCBF29CE484222325
    for x in b:
        h = ((h ^ x) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h
rows = [l.rstrip('\n').split('\t') for l in open(gen / 'ranges.tsv')][1:]
chunks = [(int(r[0], 16), int(r[1], 16)) for r in rows]
files = sorted(int(f[5:13], 16) for f in os.listdir(gen / 'funcs') if re.fullmatch(r'func_[0-9A-F]{8}\.c', f))
if [s for s, _ in chunks] != files:
    sys.exit('ranges.tsv rows are not the generated function files')
m = re.search(r'#define DOLRECOMP_ENTRY_POINT 0x([0-9A-F]+)u', (gen / 'generated.h').read_text())
if not m or int(m.group(1), 16) != entry:
    sys.exit('generated.h DOLRECOMP_ENTRY_POINT is not the DOL entry point')

# the batches' generated.h: the r2 prelude
nprel = out / 'generated-nprelude-r2.h'
subprocess.run([sys.executable, str(HERE / 'sagas-tools/prelude_swap.py'), str(gen / 'generated.h'), str(nprel),
                '--prelude', str(R2 / 'include/nimbus_prelude.h')], check=True, capture_output=True)
NPREL_INC = f'#include "{nprel}"'
note(f'generated-nprelude-r2.h: prelude_swap.py of {gen}/generated.h, r2 prelude')

# module.c
t = (C19 / 'fast-b056ca485b3b/module.c').read_text()
def rep(t, old, new, what, cnt=1):
    if t.count(old) != cnt:
        sys.exit(f'{what}: expected {cnt} of {old[:60]!r}, found {t.count(old)}')
    return t.replace(old, new)
t = re.sub(r'static const Range ranges\[\]=\{[^;]*\};', 'static const Range ranges[]={' + ','.join(
    '{0x%08Xu,0x%08Xu}' % c for c in chunks) + '};', t, count=1)
t = re.sub(r'static const u64 hashes\[\]=\{[^;]*\};', 'static const u64 hashes[]={' + ','.join(
    '0x%016Xull' % fnv1a64(dol(s, e - s)) for s, e in chunks) + '};', t, count=1)
t = rep(t, 'extern void sagas_movie_interval_sync(CPUState*);\n', '', 'module.c movie hook declaration')
t = rep(t, 'static void loaded(CPUState* s) { sagas_movie_interval_sync(s); s->ram_write_counter',
        'static void loaded(CPUState* s) { s->ram_write_counter', 'module.c movie hook call')
t = rep(t, '"SAGAS NATIVE C MODULE: loaded;', '"NIMBUS NATIVE C MODULE (%s): loaded;' % a.game, 'module.c message')
t = rep(t, '"GZEE70",0x80003100u,dispatch,loaded,\nranges,9969,NULL,0,ranges,9969,hashes,NULL,0};',
        '"%s",0x%08Xu,dispatch,loaded,\nranges,%d,NULL,0,ranges,%d,hashes,NULL,0};' % (a.game[:6], entry, len(chunks), len(chunks)),
        'module.c descriptor')
put('module.c', t)
note(f'module.c: {a.game}, entry {entry:08X}, {len(chunks)} chunks with FNV-1a 64 hashes, no movie hook')

# replacements.c: the overlay file's runtime part with no replacements
ov = (C19 / 'replacements.overlay.c').read_text()
head = ov[:ov.index('#include "', ov.index('#define DOLRECOMP_ENABLE_REPLACEMENTS'))]
t = (head + NPREL_INC + '\n#include <stdlib.h>\n#include <string.h>\n\n'
     '/* no matched C in this game: kit/chain/game_runtime.py */\n'
     'const unsigned hy_repl_count = 0u;\n'
     'const u32 hy_repl_addrs[1] = {0u};\n'
     'unsigned char hy_enabled[1];\n'
     '/* C16: per-replacement hit counters only with -DSAGAS_BRIDGE_STATS (they cost cache traffic on every dispatch) */\n'
     '#ifdef SAGAS_BRIDGE_STATS\n#define HY_HIT(i) (hy_repl_hits[i]++)\n#else\n#define HY_HIT(i) ((void)0)\n#endif\n'
     'unsigned long hy_repl_hits[1];\n'
     'const unsigned hy_range_count = %du;\n' % len(chunks) +
     'const u32 hy_range_starts[%d] = {' % len(chunks) + ','.join('0x%08Xu' % s for s, _ in chunks) + '};\n\n'
     'void hy_replacements_init(void) {}\n\n'
     'int dolrecomp_dispatch_replacement(CPUState* ctx, u32 a) {\n    (void)ctx; (void)a; return 0;\n}\n\n'
     '#pragma GCC visibility pop\n')
for sym in ('const unsigned hy_repl_count', 'const u32 hy_repl_addrs[', 'unsigned char hy_enabled[', 'unsigned long hy_repl_hits[',
            'const unsigned hy_range_count', 'const u32 hy_range_starts[', 'void hy_replacements_init(void)',
            'int dolrecomp_dispatch_replacement(CPUState* ctx, u32 a)'):
    if sym not in ov:
        sys.exit(f'replacements: the Sagas file has no {sym!r} (interface changed)')
put('replacements.c', t)
note('replacements.c: 0 replacements, %d chunk starts' % len(chunks))

# hy_fn_table.c
t = (C19 / 'fast-21a77c032a1d/hy_fn_table.c').read_text()
if 'int (*const hy_fn_table[])(CPUState*)={' not in t:
    sys.exit('hy_fn_table.c: table definition not found')
lines = [l for l in t.splitlines(True) if not l.startswith('extern int hy_') and not l.startswith('int (*const hy_fn_table[])')]
i = next(k for k, l in enumerate(lines) if l.startswith('#include'))
lines.insert(i + 1, '/* no matched C in this game: kit/chain/game_runtime.py */\nint (*const hy_fn_table[1])(CPUState*)={0};\n')
put('hy_fn_table.c', ''.join(lines))
note('hy_fn_table.c: empty')

# bridge (the dl3 overlay file C19B compiled in place of bridge_fcontext.c)
t = (C19 / 'bridge_fcontext_dl3.c').read_text()
SY = ('static const u32 yield_points[]={\n 0x8016B6F8u,0x8016B778u,0x8016D1C0u,0x8016F248u,\n'
      ' 0x8016F470u,0x8016F4A0u,0x8016FAA4u,0x8016FD2Cu,\n 0x8016FE9Cu,0x8016FF88u,0x8017E988u,0x80185E44u\n};\n')
t = rep(t, SY, 'static const u32 yield_points[]={\n ' + ','.join(f'0x{y}u' for y in yields) + '\n};\n', 'bridge yield_points')
SW = (' case 0x8016B6F8u:case 0x8016B778u:case 0x8016D1C0u:case 0x8016F248u:\n'
      ' case 0x8016F470u:case 0x8016F4A0u:case 0x8016FAA4u:case 0x8016FD2Cu:\n'
      ' case 0x8016FE9Cu:case 0x8016FF88u:case 0x8017E988u:case 0x80185E44u:return 1;\n')
t = rep(t, SW, ' ' + ''.join(f'case 0x{y}u:' for y in yields) + 'return 1;\n', 'bridge yield_point switch')
mh = re.search(r'const unsigned char sagas_hybrid_has_calls\[\]=\{[01,]+\};\n_Static_assert\(sizeof\(sagas_hybrid_has_calls\)==5935,"replacement call metadata"\);\n', t)
if not mh:
    sys.exit('bridge: sagas_hybrid_has_calls + its static assert not found')
t = t[:mh.start()] + ('/* no matched C in this game (kit/chain/game_runtime.py): one unused element, hy_repl_count is 0 */\n'
                      'const unsigned char sagas_hybrid_has_calls[1]={0};\n') + t[mh.end():]
t = rep(t, '#include "/home/charles-ruble/sagas-gpu-test/llvm-core-20261022/c16-inline-overlay/dc_yield_reach.h"',
        f'#include "{out}/dc_yield_reach.h"', 'bridge dc_yield_reach include')
t = rep(t, '#include "/home/charles-ruble/sagas-gpu-test/llvm-core-20261022/c16-inline-overlay/hy_rt_fast.h"',
        f'#include "{inc}/hy_rt_fast.h"', 'bridge hy_rt_fast include')
t = rep(t, '#include "/home/charles-ruble/sagas-gpu-test/llvm-core-20261022/c16-inline-overlay/dl3/hy_dl3.h"',
        f'#include "{inc}/dl3/hy_dl3.h"', 'bridge hy_dl3 include')
left = [x for x in re.findall(r'0x8[0-9A-F]{7}u?', t) if x.rstrip('u') not in ('0x80000000', '0x80003000', '0x80304000')]
bad = [x for x in left if x.rstrip('u')[2:] not in yields]
if bad:
    sys.exit(f'bridge: Sagas addresses left: {sorted(set(bad))[:8]}')
if not (out / 'dc_yield_reach.h').is_file():
    sys.exit(f'{out}/dc_yield_reach.h first (kit/chain/yield_reach.py over the C16 tree)')
put('bridge_fcontext.c', t)
note(f'bridge_fcontext.c: dl3 bridge, {len(yields)} yield points, no replacement metadata, the game\'s dc_yield_reach.h')

# hy_rt.c + its hy_rt.h
t = (C19 / 'fast-692f2d7c30e1/hy_rt.c').read_text()
t = SAGAS_GEN_INC.sub(NPREL_INC, t, count=1)
hdr = '/home/charles-ruble/sagas-gpu-test/llvm-core-20261022/compile_sources/opus-276726d50ce6/fastdeps/274a4f35bdf7/hy_rt.h'
t = rep(t, f'#include "{hdr}"', f'#include "{inc}/hy_rt.h"', 'hy_rt.h include')
fp_pc = chain.get('fp_claim_pc')
t = rep(t, 'void hy_fp_claim_slow(CPUState* ctx) {\n    if (!hy_call_hook || ctx->exception) return;\n',
        '/* kit/chain/game_runtime.py: the guest function the claim runs, per game (0: none - the claim is skipped, as\n'
        '   without a bridge; only matched C ever claims, and this game has none) */\n'
        '#define NIMBUS_FP_CLAIM_PC 0x%08Xu\n#define NIMBUS_FP_CLAIM_D %du\n'
        'void hy_fp_claim_slow(CPUState* ctx) {\n    if (!NIMBUS_FP_CLAIM_PC || !hy_call_hook || ctx->exception) return;\n'
        % (int(fp_pc[0], 16) if fp_pc else 0, int(fp_pc[1]) if fp_pc else 3528), 'hy_rt fp claim')
t = rep(t, '    const u32 a = scratch - 3528u;\n    hy_call_core(ctx, 0x80011D34u, 1, &a, 0, 0);\n',
        '    const u32 a = scratch - NIMBUS_FP_CLAIM_D;\n    hy_call_core(ctx, NIMBUS_FP_CLAIM_PC, 1, &a, 0, 0);\n', 'hy_rt fp claim call')
put('hy_rt.c', t)
note('hy_rt.c: FP-claim helper %s' % (f'at {fp_pc[0]}' if fp_pc else 'off (no `stfs f0,d(r3); blr` function, no matched C)'))

# dispatcher, unchanged but for generated.h
t = (C19 / 'fast-6bdc87a35cf0/sagas_tree_dispatch.c').read_text()
t, n = SAGAS_GEN_INC.subn(NPREL_INC, t)
if n != 1:
    sys.exit('dispatcher: generated.h include not found once')
put('sagas_tree_dispatch.c', t)
for name, sub in (('mixed_calls.c', 'fast-1c7d98a52b4b'), ('mesh_publish.c', 'fast-25231bd6a390'),
                  ('context_boost.cpp', 'fast-ef9024b76262'), ('nimbus_cpu.c', 'fast-f5de5cec4c8e')):
    shutil.copy2(C19 / sub / name, src / name)
note('dispatcher, mixed_calls.c, mesh_publish.c, context_boost.cpp, nimbus_cpu.c: C19B\'s compiled copies')
for f in src.iterdir():
    s = f.read_text(errors='replace')
    if 'gc-port-kit' in s or '/nimbus/kit/' in s or '/tools/gamecube-kit/' in s:
        sys.exit(f'{f.name}: includes a kit path (not mirrored for remote builds)')
    if re.search(r'sources/deps/(?:d09f80048ab0|5172656c6f7d)/generated\.h|GZEE70', s):
        sys.exit(f'{f.name}: still names a Sagas generated.h or GZEE70')

jobs = [{'kind': 'native', 'source': str(src / n), 'output': 'objects/' + o} for n, o in (
    ('nimbus_cpu.c', 'cpu.o'), ('hy_rt.c', 'runtime.o'), ('sagas_tree_dispatch.c', 'shim.o'), ('module.c', 'module.o'),
    ('bridge_fcontext.c', 'bridge_fcontext.o'), ('replacements.c', 'replacements.o'), ('hy_fn_table.c', 'hy_fn_table.o'),
    ('mixed_calls.c', 'mixed_calls.o'), ('mesh_publish.c', 'mesh_publish.o'), ('context_boost.cpp', 'context_boost.o'))]
jobs.append({'kind': 'assembly_archive', 'frozen': str(Path.home() / 'sagas-gpu-test/llvm-core-20261022/frozen/libboost_context.a'),
             'output': 'objects/libboost_context.a'})
for b in sorted((tree / 'unity').glob('batch_*.c')):
    jobs.append({'kind': 'batch', 'batch': b.stem, 'source': str(b), 'output': f'generated_objects/{b.stem}.c.o'})
(out / 'PLAN.json').write_text(json.dumps({'game': a.game, 'tree': str(tree), 'generated': str(gen), 'nprelude': str(nprel),
    'tree_functions': len(files), 'tree_id': sha(gen / 'generated.h')[:12], 'jobs': jobs}, indent=1) + '\n')
(out / 'MANIFEST.json').write_text(json.dumps({'tool': 'kit/chain/game_runtime.py', 'when': time.strftime('%Y-%m-%d %H:%M'),
    'game': a.game, 'from': 'C19B plain parent c18l1p compiled sources (kit/chain/c19-runtime)', 'notes': notes,
    'sources_sha256': {f.name: sha(f) for f in sorted(src.iterdir())}}, indent=1) + '\n')
print(f'runtime: {len(jobs)} jobs ({sum(j["kind"] == "batch" for j in jobs)} batches) -> {out}')

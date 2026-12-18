#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""det_id.py GAME [--plan PLAN.json] [--cpu-header H]: the determinism id of a kit/chain core (plan C1), printed as
`0x<16 hex> <what it hashes>`. FNV-1a 64 over what decides guest RAM: the game id, the tree id (the generated code and its
hand edits), the sha256 of the nimbus-cpu r2 header the core compiles against (FP helpers, fastmem, FPSCR policy), and the
FP policy string. Deliberately NOT part of it: the target ISA, the compiler, PGO/BOLT, the x86 fast-path overlay - a core
built for x86-64-v3, x86-64-v2 or AArch64 from the same tree under the policy produces the same RAM (that is the point:
kit/chain/base_checks_game.sh, kit/chain/xarch_gate.sh), so the hosts must accept each other. The chain emits the id into the
core as nimbus_det_id / nimbus_det_id_text (build_game.py --det-id); the host's HELLO compares it (C1, host side pending).
Sagas (GZEE70): the tree id comes from llvm-core c19b/BUILD.json's -DSAGAS_TREE_ID flag (its plan is not a kit/chain plan)."""
import argparse, hashlib, json, re, sys
from pathlib import Path
H = Path.home()
ap = argparse.ArgumentParser(); ap.add_argument('game'); ap.add_argument('--plan'); ap.add_argument('--cpu-header', default=str(H / 'nimbus/runtime/nimbus-cpu-r2/include/cpu/cpu.h'))
a = ap.parse_args()
POLICY = 'fp:-ffp-contract=off,-fno-fast-math,-fexcess-precision=standard;fma:__builtin_fma-only;ni:FTZ+DAZ|FPCR.FZ;char:signed'
if a.plan: tree_id = json.loads(Path(a.plan).read_text())['tree_id']
elif a.game == 'GZEE70':
    f = json.loads((H / 'sagas-gpu-test/llvm-core-20261022/c19b/BUILD.json').read_text())['compile_flags']
    tree_id = next(re.fullmatch(r'-DSAGAS_TREE_ID="(.*)"', x).group(1) for x in f if x.startswith('-DSAGAS_TREE_ID='))
else:
    env = (H / f'nimbus/games/{a.game}/game.env').read_text()
    rel = re.search(r'^RELEASE_CORE=(\S+)', env, re.M).group(1).replace('$HOME', str(H)).rsplit('/', 1)[0].removesuffix('-bolt')
    tree_id = json.loads(Path(json.loads((Path(rel) / 'BUILD.json').read_text())['plan']).read_text())['tree_id']
hdr = hashlib.sha256(Path(a.cpu_header).read_bytes()).hexdigest()
# the r2 header includes nimbus_cpu.h beside it: hash that too (fastmem forms, FP helpers)
nh = Path(a.cpu_header).resolve().parent.parent / 'nimbus_cpu.h'
if nh.is_file(): hdr += '+' + hashlib.sha256(nh.read_bytes()).hexdigest()
what = f'nimbus-det-v1|{a.game}|tree:{tree_id}|cpuhdr:{hdr}|{POLICY}'
h = 0xcbf29ce484222325
for b in what.encode(): h = ((h ^ b) * 0x100000001b3) & 0xFFFFFFFFFFFFFFFF
print(f'0x{h:016x} {what}')

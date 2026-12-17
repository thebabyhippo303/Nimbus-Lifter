#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""stage_ee.py SRC_TREE DST_TREE PLAN_IN PLAN_OUT: kit/chain's interrupt-enable step, for every game built from now on
(owner 2026-10-29: game-agnostic, no band-aids; existing cores - Sagas C19B, Budokai 2 c19r1-bolt - stay as they are).

On hardware an mtmsr that sets MSR[EE] while an external or decrementer interrupt is pending takes it at once. The
host (host-n6/nimbus-host-ee) only checks between dispatches, so a loop whose slices always end with EE off (Budokai 1's
MusyX ARAM ring: OSDisableInterrupts / count / OSRestoreInterrupts) never took it. Cores built with this step export
`nimbus_irq_pending`, which the host keeps = (PI cause & mask) || decrementer pending, and leave to the dispatcher right
after such an mtmsr (ctx->pc = the next instruction), where the host takes the interrupt.

Per function file with an mtmsr (`// ADDR: mtmsr` then `ctx->msr = ...;`):
  - the plain body (func_X_orig, no register caching, ctx->downcount live) gets after each mtmsr
      if (nimbus_irq_pending && (ctx->msr & 0x8000u)) { ctx->pc = NEXT; return; }
  - the optimised wrapper (func_X: cached registers, local downcount) runs func_X_orig instead, so no cached value is
    lost on that exit (these are the SDK's interrupt enable/disable/restore functions and exception paths: small).
  - callers see a call that did not return straight and leave to the dispatcher by their own existing path.
DST_TREE is a copy of SRC_TREE with its own paths; PLAN_OUT is PLAN_IN on DST_TREE. Exit 1 on any site it cannot place."""
import json, re, shutil, sys
from pathlib import Path

src, dst, plan_in, plan_out = (Path(a).resolve() for a in sys.argv[1:5])
if dst.exists():
    sys.exit(f'{dst} exists')
shutil.copytree(src, dst, symlinks=True)
S, D = str(src) + '/', str(dst) + '/'
for p in dst.rglob('*'):  # the copy's own paths (unity batches include funcs/ by absolute path)
    if p.is_file() and not p.is_symlink() and p.suffix in ('.c', '.h', '.json', '.tsv', '.txt'):
        t = p.read_text(errors='surrogateescape')
        if S in t:
            p.write_text(t.replace(S, D), errors='surrogateescape')

MT = re.compile(r'^\s*// ([0-9A-F]{8}): mtmsr\b')
SET = re.compile(r'^(\s*)ctx->msr = [^;]+;\s*$')
LABEL = re.compile(r'^label_([0-9A-F]{8}):')
files = sorted(f for f in (dst / 'funcs').glob('func_*.c') if 'ctx->msr = ' in f.read_text())
sites = 0; defined = False; report = []
for f in files:
    name = f.stem; L = f.read_text().split('\n')
    o0 = next((i for i, l in enumerate(L) if re.match(rf'static .*void {name}_orig\(CPUState\* ctx\) {{$', l)), None)
    w0 = next((i for i, l in enumerate(L) if l == f'void {name}(CPUState* ctx) {{'), None)
    if o0 is None or w0 is None or not o0 < w0:
        sys.exit(f'{f.name}: no {name}_orig before {name}: layout not handled')
    out = []; n = 0
    for i, l in enumerate(L):
        out.append(l)
        if o0 < i < w0 and SET.match(l) and i > 0 and MT.match(L[i - 1]):
            nxt = next((LABEL.match(x).group(1) for x in L[i + 1:w0] if LABEL.match(x)), None)
            if nxt is None:
                sys.exit(f'{f.name}:{i + 1}: no instruction after the mtmsr')
            out.append(f'{SET.match(l).group(1)}if (nimbus_irq_pending && (ctx->msr & 0x8000u)) {{ ctx->pc = 0x{nxt}u; return; }}   /* ee */')
            n += 1
        if i == w0:
            out.append(f'    {{ {name}_orig(ctx); return; }}   /* ee: this function has an mtmsr - the plain body, which can leave there */')
    mt_total = sum(1 for i, l in enumerate(L) if o0 < i < w0 and SET.match(l))
    if n == 0 or n != mt_total:
        sys.exit(f'{f.name}: {n} of {mt_total} mtmsr sites placed')
    inc = max(i for i, l in enumerate(out[:20]) if l.startswith('#include'))
    decl = 'volatile int nimbus_irq_pending = 0;   /* ee: kept by the host (nimbus-host-ee) */' if not defined else 'extern volatile int nimbus_irq_pending;'
    defined = True
    out.insert(inc + 1, decl)
    f.write_text('\n'.join(out)); sites += n; report.append(f'{name}\t{n}')

plan = json.loads(plan_in.read_text()); t = json.dumps(plan).replace(S, D).replace('"' + str(src) + '"', '"' + str(dst) + '"')
plan = json.loads(t); plan['tree_id'] = plan.get('tree_id', '') + '-ee'
plan_out.parent.mkdir(parents=True, exist_ok=True); plan_out.write_text(json.dumps(plan, indent=1) + '\n')
(dst / 'EE_SITES.tsv').write_text('function\tmtmsr sites\n' + '\n'.join(report) + '\n')
print(f'stage_ee: {len(files)} functions, {sites} mtmsr sites -> {dst}; plan {plan_out}')

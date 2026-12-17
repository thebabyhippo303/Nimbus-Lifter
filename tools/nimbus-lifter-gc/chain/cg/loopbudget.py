# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Loop budget pass: loops in generated code leave for the dispatcher after CG_LOOP_BUDGET guest
cycles instead of DolRecomp's 256 (DOLRECOMP_C_LOOP_CYCLE_BUDGET).

Direct calls (sagas_dc.h) give every callee a fresh downcount and allow a chain SAGAS_DC_BUDGET
(4096) cycles between dispatcher visits, but a loop inside a callee still exits at 256, which fails
the caller's return check and unwinds the whole chain to the dispatcher. CG_LOOP_BUDGET defaults
to SAGAS_DC_BUDGET, so loops and chains share one bound.

Exempt (keep 256): every function containing one of the hybrid yield points / the idle loop
(SAGAS_YIELD below; the host's idle skip and the fiber bridge expect those loops to come back
every 256 cycles).

usage: loopbudget.py FUNCS_DIR   (in place; run after regalloc.py, which appends cg_fp.h)
"""
import os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import chaincfg   # kit: the game's yield points (Sagas's 13 without NIMBUS_CHAIN_CONFIG)
SAGAS_YIELD = chaincfg.YIELD_INTS
OLD = '-(s64)DOLRECOMP_C_LOOP_CYCLE_BUDGET'
NEW = '-(s64)CG_LOOP_BUDGET'
HDR = """
/* tools/cg/loopbudget.py: loops leave for the dispatcher after this many guest cycles */
#ifndef CG_LOOP_BUDGET
#define CG_LOOP_BUDGET SAGAS_DC_BUDGET
#endif
"""

d = sys.argv[1]
files = sorted(f for f in os.listdir(d) if f.startswith('func_') and f.endswith('.c'))
exempt = set()
for f in files:
    s = open(os.path.join(d, f)).read()
    if any(('label_%08X:' % a) in s for a in SAGAS_YIELD):
        exempt.add(f)
sites = kept = 0
for f in files:
    p = os.path.join(d, f); s = open(p).read()
    n = s.count(OLD)
    if not n: continue
    if f in exempt:
        kept += n; continue
    open(p, 'w').write(s.replace(OLD, NEW)); sites += n
h = os.path.join(d, 'sagas_dc.h'); s = open(h).read()
if 'CG_LOOP_BUDGET' not in s:
    at = s.rfind('#endif')
    open(h, 'w').write(s[:at] + HDR + s[at:])
print('loop budget sites rewritten %d, kept at 256 %d (exempt files: %s)' % (sites, kept, ' '.join(sorted(exempt))))

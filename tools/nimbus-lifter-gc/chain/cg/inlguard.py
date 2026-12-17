#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""inlguard.py FUNCS_DIR: C17-G extra item (Opus 2026-10-24), keep each file's own cg_inl_* store helper.

inline.py emits the store helpers of inlined callees once per file under an include guard:
    #ifndef CG_INL_DEF_cg_inl_write32 / #define ... / static inline void cg_inl_write32(...) { mem_write32(...); }
The gather-pipe passes (stackstore/gpp2) rewrote some files' helper bodies to mem_writeN_nogp, others kept mem_writeN
(the gather-pipe-checked store). A unity batch includes many files, so the FIRST definition in the batch wins: in
batch_0228, func_8024292C.c / func_80242968.c define the _nogp versions and func_802430D4.c's inlined GX code (FIFO
stores to 0xCC008000 through r4 = 0xCC010000 - 0x8000) loses its gather-pipe check. Each such store faults into the
host's SIGSEGV emulator: 9,414 of the 9,498 fastmem faults of the gate replay (SAGAS_FM_DIAG=1, c17-g1 = c16p-fin)
come from 4 sites in func_802430D4, and most of the remaining single faults are in files of the same kind.

Fix: a file whose own definition is the gather-pipe-checked store gets its own helper name, cg_inl_writeN_gp (guard,
definition and every use in that file), so batch order no longer decides. Exact either way: the host emulates a
faulting store with the same gather-pipe/hook semantics as SAGAS_GP_TRY / ppc_mem_writeN_slow; this only avoids the
signal. Files with _nogp definitions are unchanged.
"""
import os, re, sys
d = sys.argv[1]; files = 0; sites = 0; helpers = 0
DEF = re.compile(r'#ifndef CG_INL_DEF_(cg_inl_write(8|16|32|64))\n#define CG_INL_DEF_\1\n(static inline __attribute__\(\(always_inline\)\) void )\1(\(CPUState\* ctx, u32 addr, u\d+ value\) \{ mem_write\2\(ctx, addr, value\); \})\n#endif')
for f in sorted(os.listdir(d)):
    if not (f.startswith('func_') and f.endswith('.c')): continue
    p = os.path.join(d, f); s = open(p).read()
    names = [m.group(1) for m in DEF.finditer(s)]
    if not names: continue
    if re.search(r'CG_INL_DEF_cg_inl_write\d+_gp\b', s): raise SystemExit('inlguard: %s already done' % f)
    for n in names:
        k = len(re.findall(r'\b%s\(' % n, s)) - 1   # minus the definition
        s = s.replace('CG_INL_DEF_%s\n' % n, 'CG_INL_DEF_%s_gp\n' % n)   # the guard (no word boundary before cg_)
        s = re.sub(r'\b%s\b' % n, n + '_gp', s)                           # definition and uses
        sites += k; helpers += 1
    open(p, 'w').write(s); files += 1
print('inlguard: %d helpers in %d files renamed to *_gp, %d store sites keep their gather-pipe check' % (helpers, files, sites))

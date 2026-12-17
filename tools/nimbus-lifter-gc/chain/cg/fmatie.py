#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""fmatie.py FUNCS_DIR: C17-G item 1 (Opus 2026-10-24). In the tree's sagas_dc.h, cg_fma and cgfv_fma (fpfast.h) test
`(cpu->fpscr & 3u) == 0 && <tie pattern of the fma result>` for every single-precision fused op, so FPSCR is loaded
on the hot path. Both operands are side-effect free, so testing the (rare) tie pattern first is the same boolean;
FPSCR is then read only for a tie. Exactly 2 sites (cg_fma, cgfv_fma) must change; cgf_fma already has this order."""
import os, sys
h = os.path.join(sys.argv[1], 'sagas_dc.h'); s = open(h).read()
OLD = '(cpu->fpscr & 3u) == 0 && (cg_bits(r) & 0x000000001FFFFFFFull) == 0x0000000010000000ull'
NEW = '(cg_bits(r) & 0x000000001FFFFFFFull) == 0x0000000010000000ull && (cpu->fpscr & 3u) == 0'
n = s.count(OLD)
if n != 2: raise SystemExit('fmatie: expected 2 sites in %s, found %d' % (h, n))
open(h, 'w').write(s.replace(OLD, NEW)); print('fmatie: %s: 2 sites reordered' % h)

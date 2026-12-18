#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""raw_gif_gate.py HLE_SRC_DIR: owner 2026-11-08: a PS2 core cannot be built until raw GIF passes, the Infinite World path:
VU1 XGKICK and EE PATH3 hand raw GIF packets to the GIF stage. Exit 0 only when that whole path is present. Run by build_lifted.sh before anything compiles."""
import re, sys
from pathlib import Path
d = Path(sys.argv[1])
src = '\n'.join((d / f).read_text(errors='replace') for f in ('ps2_gs.c', 'ps2_gsq.c', 'ps2_vu1.c'))
need = {'gif_feed': r'\bgif_feed\s*\(', 'ps2_gs_gif_run': r'\bps2_gs_gif_run\s*\(', 'ps2_gs_path3': r'\bps2_gs_path3\s*\(', 'ps2_gif_path1': r'\bps2_gif_path1\s*\(', 'ps2_gsq_gif': r'\bps2_gsq_gif\s*\('}
missing = sorted(n for n, p in need.items() if not re.search(p, src))
vu1 = (d / 'ps2_vu1.c').read_text(errors='replace'); model = (d / 'ps2_vu1_model.h').read_text(errors='replace')
if 'ps2_gif_path1(m, qaddr)' not in vu1 or 'ps2_vu1_kick' not in model: missing.append('VU1 XGKICK to ps2_gif_path1')
if missing: sys.exit('RAW GIF GATE FAILED, core not built. Missing: ' + ', '.join(missing))
print('raw GIF gate: pass')

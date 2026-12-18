#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""frames_png.py RUN_LOG DIR: the raw RGBA frames a SAGAS_FRAME_DUMP run wrote into DIR (frame-N.rgba) -> frame-N.png,
sizes from the log's "[gx] frame N dumped: WxH" lines; the .rgba files are removed after conversion."""
import re, sys
from pathlib import Path
from PIL import Image
log, d = Path(sys.argv[1]), Path(sys.argv[2])
n = 0
for m in re.finditer(r'\[gx\] frame (\d+) dumped: (\d+)x(\d+)', log.read_text(errors='replace')):
    f = d / f'frame-{m.group(1)}.rgba'
    if f.exists():
        w, h = int(m.group(2)), int(m.group(3))
        Image.frombytes('RGBA', (w, h), f.read_bytes()[:w * h * 4]).convert('RGB').save(d / f'frame-{m.group(1)}.png'); f.unlink(); n += 1
print(f'{n} frames -> {d}/frame-*.png')

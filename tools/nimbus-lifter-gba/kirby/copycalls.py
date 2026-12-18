#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import re, sys, os, glob
# katam src: copy calls whose source is a ROM symbol given directly (bare symbol or symbol + offset / [index] of a raw array), destination class
root = sys.argv[1]
CALL = re.compile(r'\b(DmaCopy(?:16|32)|DmaCopy16Plus|CpuCopy(?:16|32)|CpuFastCopy|Load(?:Bg|Obj)Palette\w*)\s*\(')
SYM = re.compile(r'\b([gs][A-Z][A-Za-z0-9_]*)\b')
def split(args):
    out = []; d = 0; cur = ''
    for ch in args:
        if ch in '([': d += 1
        elif ch in ')]': d -= 1
        if ch == ',' and d == 0: out.append(cur); cur = ''
        else: cur += ch
    out.append(cur); return [x.strip() for x in out]
for path in sorted(glob.glob(os.path.join(root, 'src', '*.c'))):
    text = open(path, errors='replace').read()
    for m in CALL.finditer(text):
        i = m.end(); d = 1
        while d and i < len(text):
            d += {'(': 1, ')': -1}.get(text[i], 0); i += 1
        a = split(text[m.end():i - 1]); fn = m.group(1)
        if fn.startswith('Dma') and len(a) >= 4: src, dst, size = a[1], a[2], a[3]
        elif fn.startswith('Load'): src, dst, size = a[0], 'PALETTE', a[2] if len(a) > 2 else ''
        elif len(a) >= 3: src, dst, size = a[0], a[1], a[2]
        else: continue
        syms = [s for s in SYM.findall(src) if not s.startswith(('gBg', 'gObj', 'gCur', 'gMain', 'gDisp', 'gUnk_02', 'gUnk_03', 'gLanguage', 'gKirby', 'gMulti', 'gIntr', 'gLocal'))]
        if not syms: continue
        if re.search(r'PLTT|Palette|PALETTE|0x0?50[0-9A-F]{5}', dst): cls = 'palette'
        elif re.search(r'OAM|0x0?7000', dst): cls = 'oam'
        elif re.search(r'BG_SCREEN|tilemapVram|0x0?600[EF]', dst): cls = 'bg-map'
        elif re.search(r'VRAM|BG_CHAR|tilesVram|0x0?60[0-9A-F]{5}|OBJ_VRAM', dst): cls = 'vram-tiles'
        else: cls = 'ram'
        line = text.count('\n', 0, m.start()) + 1
        print('%s:%d\t%s\t%s\t%s\t%s\t%s' % (os.path.basename(path), line, fn, cls, ' '.join(syms), src[:70], size[:40]))

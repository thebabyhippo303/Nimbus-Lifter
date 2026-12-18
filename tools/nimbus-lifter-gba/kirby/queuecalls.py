#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import re, sys, os, glob
# katam src: fills of the IWRAM DMA queue gUnk_03002EC0 (12-byte {src, dst, size} entries, drained by 0x08152610/0x08152644):
# '...unk0 = (uintptr_t)SRC;' then within the next lines '...unk8 = SIZE;'. Emitted in copycalls.tsv form (dest class vram-tiles).
root = sys.argv[1]
SYM = re.compile(r'\b([gs][A-Z][A-Za-z0-9_]*)\b')
for path in sorted(glob.glob(os.path.join(root, 'src', '*.c'))):
    lines = open(path, errors='replace').read().split('\n')
    for i, l in enumerate(lines):
        m = re.search(r'gUnk_03002EC0\[[^\]]*\]\.unk0\s*=\s*(.*);', l)
        if not m:
            continue
        src = re.sub(r'^\(uintptr_t\)\s*', '', m.group(1).strip())
        size = ''
        for l2 in lines[i + 1:i + 6]:
            m2 = re.search(r'\.unk8\s*=\s*(.*);', l2)
            if m2:
                size = m2.group(1).strip(); break
        syms = [s for s in SYM.findall(src) if not s.startswith(('gUnk_02', 'gUnk_03', 'gLanguage', 'gCur', 'gKirbys', 'gMain'))]
        if syms:
            print('%s:%d\tqueue\tvram-tiles\t%s\t%s\t%s' % (os.path.basename(path), i + 1, ' '.join(syms), src[:70], size[:40]))

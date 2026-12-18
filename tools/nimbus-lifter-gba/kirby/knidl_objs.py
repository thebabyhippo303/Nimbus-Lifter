#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import re, os, sys, collections, json
# knidl data/*.s -> objects {name, file, seg, addr, size, words}: an object runs from its label to the next label; its bytes are the
# .incbin slices (exact ROM ranges) and the .word words (4 bytes each), in file order.
root = sys.argv[1]; out = sys.argv[2]
objs = []
for fn in sorted(os.listdir(os.path.join(root, 'data'))):
    if not fn.endswith('.s'): continue
    cur = None; seg = None; pos = None
    for line in open(os.path.join(root, 'data', fn)):
        m = re.match(r'@ Segment (\S+): 0x([0-9A-F]+)-0x([0-9A-F]+)', line)
        if m: seg = m.group(1); pos = int(m.group(2), 16)
        m = re.match(r'\s*\.section\s+\.(\S+?)[,\s]', line)
        if m: seg = m.group(1)
        m = re.match(r'^([A-Za-z_][A-Za-z0-9_]*):\s*$', line)
        if m:
            cur = {'name': m.group(1), 'file': fn, 'seg': seg, 'start': pos, 'items': []}; objs.append(cur); continue
        m = re.match(r'\s*\.incbin\s+"baserom\.gba",\s*0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)', line)
        if m:
            a = 0x08000000 + int(m.group(1), 16); n = int(m.group(2), 16)
            if cur is not None: cur['items'].append(('bin', a, n))
            pos = a + n; continue
        m = re.match(r'\s*\.word\s+(\S+)', line)
        if m:
            if cur is not None: cur['items'].append(('word', pos, m.group(1)))
            if pos is not None: pos += 4
for o in objs:
    # the first item with a known position fixes the start; .word items before any .incbin got their position from the running counter
    its = o['items']
    o['addr'] = its[0][1] if its and its[0][1] is not None else None
    end = None
    for it in its:
        if it[0] == 'bin': end = it[1] + it[2]
        elif it[1] is not None: end = it[1] + 4
    o['size'] = (end - o['addr']) if (end is not None and o['addr'] is not None) else 0
    o['words'] = [it[2] for it in its if it[0] == 'word']
    del o['items']; del o['start']
json.dump(objs, open(out, 'w'))
print(len(objs), 'objects; no address', sum(1 for o in objs if o['addr'] is None))
for nm in ('gSongTable', 'gMPlayTable', 'gUnk_087319C8', 'gUnk_08731F78', 'gUnk_0873185C', 'gUnk_08731980'):
    x = [o for o in objs if o['name'] == nm]
    print(nm, [(hex(o['addr'] or 0), o['size'], o['seg']) for o in x])

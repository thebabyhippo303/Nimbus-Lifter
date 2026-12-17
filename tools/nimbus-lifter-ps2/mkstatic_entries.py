#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# Static VU1 programs, one per real start address (vu1native.py compiles each line of static_programs.txt as ONE program, the union of
# its starts, so a line must hold a single start or the program only matches when all of the union is in memory):
# for every ELF chain (elfmpg.py) snapshot VU1 micro memory after each block upload, and add that image at the block's own address and
# at every start address seen in a capture that falls inside the block. Reaches that run into words the chain never loaded are dropped.
# usage: mkstatic_entries.py CHAINS.pkl DUMP_DIR CAPTURE_DIR...   (appends to DUMP_DIR/static_programs.txt, writes the images it needs)
#        mkstatic_entries.py --provenance CHAINS.pkl DUMP_DIR CAPTURE_DIR...   (2.2, opt-in, writes nothing: run it BEFORE adding programs; says for every
#        captured program (programs.txt + .imem of each CAPTURE_DIR) whether all its reachable pairs are code of the ELF chains: ELF / partial / none)
import hashlib, os, pickle, sys
here = os.path.dirname(os.path.abspath(__file__)); sys.path[0:0] = [here, os.path.join(here, '..', '..', 'tools', 'nimbus-lifter-ps2')]; sys.setrecursionlimit(20000)   # works from MASTER-TOOL-MIRROR/tools/ps2recomp or from PS2 REVERSE ENGINEERING/tools
import vu1native as V

provenance = '--provenance' in sys.argv[1:]   # 2.2 opt-in report; without the flag nothing below changes
if provenance: sys.argv.remove('--provenance')
chains = pickle.load(open(sys.argv[1], 'rb')); dump = sys.argv[2]; caps = sys.argv[3:]
if provenance:
    import collections
    elf = collections.defaultdict(set)   # VU1 address -> the 8-byte pairs the ELF's chains load there
    for c in chains:
        for off, ad, n, s, b in c:
            for q in range(n): elf[(ad + q) & 0x7FF].add(b[8 * q:8 * q + 8])
    tot, bad = collections.Counter(), 0
    for d in caps:
        p = os.path.join(d, 'programs.txt'); per = collections.Counter()
        for l in open(p) if os.path.isfile(p) else []:
            f = l.split()
            if len(f) != 2: continue
            key, st = f[0], int(f[1], 16); img = open(os.path.join(d, key + '.imem'), 'rb').read()
            pr = V.reachable(img, st); hit = sum(1 for pc in pr if img[8 * pc:8 * pc + 8] in elf[pc])
            cls = 'ELF' if hit == len(pr) else ('none' if hit == 0 else 'partial'); per[cls] += 1; tot[cls] += 1
            if cls != 'ELF': bad += 1; print('%s %s start %03x pairs %d in-ELF %d  %s' % (os.path.basename(os.path.normpath(d)), key, st, len(pr), hit, cls))
        print('%s: %s' % (d, dict(per) if per else 'no programs.txt / no programs'))
    print('captured programs by provenance: %s of %d (%s)' % (dict(tot), sum(tot.values()), 'all code of the ELF chains' if tot and not bad else 'NOT all from the ELF: some code is not in the chains, static entries cover only the ELF part'))
    sys.exit(1 if bad else 0)
seen_starts = set()
for d in caps + [dump]:
    p = os.path.join(d, 'programs.txt')
    for l in open(p) if os.path.isfile(p) else []:
        f = l.split()
        if len(f) == 2: seen_starts.add(int(f[1], 16))
for extra in (os.path.join(dump, 'extra_starts.txt'),):
    if os.path.isfile(extra): seen_starts |= {int(t, 16) for t in open(extra).read().split()}

static = os.path.join(dump, 'static_programs.txt')
have = set(l.strip() for l in open(static)) if os.path.isfile(static) else set()
lines, images, dropped = [], set(), 0
for c in chains:
    img = bytearray(16384); loaded = bytearray(2048)
    for off, ad, n, s, b in c:
        img[8 * ad:8 * ad + 8 * n] = b
        for q in range(n): loaded[(ad + q) & 2047] = 1
        snapshot = bytes(img); key = hashlib.sha256(snapshot).hexdigest()[:16]
        for e in sorted({ad} | {x for x in seen_starts if ad <= x < ad + n}):
            reach = V.reachable(snapshot, e)
            if not all(loaded[pc & 2047] for pc in reach): dropped += 1; continue
            line = '%s %03x' % (key, e)
            if line in have: continue
            have.add(line); lines.append(line)
            if key not in images:
                images.add(key)
                path = os.path.join(dump, key + '.imem')
                if not os.path.isfile(path): open(path, 'wb').write(snapshot)
with open(static, 'a') as f:
    for l in lines: f.write(l + '\n')
print('start addresses seen %d, new static programs %d (images %d), dropped for leaving loaded code %d' % (len(seen_starts), len(lines), len(images), dropped))

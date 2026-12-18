#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Check an upscaled texture pack against the original textures before using it.

  texpack_check.py PACK ORIGINALS... [--fix-report OUT.csv]

PACK: a tiered pack (subfolders 2x/, 3x/, 4x/ ...) or a flat folder. ORIGINALS: folders of the original PNGs (e.g.
~/sagas-textures/static ~/sagas-textures/pack/png), searched recursively. Per tier it reports: textures matched by
name, names the game will never look up (not among the originals), originals missing from the tier, files whose size
is not exactly tier x the original (a flat pack accepts any whole multiple), and alpha problems (an opaque original
that gained transparency, or a transparent one that became fully opaque). Exit status 1 if anything is wrong.
"""
import os
import sys
from collections import defaultdict

from PIL import Image


def pngs(root):
    out = {}
    for d, _, fs in os.walk(root):
        for f in fs:
            if f.lower().endswith(('.png', '.dds')) and f.startswith('tex1_'):
                out.setdefault(os.path.splitext(f)[0], os.path.join(d, f))
    return out


def alpha_kind(path):
    im = Image.open(path)
    if im.mode not in ('RGBA', 'LA', 'PA') and 'transparency' not in im.info:
        return 'opaque'
    lo, _ = im.convert('RGBA').getchannel('A').getextrema()
    return 'opaque' if lo == 255 else 'transparent'


def main():
    argv = sys.argv[1:]
    if '--fix-report' in argv: i = argv.index('--fix-report'); argv = argv[:i] + argv[i + 2:]
    a = [x for x in argv if not x.startswith('--')]
    if len(a) < 2:
        print(__doc__); return 2
    pack, origs = a[0], a[1:]
    orig = {}
    for o in origs:
        for k, v in pngs(o).items(): orig.setdefault(k, v)
    tiers = sorted(int(d[:-1]) for d in os.listdir(pack) if d[:-1].isdigit() and d.endswith('x') and os.path.isdir(os.path.join(pack, d)))
    sets = [(t, os.path.join(pack, '%dx' % t)) for t in tiers] or [(0, pack)]
    print('originals: %d textures from %s' % (len(orig), ', '.join(origs)))
    bad = 0
    report = []
    for tier, d in sets:
        files = pngs(d)
        stats = defaultdict(int)
        for name, path in sorted(files.items()):
            if name not in orig:
                stats['unknown name'] += 1; report.append((tier, name, 'unknown name')); continue
            ow, oh = Image.open(orig[name]).size
            w, h = Image.open(path).size
            ok = (w == ow * tier and h == oh * tier) if tier else (w % ow == 0 and h % oh == 0 and w // ow == h // oh)
            if not ok:
                stats['wrong size'] += 1; report.append((tier, name, 'size %dx%d, original %dx%d' % (w, h, ow, oh))); continue
            if path.lower().endswith('.png'):
                ka, kb = alpha_kind(orig[name]), alpha_kind(path)
                if ka != kb:
                    stats['alpha changed'] += 1; report.append((tier, name, 'alpha %s -> %s' % (ka, kb))); continue
            stats['ok'] += 1
        missing = len(set(orig) - set(files))
        label = '%dx' % tier if tier else 'flat'
        print('%-5s %5d files: %d ok, %d unknown name, %d wrong size, %d alpha changed; %d originals not in this tier' % (
            label, len(files), stats['ok'], stats['unknown name'], stats['wrong size'], stats['alpha changed'], missing))
        bad += stats['unknown name'] + stats['wrong size'] + stats['alpha changed']
    if '--fix-report' in sys.argv:
        out = sys.argv[sys.argv.index('--fix-report') + 1]
        with open(out, 'w') as f:
            f.write('tier,name,problem\n')
            for r in report: f.write('%s,%s,%s\n' % r)
        print('problems listed in', out)
    else:
        for r in report[:15]: print('  %sx %s: %s' % r)
        if len(report) > 15: print('  ... %d more (use --fix-report FILE)' % (len(report) - 15))
    print('PACK OK' if not bad else 'PACK HAS %d PROBLEMS' % bad)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())

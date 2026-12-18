#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Pin render sets (Marrow/OPUSB): per set index.tsv sha256, PNGs on disk, index rows, PNGs on disk the index does not name (extra)
and named but absent (missing), drawn_tiles.txt sha256, LAYOUT.tsv sha256 and rows.

  pin_sets.py OUT.tsv SET...
"""
import hashlib, os, sys
# pin_sets.py OUT.tsv SET...: per set index.tsv sha256, PNGs on disk, PNGs the index names, extra / missing
with open(sys.argv[1], 'w') as fo:
    fo.write('# set\tindex_sha256\tpngs\tindex_rows\textra\tmissing\tdrawn_tiles_sha256\tlayout_sha256\tlayout_rows\n')
    for d in sys.argv[2:]:
        on = {os.path.relpath(os.path.join(r, f), d) for r, _, fs in os.walk(d) for f in fs if f.endswith('.png')}
        rows = [l.rstrip('\n').split('\t') for l in open(os.path.join(d, 'index.tsv')) if not l.startswith('#')]
        named = {r[-1] for r in rows}
        h = hashlib.sha256(open(os.path.join(d, 'index.tsv'), 'rb').read()).hexdigest()
        t = hashlib.sha256(open(os.path.join(d, 'drawn_tiles.txt'), 'rb').read()).hexdigest()
        lay = hashlib.sha256(); nl = 0
        for r_, _, fs in sorted(os.walk(d)):
            if 'LAYOUT.tsv' in fs:
                b_ = open(os.path.join(r_, 'LAYOUT.tsv'), 'rb').read(); lay.update(b_); nl += b_.count(b'\n') - 1
        fo.write('%s\t%s\t%d\t%d\t%d\t%d\t%s\t%s\t%d\n' % (d, h, len(on), len(rows), len(on - named), len(named - on), t, lay.hexdigest(), nl))
        print(d, h[:16], len(on), 'pngs', len(rows), 'rows', 'extra', len(on - named), 'missing', len(named - on))

#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# new_port.sh GAMEID DISC.iso  - Phase 0 intake for a new GameCube port.
# Creates ~/ports/GAMEID/ with: GAME_PROFILE.md (from the template, partly filled), disc/DOL hashes, the FST file
# listing with a per-extension summary, main.dol extracted, and SDK strings from the DOL. Read-only on the disc.
set -euo pipefail
ID=$1; ISO=$2; K=$(cd "$(dirname "$0")/.." && pwd); D=${PORT_DIR:-$HOME/gc-native/games/$ID}
mkdir -p "$D/orig"
python3 -I - "$ISO" "$D" <<'EOF'
import struct, sys, os, collections, hashlib
iso, d = sys.argv[1], sys.argv[2]
f = open(iso, 'rb')
hdr = f.read(0x440)
game_id = hdr[0:6].decode('ascii', 'replace'); title = hdr[0x20:0x20 + 0x3E0].split(b'\0')[0].decode('latin1')
dol_off = struct.unpack('>I', hdr[0x420:0x424])[0]
fst_off, fst_size = struct.unpack('>II', hdr[0x424:0x42C])
# main.dol: size from its section table (7 text + 11 data offsets/sizes)
f.seek(dol_off); dh = f.read(0x100)
offs = struct.unpack('>18I', dh[0:72]); sizes = struct.unpack('>18I', dh[0x90:0xD8])
dol_size = max(o + s for o, s in zip(offs, sizes) if s)
f.seek(dol_off); dol = f.read(dol_size); open(os.path.join(d, 'orig', 'main.dol'), 'wb').write(dol)
f.seek(fst_off); fst = f.read(fst_size); n = struct.unpack('>I', fst[8:12])[0]; strtab = fst[n * 12:]
# walk the FST with directory paths
paths = []; stack = [(n, '')]
i = 1
def name(no): return strtab[no:strtab.index(b'\0', no)].decode('latin1')
ends = {}
cur = ''
dirs = [(n, '')]
for i in range(1, n):
    while dirs and i >= dirs[-1][0]: dirs.pop()
    e = fst[i * 12:i * 12 + 12]; isdir = e[0]; no = int.from_bytes(e[1:4], 'big'); a, b = struct.unpack('>II', e[4:12])
    p = (dirs[-1][1] if dirs else '') + '/' + name(no)
    if isdir: dirs.append((b, p))
    else: paths.append((p, a, b))
with open(os.path.join(d, 'FILES.tsv'), 'w') as o:
    o.write('path\toffset\tsize\n'); [o.write('%s\t%d\t%d\n' % x) for x in paths]
ext = collections.Counter(); size = collections.Counter()
for p, a, b in paths:
    e = p.rsplit('.', 1)[-1].lower() if '.' in p.rsplit('/', 1)[-1] else '(none)'; ext[e] += 1; size[e] += b
with open(os.path.join(d, 'FILETYPES.txt'), 'w') as o:
    for e, c in ext.most_common(): o.write('%-10s %6d files %10.1f MB\n' % (e, c, size[e] / 1e6))
import re as _re
sdk = sorted({m.group(0) for m in _re.finditer(rb'<< (?:Dolphin|RVL)[ _]SDK[^\x00>]{0,100}>>', dol)}, key=len)[:16]
mw = {}
for nm, pat in [('CRI ADX', rb'ADXGCSDK[^\x00]{0,40}|CRI ADX[^\x00]{0,40}'), ('CRI Sofdec', rb'[Ss]ofdec[^\x00]{0,40}|SFD[ _]?[Vv]er[^\x00]{0,30}'),
                ('Bink', rb'Bink[^\x00]{0,30}'), ('THP', rb'THP[A-Za-z]{0,20}'), ('MusyX', rb'MusyX[^\x00]{0,30}|musyx[^\x00]{0,30}'),
                ('RenderWare', rb'RenderWare[^\x00]{0,30}|RwEngine[^\x00]{0,20}'), ('Criterion', rb'Criterion[^\x00]{0,30}'),
                ('JSystem', rb'JSystem[^\x00]{0,30}|JKernel[^\x00]{0,20}'), ('DSP AX', rb'<< Dolphin SDK - AX[^>]*>>'), ('DSP ucode (non-AX hints)', rb'DSPCARD|CARDUcode|JAudio[^\x00]{0,20}')]:
    m = _re.search(pat, dol)
    if m: mw[nm] = m.group(0).decode('latin1', 'replace').strip()
with open(os.path.join(d, 'INTAKE.txt'), 'w') as o:
    o.write('game_id %s\ntitle %s\nfiles %d\ndol_size %d\ndol_sha256 %s\n' % (game_id, title, len(paths), dol_size, hashlib.sha256(dol).hexdigest()))
    o.write('sdk_strings:\n' + ''.join('  ' + s.decode('latin1', 'replace') + '\n' for s in sdk))
    o.write('middleware:\n' + ''.join('  %s: %s\n' % kv for kv in sorted(mw.items())))
    # engine/middleware hints from file types (what the host/renderer must support for this game)
    hints = {'MusyX audio (own DSP ucode: NOT covered by the host AX HLE)': {'pool', 'proj', 'samp', 'sdir', 'song'},
             'CRI ADX streamed audio': {'adx', 'afs'}, 'CRI Sofdec movies (decoded by the game, drawn as textures)': {'sfd'},
             'Bink movies': {'bik', 'bk2'}, 'THP movies': {'thp'}, 'DSP-ADPCM sounds': {'dsp', 'adp'},
             'HAL sound (HPS)': {'hps'}, 'JAudio / JSystem': {'aaf', 'baa', 'bms', 'bst', 'arc', 'szs'},
             'RenderWare assets': {'rws', 'dff', 'txd', 'rwtex'}, 'Nintendo TPL/BTI textures': {'tpl', 'bti'},
             'U8/RARC archives': {'arc', 'u8', 'szs'}}
    have = set(ext)
    o.write('engine_hints:\n')
    for h, exts in hints.items():
        hit = sorted(exts & have)
        if hit: o.write('  %s  [%s]\n' % (h, ', '.join('.%s x%d' % (e, ext[e]) for e in hit)))
    if not any(x in s_ for s_ in (s.decode('latin1') for s in sdk) for x in ('- AX\t', '- AX ')): o.write('  NOTE: no AX library in the DOL: check the DSP ucode before phase 2\n')
print(open(os.path.join(d, 'INTAKE.txt')).read()); print(open(os.path.join(d, 'FILETYPES.txt')).read())
EOF
grep -q '^disc_sha256' "$D/INTAKE.txt" || echo "disc_sha256 $(sha256sum "$ISO" | cut -d' ' -f1)" >> "$D/INTAKE.txt"
[ -f "$D/GAME_PROFILE.md" ] || sed "s/<GAMEID>/$ID/g" "$K/GAME_PROFILE.template.md" > "$D/GAME_PROFILE.md"
echo "port dir: $D  (profile: $D/GAME_PROFILE.md)"

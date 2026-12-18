#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01 single-pak multiboot clients: graphics their code loads (Marrow/OPUSB, count audit Vellum #556).

  mbgfx.py KATAM_ROOT OUT.tsv

For each decomp'd client (multi_boot/unk_8D94B9C, unk_8E1FE28, unk_8E8490C; images at ROM 08D94B9C, 08E1FE28, 08E8490C, mapped at
0x02000000), every 'bl CpuSet|CpuFastSet|LZ77UnCompVram|RLUnCompVram' is read with the last 'ldr r0/r1/r2 ... @ =X' before it in the same
function: r0 a client data label (gUnk_0200xxxx) = ROM source, r1 a VRAM/palette/OAM address = destination, r2 the CpuSet control word
(count in bits 0-20, bit 26 = 32-bit units, bit 24 = fill: a fill is not a copy of graphics). Data labels and sizes come from
the client's data/data.s (label @ address, .incbin size). Prints one line per graphic: client, label, ROM address, bytes, class, call.
"""
import os, re, sys

root, out = sys.argv[1], sys.argv[2]
CLIENTS = {'unk_8D94B9C': 0x08D94B9C, 'unk_8E1FE28': 0x08E1FE28, 'unk_8E8490C': 0x08E8490C}
rows = []
for name, rom in CLIENTS.items():
    d = os.path.join(root, 'multi_boot', name)
    labels = {}; sizes = {}
    text = open(os.path.join(d, 'data', 'data.s')).read()
    for m in re.finditer(r'^(\w+)::\s*@\s*(?:0x)?([0-9A-Fa-f]{8})\s*\n\s*\.incbin\s+"[^"]+",\s*0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)', text, re.M):
        labels[m.group(1)] = int(m.group(2), 16); sizes[m.group(1)] = int(m.group(4), 16)
    for m in re.finditer(r'^(\w+)::\s*@\s*(?:0x)?([0-9A-Fa-f]{8})', text, re.M):
        labels.setdefault(m.group(1), int(m.group(2), 16))
    for fn in sorted(os.listdir(os.path.join(d, 'asm'))):
        if not fn.startswith('code') or not fn.endswith('.s'):
            continue
        lines = open(os.path.join(d, 'asm', fn)).read().split('\n')
        for i, l in enumerate(lines):
            m = re.search(r'\bbl (CpuSet|CpuFastSet|LZ77UnCompVram|RLUnCompVram|LZ77UnCompWram|RLUnCompWram)\b', l)
            if not m:
                continue
            regs = {}
            for back in range(i - 1, max(0, i - 16), -1):
                lb = lines[back]
                if re.match(r'\s*(thumb_func_start|arm_func_start|\w+:$)', lb) and 'thumb_func_start' in lb:
                    break
                mm = re.search(r'\bldr (r[0-2]), [^@]*@ =(\S+)', lb)
                if mm and mm.group(1) not in regs:
                    regs[mm.group(1)] = mm.group(2)
                mm = re.search(r'\b(?:movs|adds) (r[0-2]), ', lb)
                if mm and mm.group(1) not in regs:
                    regs[mm.group(1)] = '?'
            src, dst, ctl = regs.get('r0'), regs.get('r1'), regs.get('r2')
            if not src or src not in labels:
                continue
            dv = int(dst, 16) if dst and re.fullmatch(r'0x[0-9A-Fa-f]+', dst) else None
            if dv is None or not (0x05000000 <= dv < 0x08000000):
                continue
            # every client BGCNT selects screen base 28-31 (0x1C01/0x1C02/0x1C06/0x1D01/0x1D02/0x1D06/0x1E01/0x1E0D/0x1F03, e.g.
            # unk_8E1FE28 code.s:2238, 6912-6914, 9356-9358, 10571, 11205): a copy to 0x0600E000-0x0600FFFF is a tilemap (gba #854)
            cls = 'palette' if dv < 0x06000000 else ('oam' if dv >= 0x07000000 else ('map' if dv >= 0x0600E000 else 'tiles'))
            call = m.group(1)
            if call.startswith(('CpuSet', 'CpuFastSet')):
                cv = int(ctl, 16) if ctl and re.fullmatch(r'0x[0-9A-Fa-f]+', ctl) else None
                if cv is None:
                    nbytes = sizes.get(src)
                elif cv & (1 << 24):
                    continue                     # a fill, not a copy
                else:
                    nbytes = (cv & 0x1fffff) * (4 if (cv & (1 << 26) or call == 'CpuFastSet') else 2)
                kind = 'raw'
            else:
                nbytes = sizes.get(src); kind = call[:4].lower()
            off = labels[src] - 0x02000000
            rows.append((name, src, rom + off, nbytes, cls, kind, '%s:%d %s' % (fn, i + 1, call)))
# tilesets a client loads through its screen structs (LZ77UnCompVram of struct +0 / +8; survey ~/.cache/b8ke-move/mb_client_gfx.tsv):
# the comm-error screen (sub_02001160 -> sub_02001378) and the message bar (gUnk_0200C6A4-style struct, LZ77 to 0x0600C000); the two
# images without a decompilation (08D71FC8, 08E57898) are the JP twins of unk_8D94B9C / unk_8E8490C, same structs at a small offset.
# All 231 of their distinct tiles are byte copies of main-ROM tiles (link-error / message entries of gUnk_082D7850).
STRUCT_TILES = [('unk_8D94B9C', 'gUnk_0200BB24', 0x08DA06C0, 724, 'comm-error struct 0200C2B0 +0'), ('unk_8D94B9C', 'gUnk_0200C4D4', 0x08DA1070, 342,
                 'message bar struct gUnk_0200C6A4 +8'), ('unk_8E1FE28', 'gUnk_0200CBB0', 0x08E2C9D8, 724, 'comm-error struct 0200D33C +0'),
                ('unk_8E1FE28', 'gUnk_0200D560', 0x08E2D388, 342, 'message bar struct gUnk_0200D730 +8 (code.s:2527-2532)'),
                ('unk_8E8490C', 'gUnk_0200D318', 0x08E91C24, 724, 'comm-error struct 0200DAA4 +0'), ('unk_8E8490C', 'gUnk_0200DCC8', 0x08E925D4, 342,
                 'message bar struct gUnk_0200DE98 +8'), ('img_08D71FC8', 'ram 0200BB08', 0x08D7DAD0, 757, 'JP comm-error struct 0200C2B8 +0'),
                ('img_08D71FC8', 'ram 0200C4DC', 0x08D7E4A4, 329, 'message bar struct 0200C6A0 +8'), ('img_08E57898', 'ram 0200D2F4', 0x08E64B8C, 757,
                 'JP comm-error struct 0200DAA4 +0'), ('img_08E57898', 'ram 0200DCC8', 0x08E65560, 329, 'message bar struct 0200DE8C +8')]
for name, src, a, packed, why in STRUCT_TILES:
    rows.append((name, src, a, packed, 'tiles', 'lz77', why + ' LZ77UnCompVram'))
seen = {}
for r in rows:
    k = r[2]
    if k not in seen or (r[3] or 0) > (seen[k][3] or 0):
        seen[k] = r
with open(out, 'w') as f:
    f.write('# rom\tbytes\tclass\tclient\tlabel\tkind\tcall\n')
    for k in sorted(seen):
        name, src, a, nb, cls, kind, call = seen[k]
        f.write('%08x\t%s\tmultiboot-gfx-%s\t%s\t%s\t%s\t%s\n' % (a, nb if nb else 0, cls, name, src, kind, call))
import collections
c = collections.Counter((r[0], r[4], r[5]) for r in seen.values()); b = collections.Counter()
for r in seen.values():
    b[(r[0], r[4], r[5])] += r[3] or 0
for k in sorted(c):
    print(k, c[k], 'objects', b[k], 'bytes')

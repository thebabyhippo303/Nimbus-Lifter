#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""extable_check.py CORE.so [--sample N]: is the core's cg_extable (the fastmem fault-redirect table) still correct?

cg_extable is a section of self-relative int32 pairs (access instruction, slow-path label) written by the fastmem asm goto
accesses (nimbus_cpu.h). The host resumes a faulting plain-mov access (cores without movbe) through it, so the table must
point at the real access instructions and at code inside the same function. A binary rewriter that moves code and does not
patch the table (BOLT) breaks it silently: the replay gates never fault, so they never use it. This tool checks every entry
(or a random sample): the instruction at the entry address must be a mov / movzx / movb / movw with the 0x40000000 window
displacement, and the label must be an instruction boundary in an executable section. Prints a summary; exit 1 if any entry
is bad (and lists the first few). The disassembly is objdump -d over the whole file (one pass, ~30 s for an 80 MB core)."""
import re, struct, subprocess, sys, random

def sections(path):
    out = subprocess.run(['readelf', '-W', '-S', path], capture_output=True, text=True, check=True).stdout
    S = {}
    for l in out.splitlines():
        m = re.match(r'\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+\S+\s+(\S*)', l)
        if m:
            S[m.group(1)] = (int(m.group(2), 16), int(m.group(3), 16), int(m.group(4), 16), m.group(5))
    return S

def main():
    a = sys.argv[1:]; path = a[0]; sample = int(a[a.index('--sample') + 1]) if '--sample' in a else 0
    S = sections(path)
    if 'cg_extable' not in S:
        print(f'{path}: no cg_extable section'); return 1
    va, off, size, _ = S['cg_extable']
    data = open(path, 'rb').read()[off:off + size]
    n = size // 8
    ent = []
    for i in range(n):
        d0, d1 = struct.unpack_from('<ii', data, 8 * i)
        ent.append((va + 8 * i + d0, va + 8 * i + 4 + d1))
    if sample and sample < n:
        random.seed(1); ent = random.sample(ent, sample)
    # live code only: BOLT keeps the original text as .bolt.org.text (never executed), where a stale entry would still find its old instruction
    live = [(v, v + s) for n_, (v, o_, s, f) in S.items() if 'X' in f and not n_.startswith('.bolt.org')]
    in_live = lambda x: any(lo <= x < hi for lo, hi in live)
    outside = [e for e in ent if not (in_live(e[0]) and in_live(e[1]))]
    want_i = {e[0] for e in ent}; want_l = {e[1] for e in ent}
    ins = {}; lab = set(); allins = 0
    p = subprocess.Popen(['objdump', '-d', '--no-show-raw-insn', '-w', path], stdout=subprocess.PIPE, text=True, bufsize=1 << 20)
    for l in p.stdout:
        m = re.match(r'\s*([0-9a-f]+):\t(.*)', l)
        if not m: continue
        ad = int(m.group(1), 16)
        if ad in want_i: ins[ad] = m.group(2).strip()
        if ad in want_l: lab.add(ad)
    p.wait()
    ok = re.compile(r'^(mov[bwlq]?|movzb[lw]|movzw[lq]|movbe[wlq]?)\s.*0x40000000\(')
    bad_i = [(x, ins.get(x)) for x, _ in ent if x not in ins or not ok.match(ins[x]) or not in_live(x)]
    bad_l = [y for _, y in ent if y not in lab or not in_live(y)]
    kinds = {}
    for x, _ in ent:
        if x in ins: k = ins[x].split()[0]; kinds[k] = kinds.get(k, 0) + 1
    print(f'{path}: cg_extable {n} entries{" (sample %d)" % len(ent) if sample else ""}; access instructions wrong {len(bad_i)}, '
          f'labels not on a live instruction {len(bad_l)}; forms {dict(sorted(kinds.items(), key=lambda kv: -kv[1])[:6])}')
    for x, t in bad_i[:5]: print(f'  bad access {x:#x}: {t}')
    for y in bad_l[:5]: print(f'  bad label {y:#x}')
    return 1 if bad_i or bad_l else 0

sys.exit(main())

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""For each overlay ELF (offsets from OVERLAYS.tsv) count jal/j targets: self,
main-exe import stubs (by name), main-exe text, other. Writes derived text only.
usage: overlay_calls.py ISO SECTOR SIZE OVERLAYS.tsv MAIN_ELF IMPORTS.tsv OUT.md"""
import sys, os, mmap, array, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import elf_psp

def main(iso, sector, size, tsv, main_elf, imports, out):
    base = int(sector) * 2048
    fh = open(iso, 'rb')
    mm = mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ)
    stubs = {}
    for l in list(open(imports))[1:]:
        lib, nid, name, st, calls = l.rstrip('\n').split('\t')
        if st != 'VAR':
            stubs[int(st, 16)] = (lib, name)
    m = elf_psp.PspElf(open(main_elf, 'rb').read()).parse()
    (ta, to, tsz) = m.code_ranges()[0]
    mtext = (ta, ta + tsz)
    L = ['# Overlay call targets (jal/j)\n']
    tot = collections.Counter()
    for l in list(open(tsv))[1:]:
        o = int(l.split('\t')[0], 16)
        e = elf_psp.PspElf(mm[base + o: base + o + 4 * 1024 * 1024])
        c = collections.Counter(); libs = collections.Counter()
        for s in e.segments:
            if s.type != 1 or not s.flags & 1:
                continue
            w = array.array('I'); w.frombytes(bytes(e.raw[s.offset:s.offset + (s.filesz & ~3)]))
            for i, x in enumerate(w):
                if x >> 26 in (2, 3):
                    pc = s.vaddr + 4 * i
                    t = ((pc + 4) & 0xF0000000) | ((x & 0x3FFFFFF) << 2)
                    if s.vaddr <= t < s.vaddr + s.memsz: c['self'] += 1
                    elif t in stubs: c['stub'] += 1; libs[stubs[t]] += 1
                    elif mtext[0] <= t < mtext[1]: c['main_text'] += 1
                    else: c['other'] += 1
        L.append('- 0x%x: %s; stub calls: %s' % (o, dict(c), ', '.join('%s.%s x%d' % (k[0], k[1], v) for k, v in libs.most_common())))
        for k, v in libs.items(): tot[k] += v
    L.append('\nTotals via overlays: ' + ', '.join('%s.%s x%d' % (k[0], k[1], v) for k, v in tot.most_common()))
    open(out, 'w').write('\n'.join(L) + '\n')
    print('\n'.join(L))
main(*sys.argv[1:8])

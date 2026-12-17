#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Find ELF images inside a blob region of an ISO (mmap) and census each.
usage: overlays_report.py ISO EXTENT_SECTOR SIZE OUT.tsv PSPSDK UOFW [DETAIL.md]"""
import sys, os, mmap, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import elf_psp, nid


def main(iso, sector, size, out, pspsdk, uofw, detail=None):
    base = int(sector) * 2048
    size = int(size)
    f = open(iso, 'rb')
    mm = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    offs = []
    p = base
    end = base + size
    while True:
        p = mm.find(b'\x7fELF', p, end)
        if p < 0:
            break
        offs.append(p - base)
        p += 4
    table = nid.build_table(pspsdk, uofw)
    rows = ['offset\tsize_guess\ttype\tmachine\tentry\tphnum\tshnum\tprogram_headers\tmodule\timports\tlibs\twrap_note']
    md = []
    for o in offs:
        blob = mm[base + o: base + min(o + 16 * 1024 * 1024, size)]
        note = ''
        try:
            e = elf_psp.PspElf(blob)
            e.parse()
        except Exception as ex:
            rows.append('0x%x\t?\t?\t?\t?\t?\t?\t?\t?\t?\t?\tparse-fail: %s' % (o, ex))
            continue
        sz = e.file_size_guess()
        ph = ';'.join('t%#x off%#x va%#x pa%#x fs%#x ms%#x fl%d' % (s.type, s.offset, s.vaddr, s.paddr, s.filesz, s.memsz, s.flags) for s in e.segments)
        mod = e.modinfo.name if e.modinfo else ''
        nimp = sum(len(l.imports) for l in e.import_libs)
        libs = ','.join('%s:%d' % (l.name, len(l.imports)) for l in e.import_libs)
        rows.append('0x%x\t%d\t%#x\t%d\t%#x\t%d\t%d\t%s\t%s\t%d\t%s\t%s' % (
            o, sz, e.type, e.machine, e.entry, e.phnum, e.shnum, ph, mod, nimp, libs, note))
        md.append('## ELF at PACKFILE+0x%x (size guess %d)\n type %#x machine %d entry %#x, phnum %d, shnum %d, module `%s`' % (o, sz, e.type, e.machine, e.entry, e.phnum, e.shnum, mod))
        for l in e.import_libs:
            for im in l.imports:
                md.append('  - %s %#010x %s stub %#x' % (l.name, im.nid, table.get(im.nid, 'UNKNOWN'), im.stub_addr))
        md.append('')
    open(out, 'w').write('\n'.join(rows) + '\n')
    if detail:
        open(detail, 'w').write('\n'.join(md) + '\n')
    print(len(offs), 'ELF magics')


if __name__ == '__main__':
    main(*sys.argv[1:8])

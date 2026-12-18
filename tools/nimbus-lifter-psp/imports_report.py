#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Census of a PSP ELF: IMPORTS.tsv + IMPORT-SUMMARY.md.
usage: imports_report.py ELF OUTDIR PSPSDK_ROOT UOFW_ROOT"""
import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import elf_psp, nid


def main(elf, out, pspsdk, uofw):
    data = open(elf, 'rb').read()
    e = elf_psp.PspElf(data).parse()
    table = nid.build_table(pspsdk, uofw, data)
    e.count_call_sites()
    mi = e.modinfo
    rows = []
    for im in e.all_imports():
        name = table.get(im.nid, 'UNKNOWN')
        im.name = name
        rows.append(im)
    with open(os.path.join(out, 'IMPORTS.tsv'), 'w') as f:
        f.write('library\tnid\tresolved_name\tstub_addr\tcall_site_count\n')
        for im in rows:
            f.write('%s\t0x%08x\t%s\t%s\t%d\n' % (
                im.lib, im.nid, im.name,
                '0x%08x' % im.stub_addr if im.stub_addr else 'VAR', im.calls))
    bylib = collections.OrderedDict()
    for im in rows:
        bylib.setdefault(im.lib, []).append(im)
    L = []
    L.append('# Import summary\n')
    L.append('Libraries: %d. Imports: %d (functions %d, variables %d). Resolved %d, unknown %d.\n' % (
        len(bylib), len(rows), sum(1 for i in rows if not i.is_var), sum(1 for i in rows if i.is_var),
        sum(1 for i in rows if i.name != 'UNKNOWN'), sum(1 for i in rows if i.name == 'UNKNOWN')))
    L.append('## Module info\n')
    if mi:
        L.append('name `%s`, attr 0x%04x, version 0x%04x, gp 0x%08x, modinfo at 0x%08x, ent %#x-%#x, stub %#x-%#x\n' % (
            mi.name, mi.attr, mi.version, mi.gp, mi.addr, mi.ent_top, mi.ent_end, mi.stub_top, mi.stub_end))
    L.append('entry 0x%08x\n' % e.entry)
    L.append('## Libraries (resolved/unknown/total, call sites)\n')
    L.append('| library | ver | attr | funcs | vars | resolved | unknown | call sites |\n|---|---|---|---|---|---|---|---|')
    libs = {l.name: l for l in e.import_libs}
    for n, ims in bylib.items():
        l = libs[n]
        r = sum(1 for i in ims if i.name != 'UNKNOWN')
        L.append('| %s | %d | 0x%04x | %d | %d | %d | %d | %d |' % (
            n, l.version, l.attr, l.nfuncs, l.nvars, r, len(ims) - r, sum(i.calls for i in ims)))
    L.append('\n## Exports\n')
    for x in e.export_libs:
        L.append('- lib `%s` ver %d attr 0x%04x: %d funcs, %d vars' % (x.name, x.version, x.attr, x.nfuncs, x.nvars))
        for n, a in x.funcs + x.vars:
            L.append('  - 0x%08x -> 0x%08x %s' % (n, a, table.get(n, 'UNKNOWN')))
    L.append('\n## Unknown NIDs by call_site_count\n')
    L.append('| library | nid | stub | calls |\n|---|---|---|---|')
    for im in sorted((i for i in rows if i.name == 'UNKNOWN'), key=lambda i: -i.calls):
        L.append('| %s | 0x%08x | 0x%08x | %d |' % (im.lib, im.nid, im.stub_addr, im.calls))
    open(os.path.join(out, 'IMPORT-SUMMARY.md'), 'w').write('\n'.join(L) + '\n')
    print('\n'.join(L[:6]))


if __name__ == '__main__':
    main(*sys.argv[1:5])

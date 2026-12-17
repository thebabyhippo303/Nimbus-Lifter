#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""irxsplit (Nimbus 2.2, lane TOOLS; taught by Naruto Ultimate Ninja 5, SLES-55605): split a packed IOP module container into IRX files.

Why: some PS2 games ship their IOP modules not as loose .IRX files but packed back to back in one file (UN5: MODULES/MODULES.BIN,
315,392 bytes, nine modules) and load them with sceSifLoadModuleBuffer. The runtime (ps2_iop.c LOADFILE 6) and irxlink.py need each
module on its own, named as the IOP names it (the .iopmod name, not a file name: a packed module has none), and cut to its real size.

What it does: finds every IOP ELF in the container (magic 7F 'ELF', e_type 0xFF80, MIPS), computes the module's ELF EXTENT
= max(ELF header, program header table, section header table, end of every section that is not NOBITS), reads the module name and
version from its .iopmod section (section type 0x70000080: u32 moduleinfo, entry, gp, text, data, bss, u16 version, char name[]),
and writes <index>-<name>.irx cut to that extent. The extent equals the file size of every loose IRX on the shipped discs (proof
below), so a split module is what the loose file would have been.

Usage (plain Python 3, stdlib only; run with -I):
  python3 -I irxsplit.py MODULES.BIN --out DIR           list the modules and write them to DIR
  python3 -I irxsplit.py MODULES.BIN                      list only (offset, extent, name, version, sha256 prefix)
  python3 -I irxsplit.py MODULES.BIN --match DIR [DIR..]  also say which loose *.IRX under DIR (recursive) each module equals byte for byte
  python3 -I irxsplit.py --extent FILE.IRX [FILE.IRX..]   for loose IRX files: computed extent vs file size (the proof that extent == size)
  --align N   scan step for module starts (default 4)

Things to know:
  - It never writes into the container's folder unless you say --out there. Output is game data: keep it outside ~/nimbus.
  - Modules are found by scanning, so the container needs no table. After a module the scan resumes at the end of its extent, so an
    ELF image embedded inside another module is not reported.
  - A loose IRX whose extent is smaller than its file size has trailing bytes (padding); --extent prints both numbers and flags it.
  - Program-header segment ends are reported (column seg) but do not set the extent: the brief's rule is headers + section table +
    every non-NOBITS section.
Status: written 2026-11-14 from ORCH's scratch split.py / iop.sh. Proven on UN5 and BT3 / Infinite World / Super DBZ loose IRX (see
irxsplit.md and TTT/UN5_2_2/TOOLS-LOG.md for the runs).
"""
import argparse
import hashlib
import os
import struct
import sys

SHT_NOBITS = 8
SHT_IOPMOD = 0x70000080
ET_IRX = 0xFF80
EM_MIPS = 8


def elf_info(m, o=0):
    """Return None if m[o:] is not a plausible IRX, else a dict (extent, name, version, entry fields)."""
    if len(m) < o + 0x34 or m[o:o + 4] != b'\x7fELF' or m[o + 4] != 1 or m[o + 5] != 1:
        return None
    etype, emach = struct.unpack_from('<HH', m, o + 16)
    if etype != ET_IRX or emach != EM_MIPS:
        return None
    phoff, shoff = struct.unpack_from('<II', m, o + 0x1C)
    ehs, phes, phn, shes, shn, shx = struct.unpack_from('<HHHHHH', m, o + 0x28)
    if ehs != 0x34 or shes != 40 or shn == 0 or shn > 64 or (phn and phes != 32) or shoff + shes * shn > len(m) - o:
        return None
    ext = max(ehs, shoff + shes * shn)
    if phn:
        ext = max(ext, phoff + phes * phn)
    seg = 0
    for k in range(phn):
        p = struct.unpack_from('<8I', m, o + phoff + phes * k)
        seg = max(seg, p[1] + p[4])
    name, ver, iopmod = None, 0, None
    for k in range(shn):
        sh = struct.unpack_from('<10I', m, o + shoff + shes * k)
        stype, soff, ssz = sh[1], sh[4], sh[5]
        if stype != SHT_NOBITS:
            ext = max(ext, soff + ssz)
        if stype == SHT_IOPMOD and iopmod is None:
            iopmod = (soff, ssz)
    if ext > len(m) - o:
        return None
    if iopmod is not None:
        off = o + iopmod[0]
        ver, = struct.unpack_from('<H', m, off + 24)
        name = m[off + 26:off + 26 + 40].split(b'\0')[0].decode('latin-1')
    return {'extent': ext, 'seg': seg, 'name': name, 'ver': ver, 'iopmod': iopmod is not None}


def scan(b, align=4):
    out, o = [], 0
    while o + 0x34 <= len(b):
        info = elf_info(b, o) if b[o:o + 4] == b'\x7fELF' else None
        if info:
            info['off'] = o
            out.append(info)
            o += (info['extent'] + align - 1) & ~(align - 1)
        else:
            o += align
    return out


def safe(name, k, used):
    s = ''.join(c if (c.isalnum() or c in '-_.') else '_' for c in (name or 'unnamed'))
    fn = '%02d-%s.irx' % (k, s)
    while fn in used:
        fn = '%02d-%s-x.irx' % (k, s)
    used.add(fn)
    return fn


def sha(b):
    return hashlib.sha256(b).hexdigest()


def main():
    ap = argparse.ArgumentParser(description='split a packed IRX container by .iopmod name, cut to the ELF extent')
    ap.add_argument('container', nargs='?')
    ap.add_argument('--out')
    ap.add_argument('--match', nargs='+', metavar='DIR', help='folders searched (recursive) for loose *.IRX files to compare with')
    ap.add_argument('--extent', nargs='+', metavar='IRX', help='loose IRX files: print computed extent vs file size')
    ap.add_argument('--align', type=int, default=4)
    a = ap.parse_args()
    if a.extent:
        bad = 0
        for f in a.extent:
            d = open(f, 'rb').read()
            i = elf_info(d, 0)
            if not i:
                print('%-60s not an IRX' % f)
                bad += 1
                continue
            ok = i['extent'] == len(d)
            bad += not ok
            print('%-60s size %7d extent %7d seg %7d  %-26s %s' % (f, len(d), i['extent'], i['seg'], i['name'], 'EQUAL' if ok else 'DIFFERENT (%+d)' % (len(d) - i['extent'])))
        print('%d file(s), %d not equal' % (len(a.extent), bad))
        return 1 if bad else 0
    if not a.container:
        ap.error('container file required (or --extent)')
    b = open(a.container, 'rb').read()
    mods = scan(b, a.align)
    loose = {}
    for d in a.match or ():
        for root, _, files in os.walk(d):
            for f in files:
                if f.upper().endswith('.IRX'):
                    p = os.path.join(root, f)
                    loose.setdefault(sha(open(p, 'rb').read()), []).append(p)
    if a.out:
        os.makedirs(a.out, exist_ok=True)
    print('%s: %d bytes, %d module(s)' % (a.container, len(b), len(mods)))
    print('%8s %8s %8s %8s  %-26s %-6s %s' % ('offset', 'extent', 'seg', 'gap', 'name', 'ver', 'sha256[:16]'))
    used = set()
    for k, m in enumerate(mods):
        nxt = mods[k + 1]['off'] if k + 1 < len(mods) else len(b)
        data = b[m['off']:m['off'] + m['extent']]
        m['sha'] = sha(data)
        line = '%8d %8d %8d %8d  %-26s v%x.%02x  %s' % (m['off'], m['extent'], m['seg'], nxt - m['off'] - m['extent'], m['name'] or '(no .iopmod)', m['ver'] >> 8, m['ver'] & 255, m['sha'][:16])
        if a.out:
            fn = safe(m['name'], k, used)
            open(os.path.join(a.out, fn), 'wb').write(data)
            line += '  -> ' + fn
        if a.match:
            hit = loose.get(m['sha'])
            line += '  == ' + ', '.join(hit) if hit else '  (no loose file equal)'
        print(line)
    covered = sum(m['extent'] for m in mods)
    print('modules cover %d of %d bytes (the rest is padding between modules)' % (covered, len(b)))
    return 0


if __name__ == '__main__':
    sys.exit(main())

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""mkcard.py (Nimbus 2.2, ORCH; taught by Naruto Ultimate Ninja 5): a FORMATTED 8 MB PS2 memory card image (PCSX2 "Mcd001.ps2" file
card, raw: 16,384 pages of 512 data + 16 spare bytes = 8,650,752 B) holding save folders, for PCSX2 oracle runs that need a save.

Why: a card file PCSX2 makes by itself is ERASED FLASH (all 0xFF, unformatted), and some games (UN5) read that as "no data" even for
New Game; a pre-made empty folder card is not mounted either. Our own host keeps cards as folders (mc/port0/<save folder>), so the
owner's save folders can be put on a raw card with this tool and handed to oracle.sh -c.

usage: mkcard.py OUT.ps2 [SAVE_DIR ...]      each SAVE_DIR is a save folder (e.g. BESLES-55605NARUTO5 with its files), copied into the
                                             card root under its own name; then the image is read back and every file compared
       mkcard.py --list CARD.ps2             print the directory tree of a card (also checks the ECC of every used page)

Format written (the standard PS2 memory card file system, 8 MB card): superblock "Sony PS2 Memory Card Format 1.2.0.0" in cluster 0,
page 512, 2 pages per cluster, 16 pages per erase block, 8192 clusters, indirect FAT list at cluster 8, FAT clusters 9..40, allocatable
clusters from 41 to 8135 (cluster numbers in the FAT and directory entries are relative to 41), backup blocks 1023 / 1022 erased, every
written page with its Hamming ECC (3 bytes per 128-byte chunk) in the spare area. Unused pages stay erased (0xFF).
"""
import os, struct, sys, time

PAGE, SPARE, PPC, PPB, CLUSTERS = 512, 16, 2, 16, 8192
CL = PAGE * PPC
ALLOC_OFF, ALLOC_END, IFC, FAT0, NFAT = 41, 8135, 8, 9, 32
RAW = (PAGE + SPARE) * CLUSTERS * PPC
FREE, EOC = 0x7FFFFFFF, 0xFFFFFFFF
M_DIR, M_DOTDOT, M_FILE = 0x8427, 0xA426, 0x8497

_par = [bin(i).count('1') & 1 for i in range(256)]
_cpm = [0x55, 0x33, 0x0F, 0x00, 0xAA, 0xCC, 0xF0]
_colm = [sum(_par[b & m] << i for i, m in enumerate(_cpm)) for b in range(256)]

def ecc128(s):
    cp, lp0, lp1 = 0x77, 0x7F, 0x7F
    for i, b in enumerate(s):
        cp ^= _colm[b]
        if _par[b]: lp0 ^= ~i; lp1 ^= i
    return bytes([cp & 0xFF, lp0 & 0x7F, lp1 & 0x7F])

def spare_of(page): return b''.join(ecc128(page[k:k + 128]) for k in range(0, PAGE, 128)) + b'\0' * 4

def tod(t=None):
    t = time.gmtime(t if t is not None else time.time())
    return struct.pack('<BBBBBBH', 0, t.tm_sec, t.tm_min, t.tm_hour, t.tm_mday, t.tm_mon, t.tm_year)

def dirent(mode, length, cluster, dir_entry, name, t):
    e = struct.pack('<HHI8sII8sI', mode, 0, length, t, cluster, dir_entry, t, 0)
    e += b'\0' * (0x40 - len(e)) + name.encode('ascii')[:31].ljust(32, b'\0')
    return e.ljust(512, b'\0')

class Card:
    def __init__(self):
        self.cl = {}                     # absolute cluster -> 1024 bytes (written clusters only)
        self.fat = [FREE] * CLUSTERS     # relative cluster -> next | 0x80000000, EOC, FREE
        self.next = 0
    def alloc(self, n):
        out = []
        for _ in range(max(n, 1)):
            if self.next >= ALLOC_END - ALLOC_OFF: sys.exit('mkcard.py: card full')
            out.append(self.next); self.next += 1
        for a, b in zip(out, out[1:]): self.fat[a] = b | 0x80000000
        self.fat[out[-1]] = EOC
        return out
    def put(self, rel_clusters, data):
        data = data.ljust(len(rel_clusters) * CL, b'\xff' if not data else b'\0')
        for k, c in enumerate(rel_clusters): self.cl[ALLOC_OFF + c] = data[k * CL:(k + 1) * CL]
    def image(self):
        sb = bytearray(b'\xff' * CL)
        hdr = b'Sony PS2 Memory Card Format '.ljust(28, b'\0') + b'1.2.0.0'.ljust(12, b'\0')
        hdr += struct.pack('<HHHHIIIIII', PAGE, PPC, PPB, 0xFF00, CLUSTERS, ALLOC_OFF, ALLOC_END, 0, 1023, 1022)
        hdr = hdr.ljust(0x50, b'\0') + struct.pack('<32I', IFC, *([0] * 31)) + struct.pack('<32I', *([0xFFFFFFFF] * 32)) + bytes([2, 0x52])
        sb[:len(hdr)] = hdr; sb[len(hdr):0x154] = b'\0' * (0x154 - len(hdr))
        self.cl[0] = bytes(sb)
        self.cl[IFC] = struct.pack('<%dI' % NFAT, *range(FAT0, FAT0 + NFAT)).ljust(CL, b'\0')
        for k in range(NFAT): self.cl[FAT0 + k] = struct.pack('<256I', *self.fat[k * 256:(k + 1) * 256])
        out = bytearray(b'\xff' * RAW)
        for c, d in self.cl.items():
            for p in range(PPC):
                page = d[p * PAGE:(p + 1) * PAGE]; off = (c * PPC + p) * (PAGE + SPARE)
                out[off:off + PAGE] = page; out[off + PAGE:off + PAGE + SPARE] = spare_of(page)
        return bytes(out)

def build(out, saves):
    t = tod(); c = Card()
    root_n = 2 + len(saves); root_cl = c.alloc((root_n + 1) // 2)
    root = [dirent(M_DIR, root_n, 0, 0, '.', t), dirent(M_DOTDOT, 0, 0, 0, '..', t)]
    for i, sd in enumerate(saves):
        files = sorted(f for f in os.listdir(sd) if os.path.isfile(os.path.join(sd, f)))
        n = 2 + len(files); dcl = c.alloc((n + 1) // 2)
        ents = [dirent(M_DIR, 0, root_cl[0], 2 + i, '.', t), dirent(M_DOTDOT, 0, 0, 0, '..', t)]
        for f in files:
            b = open(os.path.join(sd, f), 'rb').read()
            fcl = c.alloc((len(b) + CL - 1) // CL) if b else None
            if fcl: c.put(fcl, b)
            ents.append(dirent(M_FILE, len(b), fcl[0] if fcl else EOC, 0, f, t))
        c.put(dcl, b''.join(ents).ljust(len(dcl) * CL, b'\0'))
        root.append(dirent(M_DIR, n, dcl[0], 0, os.path.basename(os.path.normpath(sd)), t))
    c.put(root_cl, b''.join(root).ljust(len(root_cl) * CL, b'\0'))
    open(out, 'wb').write(c.image())

def read(path):
    """parse a card image: {(dir, name): bytes}; checks magic and the ECC of every page that is not erased"""
    raw = open(path, 'rb').read()
    if len(raw) != RAW: sys.exit('mkcard.py: %s is %d bytes, not %d' % (path, len(raw), RAW))
    def page(n): o = n * (PAGE + SPARE); return raw[o:o + PAGE], raw[o + PAGE:o + PAGE + SPARE]
    bad = 0
    for n in range(CLUSTERS * PPC):
        d, s = page(n)
        if d != b'\xff' * PAGE and s[:12] != spare_of(d)[:12]: bad += 1
    def cl(a): return page(a * PPC)[0] + page(a * PPC + 1)[0]
    if not cl(0).startswith(b'Sony PS2 Memory Card Format '): sys.exit('mkcard.py: %s is not formatted' % path)
    ifc = struct.unpack_from('<I', cl(0), 0x50)[0]
    fatcl = [x for x in struct.unpack('<256I', cl(ifc)) if x][:NFAT]
    fat = [v for f in fatcl for v in struct.unpack('<256I', cl(f))]
    def chain(r):
        out = []
        while r != EOC and len(out) < CLUSTERS:
            out.append(r); v = fat[r]
            r = EOC if v == EOC else v & 0x7FFFFFFF
        return out
    def data(r, n): return b''.join(cl(ALLOC_OFF + x) for x in chain(r))[:n]
    def ents(r, n):
        d = data(r, n * 512); return [d[k * 512:(k + 1) * 512] for k in range(n)]
    files = {}
    root = ents(0, struct.unpack_from('<I', cl(ALLOC_OFF), 4)[0])
    for e in root[2:]:
        mode, _, ln = struct.unpack_from('<HHI', e); first = struct.unpack_from('<I', e, 0x10)[0]; nm = e[0x40:0x60].split(b'\0')[0].decode()
        if not mode & 0x8000 or not mode & 0x20: continue
        for f in ents(first, ln)[2:]:
            fm, _, fl = struct.unpack_from('<HHI', f); fc = struct.unpack_from('<I', f, 0x10)[0]
            if fm & 0x8000 and fm & 0x10: files[(nm, f[0x40:0x60].split(b'\0')[0].decode())] = data(fc, fl) if fl else b''
    return files, bad

def main():
    a = sys.argv[1:]
    if not a: sys.exit(__doc__)
    if a[0] == '--list':
        files, bad = read(a[1])
        for (d, f), b in sorted(files.items()): print('%s/%s %d' % (d, f, len(b)))
        print('files %d, pages with a wrong ECC %d' % (len(files), bad)); sys.exit(1 if bad else 0)
    out, saves = a[0], a[1:]
    for s in saves:
        if not os.path.isdir(s): sys.exit('mkcard.py: not a folder: %s' % s)
    build(out, saves)
    files, bad = read(out)
    want = {(os.path.basename(os.path.normpath(s)), f): open(os.path.join(s, f), 'rb').read()
            for s in saves for f in os.listdir(s) if os.path.isfile(os.path.join(s, f))}
    ok = files == want and bad == 0
    print('%s: %d bytes, %d save folder(s), %d files read back %s, ECC errors %d' % (out, os.path.getsize(out), len(saves), len(files), 'equal' if files == want else 'DIFFERENT', bad))
    sys.exit(0 if ok else 1)

if __name__ == '__main__':
    main()

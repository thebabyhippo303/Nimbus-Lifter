#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Yield (label, base_va, bytes) code ranges: main EBOOT .text + overlays.

  extract_code.py EBOOT ISO OVERLAYS.tsv   (library use; see load_ranges)
Code bytes are returned in memory only; nothing is written to disk.
"""
import mmap
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import elf_psp  # noqa: E402

PACK_EXTENT = 57104  # PSP_GAME/USRDIR/PACKFILE.BIN, 2048-byte sectors
SHF_EXECINSTR = 4


def exec_ranges(e, raw):
    out = []
    for s in e.sections:
        if s.flags & SHF_EXECINSTR and s.type == 1 and s.size:
            out.append((s.name, s.addr, bytes(raw[s.offset:s.offset + s.size])))
    return out


def load_ranges(eboot, iso, overlays_tsv):
    res = []
    with open(eboot, "rb") as fh:
        raw = fh.read()
    e = elf_psp.PspElf(raw)
    for name, va, b in exec_ranges(e, e.raw):
        res.append(("main" + name, va, b))
    with open(iso, "rb") as fh:
        mm = mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ)
    with open(overlays_tsv) as fh:
        rows = [l.rstrip("\n").split("\t") for l in fh][1:]
    for r in rows:
        off = int(r[0], 0)
        size = int(r[1])
        blob = mm[PACK_EXTENT * 2048 + off:PACK_EXTENT * 2048 + off + size + 0x200]
        oe = elf_psp.PspElf(blob)
        rs = exec_ranges(oe, oe.raw)
        if not rs:  # fall back to the executable LOAD segment
            for sg in oe.segments:
                if sg.type == 1 and sg.flags & 1:
                    rs.append(("seg", sg.vaddr, bytes(oe.raw[sg.offset:sg.offset + sg.filesz])))
        for n, va, b in rs:
            res.append(("ov%x%s" % (off, n), va, b))
    return res

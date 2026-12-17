#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Relocate a PSP PRX (ELF type 0xFFA0, old-style SHT 0x700000A0 relocation sections) to a fixed base and write a
fixed-address executable (ET_EXEC) that the lifter (image.load_main) and the host loader (load_elf) take as-is.

  prx_reloc.py IN.prx OUT.elf [--base 0x08804000] [--report OUT.json]

Output = the input file with: every PT_LOAD's bytes relocated in place, e_type 2, e_entry += base, PT_LOAD vaddr
+= base (paddr of PH0 = modinfo FILE offset, the convention elf_psp.find_modinfo already handles), SHF_ALLOC section
addr += base, relocation sections renamed to type SHT_NULL-like 0 (kept in the file, ignored).  File length is kept,
so the PSP signature trailer of a PPSSPP dump stays at its offset.

Relocation semantics (PSP kernel loader, matching the reference emulator's observed behaviour; no code copied):
  r_info: type = info & 0xff, ofs segment = (info >> 8) & 0xff, value segment = (info >> 16) & 0xff.
  target = load(seg[ofs]) + r_offset; delta = load(seg[value]) (segment load address = base + its vaddr).
  0 NONE, 7 GPREL16: nothing.  2 R_MIPS_32: word += delta.  4 R_MIPS_26: (imm26<<2 + delta) >> 2.
  5 HI16: value = (hi<<16) + (s16)lo of the next LO16 after it (other HI16 skipped) + delta; hi = carry-adjusted.
  6 LO16: lo16 += delta.  Anything else is an error (exit 1, nothing written).
Deterministic: no timestamps; the report lists counts per type and the output sha256.
Stdlib only; run with python3 -I.
"""
import argparse
import hashlib
import json
import struct
import sys

SHT_PRXRELOC = 0x700000A0
PT_LOAD = 1


def relocate(data, base):
    b = bytearray(data)
    if b[:4] != b"\x7fELF" or struct.unpack_from("<H", b, 16)[0] != 0xFFA0:
        raise SystemExit("not a PRX (ELF type 0xFFA0)")
    (_t, _m, _v, entry, phoff, shoff, _f, _eh, phent, phnum, shent, shnum, _shstr) = struct.unpack_from(
        "<HHIIIIIHHHHHH", b, 16)
    segs = []
    for i in range(phnum):
        o = phoff + i * phent
        segs.append(list(struct.unpack_from("<8I", b, o)) + [o])

    def seg_load(i):
        return (base + segs[i][2]) & 0xFFFFFFFF

    def va_to_off(va):
        for s in segs:
            if s[0] == PT_LOAD and base + s[2] <= va < base + s[2] + s[4]:
                return s[1] + va - base - s[2]
        return None

    rels = []
    secs = []
    for i in range(shnum):
        o = shoff + i * shent
        f = list(struct.unpack_from("<10I", b, o))
        secs.append((o, f))
        if f[1] == SHT_PRXRELOC:
            for k in range(f[5] // 8):
                rels.append(struct.unpack_from("<II", b, f[4] + 8 * k))
    counts = {}
    errors = []
    # all words are read from the ORIGINAL bytes (a HI16 pairs with the unrelocated LO16, as the loader does)
    orig = bytes(b)

    def rd(off):
        return struct.unpack_from("<I", orig, off)[0]

    for r, (roff, info) in enumerate(rels):
        typ, so, sv = info & 0xFF, (info >> 8) & 0xFF, (info >> 16) & 0xFF
        counts[typ] = counts.get(typ, 0) + 1
        if typ in (0, 7):
            continue
        if so >= len(segs) or sv >= len(segs):
            errors.append((r, "segment index", roff, info))
            continue
        va = seg_load(so) + roff
        off = va_to_off(va)
        if off is None:
            errors.append((r, "target outside PT_LOAD", roff, info))
            continue
        delta = seg_load(sv)
        op = rd(off)
        if typ == 2:
            op = (op + delta) & 0xFFFFFFFF
        elif typ == 4:
            a = ((((op & 0x03FFFFFF) << 2) + delta) >> 2) & 0x03FFFFFF
            op = (op & 0xFC000000) | a
        elif typ == 5:
            lo = None
            for t in range(r + 1, len(rels)):
                tt = rels[t][1] & 0xFF
                if tt == 5:
                    continue
                if tt == 6:
                    lo_off = va_to_off(seg_load((rels[t][1] >> 8) & 0xFF) + rels[t][0])
                    if lo_off is not None:
                        lo = struct.unpack_from("<h", orig, lo_off)[0]
                break
            if lo is None:
                errors.append((r, "HI16 without LO16", roff, info))
                continue
            cur = (((op & 0xFFFF) << 16) + lo + delta) & 0xFFFFFFFF
            hi = ((cur >> 16) + (1 if cur & 0x8000 else 0)) & 0xFFFF
            op = (op & 0xFFFF0000) | hi
        elif typ == 6:
            op = (op & 0xFFFF0000) | (((op & 0xFFFF) + delta) & 0xFFFF)
        else:
            errors.append((r, "unsupported type %d" % typ, roff, info))
            continue
        struct.pack_into("<I", b, off, op)
    if errors:
        return None, {"errors": errors[:20], "nerrors": len(errors), "counts": counts}
    # headers
    struct.pack_into("<H", b, 16, 2)
    struct.pack_into("<I", b, 24, (entry + base) & 0xFFFFFFFF)
    for s in segs:
        if s[0] == PT_LOAD:
            struct.pack_into("<I", b, s[8] + 8, (s[2] + base) & 0xFFFFFFFF)
    for o, f in secs:
        if f[1] == SHT_PRXRELOC:
            struct.pack_into("<I", b, o + 4, 0)
        elif f[2] & 2:   # SHF_ALLOC
            struct.pack_into("<I", b, o + 12, (f[3] + base) & 0xFFFFFFFF)
    rep = {"base": "0x%08x" % base, "entry": "0x%08x" % ((entry + base) & 0xFFFFFFFF), "relocs": len(rels),
           "counts": {str(k): v for k, v in sorted(counts.items())},
           "segments": [{"vaddr": "0x%08x" % ((s[2] + base) & 0xFFFFFFFF), "filesz": s[4], "memsz": s[5]}
                        for s in segs if s[0] == PT_LOAD],
           "in_sha256": hashlib.sha256(data).hexdigest(), "out_sha256": hashlib.sha256(bytes(b)).hexdigest()}
    return bytes(b), rep


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("inp")
    ap.add_argument("out")
    ap.add_argument("--base", type=lambda v: int(v, 0), default=0x08804000)
    ap.add_argument("--report")
    a = ap.parse_args()
    data = open(a.inp, "rb").read()
    out, rep = relocate(data, a.base)
    if out is None:
        print(json.dumps(rep, indent=1), file=sys.stderr)
        sys.exit(1)
    with open(a.out + ".tmp", "wb") as fh:
        fh.write(out)
    import os
    os.replace(a.out + ".tmp", a.out)
    if a.report:
        with open(a.report, "w") as fh:
            json.dump(rep, fh, indent=1, sort_keys=True)
            fh.write("\n")
    print(json.dumps(rep, sort_keys=True))


if __name__ == "__main__":
    main()

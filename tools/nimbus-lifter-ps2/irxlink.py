#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""irxlink (Nimbus 1.8, lane CORE): link IOP .IRX modules into one fixed-address IOP image for the ps2recomp lifter (--iop).

What the IOP's loadcore does at LoadModule time, done once at build time and deterministically:
  - each IRX (ELF type 0xFF80, .iopmod info) is placed at a fixed base (256-byte aligned, in the order given), its alloc sections
    copied and NOBITS zeroed, every REL section applied (R_MIPS_32 / R_MIPS_26 / HI16+LO16 pairs; IRX relocations carry no symbols);
  - export tables (magic 0x41C00000, name[8], function pointers) are collected per library;
  - import stubs (magic 0x41E00000, name[8], pairs "jr ra ; addiu $0,$0,N") are bound like loadcore binds them: an import of a
    library exported by a linked module becomes "j target ; nop"; any other import (the IOP kernel: thbase, sifcmd, ...) becomes
    "jr ra ; syscall CODE" so the lifted code reaches the runtime's HLE (nimbus_iop_syscall, pc = stub + 4, CODE = import id).
Outputs (game-derived: keep them outside ~/nimbus): <out>/iop.elf (ET_EXEC, one PT_LOAD, one executable section per module .text),
<out>/IOP-LINK.json (modules, bases, entries, exports, HLE import table), <out>/iop_seeds.tsv (start/export/code-pointer seeds),
<out>/iop_link.c (C tables for the runtime: modules + HLE imports + image bytes are NOT included; the runtime copies iop.elf's
 image at boot from the core, see iop_image.c).
"""
import argparse
import hashlib
import json
import os
import struct
import sys

EXPORT_MAGIC, IMPORT_MAGIC = 0x41C00000, 0x41E00000
JR_RA, NOP = 0x03E00008, 0x00000000


def secs(d):
    shoff = struct.unpack_from("<I", d, 0x20)[0]
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", d, 0x2E)
    S = [struct.unpack_from("<10I", d, shoff + shentsize * i) for i in range(shnum)]
    stro = S[shstrndx][4]
    out = []
    for s in S:
        nm = d[stro + s[0]: d.index(b"\0", stro + s[0])].decode("latin-1")
        out.append(dict(name=nm, type=s[1], flags=s[2], addr=s[3], off=s[4], size=s[5], link=s[6], info=s[7]))
    return out


class Module(object):
    def __init__(self, path):
        self.path = path
        self.file = os.path.basename(path).split(".")[0].upper()
        d = open(path, "rb").read()
        self.sha256 = hashlib.sha256(d).hexdigest()
        if d[:4] != b"\x7fELF" or struct.unpack_from("<H", d, 0x10)[0] != 0xFF80:
            raise SystemExit("irxlink: %s is not an IRX (ELF type 0xFF80)" % path)
        self.d = d
        self.S = secs(d)
        im = [s for s in self.S if s["name"] == ".iopmod"][0]
        mi = struct.unpack_from("<6I", d, im["off"])
        self.entry, self.gp, self.text_size, self.data_size, self.bss_size = mi[1], mi[2], mi[3], mi[4], mi[5]
        self.size = self.text_size + self.data_size + self.bss_size
        hi = 0
        for s in self.S:
            if s["flags"] & 2:
                hi = max(hi, s["addr"] + s["size"])
        self.size = max(self.size, hi)
        self.text = [s for s in self.S if s["name"] == ".text"][0]


def link(mods, base0, align):
    image = {}
    base = base0
    for m in mods:
        m.base = base
        base = (base + m.size + align - 1) & ~(align - 1)
    lo, hi = base0, base
    img = bytearray(hi - lo)
    for m in mods:
        for s in m.S:
            if s["flags"] & 2 and s["type"] != 8:      # SHF_ALLOC, not NOBITS
                o = m.base + s["addr"] - lo
                img[o:o + s["size"]] = m.d[s["off"]:s["off"] + s["size"]]
    def rw(a):
        return struct.unpack_from("<I", img, a - lo)[0]
    def ww(a, v):
        struct.pack_into("<I", img, a - lo, v & 0xFFFFFFFF)
    ptrs = []                                          # absolute words written by R_MIPS_32 (code pointer seeds)
    hilo = []
    counts = {}
    for m in mods:
        for s in m.S:
            if s["type"] != 9:
                continue
            tgt = m.S[s["info"]]
            if not (tgt["flags"] & 2):
                continue
            pend = []
            for k in range(s["size"] // 8):
                off, info = struct.unpack_from("<II", m.d, s["off"] + 8 * k)
                t = info & 0xFF
                counts[t] = counts.get(t, 0) + 1
                a = m.base + off
                w = rw(a)
                if t == 2:
                    ww(a, w + m.base); ptrs.append((w + m.base) & 0xFFFFFFFF)
                elif t == 4:
                    tg = ((w & 0x03FFFFFF) << 2) + m.base
                    ww(a, (w & 0xFC000000) | ((tg >> 2) & 0x03FFFFFF))
                elif t == 5:
                    pend.append(a)
                elif t == 6:
                    lo16 = w & 0xFFFF
                    slo = lo16 - 0x10000 if lo16 & 0x8000 else lo16
                    for ha in pend:
                        hw = rw(ha)
                        ahl = ((hw & 0xFFFF) << 16) + slo + m.base
                        ww(ha, (hw & 0xFFFF0000) | (((ahl + 0x8000) >> 16) & 0xFFFF))
                        hilo.append(ahl & 0xFFFFFFFF)
                    pend = []
                    ww(a, (w & 0xFFFF0000) | ((lo16 + m.base) & 0xFFFF))
                elif t == 0:
                    pass
                else:
                    raise SystemExit("irxlink: %s: relocation type %d not supported" % (m.file, t))
            if pend:
                raise SystemExit("irxlink: %s: HI16 without LO16 in %s" % (m.file, s["name"]))
    # exports / imports (scan each module's text)
    exports = {}
    imports = []
    for m in mods:
        m.exports = {}
        t0, t1 = m.base + m.text["addr"], m.base + m.text["addr"] + m.text["size"]
        a = t0
        while a < t1 - 20:
            w = rw(a)
            if w == EXPORT_MAGIC:
                name = bytes(img[a + 12 - lo:a + 20 - lo]).split(b"\0")[0].decode("latin-1")
                ver = rw(a + 8) & 0xFFFF
                fns = []
                p = a + 20
                while rw(p) != 0:
                    fns.append(rw(p)); p += 4
                exports[name] = dict(module=m.file, table=a, version=ver, fns=fns)
                m.exports[name] = fns
                a = p
            elif w == IMPORT_MAGIC:
                name = bytes(img[a + 12 - lo:a + 20 - lo]).split(b"\0")[0].decode("latin-1")
                p = a + 20
                while rw(p) == JR_RA and (rw(p + 4) & 0xFFFF0000) == 0x24000000:
                    imports.append(dict(module=m.file, lib=name, index=rw(p + 4) & 0xFFFF, stub=p))
                    p += 8
                a = p
            else:
                a += 4
    hle = []
    for im in imports:
        e = exports.get(im["lib"])
        if e and im["index"] < len(e["fns"]) and e["fns"][im["index"]]:
            tg = e["fns"][im["index"]]
            ww(im["stub"], 0x08000000 | ((tg >> 2) & 0x03FFFFFF)); ww(im["stub"] + 4, NOP)
            im["bound"] = "%08x" % tg
        else:
            key = (im["lib"], im["index"])
            ids = [h for h in hle if (h["lib"], h["index"]) == key]
            if ids:
                hid = ids[0]["id"]
            else:
                hid = len(hle) + 1
                hle.append(dict(id=hid, lib=im["lib"], index=im["index"]))
            ww(im["stub"] + 4, 0x0000000C | (hid << 6))   # syscall CODE (delay slot of jr ra)
            im["hle"] = hid
    texts = [(m.base + m.text["addr"], m.base + m.text["addr"] + m.text["size"], m.file) for m in mods]
    def in_text(v):
        return any(a <= v < b for a, b, _ in texts) and not v & 3
    seeds = set()
    for m in mods:
        seeds.add(m.base + m.entry)
    for e in exports.values():
        for f in e["fns"]:
            if in_text(f):
                seeds.add(f)
    for v in ptrs + hilo:
        if in_text(v):
            seeds.add(v)
    stubs = set(im["stub"] for im in imports)
    seeds |= stubs
    seeds = set(v for v in seeds if rw(v) not in (EXPORT_MAGIC, IMPORT_MAGIC))   # library table headers are data
    return lo, hi, img, exports, imports, hle, texts, sorted(seeds), counts


def write_elf(path, lo, img, texts, entry):
    # ELF32 LE MIPS, ET_EXEC: one PT_LOAD (whole image, RWX), section headers: null, one PROGBITS+X per module text, .shstrtab
    names = b"\0.shstrtab\0" + b"".join((".text.%s\0" % n.lower()).encode() for _, _, n in texts)
    ehsz, phsz, shsz = 52, 32, 40
    img_off = 0x100
    shstr_off = img_off + len(img)
    sh_off = (shstr_off + len(names) + 3) & ~3
    shnum = 2 + len(texts)
    out = bytearray(sh_off + shsz * shnum)
    struct.pack_into("<4sBBBB8xHHIIIIIHHHHHH", out, 0, b"\x7fELF", 1, 1, 1, 0, 2, 8, 1, entry, ehsz, sh_off, 0, ehsz, phsz, 1, shsz, shnum, 1)
    struct.pack_into("<8I", out, ehsz, 1, img_off, lo, lo, len(img), len(img), 7, 0x10)
    out[img_off:img_off + len(img)] = img
    out[shstr_off:shstr_off + len(names)] = names
    # sh 1: .shstrtab
    struct.pack_into("<10I", out, sh_off + shsz * 1, 1, 3, 0, 0, shstr_off, len(names), 0, 0, 1, 0)
    p = 11
    for k, (a, b, n) in enumerate(texts):
        struct.pack_into("<10I", out, sh_off + shsz * (2 + k), p, 1, 6, a, img_off + a - lo, b - a, 0, 0, 16, 0)
        p += len(".text.%s\0" % n.lower())
    open(path, "wb").write(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", required=True)
    ap.add_argument("--base", default="40000", help="hex base of the first module (IOP RAM)")
    ap.add_argument("irx", nargs="+")
    a = ap.parse_args()
    mods = [Module(p) for p in a.irx]
    lo, hi, img, exports, imports, hle, texts, seeds, counts = link(mods, int(a.base, 16), 256)
    os.makedirs(a.out, exist_ok=True)
    write_elf(os.path.join(a.out, "iop.elf"), lo, img, texts, mods[0].base + mods[0].entry)
    with open(os.path.join(a.out, "iop_seeds.tsv"), "w") as fh:
        for s in seeds:
            fh.write("%08x\n" % s)
    rep = dict(tool="irxlink-1.8.0", image=["%08x" % lo, "%08x" % hi],
               image_sha256=hashlib.sha256(bytes(img)).hexdigest(),
               modules=[dict(file=m.file, sha256=m.sha256, base="%08x" % m.base, entry="%08x" % (m.base + m.entry),
                             gp="%08x" % (m.base + m.gp), size="%x" % m.size,
                             text=["%08x" % (m.base + m.text["addr"]), "%08x" % (m.base + m.text["addr"] + m.text["size"])],
                             exports=sorted(m.exports)) for m in mods],
               exports={k: dict(module=v["module"], fns=["%08x" % f for f in v["fns"]]) for k, v in sorted(exports.items())},
               hle_imports=hle, bound=sum(1 for i in imports if "bound" in i), relocs={str(k): v for k, v in sorted(counts.items())})
    with open(os.path.join(a.out, "IOP-LINK.json"), "w") as fh:
        json.dump(rep, fh, indent=1, sort_keys=True)
    # C table for the runtime (no game bytes in it: ids, library names, indices, module bases/entries)
    def fnv(b):
        h = 0xcbf29ce484222325
        for x in b:
            h = ((h ^ x) * 0x100000001b3) & 0xFFFFFFFFFFFFFFFF
        return h
    c = ["/* generated by MASTER-TOOL-MIRROR/tools/ps2recomp/irxlink.py: IOP link table (no game bytes: ids, names, addresses, hashes) */", "#include <stdint.h>",
         "#define V __attribute__((visibility(\"default\")))",
         "typedef struct NimbusIopHleImport { uint16_t id, index; const char* lib; } NimbusIopHleImport;",
         "typedef struct NimbusIopModule { const char* name; uint32_t base, entry, gp, size, text_lo, text_hi; const char* irx_sha256; uint64_t linked_fnv; } NimbusIopModule;",
         "V const NimbusIopHleImport nimbus_iop_hle_imports[] = {"]
    for h in hle:
        c.append("  {%d, %d, \"%s\"}," % (h["id"], h["index"], h["lib"]))
    c += ["  {0, 0, 0}", "};", "V const NimbusIopModule nimbus_iop_modules[] = {"]
    for m in mods:
        c.append("  {\"%s\", 0x%08xu, 0x%08xu, 0x%08xu, 0x%xu, 0x%08xu, 0x%08xu, \"%s\", 0x%016xull}," % (
            m.file, m.base, m.base + m.entry, m.base + m.gp, m.size, m.base + m.text["addr"], m.base + m.text["addr"] + m.text["size"],
            m.sha256, fnv(bytes(img[m.base - lo:m.base - lo + m.size]))))
    c += ["  {0, 0, 0, 0, 0, 0, 0, 0, 0}", "};", "V const uint32_t nimbus_iop_image_lo = 0x%08xu, nimbus_iop_image_hi = 0x%08xu;" % (lo, hi)]
    with open(os.path.join(a.out, "iop_link.c"), "w") as fh:
        fh.write("\n".join(c) + "\n")
    print("irxlink: %d modules, image %08x..%08x, %d exports libs, %d imports (%d bound, %d HLE ids), %d seeds, relocs %s" % (
        len(mods), lo, hi, len(exports), len(imports), rep["bound"], len(hle), len(seeds), rep["relocs"]))
    for m in mods:
        print("  %-9s base %08x entry %08x size %6x exports %s" % (m.file, m.base, m.base + m.entry, m.size, ",".join(sorted(m.exports)) or "-"))
    for h in hle:
        print("  hle %2d %s#%d" % (h["id"], h["lib"], h["index"]))


if __name__ == "__main__":
    main()

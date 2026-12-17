# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""PSP ELF / PRX loader for static recompilation work (stdlib only).

Parses ELF32 LE MIPS images (ET_EXEC 2 or PRX 0xFFA0), program headers,
sections, SceModuleInfo, library stub (import) table, export table, and
counts jal/j call sites to each import stub.

Library stub record (sceLibStub, 20 bytes = entsize 5 words) -- verified layout:
  +0  u32 name ptr
  +4  u16 version
  +6  u16 attribute
  +8  u8  entsize (words)
  +9  u8  var count
  +10 u16 func count
  +12 u32 NID table ptr
  +16 u32 stub table ptr (8 bytes per function: jr ra / nop, patched at load)
Library entry (export) record (sceLibEnt, 16 bytes = 4 words):
  +0 name ptr (0 for the module's own syslib export), +4 u16 version,
  +6 u16 attr, +8 u8 entsize, +9 u8 varcount, +10 u16 funccount,
  +12 u32 resident ptr: [nids x (func+var)] then [addrs x (func+var)].
SceModuleInfo: u16 attr, u16 version, char name[27], u8 terminator/ver,
  u32 gp, u32 entTop, u32 entEnd, u32 stubTop, u32 stubEnd.
"""
import struct
from array import array

PT_LOAD = 1
PT_PRX = 0x700000A1
ET_EXEC = 2
ET_PRX = 0xFFA0
SHT_NOBITS = 8
EM_MIPS = 8


class ElfError(Exception):
    pass


class Section:
    __slots__ = ("name", "type", "flags", "addr", "offset", "size", "link",
                 "info", "addralign", "entsize")


class Segment:
    __slots__ = ("type", "offset", "vaddr", "paddr", "filesz", "memsz",
                 "flags", "align")


class Import:
    def __init__(self, lib, nid, stub_addr, index):
        self.lib, self.nid, self.stub_addr, self.index = lib, nid, stub_addr, index
        self.is_var = False
        self.name = None
        self.calls = 0


class ImportLib:
    def __init__(self):
        self.name = None
        self.version = self.attr = self.entsize = 0
        self.nfuncs = self.nvars = 0
        self.nid_addr = self.stub_addr = 0
        self.record_addr = 0
        self.imports = []


class ExportLib:
    def __init__(self):
        self.name = None
        self.version = self.attr = self.entsize = 0
        self.nfuncs = self.nvars = 0
        self.resident = 0
        self.funcs = []   # (nid, addr)
        self.vars = []


class ModuleInfo:
    def __init__(self):
        self.attr = self.version = 0
        self.name = ""
        self.gp = self.ent_top = self.ent_end = self.stub_top = self.stub_end = 0
        self.addr = 0


class PspElf:
    def __init__(self, data, base=0, size=None):
        """data: bytes-like; base/size select an ELF embedded in a larger blob."""
        self.raw = memoryview(data)[base:(base + size) if size else None]
        d = self.raw
        if len(d) < 52 or bytes(d[:4]) != b'\x7fELF':
            raise ElfError("not an ELF")
        if d[4] != 1 or d[5] != 1:
            raise ElfError("not ELF32 little-endian")
        (self.type, self.machine, _v, self.entry, self.phoff, self.shoff,
         self.flags, _eh, self.phentsize, self.phnum, self.shentsize,
         self.shnum, self.shstrndx) = struct.unpack_from('<HHIIIIIHHHHHH', d, 16)
        self.segments = []
        self.sections = []
        self.modinfo = None
        self.import_libs = []
        self.export_libs = []
        self._parse_ph()
        self._parse_sh()

    # ---- headers ----
    def _parse_ph(self):
        for i in range(self.phnum):
            o = self.phoff + i * self.phentsize
            if o + 32 > len(self.raw):
                break
            s = Segment()
            (s.type, s.offset, s.vaddr, s.paddr, s.filesz, s.memsz, s.flags,
             s.align) = struct.unpack_from('<8I', self.raw, o)
            self.segments.append(s)

    def _parse_sh(self):
        if not self.shoff or not self.shnum or self.shentsize < 40:
            return
        if self.shoff + self.shnum * self.shentsize > len(self.raw):
            return
        for i in range(self.shnum):
            o = self.shoff + i * self.shentsize
            n, t, fl, ad, of, sz, lk, inf, al, es = struct.unpack_from('<10I', self.raw, o)
            s = Section()
            s.name, s.type, s.flags, s.addr, s.offset, s.size = n, t, fl, ad, of, sz
            s.link, s.info, s.addralign, s.entsize = lk, inf, al, es
            self.sections.append(s)
        if self.shstrndx < len(self.sections):
            st = self.sections[self.shstrndx]
            blob = bytes(self.raw[st.offset:st.offset + st.size])
            for s in self.sections:
                e = blob.find(b'\0', s.name)
                s.name = blob[s.name:e].decode('latin1') if e >= 0 else ""
        else:
            for s in self.sections:
                s.name = ""

    def section(self, name):
        for s in self.sections:
            if s.name == name:
                return s
        return None

    def file_size_guess(self):
        """End of the furthest-reaching header table / segment / section."""
        end = 52
        if self.phoff:
            end = max(end, self.phoff + self.phnum * self.phentsize)
        for s in self.segments:
            end = max(end, s.offset + s.filesz)
        for s in self.sections:
            if s.type != SHT_NOBITS:
                end = max(end, s.offset + s.size)
        if self.shoff and self.sections:
            end = max(end, self.shoff + self.shnum * self.shentsize)
        return end

    # ---- memory view ----
    def is_prx(self):
        return self.type == ET_PRX

    def vaddr_to_off(self, va):
        for s in self.segments:
            if s.type == PT_LOAD and s.vaddr <= va < s.vaddr + s.filesz:
                return s.offset + (va - s.vaddr)
        return None

    def off_to_vaddr(self, off):
        for s in self.segments:
            if s.type == PT_LOAD and s.offset <= off < s.offset + s.filesz:
                return s.vaddr + (off - s.offset)
        return None

    def read(self, va, n):
        o = self.vaddr_to_off(va)
        if o is None or o + n > len(self.raw):
            raise ElfError("unmapped read %#x+%d" % (va, n))
        return bytes(self.raw[o:o + n])

    def u32(self, va):
        return struct.unpack('<I', self.read(va, 4))[0]

    def cstr(self, va, limit=128):
        if not va:
            return None
        o = self.vaddr_to_off(va)
        if o is None:
            return None
        b = bytes(self.raw[o:o + limit])
        e = b.find(b'\0')
        return b[:e if e >= 0 else limit].decode('latin1')

    # ---- module info ----
    def find_modinfo(self):
        cands = []
        s = self.section(".rodata.sceModuleInfo")
        if s and s.addr:
            cands.append(s.addr)
        for seg in self.segments:
            if seg.type == PT_PRX or seg.type == PT_LOAD:
                # PSP convention: PH0 paddr is the module info (offset in PRX,
                # absolute in fixed executables)
                pa = seg.paddr
                if seg.type == PT_LOAD and pa:
                    if self.vaddr_to_off(pa) is not None:
                        cands.append(pa)          # absolute address
                    # otherwise PSP stores the modinfo as a FILE OFFSET
                    # (verified on ULUS10537: 0x263b48 -> vaddr 0x08a66b70)
                    va = self.off_to_vaddr(pa)
                    if va is not None:
                        cands.append(va)
                    cands.append(seg.vaddr + pa)   # PRX: offset in segment
                break
        for va in cands:
            try:
                mi = self._read_modinfo(va)
            except ElfError:
                continue
            if mi.name and self._ptr_ok(mi.ent_top) and self._ptr_ok(mi.stub_top):
                return mi
        return None

    def _ptr_ok(self, va):
        return self.vaddr_to_off(va) is not None

    def _read_modinfo(self, va):
        b = self.read(va, 52)
        mi = ModuleInfo()
        mi.addr = va
        mi.attr, mi.version = struct.unpack_from('<HH', b, 0)
        nm = b[4:31]
        mi.name = nm.split(b'\0')[0].decode('latin1')
        mi.gp, mi.ent_top, mi.ent_end, mi.stub_top, mi.stub_end = struct.unpack_from('<5I', b, 32)
        return mi

    # ---- tables ----
    def parse(self):
        self.modinfo = self.find_modinfo()
        if not self.modinfo:
            return self
        mi = self.modinfo
        self._parse_stubs(mi.stub_top, mi.stub_end)
        self._parse_exports(mi.ent_top, mi.ent_end)
        return self

    def _parse_stubs(self, top, end):
        va = top
        while va + 20 <= end:
            lib = ImportLib()
            lib.record_addr = va
            nm, ver, attr, es, nvar, nfn, nidp, stubp = struct.unpack('<IHHBBHII', self.read(va, 20))
            lib.name = self.cstr(nm)
            lib.version, lib.attr, lib.entsize = ver, attr, es
            lib.nvars, lib.nfuncs, lib.nid_addr, lib.stub_addr = nvar, nfn, nidp, stubp
            for i in range(nfn):
                nid = self.u32(nidp + 4 * i)
                lib.imports.append(Import(lib.name, nid, stubp + 8 * i, i))
            # variable imports follow the function nids; stubs for vars are
            # not call targets, so they are listed but flagged.
            for j in range(nvar):
                try:
                    nid = self.u32(nidp + 4 * (nfn + j))
                except ElfError:
                    break
                im = Import(lib.name, nid, 0, nfn + j)
                im.is_var = True
                lib.imports.append(im)
            self.import_libs.append(lib)
            va += max(es, 5) * 4

    def _parse_exports(self, top, end):
        va = top
        while va + 16 <= end:
            lib = ExportLib()
            nm, ver, attr, es, nvar, nfn, res = struct.unpack('<IHHBBHI', self.read(va, 16))
            lib.name = self.cstr(nm) if nm else None
            lib.version, lib.attr, lib.entsize = ver, attr, es
            lib.nvars, lib.nfuncs, lib.resident = nvar, nfn, res
            tot = nfn + nvar
            try:
                nids = [self.u32(res + 4 * i) for i in range(tot)]
                addrs = [self.u32(res + 4 * (tot + i)) for i in range(tot)]
                lib.funcs = list(zip(nids[:nfn], addrs[:nfn]))
                lib.vars = list(zip(nids[nfn:], addrs[nfn:]))
            except ElfError:
                pass
            self.export_libs.append(lib)
            va += max(es, 4) * 4

    # ---- call sites ----
    def code_ranges(self):
        # section names may be stripped; use SHF_EXECINSTR (4) PROGBITS
        r = [(s.addr, s.offset, s.size) for s in self.sections
             if s.flags & 4 and s.type == 1 and s.size]
        if r:
            return r
        out = []
        for g in self.segments:
            if g.type == PT_LOAD and g.flags & 1:
                out.append((g.vaddr, g.offset, g.filesz))
        return out

    def count_call_sites(self):
        stubs = {}
        for lib in self.import_libs:
            for im in lib.imports:
                if not im.is_var and im.stub_addr:
                    stubs[im.stub_addr] = im
        for addr, off, size in self.code_ranges():
            words = array('I')
            words.frombytes(bytes(self.raw[off:off + (size & ~3)]))
            import sys
            if sys.byteorder != 'little':
                words.byteswap()
            for i, w in enumerate(words):
                op = w >> 26
                if op == 2 or op == 3:
                    t = ((addr + 4 * i + 4) & 0xF0000000) | ((w & 0x3FFFFFF) << 2)
                    im = stubs.get(t)
                    if im:
                        im.calls += 1
        return stubs

    def all_imports(self):
        for lib in self.import_libs:
            for im in lib.imports:
                yield im

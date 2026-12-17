# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Guest images for the lifter: the main fixed-address executable, PACKFILE overlays, synthetic test ELFs.

An Image is a set of byte regions at guest addresses plus the code ranges to discover in, the strong seeds
(entry/exports), the import stubs (address -> (library, nid, name)) and the ranges whose words are scanned for
pointers into code.  Stdlib only; the bytes stay in memory (nothing is written).
"""
import bisect
import csv
import hashlib
import mmap
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import elf_psp  # noqa: E402

SHF_EXECINSTR = 4
PACK_EXTENT = 57104          # PSP_GAME/USRDIR/PACKFILE.BIN start sector (2048-byte sectors) in the ULUS10537 ISO
OVERLAY_BASE = 0x08A814A0    # every PACKFILE overlay ELF links here (OVERLAYS.tsv)
OVERLAY_END = 0x08AEFB70     # = main PH1 vaddr; the largest overlay's memsz ends exactly here


def fnv1a64(data):
    h = 0xCBF29CE484222325
    for b in data:
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


class Image(object):
    def __init__(self, name, prefix, module_id=0):
        self.name = name                # "main", "ov53b000", "test"
        self.prefix = prefix            # C symbol prefix: "F" (main), "ov0".."ov10" (ADR-4: overlay ids are 0-based in symbols)
        self.module_id = module_id      # 0 = main, k+1 = overlay id k (so the runtime's active_overlay = module_id; 0 = none/unknown)
        self.regions = []               # sorted [(base, bytes)]
        self._bases = []
        self.code = []                  # [(lo, hi)] discovery ranges (half-open)
        self.data = []                  # [(lo, hi)] scanned for pointers into code
        self.entry = None
        self.exports = []               # [(addr, name)]
        self.stubs = {}                 # addr -> (lib, nid, name)
        self.stub_range = None          # (lo, hi) of the import stub section, excluded from discovery
        self.sha256 = ""
        self.extra_seeds = []           # [(addr, why)] strong seeds given by the caller
        self.overlay_region = None      # (lo, hi) for main: jal targets there are dynamic overlay calls
        self.meta = {}

    def add_region(self, base, data):
        k = bisect.bisect(self._bases, base)
        self._bases.insert(k, base)
        self.regions.insert(k, (base, bytes(data)))

    def word(self, addr):
        if addr & 3:
            return None
        k = bisect.bisect(self._bases, addr) - 1
        if k < 0:
            return None
        base, data = self.regions[k]
        off = addr - base
        if off + 4 > len(data):
            return None
        return struct.unpack_from('<I', data, off)[0]

    def in_code(self, addr):
        for lo, hi in self.code:
            if lo <= addr < hi:
                return True
        return False

    def code_words(self):
        n = 0
        for lo, hi in self.code:
            n += (hi - lo) // 4
        return n


def _load_elf_common(img, e):
    for s in e.segments:
        if s.type == elf_psp.PT_LOAD and s.filesz:
            img.add_region(s.vaddr, e.raw[s.offset:s.offset + s.filesz])


def load_main(path, overlay_region=(OVERLAY_BASE, OVERLAY_END), imports_tsv=None):
    """The fixed-address ET_EXEC (decrypted EBOOT).  Code = SHF_EXECINSTR sections minus the import stub section."""
    raw = open(path, 'rb').read()
    e = elf_psp.PspElf(raw).parse()
    img = Image("main", "F", 0)
    img.sha256 = hashlib.sha256(raw).hexdigest()
    _load_elf_common(img, e)
    img.entry = e.entry
    names = {}
    if imports_tsv:                               # census IMPORTS.tsv: lib nid name stub calls
        for l in list(open(imports_tsv))[1:]:
            f = l.rstrip("\n").split("\t")
            if len(f) >= 3 and f[2] and f[2] != 'UNKNOWN':
                names[int(f[1], 16)] = f[2]
    stub_lo, stub_hi = None, None
    for lib in e.import_libs:
        for im in lib.imports:
            if im.is_var or not im.stub_addr:
                continue
            nm = im.name or names.get(im.nid) or ''
            img.stubs[im.stub_addr] = (lib.name, im.nid, nm)
            stub_lo = im.stub_addr if stub_lo is None else min(stub_lo, im.stub_addr)
            stub_hi = im.stub_addr + 8 if stub_hi is None else max(stub_hi, im.stub_addr + 8)
    if stub_lo is not None:
        img.stub_range = (stub_lo, stub_hi)
    for lib in e.export_libs:
        for nid_, addr in lib.funcs:
            img.exports.append((addr, "export_%08x" % nid_))
    for s in e.sections:
        if s.type == 1 and s.size and s.flags & SHF_EXECINSTR:
            lo, hi = s.addr, s.addr + s.size
            if img.stub_range and ((lo <= img.stub_range[0] and img.stub_range[1] <= hi) or
                                   (img.stub_range[0] <= lo and hi <= img.stub_range[1])):
                continue                          # .sceStub.text (one section, or one per library as in ULUS10234): HLE, not lifted
            img.code.append((lo, hi))
        elif s.type == 1 and s.size and s.flags & 2:  # SHF_ALLOC data/rodata
            img.data.append((s.addr, s.addr + s.size))
    img.code.sort()
    img.data.sort()
    img.overlay_region = overlay_region
    img.meta = {"elf_type": e.type, "entry": e.entry, "flags": e.flags}
    if e.modinfo:
        img.meta.update(module_name=e.modinfo.name, gp=e.modinfo.gp, modinfo=e.modinfo.addr)
    return img


def load_overlays(iso_path, overlays_tsv, pack_extent=PACK_EXTENT):
    """PACKFILE overlay ELFs (type 0xffa8, one RWX segment at 0x08a814a0).  Code and data share the segment, so the
    whole segment is the discovery range but discovery is recursive-only (no gap seeding) for overlays."""
    with open(overlays_tsv) as fh:
        rows = [l.rstrip("\n").split("\t") for l in fh if l.strip()][1:]
    fh = open(iso_path, 'rb')
    mm = mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ)
    out = []
    for k, r in enumerate(rows):
        off = int(r[0], 0)
        size = int(r[1])
        blob = bytes(mm[pack_extent * 2048 + off:pack_extent * 2048 + off + size + 0x200])
        e = elf_psp.PspElf(blob)
        img = Image("ov%x" % off, "ov%d" % k, k + 1)       # ADR-4: overlay id k (0-based), symbols ov<id>_<addr>
        img.meta = {"packfile_offset": off, "elf_type": e.type}
        h = hashlib.sha256()
        for s in e.segments:
            if s.type == elf_psp.PT_LOAD and s.filesz:
                seg = e.raw[s.offset:s.offset + s.filesz]
                img.add_region(s.vaddr, seg)
                h.update(bytes(seg))
                if s.flags & 1:
                    img.code.append((s.vaddr, s.vaddr + s.filesz))
                    img.data.append((s.vaddr, s.vaddr + s.filesz))
                img.meta.setdefault("segments", []).append([s.vaddr, s.filesz, s.memsz])
        img.sha256 = h.hexdigest()
        img.meta["fnv1a64"] = fnv1a64(b"".join(d for _b, d in img.regions))
        out.append(img)
    return out


def load_mwo_overlays(archive_path, report_tsv, bank_bytes, expected_count=None):
    """Load fixed-address MWo3 text/data from a checked intake manifest.

    The 64-byte header stays in guest RAM when the game loads the member; it
    is not executable. Header IDs remain the ELF PT_NULL IDs, so dispatch and
    canonical seeds never confuse AFS unit-first order with bank-first order.
    """
    with open(report_tsv) as stream:
        rows = list(csv.DictReader(stream, delimiter='\t'))
    if not rows or (expected_count is not None and len(rows) != expected_count):
        raise ValueError('MWo3 manifest must contain every member')
    out, ids = [], set()
    with open(archive_path, 'rb') as stream:
        for row in rows:
            size, off = int(row['file_bytes']), int(row['afs_offset'])
            stream.seek(off)
            blob = stream.read(size)
            if size < 64 or len(blob) != size or hashlib.sha256(blob).hexdigest() != row['sha256']:
                raise ValueError('MWo3 member differs from intake: ' + row['name'])
            magic, ident, base, text, data, bss, clo, chi = struct.unpack_from('<8I', blob)
            if (magic != 0x336f574d or ident != int(row['header_id']) or ident in ids or
                    base != int(row['load_base']) or text != int(row['text_bytes']) or
                    data != int(row['data_bytes']) or bss != int(row['bss_bytes']) or
                    64 + text + data != size or size + bss > bank_bytes or
                    not text or (base | text | data | bss) & 3 or
                    clo != chi or bss):
                raise ValueError('unsupported/mismatched MWo3 header: ' + row['name'])
            ids.add(ident)
            img = Image('mwo_' + row['name'].removesuffix('.bin'), 'ov%d' % (ident - 1), ident)
            code_base = base + 64
            img.add_region(code_base, blob[64:])
            img.code = [(code_base, code_base + text)]
            img.data = [(code_base + text, base + size)]
            img.sha256 = hashlib.sha256(blob[64:]).hexdigest()
            img.meta = {'format': 'mwo3', 'bank_region': [base, base + bank_bytes],
                        'header_id': ident, 'source_name': row['name'],
                        'source_sha256': row['sha256'], 'packfile_offset': off,
                        'segments': [[code_base, size - 64, size - 64]],
                        'fnv1a64': fnv1a64(blob[64:])}
            out.append(img)
    if ids != set(range(1, len(out) + 1)):
        raise ValueError('MWo3 IDs must be contiguous from 1')
    return sorted(out, key=lambda img: img.module_id)


def load_test_elf(path, entry_symbol_addr=None):
    """Synthetic test ELF (ld.lld output); code = executable sections, data = alloc'd non-exec sections."""
    raw = open(path, 'rb').read()
    e = elf_psp.PspElf(raw)
    img = Image("test", "F", 0)
    img.sha256 = hashlib.sha256(raw).hexdigest()
    _load_elf_common(img, e)
    img.entry = entry_symbol_addr if entry_symbol_addr is not None else e.entry
    for s in e.sections:
        if s.type == 1 and s.size and s.flags & SHF_EXECINSTR:
            img.code.append((s.addr, s.addr + s.size))
        elif s.type == 1 and s.size and s.flags & 2:
            img.data.append((s.addr, s.addr + s.size))
    img.code.sort()
    img.data.sort()
    return img

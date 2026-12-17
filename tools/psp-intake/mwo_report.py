#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Report MWo3 overlays in an AFS and cross-check their fixed main ELF.

GvsG NEXT PLUS taught this format: a zero-file-size ELF section can name
code stored as an MWo3 member, rather than an embedded ELF. Reuses the
existing MASTER-TOOL-MIRROR/tools/gvg/afsnames.py reader (parent: tools/sbar/afs.py), after
bounded preflight, and psprecomp/elf_psp.py for the main-image metadata.
The 64-byte header layout comes from this disc and its own post-load code
at 0x08a00768/0x08a00694; see games/NPJH50107/OVERLAY-INTAKE.md.

Writes derived text only; never extracts, relocates, lifts or runs code.
"""
import argparse
import collections
import csv
import hashlib
import json
import struct
import sys
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS / "gvg"))
sys.path.insert(0, str(TOOLS / "psprecomp"))
import afsnames  # noqa: E402
import elf_psp  # noqa: E402


class MwoError(ValueError):
    """An unsupported or inconsistent overlay intake input."""


def sha256_file(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def checked_toc(path):
    """Bound the legacy flat-file AFS reader before it allocates/reads."""
    size = path.stat().st_size
    with path.open("rb") as stream:
        head = stream.read(8)
        if len(head) != 8 or head[:4] != b"AFS\x00":
            raise MwoError("missing AFS header")
        count = struct.unpack_from("<I", head, 4)[0]
        table_end = 8 + 8 * count + 8
        if not 1 <= count <= 65536 or table_end > size:
            raise MwoError("AFS count/table is out of bounds")
        stream.seek(table_end - 8)
        names_off, names_size = struct.unpack("<II", stream.read(8))
        if (names_size != count * 48 or names_off < table_end or
                names_off + names_size > size):
            raise MwoError("missing or invalid AFS 48-byte name table")
    rows = afsnames.toc(str(path))
    seen = set()
    spans = [(names_off, names_off + names_size)]
    for name, off, length in rows:
        if not name or name in seen:
            raise MwoError("AFS member names must be nonempty and unique")
        seen.add(name)
        if length < 64 or off < table_end or off + length > size:
            raise MwoError("AFS member %s is out of bounds or too short" % name)
        spans.append((off, off + length))
    spans.sort()
    if any(a[1] > b[0] for a, b in zip(spans, spans[1:])):
        raise MwoError("AFS member/name-table ranges overlap")
    return rows


def parse_header(head, file_size):
    if len(head) < 64 or head[:4] != b"MWo3":
        raise MwoError("missing 64-byte MWo3 header")
    _, ident, base, text_size, data_size, bss_size, ctors_lo, ctors_hi = (
        struct.unpack_from("<8I", head))
    name_bytes = head[32:64]
    if b"\x00" not in name_bytes:
        raise MwoError("unterminated MWo3 member name")
    try:
        name = name_bytes.split(b"\x00", 1)[0].decode("ascii")
    except UnicodeDecodeError as error:
        raise MwoError("MWo3 member name is not ASCII") from error
    if not ident or not name or any(ord(c) < 32 or ord(c) > 126 for c in name):
        raise MwoError("invalid MWo3 ID/name")
    if 64 + text_size + data_size != file_size:
        raise MwoError("MWo3 text/data spans do not cover the AFS member")
    if (not base or (base | text_size | data_size | bss_size |
                     ctors_lo | ctors_hi) & 3 or
            base + file_size + bss_size > 0x100000000):
        raise MwoError("MWo3 address/size is unaligned or overflows")
    if not base <= ctors_lo <= ctors_hi <= base + file_size:
        raise MwoError("MWo3 constructor range is outside the file image")
    return dict(name=name, header_id=ident, load_base=base,
                text_offset=64, text_bytes=text_size,
                data_offset=64 + text_size, data_bytes=data_size,
                bss_bytes=bss_size, ctors_begin=ctors_lo, ctors_end=ctors_hi)


def report(archive, main):
    toc = checked_toc(archive)
    raw_main = main.read_bytes()
    elf = elf_psp.PspElf(raw_main)
    if (elf.type != elf_psp.ET_EXEC or elf.machine != elf_psp.EM_MIPS or
            len(elf.segments) != elf.phnum or len(elf.sections) != elf.shnum):
        raise MwoError("main must have complete fixed-address MIPS ELF tables")
    named = [(i, s) for i, s in enumerate(elf.sections)
             if s.type == 1 and s.flags & 4 and s.name.endswith(".bin")]
    sections = {s.name: (i, s) for i, s in named}
    if len(sections) != len(named) or set(sections) != {n for n, _, _ in toc}:
        raise MwoError("ELF .bin section names differ from the AFS members")
    null_ids = {i for i, s in enumerate(elf.segments) if s.type == 0}
    rows, ids = [], set()
    with archive.open("rb") as stream:
        for index, (name, off, size) in enumerate(toc):
            stream.seek(off)
            row = parse_header(stream.read(64), size)
            ident = row["header_id"]
            if row["name"] != name or ident in ids or ident not in null_ids:
                raise MwoError("MWo3 name/ID differs, repeats or lacks PT_NULL")
            ids.add(ident)
            ph = elf.segments[ident]
            sh_index, sh = sections[name]
            if (ph.filesz != 0 or ph.vaddr != row["load_base"] or
                    ph.memsz != size + row["bss_bytes"] or
                    sh.addr != ph.vaddr or sh.size != 0):
                raise MwoError("MWo3/ELF address, size or empty-section mismatch")
            stream.seek(off)
            digest = hashlib.sha256()
            remaining = size
            while remaining:
                block = stream.read(min(remaining, 1024 * 1024))
                if not block:
                    raise MwoError("AFS member truncated while hashing")
                digest.update(block)
                remaining -= len(block)
            row.update(afs_index=index, afs_offset=off, file_bytes=size,
                       elf_ph_index=ident, elf_sh_index=sh_index,
                       sha256=digest.hexdigest())
            rows.append(row)
    if ids != null_ids:
        raise MwoError("not every ELF PT_NULL has a corresponding MWo3 member")
    banks = collections.defaultdict(list)
    for row in rows:
        banks[row["load_base"]].append(row)
    summary = dict(schema="nimbus.psp-mwo.v1", native_execution_verified=False,
                   archive=dict(file=archive.name, bytes=archive.stat().st_size,
                                sha256=sha256_file(archive)),
                   main=dict(file=main.name, bytes=len(raw_main),
                             sha256=hashlib.sha256(raw_main).hexdigest()),
                   members=len(rows), elf_names_ids_addresses_sizes_match=True,
                   text_bytes=sum(r["text_bytes"] for r in rows),
                   data_bytes=sum(r["data_bytes"] for r in rows),
                   bss_bytes=sum(r["bss_bytes"] for r in rows),
                   nonempty_constructor_ranges=sum(r["ctors_begin"] != r["ctors_end"] for r in rows),
                   banks=[dict(load_base="0x%08x" % base, members=len(group),
                               min_file_bytes=min(r["file_bytes"] for r in group),
                               max_file_bytes=max(r["file_bytes"] for r in group))
                          for base, group in sorted(banks.items())],
                   tools={p.name: sha256_file(p) for p in
                          (Path(__file__).resolve(), Path(afsnames.__file__),
                           Path(elf_psp.__file__))})
    return summary, rows


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("main_elf", type=Path)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args(argv)
    try:
        summary, rows = report(args.archive, args.main_elf)
        args.out.mkdir(parents=True, exist_ok=True)
        with (args.out / "MWO-OVERLAYS.tsv").open("w", newline="", encoding="utf-8") as stream:
            writer = csv.DictWriter(stream, fieldnames=list(rows[0]), delimiter="\t", lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        (args.out / "MWO-REPORT.json").write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    except (OSError, ValueError, struct.error, elf_psp.ElfError) as error:
        parser.exit(1, "mwo_report: %s\n" % error)
    print("MWo3: %d members, %d load banks; ELF name/ID/address/size checks passed" %
          (summary["members"], len(summary["banks"])))


if __name__ == "__main__":
    main()

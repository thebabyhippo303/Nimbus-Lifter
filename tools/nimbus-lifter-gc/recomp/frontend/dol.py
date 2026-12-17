# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""DOL container, from the public WiiBrew format description (DL-1)."""
from dataclasses import dataclass
import struct


@dataclass(frozen=True)
class Section:
    index: int
    address: int
    data: bytes
    executable: bool
    offset: int = 0

    @property
    def end(self):
        return self.address + len(self.data)


@dataclass(frozen=True)
class Image:
    sections: tuple[Section, ...]
    entry: int
    bss_address: int = 0
    bss_size: int = 0

    def read(self, address, size):
        for section in self.sections:
            if section.address <= address and address + size <= section.end:
                start = address - section.address
                return section.data[start:start + size]
        raise ValueError(f"unmapped image range {address:08X}+{size:X}")

    @property
    def text(self):
        return tuple(s for s in self.sections if s.executable)


def load(data: bytes) -> Image:
    if len(data) < 256:
        raise ValueError("truncated DOL header")
    fields = struct.unpack_from(">57I", data)
    sections = []
    intervals = []
    for index in range(18):
        offset, address, size = fields[index], fields[18 + index], fields[36 + index]
        if not size:
            continue
        if offset < 256 or offset + size > len(data):
            raise ValueError(f"DOL section {index}: invalid file bounds")
        if address + size > 1 << 32:
            raise ValueError(f"DOL section {index}: address overflow")
        if index < 7 and (address | size) & 3:
            raise ValueError(f"DOL text {index}: unaligned code")
        if any(address < s.end and s.address < address + size for s in sections):
            raise ValueError("overlapping DOL virtual sections")
        if any(offset < b and a < offset + size for a, b in intervals):
            raise ValueError("overlapping DOL file sections")
        intervals.append((offset, offset + size))
        sections.append(Section(index, address, data[offset:offset + size], index < 7, offset))
    bss, bss_size, entry = fields[54:57]
    if bss + bss_size > 1 << 32:
        raise ValueError("DOL BSS address overflow")
    # BSS can cover holes between initialised sections; do not reject that layout.
    if not any(s.executable and s.address <= entry < s.end and not entry & 3 for s in sections):
        raise ValueError("DOL entry is outside executable sections")
    return Image(tuple(sorted(sections, key=lambda s: s.address)), entry, bss, bss_size)

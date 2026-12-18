# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""ELF data extraction uses section semantics, never nominal BSS file bytes."""

from pathlib import Path
import struct
import tempfile
import unittest

from recomp.tools.export_sagas_registry import _elf_data_symbols


def elf_fixture(*, bss_delta=4, bss_size=4, data_delta=3, data_size=4,
                data_section=".rodata", duplicate=False, duplicate_delta=7, object_type=1):
    """Small ELF64 with a PROGBITS table and a poisoned NOBITS file offset."""
    blob = bytearray(0x500)
    blob[:7] = b"\x7fELF\x02\x01\x01"
    section_headers = 0x300
    struct.pack_into("<Q", blob, 40, section_headers)
    section_name_index = 6 if duplicate else 5
    struct.pack_into("<HHH", blob, 58, 64, 7 if duplicate else 6, section_name_index)

    strings = b"\0enabled\0calls\0"
    names = b"\0.strtab\0.symtab\0.rodata\0.bss\0.dynsym\0.shstrtab\0.text\0"
    enabled_name = strings.index(b"enabled")
    calls_name = strings.index(b"calls")
    blob[0x100:0x100 + len(strings)] = strings
    blob[0x260:0x260 + len(names)] = names
    rodata = bytes.fromhex("10 20 30 40 50 60 70 80 90 a0 b0 c0 d0 e0 f0 01")
    blob[0x220:0x230] = rodata
    # These bytes exist in the file but are not the BSS section's load image.
    blob[0x248:0x258] = b"\xfe" * 16

    symbol_format = "<IBBHQQ"
    struct.pack_into(symbol_format, blob, 0x180 + 24, enabled_name, 1, 0, 4,
                     0x500000 + bss_delta, bss_size)
    struct.pack_into(symbol_format, blob, 0x180 + 48, calls_name, object_type, 0, 3,
                     0x400000 + data_delta, data_size)
    if duplicate:
        struct.pack_into(symbol_format, blob, 0x1D0 + 24, calls_name, 1, 0, 3,
                         0x400000 + duplicate_delta, data_size)

    section_format = "<IIQQQQIIQQ"
    def section(index, name, kind, address, offset, size, *, link=0, entry_size=0):
        struct.pack_into(section_format, blob, section_headers + index * 64,
                         names.index(name.encode()), kind, 0, address, offset, size,
                         link, 0, 1, entry_size)
    section(1, ".strtab", 3, 0, 0x100, len(strings))
    section(2, ".symtab", 2, 0, 0x180, 72, link=1, entry_size=24)
    section(3, data_section, 1, 0x400000, 0x220, 16)
    section(4, ".bss", 8, 0x500000, 0x248, 16)
    if duplicate:
        section(5, ".dynsym", 11, 0, 0x1D0, 48, link=1, entry_size=24)
    section(section_name_index, ".shstrtab", 3, 0, 0x260, len(names))
    return bytes(blob)


class ElfDataTests(unittest.TestCase):
    def read(self, data, names=frozenset(("enabled", "calls")), *, with_sections=False,
             allow_nobits=False):
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "synthetic.so"
            path.write_bytes(data)
            return _elf_data_symbols(path, names, with_sections=with_sections,
                                     allow_nobits=allow_nobits)

    def test_nobits_is_zero_filled_despite_poison_at_nominal_file_offset(self):
        values, sections = self.read(elf_fixture(), with_sections=True, allow_nobits=True)
        self.assertEqual(values["enabled"], b"\0" * 4)
        self.assertEqual(sections["enabled"], 8)
        self.assertEqual(values["calls"], bytes.fromhex("40 50 60 70"))
        self.assertEqual(sections["calls"], 1)

    def test_progbits_uses_section_relative_file_offset(self):
        values = self.read(elf_fixture(data_delta=9, data_size=3), names={"calls"})
        self.assertEqual(values["calls"], bytes.fromhex("a0 b0 c0"))

    def test_required_object_in_code_section_fails_closed(self):
        with self.assertRaisesRegex(ValueError, "not in an initialized data section"):
            self.read(elf_fixture(data_section=".text"), names={"calls"})

    def test_required_nobits_symbol_fails_closed(self):
        with self.assertRaisesRegex(ValueError, "required data symbol is in SHT_NOBITS"):
            self.read(elf_fixture())

    def test_object_must_fit_virtual_section_even_for_nobits(self):
        for data, name in ((elf_fixture(bss_delta=15, bss_size=2), "enabled"),
                           (elf_fixture(data_delta=14, data_size=4), "calls")):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "outside its section"):
                self.read(data, allow_nobits=True)

    def test_conflicting_dynsym_and_symtab_objects_are_rejected(self):
        with self.assertRaisesRegex(ValueError, "conflicting definitions"):
            self.read(elf_fixture(duplicate=True), names={"calls"})

    def test_non_object_symbol_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "not an object"):
            self.read(elf_fixture(object_type=2), names={"calls"})


if __name__ == "__main__":
    unittest.main()

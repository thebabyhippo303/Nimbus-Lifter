# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Modules that run at any address, and finding them on a disc."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / 'nimbus-lifter'))
import modules
import relocatable
from relocatable import BSS, CODE


def tree(folder, body):
    (folder / 'funcs').mkdir()
    (folder / 'funcs/func_81800040.c').write_text(body)
    (folder / 'generated.h').write_text('typedef unsigned u32;\n')
    (folder / 'module.c').write_text('#include "generated.h"\n')
    (folder / 'direct.c').write_text('void (*sagas_dispatch_lookup(u32 address))(CPUState*) {\n}\nint sagas_dispatch(CPUState* ctx, u32 address) {\n}\n')
    (folder / 'dispatch.c').write_text('static int nimbus_try_call(NimbusCPU *cpu, u32 address, unsigned route) {\n}\n')


def module(number=5, bss=0x40):
    """A module with one instruction and one relocation against the main executable."""
    head = struct.pack('>12I', number, 0, 0, 3, 0x48, 0, 0, 2, bss, 0x70, 0x68, 8) + bytes(4) + struct.pack('>3I', 0, 0, 0) + struct.pack('>2I', 32, 32)
    sections = struct.pack('>6I', 0, 0, 0x64 | 1, 4, 0, bss)
    body = head + sections
    body += bytes(0x64 - len(body)) + bytes.fromhex('4E800020') + struct.pack('>2I', 0, 0x70)
    return body + struct.pack('>HBBI', 0, 202, 1, 0) + struct.pack('>HBBI', 0, 203, 0, 0)


class Relocatable(unittest.TestCase):
    def rewrite(self, line, size=0x20000, bss=0x100):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            tree(folder, line + '\n')
            moved = relocatable.apply(folder, CODE, size, BSS, bss)
            return moved, (folder / 'funcs/func_81800040.c').read_text().strip()

    def test_own_addresses_move(self):
        self.assertEqual(self.rewrite('ctx->pc = 0x81800044u;'), (1, 'ctx->pc = (0x81800044u + nimbus_rel_delta);'))
        self.assertEqual(self.rewrite('x = 0x8A000010u;'), (1, 'x = (0x8A000010u + nimbus_rel_bss_delta);'))
        self.assertEqual(self.rewrite('end = 0x81820000u;')[0], 1)              # one past the end: loops compare with it

    def test_everything_else_stays(self):
        for line in ('case 0x81800044u: goto label_81800044;', 'a = t[(0x81800044u - DOLRECOMP_LOOKUP_BASE) >> 2];',
                     'ctx->lr = 0x80045550u;', 'x = 0x81820004u;', 'x = ((u32)(s32)(-32764) << 16);'):
            self.assertEqual(self.rewrite(line), (0, line))

    def test_upper_halves(self):
        # lis loads the half that fits a signed lower half: 0x8180 and 0x8181 and 0x8182 for 128 KiB at 0x81800000
        for page in (0x8180, 0x8181, 0x8182):
            line = f'r = ((u32)(s32)({page - 0x10000}) << 16);'
            self.assertEqual(self.rewrite(line), (1, line.replace(' << 16)', ' << 16) + nimbus_rel_delta)').replace('= (', '= ((', 1)))
        self.assertIn('nimbus_rel_bss_delta', self.rewrite(f'r = ((u32)(s32)({0x8A00 - 0x10000}) << 16);')[1])

    def test_incoming_addresses_are_moved_back(self):
        self.assertEqual(self.rewrite('switch (ctx->pc) {'), (0, 'switch (nimbus_rel_lifted(ctx->pc)) {'))

    def test_unknown_forms_are_refused(self):
        with self.assertRaisesRegex(ValueError, 'cannot move'):
            self.rewrite(f'x = {0x81800044};')
        with self.assertRaisesRegex(ValueError, 'cannot move'):
            self.rewrite(f'x = {0x81800044 - (1 << 32)};')

    def test_another_address_is_refused(self):
        with tempfile.TemporaryDirectory() as tmp:
            tree(Path(tmp), '')
            with self.assertRaises(ValueError):
                relocatable.apply(tmp, 0x80500000, 0x100)


class Finder(unittest.TestCase):
    def test_a_module_and_its_length(self):
        raw = bytes(0x40) + module() + b'\xff' * 64
        self.assertEqual(modules._length(raw, 0x40), len(module()))
        self.assertEqual(modules._length(raw, 0), 0)
        self.assertEqual(modules._length(module()[:-8], 0), 0)                  # cut off

    def test_compressed(self):
        body = module()
        literal = lambda bits, order: b''.join(bytes([bits]) + body[i:i + 8] for i in range(0, len(body), 8))
        yaz = b'Yaz0' + struct.pack('>I', len(body)) + bytes(8) + literal(0xFF, 'msb')
        self.assertEqual(modules._unpack_yaz0(yaz), body)
        self.assertEqual(modules._unpack_yaz0(yaz, 0, 16), body[:16])
        self.assertEqual(modules._unpack_lzss(literal(0xFF, 'lsb'), 0, len(body)), body)
        # copies: "abcabcabca" as three letters and one copy of seven
        self.assertEqual(modules._unpack_yaz0(b'Yaz0' + struct.pack('>I', 10) + bytes(8) + bytes([0b11100000]) + b'abc' + bytes([0x50, 0x02])), b'abcabcabca')
        self.assertEqual(modules._unpack_lzss(bytes([0b00000111]) + b'abc' + bytes([0xEE, 0xF4]), 0, 10), b'abcabcabca')
        self.assertEqual(modules._unpack_yaz0(yaz[:20]), b'')                   # cut off


if __name__ == '__main__':
    unittest.main()

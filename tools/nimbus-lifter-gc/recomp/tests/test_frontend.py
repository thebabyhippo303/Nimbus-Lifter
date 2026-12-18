# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import struct
import unittest
from recomp.frontend import dol,ranges
from recomp.frontend.decode import TABLE,decode,rotate_mask


def image_bytes(words=(0x38600001,0x4E800020)):
    code=struct.pack('>'+str(len(words))+'I',*words)
    data=bytearray(256)+code
    for offset,value in ((0,256),(0x48,0x80001000),(0x90,len(code)),(0xE0,0x80001000)):
        struct.pack_into('>I',data,offset,value)
    return bytes(data)


class FrontendTests(unittest.TestCase):
    def test_dol(self):
        image=dol.load(image_bytes())
        self.assertEqual(image.entry,0x80001000)
        self.assertEqual(image.read(image.entry,4),bytes.fromhex('38600001'))
        for bad in (b'',image_bytes()[:-1]):
            with self.assertRaises(ValueError):dol.load(bad)
    def test_dol_overlap_and_wrap(self):
        for address in (0x80001000,0xFFFFFFFC):
            data=bytearray(image_bytes())+bytes(8)
            for offset,value in ((4,264),(0x4C,address),(0x94,8)):
                struct.pack_into('>I',data,offset,value)
            with self.assertRaises(ValueError):dol.load(data)
    def test_gap_tiling(self):
        image=dol.load(image_bytes((0,)*8))
        symbols=ranges.read_map('80001004 00000008 middle\n80001018 00000004 tail\n')
        tiled=ranges.tile(image,symbols)
        self.assertEqual([(r.start-image.entry,r.end-image.entry,r.kind) for r in tiled],
                         [(0,4,'gap'),(4,12,'map'),(12,24,'gap'),(24,28,'map'),(28,32,'gap')])
    def test_mask_exhaustive(self):
        for begin in range(32):
            for end in range(32):
                expected=0;bit=begin
                while True:
                    expected|=1<<(31-bit)
                    if bit==end:break
                    bit=(bit+1)%32
                self.assertEqual(rotate_mask(begin,end),expected)
    def test_instruction_vectors(self):
        for word,name in ((0x3860FFFF,'addi'),(0x4E800020,'bclr'),(0x7C0802A6,'mfspr'),
                          (0x7C0803A6,'mtspr'),(0x60000000,'ori'),(0xFC000090,'fmr'),
                          (0x1000000C,'psq_lx'),(0x1000004C,'psq_lux'),(0xFC00002A,'fadd')):
            self.assertEqual(decode(word,0x80000000).name,name)
        self.assertEqual(decode(0x7C0802A6,0).spr,8)
        self.assertEqual(decode(0x4BFFFFFC,0x80001000).target,0x80000FFC)
        self.assertEqual(decode(0x4BFFFFFE,0).target,0xFFFFFFFC)
        self.assertTrue(decode(0,0).embedded)
        self.assertTrue(decode(1,0).embedded)
        self.assertTrue(decode(0x03FFFFFF,0).embedded)
        self.assertFalse(decode(0x04040404,0).embedded)
    def test_every_table_row_reachable(self):
        for row in TABLE:
            with self.subTest(name=row.name):self.assertEqual(decode(row.bits,0).name,row.name)


if __name__=='__main__':unittest.main()

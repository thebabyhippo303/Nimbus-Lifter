# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import struct
import unittest
from recomp.frontend.rel import load,link,patch


class RelTests(unittest.TestCase):
    def fixture(self,version):
        data=bytearray(0xC0)
        fields=(1,0,0,2,0x50,0,0,version,0,0x98,0x90,8)
        struct.pack_into('>12I',data,0,*fields)
        data[0x30]=1
        if version>=2:struct.pack_into('>2I',data,0x40,32,32)
        struct.pack_into('>2I',data,0x58,0x81,16)
        struct.pack_into('>2I',data,0x90,0,0x98)
        struct.pack_into('>HBBI',data,0x98,0,202,1,0)
        struct.pack_into('>HBBI',data,0xA0,0,1,0,0x80001234)
        struct.pack_into('>HBBI',data,0xA8,0,203,0,0)
        return bytes(data)
    def test_versions(self):
        for version in (1,2,3):
            source=load(self.fixture(version),0x80500000)
            linked=link(source)
            self.assertEqual(linked.sections[1].data[:4],bytes.fromhex('80001234'))
            self.assertEqual(source.sections[1].data[:4],bytes(4))
    def test_relocations(self):
        for kind,target,expected in ((1,0x81234567,'81234567'),(3,0xABCD,'abcd'),
                                      (4,0x8123ABCD,'abcd'),(5,0x8123ABCD,'8123'),(6,0x8123ABCD,'8124')):
            buffer=bytearray(4);patch(buffer,0,kind,target,0x80001000)
            self.assertEqual(buffer[:len(bytes.fromhex(expected))],bytes.fromhex(expected))
        buffer=bytearray.fromhex('48000001');patch(buffer,0,10,0x80000FFC,0x80001000)
        self.assertEqual(buffer.hex(),'4bfffffd')
        with self.assertRaises(ValueError):patch(bytearray(4),0,10,0x90000000,0x80000000)
        with self.assertRaises(ValueError):patch(bytearray(4),2,1,0,0)
        with self.assertRaises(ValueError):patch(bytearray(4),0,3,0x10000,0)
    def test_malformed(self):
        data=bytearray(self.fixture(3));data[0xA9]=0
        data[0xAA]=0
        with self.assertRaises(ValueError):load(data[:0xAF],0x80500000)
        with self.assertRaises(ValueError):load(self.fixture(3),0x80500001)


if __name__=='__main__':unittest.main()

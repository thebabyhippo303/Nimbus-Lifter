# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import os, struct, sys, unittest
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))
import nid
import elf_psp


def build_elf():
    """Synthetic ET_EXEC: one RWX segment at 0x08800000 containing text,
    nids, strings, stub table, ent table, modinfo."""
    base = 0x08800000
    foff = 0x1000
    # layout inside segment
    code_off = 0
    # text: jal stub0 x2, j stub1, nop
    stub_va = base + 0x100
    text = []
    def jal(t): return 0x0C000000 | ((t >> 2) & 0x3FFFFFF)
    def j(t): return 0x08000000 | ((t >> 2) & 0x3FFFFFF)
    text = [jal(stub_va), jal(stub_va), j(stub_va + 8), 0]
    seg = bytearray(0x400)
    for i, w in enumerate(text):
        struct.pack_into('<I', seg, i * 4, w)
    # stubs at 0x100: two 8-byte stubs
    for i in range(2):
        struct.pack_into('<II', seg, 0x100 + 8 * i, 0x03E00008, 0)
    # nids at 0x120
    nids = [nid.nid_of('sceCtrlReadBufferPositive'), nid.nid_of('sceDisplayWaitVblankStart')]
    for i, n in enumerate(nids):
        struct.pack_into('<I', seg, 0x120 + 4 * i, n)
    seg[0x140:0x140 + 9] = b'sceCtrl\0\0'
    # library stub record at 0x160
    struct.pack_into('<IHHBBHII', seg, 0x160, base + 0x140, 1, 0x11, 5, 0, 2,
                     base + 0x120, base + 0x100)
    # export: resident at 0x200: 2 nids then 2 addrs (module_start, module_info)
    struct.pack_into('<IIII', seg, 0x200, nid.nid_of('module_start'), nid.nid_of('module_info'), base, base + 0x300)
    struct.pack_into('<IHHBBHI', seg, 0x180, 0, 1, 0x8000, 4, 0, 2, base + 0x200)
    # modinfo at 0x300
    struct.pack_into('<HH', seg, 0x300, 0x1000, 0x0101)
    seg[0x304:0x304 + 5] = b'TESTM'
    struct.pack_into('<5I', seg, 0x320, base + 0x7FF0, base + 0x180, base + 0x190, base + 0x160, base + 0x174)
    shstr = b'\0.text\0.rodata.sceModuleInfo\0.shstrtab\0'
    shoff = foff + len(seg) + len(shstr)
    shoff = (shoff + 3) & ~3
    secs = [(0,)*10,
            (1, 1, 6, base, foff, 16, 0, 0, 4, 0),
            (7, 1, 2, base + 0x300, foff + 0x300, 52, 0, 0, 4, 0),
            (30, 3, 0, 0, foff + len(seg), len(shstr), 0, 0, 1, 0)]
    eh = struct.pack('<16sHHIIIIIHHHHHH', b'\x7fELF\x01\x01\x01' + b'\0' * 9, 2, 8, 1, base, 52, shoff,
                     0, 52, 32, 1, 40, len(secs), 3)
    ph = struct.pack('<8I', 1, foff, base, base + 0x300, len(seg), len(seg), 7, 0x1000)
    out = bytearray(eh + ph)
    out += b'\0' * (foff - len(out))
    out += seg + shstr
    out += b'\0' * (shoff - len(out))
    for s in secs:
        out += struct.pack('<10I', *s)
    return bytes(out), nids


class T(unittest.TestCase):
    def test_nid_vector(self):
        self.assertEqual(nid.nid_of('HelloWorld'), 0xC2C18ADB)

    def test_known_nid(self):
        self.assertEqual(nid.nid_of('sceKernelExitGame'), 0x05572A5F)

    def test_parse(self):
        data, nids = build_elf()
        e = elf_psp.PspElf(data).parse()
        self.assertEqual(e.type, 2)
        self.assertEqual(e.machine, 8)
        self.assertEqual(len(e.segments), 1)
        self.assertEqual(e.modinfo.name, 'TESTM')
        self.assertEqual(e.modinfo.attr, 0x1000)
        self.assertEqual(e.modinfo.gp, 0x08807FF0)
        self.assertEqual(len(e.import_libs), 1)
        lib = e.import_libs[0]
        self.assertEqual(lib.name, 'sceCtrl')
        self.assertEqual([i.nid for i in lib.imports], nids)
        self.assertEqual([i.stub_addr for i in lib.imports], [0x08800100, 0x08800108])
        self.assertEqual(len(e.export_libs), 1)
        self.assertIsNone(e.export_libs[0].name)
        self.assertEqual(e.export_libs[0].funcs[0][1], 0x08800000)
        e.count_call_sites()
        self.assertEqual([i.calls for i in lib.imports], [2, 1])

    def test_table(self):
        t = nid.build_table(binary=b'xx sceFooBarBaz\0 sceCtrlPeekBufferPositive\0')
        self.assertEqual(t[nid.nid_of('sceFooBarBaz')], 'sceFooBarBaz')

    def test_size_guess(self):
        data, _ = build_elf()
        self.assertEqual(elf_psp.PspElf(data + b'xxxx').file_size_guess(), len(data))


if __name__ == '__main__':
    unittest.main()

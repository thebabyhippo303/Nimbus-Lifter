#!/usr/bin/env python3
import pathlib, subprocess, sys, tempfile, unittest, zipfile
TOOL = pathlib.Path(__file__).with_name('agb_intake.py')
def rom(code=b'TSTE', maker=b'01', extra=b''):
    r = bytearray(0x200)
    r[0xA0:0xAC] = b'TESTTITLE\0\0\0'; r[0xAC:0xB0] = code; r[0xB0:0xB2] = maker; r[0xB2] = 0x96
    r[0xBD] = (-(sum(r[0xA0:0xBD]) + 0x19)) & 0xFF
    return bytes(r) + extra
def run(*args):
    return subprocess.run([sys.executable, '-I', str(TOOL), *map(str, args)], capture_output=True, text=True)
class IntakeTests(unittest.TestCase):
    def test_zip_writes_intake(self):
        with tempfile.TemporaryDirectory() as t:
            t = pathlib.Path(t); z = t / 'g.zip'
            with zipfile.ZipFile(z, 'w') as w: w.writestr('Game.gba', rom(extra=b'..FLASH512_V131..MultiSio4Sio32Load010528'))
            r = run(z, t / 'games'); self.assertEqual(r.returncode, 0, r.stderr)
            txt = (t / 'games/TSTE01/intake/INTAKE.txt').read_text()
            self.assertIn('Nimbus id TSTE01', txt); self.assertIn('header checksum', txt); self.assertIn(' ok -> ', txt)
            self.assertIn('FLASH512_V131 at 0x', txt); self.assertIn('MultiSio4Sio32Load010528 at 0x', txt)
            self.assertEqual((t / 'games/TSTE01/intake/x/rom.gba').read_bytes()[:0x200], rom())
            self.assertIn('embedded cartridge headers: not scanned', txt)
            self.assertNotEqual(run(z, t / 'games').returncode, 0)  # written once
    def test_embedded_header_and_bare_rfu(self):
        with tempfile.TemporaryDirectory() as t:
            t = pathlib.Path(t); r = bytearray(rom()); r[4:0xA0] = bytes(range(1, 0x9D))
            sub = bytearray(r[:0x200]); sub[0xAC:0xB0] = b'SUBE'; sub[0xC0:0xC4] = (0xea00002e).to_bytes(4, 'little')
            g = t / 'g.gba'; g.write_bytes(bytes(r) + b'xxRFUxx' + bytes(0x1f9) + bytes(sub))
            out = run(g, '--print').stdout
            self.assertIn('embedded cartridge headers: 1: 0x400 SUBE01 +0xC0=ea00002e', out); self.assertIn('RFUxx at 0x202 (possibly data)', out)
    def test_refusals(self):
        with tempfile.TemporaryDirectory() as t:
            t = pathlib.Path(t)
            for name, members in (('two.zip', {'a.gba': rom(), 'b.gba': rom()}), ('dot.zip', {'../a.gba': rom()}),
                                  ('dir.zip', {'d/a.gba': rom()}), ('none.zip', {'a.txt': b'x'}), ('bad.zip', {'a.gba': rom(code=b'\0\0\0\0')})):
                z = t / name
                with zipfile.ZipFile(z, 'w') as w:
                    for n, d in members.items(): w.writestr(n, d)
                r = run(z, '--print'); self.assertNotEqual(r.returncode, 0, name); self.assertIn('agb_intake:', r.stderr)
            self.assertFalse(any(p.name == 'a.gba' for p in t.rglob('*')))
if __name__ == '__main__':
    unittest.main()

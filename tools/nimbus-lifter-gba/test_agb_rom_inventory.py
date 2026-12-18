#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import json, pathlib, struct, subprocess, sys, tempfile, unittest
INV = str(pathlib.Path(__file__).with_name('agb_rom_inventory.py'))
M4A = str(pathlib.Path(__file__).with_name('agb_m4a_walk.py'))
B = 0x08000000


def lz77_literal(data):
    """A valid BIOS LZ77 stream of literals only (one flag byte of 0 per 8 bytes)."""
    out = bytearray([0x10, len(data) & 0xff, len(data) >> 8 & 0xff, len(data) >> 16])
    for i in range(0, len(data), 8):
        out.append(0); out += data[i:i + 8]
    while len(out) % 4:
        out.append(0)
    return bytes(out)


class InventoryTests(unittest.TestCase):
    def test_regions_labels_and_streams(self):
        rom = bytearray(b'\x5a' * 0x4000)                        # filler that is no bin: unaccounted unless claimed
        rom[4:160] = bytes(range(156))                            # a logo that occurs once (the header bin finds embedded copies by it)
        s = lz77_literal(bytes(range(64)))
        rom[0x1000:0x1000 + len(s)] = s
        struct.pack_into('<I', rom, 0x200, B + 0x1000)           # one ROM word points at the stream
        rom[0x3000:0x3040] = b'\x00' * 0x40                       # padding run
        with tempfile.TemporaryDirectory() as tmp:
            t = pathlib.Path(tmp); (t / 'rom.gba').write_bytes(rom)
            (t / 'r1.tsv').write_text('# rom\tbytes\tclass\n%08x\t256\tgame-table\n%08x\t16\tgame-other\n' % (B + 0x2000, B + 0x2080))
            (t / 'r2.tsv').write_text('%08x\t512\tlater-class\n' % (B + 0x2000))   # overlaps r1: the first claim keeps its bytes
            (t / 'labels.tsv').write_text('%08x\tgFirst\n%08x\tgSecond\n' % (B + 0x0, B + 0x2400))
            subprocess.run([sys.executable, '-I', INV, str(t / 'rom.gba'), str(t / 'out'), '--regions', str(t / 'r1.tsv'), str(t / 'r2.tsv'),
                            '--labels', str(t / 'labels.tsv')], check=True, stdout=subprocess.PIPE)
            d = json.loads((t / 'out' / 'summary.json').read_text())
            bins = d['bytes_by_bin']
            self.assertEqual(d['streams_referenced'], 1); self.assertEqual(d['streams_by_kind'], {'lz77': 1})
            self.assertEqual(bins['stream'], len(s)); self.assertEqual(bins['game-table'], 256)
            self.assertEqual(bins['later-class'], 512 - 256); self.assertNotIn('game-other', bins)   # inside game-table already
            self.assertEqual(bins['pointer-word'], 4); self.assertEqual(bins['padding'], 0x40)
            self.assertEqual(bins['cartridge-header'], 192); self.assertEqual(sum(bins.values()), len(rom))
            lab = dict(l.split('\t') for l in (t / 'out' / 'unaccounted_by_label.tsv').read_text().splitlines() if not l.startswith('#'))
            self.assertEqual(sum(int(v) for v in lab.values()), d['unaccounted_bytes'])
            self.assertIn('gSecond', lab)
            subprocess.run([sys.executable, '-I', INV, str(t / 'rom.gba'), str(t / 'out2'), '--no-stream-bin'], check=True, stdout=subprocess.PIPE)
            d2 = json.loads((t / 'out2' / 'summary.json').read_text())
            self.assertEqual(d2['streams_referenced'], 1); self.assertNotIn('stream', d2['bytes_by_bin'])   # listed, not binned


class M4aTests(unittest.TestCase):
    def test_song_voice_sample_track(self):
        rom = bytearray(0x2000)
        tab, hdr, vg, smp, trk = 0x100, 0x200, 0x300, 0x400, 0x600
        struct.pack_into('<IHH', rom, tab, B + hdr, 0, 0)                   # one song; the next entry (zero) ends the table
        struct.pack_into('<BBBBII', rom, hdr, 1, 0, 0, 0, B + vg, B + trk)
        struct.pack_into('<BBBBIBBBBBBBB', rom, vg, 0x00, 60, 0, 0, B + smp, 0, 0, 255, 0, 0, 0, 0, 0)   # voice 0: direct sound
        struct.pack_into('<BBBBIBBBBBBBB', rom, vg + 12, 0x01, 60, 0, 0, 0, 0, 0, 15, 0, 0, 0, 0, 0)       # voice 1: square, unselected
        struct.pack_into('<IIII', rom, smp, 0, 15768 << 10, 0, 100)          # sample header, 100 samples
        track = bytes([0xBD, 0x00, 0xBE, 0x7f, 0xCF, 0x3c, 0x64, 0x90, 0x3e, 0x81, 0xB1])   # VOICE 0, VOL, TIE key vel, W, note via running status
        rom[trk:trk + len(track)] = track
        with tempfile.TemporaryDirectory() as tmp:
            t = pathlib.Path(tmp); (t / 'rom.gba').write_bytes(rom); (t / 'vg.tsv').write_text('%08x\t2\n' % (B + vg))
            subprocess.run([sys.executable, '-I', M4A, str(t / 'rom.gba'), '%08x' % (B + tab), str(t / 'o'), str(t / 'vg.tsv')], check=True, stdout=subprocess.PIPE)
            d = json.loads((t / 'o' / 'summary.json').read_text())
            self.assertEqual((d['songs'], d['samples'], d['sample_bytes'], d['track_bytes']), (1, 1, 16 + 101, len(track)))
            self.assertEqual((d['voices_selected_by_tracks'], d['voice_records']), (1, 2))
            kinds = {l.split('\t')[2] for l in (t / 'o' / 'ranges.tsv').read_text().splitlines() if not l.startswith('#')}
            self.assertEqual(kinds, {'sound-song-table', 'sound-song-header', 'sound-track', 'sound-voice', 'sound-voice-unselected', 'sound-sample'})


if __name__ == '__main__':
    unittest.main()

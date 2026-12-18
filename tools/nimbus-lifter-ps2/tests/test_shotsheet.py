#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Synthetic color blocks only; every temporary PAM/PNG is deleted by the test.
Usage: python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/tests/test_shotsheet.py
Optional audit: --ledger PATH --ledger-time TIMESTAMP_FROM_DATE
Temporary directories live beside this test, never outside the workspace.
No game pictures, source screenshots, build, host, network or subprocess is used.
"""
import argparse
from contextlib import redirect_stderr, redirect_stdout
import io
from pathlib import Path
import runpy
import sys
import tempfile
import unittest
from unittest.mock import patch

from PIL import Image, ImageDraw

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
V = runpy.run_path(str(ROOT / 'MASTER-TOOL-MIRROR/tools/ps2recomp/shotsheet.py'), run_name='shotsheet_test')
G = V['main'].__globals__
LEDGER = None
LEDGER_TIME = None
CREATED = 0
DELETED = 0
TEMP_DIRS = []


class SheetTests(unittest.TestCase):
    def setUp(self):
        self.scratch = tempfile.TemporaryDirectory(prefix='_shotsheet_synthetic_', dir=HERE)
        self.root = Path(self.scratch.name)
        TEMP_DIRS.append(self.root)
        self.artifacts = {}
        self.addCleanup(self.cleanup_scratch)

    def track(self, path, purpose='synthetic input'):
        path = Path(path)
        assert self.root in path.parents and path.is_file()
        self.artifacts.setdefault(path, purpose)
        return path

    def cleanup_scratch(self):
        global CREATED, DELETED
        # Include any unexpected partial output owned by this test before cleanup.
        for path in self.root.rglob('*'):
            if path.is_file():
                self.track(path, 'synthetic test artifact (cleanup census)')
        artifacts = list(self.artifacts.items())
        self.scratch.cleanup()
        assert not self.root.exists(), 'test temp directory was not removed'
        assert all(not path.exists() for path, _ in artifacts), 'test artifact remains'
        CREATED += len(artifacts)
        DELETED += len(artifacts)
        if LEDGER is not None and artifacts:
            rows = []
            for path, purpose in artifacts:
                rows.append((LEDGER_TIME, str(path), 'CREATE ' + purpose + '; owned test temp', 'NONE (new synthetic file)'))
                rows.append((LEDGER_TIME, str(path), 'DELETE own synthetic test file during cleanup', 'NONE (own task scratch only)'))
            rows.append((LEDGER_TIME, str(LEDGER), 'APPEND synthetic fixture creation/deletion rows for ' + self.id(), 'NONE (owner-authorized lane ledger append)'))
            with LEDGER.open('a', encoding='utf-8') as ledger:
                ledger.write(''.join('\t'.join(row) + '\n' for row in rows))

    def raw(self, name, data):
        path = self.root / name
        with path.open('xb') as out:
            out.write(data)
        return self.track(path)

    def pam(self, name, size=(2, 1), mode='RGB', data=None):
        depth = 3 if mode == 'RGB' else 4
        tuple_type = 'RGB' if depth == 3 else 'RGB_ALPHA'
        header = f'P7\nWIDTH {size[0]}\nHEIGHT {size[1]}\nDEPTH {depth}\nMAXVAL 255\nTUPLTYPE {tuple_type}\nENDHDR\n'.encode('ascii')
        if data is None:
            data = bytes((255, 0, 0) if depth == 3 else (255, 0, 0, 255)) * (size[0] * size[1])
        return self.raw(name, header + data)

    def png(self, name, size=(12, 10), mode='RGB', color=(0, 0, 0), rectangles=()):
        image = Image.new(mode, size, color)
        draw = ImageDraw.Draw(image)
        for box, fill in rectangles:
            draw.rectangle(box, fill=fill)
        path = self.root / name
        with path.open('xb') as out:
            image.save(out, format='PNG')
        image.close()
        return self.track(path)

    def test_pam_rgb_pixels(self):
        path = self.pam('rgb.pam', data=bytes((255, 0, 0, 0, 0, 255)))
        with V['read_pam'](path) as image:
            self.assertEqual((image.mode, image.size), ('RGB', (2, 1)))
            self.assertEqual([image.getpixel((x, 0)) for x in range(2)], [(255, 0, 0), (0, 0, 255)])

    def test_pam_rgb_alpha_pixels(self):
        path = self.pam('rgba.pam', mode='RGBA', data=bytes((255, 0, 0, 255, 0, 255, 0, 0)))
        with V['read_pam'](path) as image:
            self.assertEqual(image.mode, 'RGBA')
            self.assertEqual(image.getpixel((1, 0)), (0, 255, 0, 0))

    def test_pam_crlf_comments_reordered_fields_and_inferred_tuple(self):
        header = b'P7\r\n# synthetic\r\nHEIGHT 1\r\nDEPTH 3\r\nWIDTH 1 # inline comment\r\nMAXVAL 255\r\nENDHDR\r\n'
        path = self.raw('comments.pam', header + bytes((1, 2, 3)))
        with V['read_pam'](path) as image:
            self.assertEqual(image.getpixel((0, 0)), (1, 2, 3))

    def test_pam_payload_can_contain_header_marker_bytes(self):
        payload = b'ENDHDR\n!!'
        path = self.pam('marker.pam', size=(3, 1), data=payload)
        with V['read_pam'](path) as image:
            self.assertEqual(image.tobytes(), payload)

    def test_reject_malformed_unsupported_or_incomplete_pam(self):
        base = b'P7\nWIDTH 1\nHEIGHT 1\nDEPTH 3\nMAXVAL 255\nTUPLTYPE RGB\nENDHDR\n'
        cases = [base.replace(b'P7', b'P6') + b'abc', base.replace(b'DEPTH 3', b'DEPTH 1') + b'a',
                 base.replace(b'MAXVAL 255', b'MAXVAL 65535') + b'abc',
                 base.replace(b'TUPLTYPE RGB', b'TUPLTYPE RGB_ALPHA') + b'abc',
                 base.replace(b'WIDTH 1', b'WIDTH 0') + b'abc',
                 base.replace(b'MAXVAL 255\n', b'') + b'abc',
                 base.replace(b'WIDTH 1', b'WIDTH 1\nWIDTH 1') + b'abc',
                 base.replace(b'ENDHDR', b'UNKNOWN field\nENDHDR') + b'abc',
                 base + b'ab', base + b'abcd', base.replace(b'ENDHDR\n', b'')]
        for index, data in enumerate(cases):
            path = self.raw(f'bad{index}.pam', data)
            with self.subTest(index=index), self.assertRaises(ValueError):
                V['read_pam'](path)

    def test_default_oracle_crop_excludes_bars_then_trims_black(self):
        path = self.png('oracle.png', size=(1100, 680), rectangles=[
            ((0, 0, 1099, 21), (255, 255, 255)),
            ((0, 640, 1099, 679), (255, 255, 255)),
            ((30, 40, 129, 99), (255, 0, 0))])
        with V['read_image'](path) as image:
            self.assertEqual(image.size, (100, 60))
            self.assertEqual(image.getpixel((0, 0)), (255, 0, 0))

    def test_configurable_oracle_box(self):
        path = self.png('box.png', size=(20, 20), rectangles=[((8, 7, 11, 10), (0, 255, 0))])
        with V['read_image'](path, 'oracle', (4, 5, 16, 15)) as image:
            self.assertEqual(image.size, (4, 4))
            self.assertEqual(image.getpixel((3, 3)), (0, 255, 0))

    def test_nonblack_and_none_crop_modes(self):
        path = self.png('modes.png', rectangles=[((2, 3, 8, 7), (0, 0, 255))])
        with V['read_image'](path, 'nonblack') as image:
            self.assertEqual(image.size, (7, 5))
        with V['read_image'](path, 'none') as image:
            self.assertEqual(image.size, (12, 10))

    def test_all_black_crop_retains_window_region(self):
        path = self.png('black.png', size=(10, 10))
        with V['read_image'](path, 'oracle', (1, 2, 8, 9)) as image:
            self.assertEqual(image.size, (7, 7))
            self.assertIsNone(image.getbbox())

    def test_rgba_png_bbox_ignores_invisible_color(self):
        path = self.png('alpha.png', size=(8, 6), mode='RGBA', color=(0, 255, 0, 0),
                        rectangles=[((3, 2, 4, 3), (255, 0, 0, 255))])
        with V['read_image'](path, 'nonblack') as image:
            self.assertEqual((image.mode, image.size), ('RGBA', (2, 2)))
            self.assertEqual(image.getpixel((0, 0)), (255, 0, 0, 255))

    def test_invalid_or_nonintersecting_png_box(self):
        path = self.png('small.png', size=(8, 8))
        for box in ((0, 22, 1050, 640), (-1, 0, 8, 8), (0, 0, 0, 8)):
            with self.subTest(box=box), self.assertRaises(ValueError):
                V['read_image'](path, 'oracle', box)

    def test_natural_sort_every_then_last(self):
        for number in (10, 2, 1, 20, 3):
            self.pam(f'f{number}.pam', size=(1, 1))
        selected = V['select_inputs']([str(self.root)], every=2, last=2)
        self.assertEqual([path.name for path in selected], ['f3.pam', 'f20.pam'])

    def test_globs_folders_and_explicit_paths_deduplicate(self):
        first = self.pam('f1.pam')
        second = self.png('f2.png')
        notes = self.raw('notes.txt', b'synthetic notes')
        selected = V['select_inputs']([str(self.root), str(first), str(self.root / 'f*.pam')])
        self.assertEqual(selected, [first, second])
        with self.assertRaises(ValueError):
            V['select_inputs']([str(notes)])

    def test_empty_selection_and_invalid_thinning(self):
        with self.assertRaises(ValueError):
            V['select_inputs']([str(self.root / 'missing*.png')])
        with self.assertRaises(ValueError):
            V['select_inputs']([str(self.root)])
        for every, last in ((0, None), (-1, None), (1, 0)):
            with self.assertRaises(ValueError):
                V['select_inputs']([], every, last)

    def test_mixed_sheet_geometry_scale_padding_and_colors(self):
        red = self.pam('red.pam', size=(8, 4))
        blue = self.png('blue.png', size=(4, 6), color=(0, 0, 255))
        with V['make_sheet']([red, blue], columns=2, scale=.5, label='none', png_crop='none') as sheet:
            self.assertEqual(sheet.size, (8, 3))
            self.assertEqual(sheet.getpixel((1, 1)), (255, 0, 0))
            self.assertEqual(sheet.getpixel((4, 2)), (0, 0, 255))
            self.assertEqual(sheet.getpixel((6, 2)), V['BACKGROUND'])
            self.assertEqual(sheet.getpixel((0, 2)), V['BACKGROUND'])

    def test_rgba_pam_is_composited_on_sheet_background(self):
        path = self.pam('transparent.pam', mode='RGBA', data=bytes((255, 0, 0, 255, 0, 255, 0, 0)))
        with V['make_sheet']([path], columns=1, label='none') as sheet:
            self.assertEqual(sheet.getpixel((0, 0)), (255, 0, 0))
            self.assertEqual(sheet.getpixel((1, 0)), V['BACKGROUND'])

    def test_labels_and_label_strip_placement(self):
        path = self.pam('labels.pam', size=(64, 8))
        for mode, expected in (('name', 'labels.pam'), ('stem', 'labels'), ('index', '3'), ('none', '')):
            self.assertEqual(V['label_for'](path, 2, mode), expected)
        with V['make_sheet']([path], columns=1, label='name') as sheet:
            self.assertEqual(sheet.size, (64, 22))
            self.assertEqual(sheet.getpixel((0, 14)), (255, 0, 0))
            self.assertTrue(any(sheet.getpixel((x, y)) != V['BACKGROUND'] for y in range(14) for x in range(64)))

    def test_cli_writes_selected_synthetic_sheet(self):
        self.pam('f1.pam', size=(8, 4))
        self.png('f2.png', size=(8, 4), color=(0, 0, 255))
        self.pam('f3.pam', size=(8, 4), data=bytes((0, 255, 0)) * 32)
        output = self.root / 'sheet.png'
        with redirect_stdout(io.StringIO()) as out:
            rc = V['main']([str(self.root), '--output', str(output), '--columns', '2', '--scale', '.5',
                            '--label', 'none', '--every', '2', '--last', '1', '--png-crop', 'none'])
        self.track(output, 'synthetic output sheet')
        self.assertEqual(rc, 0)
        self.assertIn('1 shots, 8x2', out.getvalue())
        with Image.open(output) as sheet:
            self.assertEqual((sheet.format, sheet.mode, sheet.size), ('PNG', 'RGB', (8, 2)))
            self.assertEqual(sheet.getpixel((0, 0)), (0, 255, 0))
            self.assertEqual(sheet.getpixel((4, 0)), V['BACKGROUND'])

    def test_existing_output_is_preserved(self):
        source = self.pam('source.pam')
        output = self.png('existing.png')
        before = output.read_bytes()
        with redirect_stderr(io.StringIO()) as err:
            self.assertEqual(V['main']([str(source), '--output', str(output)]), 2)
        self.assertIn('output exists', err.getvalue())
        self.assertEqual(output.read_bytes(), before)

    def test_dry_run_reads_no_pixels_and_writes_no_output(self):
        source = self.pam('source.pam')
        output = self.root / 'preview.png'
        def forbidden(*args, **kwargs):
            raise AssertionError('dry-run tried to read pixels or write a sheet')
        with patch.dict(G, read_image=forbidden, write_sheet=forbidden), redirect_stdout(io.StringIO()) as out:
            self.assertEqual(V['main']([str(source), '--output', str(output), '--dry-run']), 0)
        self.assertIn('no pixels read or files written', out.getvalue())
        self.assertFalse(output.exists())

    def test_invalid_cli_numeric_options(self):
        for option, value in (('--columns', '0'), ('--scale', '0'), ('--scale', 'nan'),
                              ('--scale', 'inf'), ('--every', '0'), ('--last', '-1')):
            with self.subTest(option=option, value=value), redirect_stderr(io.StringIO()):
                with self.assertRaises(SystemExit) as stopped:
                    V['main'](['missing.pam', '--output', str(self.root / 'out.png'), option, value])
                self.assertEqual(stopped.exception.code, 2)

    def test_invalid_output_path_and_box_leave_no_output(self):
        source = self.pam('source.pam')
        for output, extras in ((self.root / 'out.jpg', []), (self.root / 'absent' / 'out.png', []),
                               (self.root / 'out.png', ['--png-box', '-1', '0', '10', '10'])):
            with self.subTest(output=output, extras=extras), redirect_stderr(io.StringIO()):
                self.assertEqual(V['main']([str(source), '--output', str(output), *extras]), 2)
                self.assertFalse(output.exists())


if __name__ == '__main__':
    audit = argparse.ArgumentParser(add_help=False)
    audit.add_argument('--ledger', type=Path)
    audit.add_argument('--ledger-time', help='timestamp from date -Iseconds for this light test run')
    options, remaining = audit.parse_known_args()
    if options.ledger is not None:
        if not options.ledger_time or not options.ledger.is_file():
            audit.error('--ledger needs an existing lane ledger and --ledger-time from date -Iseconds')
        LEDGER, LEDGER_TIME = options.ledger.resolve(), options.ledger_time
    suite = unittest.main(argv=[sys.argv[0], *remaining], verbosity=2, exit=False)
    clean = CREATED == DELETED and all(not path.exists() for path in TEMP_DIRS)
    print(f'Synthetic scratch files: created={CREATED}, deleted={DELETED}; temp folders removed={clean}; ledger={"appended" if LEDGER else "disabled"}')
    sys.exit(0 if suite.result.wasSuccessful() and clean else 1)

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Synthetic checks only. python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/tests/test_vu1round.py

No fixtures or bytecode are written, and no capture, generator, build, host,
network operation, or game input runs. UN5 taught the trap PC / 8 regression.
"""
from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import runpy
import subprocess
import sys
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
TOOL = Path(__file__).resolve().parents[1] / 'vu1round.py'
V = runpy.run_path(str(TOOL), run_name='vu1round_test')
MAIN = V['main']
G = MAIN.__globals__


def config():
    return {
        'tree': '/synthetic/source tree', 'work': '/synthetic/game work',
        'lift': 'lift/a', 'dump': 'vu/dump3', 'cover_dump': 'vu/dump4-new',
        'chains': 'vu/chains.pkl', 'vu0_dump': 'vu/vu0all',
        'vu1_capture': 'vu1cap-new', 'vu0_capture': 'vu0cap-new',
        'capture_globs': ['vu1cap-*'], 'vu0_capture_globs': ['vu0cap-*'],
        'capture_log': 'runs/cap/err.txt', 'check_log': 'runs/chk/err.txt',
        'check_report': 'runs/chk/out.txt', 'pad': 'pads/menu path.pad',
        'frames': 9000, 'generator_flags': ['--efu-zero', '--own-entries'],
        'capture_command': ['{work}/run-wrapper', 'cap', '{frames}', '{pad}', '{capture_core}'],
        'build_command': ['{work}/build-wrapper', '{lift}', '{next_core}'],
        'check_command': ['{work}/run-wrapper', 'chk', '{frames}', '{pad}', '{next_core}'],
        'variables': {'capture_core': 'old-core.so', 'next_core': 'new-core.so'},
    }


class RoundTests(unittest.TestCase):
    def preview(self, cfg=None, extra=()):
        output = io.StringIO()
        def forbidden(*args, **kwargs):
            raise AssertionError('dry-run attempted execution or a write')
        with patch.object(sys, 'stdin', io.StringIO(json.dumps(config() if cfg is None else cfg))), \
             patch.object(G['glob'], 'glob', return_value=[]), \
             patch.object(G['subprocess'], 'Popen', side_effect=forbidden), \
             patch.object(Path, 'write_text', side_effect=forbidden), \
             patch.object(Path, 'write_bytes', side_effect=forbidden), \
             patch.object(Path, 'mkdir', side_effect=forbidden), \
             redirect_stdout(output):
            rc = MAIN(['--config', '-', '--dry-run', *extra])
        self.assertEqual(rc, 0)
        return output.getvalue()

    def test_complete_order_and_command_arguments(self):
        output = self.preview()
        labels = [line[1:-1] for line in output.splitlines() if line.startswith('[')]
        self.assertEqual(labels, list(V['STEPS']))
        commands = [__import__('shlex').split(line[2:]) for line in output.splitlines() if line.startswith('$ ')]
        self.assertEqual(len(commands), 8)
        self.assertIn('NIMBUS_PS2_VU1_AOT_DUMP=/synthetic/game work/vu1cap-new', commands[0])
        self.assertIn('NIMBUS_PS2_VU0_AOT_DUMP=/synthetic/game work/vu0cap-new', commands[0])
        self.assertIn('/synthetic/game work/pads/menu path.pad', commands[0])
        entries, discovery, cover, native, vu0 = commands[1:6]
        self.assertTrue(entries[2].endswith('/MASTER-TOOL-MIRROR/tools/ps2recomp/mkstatic_entries.py'))
        self.assertEqual(discovery.count('--discover'), 2)
        self.assertIn('/synthetic/game work/vu1cap-*', discovery)
        self.assertIn('--own-entries', discovery)
        self.assertEqual(cover[3:], ['/synthetic/game work/vu/chains.pkl',
                                    '/synthetic/game work/vu/dump3',
                                    '/synthetic/game work/vu/dump4-new',
                                    '/synthetic/game work/lift/a/vu1_native.c'])
        self.assertIn('/synthetic/game work/vu/dump4-new', native)
        self.assertNotIn('--discover', native)
        self.assertIn('--vu0', vu0)
        self.assertNotIn('--own-entries', vu0)
        self.assertIn('no files created or changed', output)

    def test_resume_at_every_step(self):
        for index, step in enumerate(V['STEPS']):
            with self.subTest(step=step):
                output = self.preview(extra=['--from', step])
                labels = [line[1:-1] for line in output.splitlines() if line.startswith('[')]
                self.assertEqual(labels, list(V['STEPS'][index:]))

    def test_cli_only_and_overrides(self):
        cfg = config()
        args = []
        for key, value in cfg.items():
            if key == 'variables':
                for name, text in value.items():
                    args += ['--var', name + '=' + text]
            elif key in V['LISTS']:
                option = {'capture_globs': '--capture-glob', 'vu0_capture_globs': '--vu0-capture-glob',
                          'generator_flags': '--generator-flag', 'vu0_flags': '--vu0-flag'}[key]
                args += [option + '=' + item for item in value]
            elif key in V['COMMANDS']:
                args += ['--' + key.replace('_', '-'), __import__('shlex').join(value)]
            else:
                args += ['--' + key.replace('_', '-'), str(value)]
        out = io.StringIO()
        with patch.object(G['glob'], 'glob', return_value=[]), redirect_stdout(out):
            self.assertEqual(MAIN(['--dry-run', *args]), 0)
        self.assertIn('old-core.so', out.getvalue())
        overridden = self.preview(extra=['--frames', '42', '--var', 'next_core=another core.so'])
        self.assertIn(' 42 ', overridden)
        self.assertIn("'another core.so'", overridden)
        self.assertNotIn('9000', overridden)

    def test_matched_captures_sorted_unique(self):
        cfg = {'vu1_capture': '/captures/new', 'capture_globs': ['one', 'two']}
        with patch.object(G['glob'], 'glob', side_effect=[['/captures/z', '/captures/new', '/captures/a'], ['/captures/a']]), \
             patch.object(Path, 'is_dir', return_value=True):
            self.assertEqual(V['captures'](cfg), ['/captures/new', '/captures/a', '/captures/z'])

    def test_jump_pc_units_ignore_resume_and_other_traps(self):
        text = ['LOUD TRAP pc=0x58 ' + V['JUMP'], 'LOUD TRAP pc=0x0058 ' + V['JUMP'],
                'LOUD TRAP pc=0x3ff8 ' + V['JUMP'],
                'LOUD TRAP pc=0x49 VU1 no compiled program',
                'LOUD TRAP pc=0x80 VU1 entry outside the compiled program',
                'resume pc=0x4a', 'LOUD TRAP pc=0x10 ' + V['JUMP'] + ' relay_key=synthetic']
        self.assertEqual(V['jump_targets'](text), {0xb, 0x7ff})

    def test_bad_jump_pc_rejected(self):
        for pc in ('0x59', '0x4000', 'missing'):
            with self.subTest(pc=pc), self.assertRaises(ValueError):
                V['jump_targets'](['LOUD TRAP pc=' + pc + ' ' + V['JUMP']])

    def test_invalid_configs_fail_before_any_command(self):
        cases = []
        for key, value in [('frames', 0), ('frames', True), ('generator_flags', ['--dump=elsewhere']),
                           ('capture_command', ['{unknown}']), ('cover_dump', 'vu/dump3'),
                           ('cover_dump', '.'), ('typo', 'bad'), ('capture_globs', 'not a list')]:
            cfg = config()
            cfg[key] = value
            cases.append(cfg)
        for cfg in cases:
            with self.subTest(cfg=cfg), redirect_stdout(io.StringIO()), \
                 patch.object(sys, 'stderr', io.StringIO()), \
                 patch.object(sys, 'stdin', io.StringIO(json.dumps(cfg))), \
                 patch.object(G['subprocess'], 'Popen') as proc:
                with self.assertRaises(SystemExit) as stopped:
                    MAIN(['--config', '-', '--dry-run'])
                self.assertEqual(stopped.exception.code, 2)
                proc.assert_not_called()

    def test_existing_cover_refused_before_capture(self):
        with patch.object(sys, 'stdin', io.StringIO(json.dumps(config()))), \
             patch.object(Path, 'exists', return_value=True), \
             patch.object(G['subprocess'], 'Popen') as proc, redirect_stdout(io.StringIO()) as out:
            self.assertEqual(MAIN(['--config', '-']), 1)
        self.assertIn('cover_dump exists', out.getvalue())
        proc.assert_not_called()

    def test_failed_command_stops_the_round(self):
        cfg = config()
        cfg['generator_flags'] = []
        def fail(argv, cfg, dry, env=None):
            raise subprocess.CalledProcessError(9, argv)
        with patch.object(sys, 'stdin', io.StringIO(json.dumps(cfg))), \
             patch.dict(G, command=fail), patch.object(G['glob'], 'glob', return_value=[]), \
             patch.object(Path, 'exists', return_value=False), redirect_stdout(io.StringIO()) as out:
            self.assertEqual(MAIN(['--config', '-', '--from', 'static-entries']), 1)
        self.assertIn('[static-entries]', out.getvalue())
        self.assertNotIn('[discover]', out.getvalue())

    def test_output_filter(self):
        with redirect_stdout(io.StringIO()) as out:
            V['say']('safe\nrelay_key=synthetic\nstill safe')
        self.assertEqual(out.getvalue(), 'safe\nstill safe\n')


if __name__ == '__main__':
    unittest.main(verbosity=2)

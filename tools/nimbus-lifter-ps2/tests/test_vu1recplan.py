#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""UN5 text sample and synthetic checks only; no fixture files or bytecode.
Run: python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/tests/test_vu1recplan.py
No host, generator, build, network, record, game, or subprocess is run.
"""
from contextlib import redirect_stdout
import io
from pathlib import Path
import runpy
import sys
import unittest
from unittest.mock import patch

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[4]
V = runpy.run_path(str(ROOT / 'MASTER-TOOL-MIRROR/tools/ps2recomp/vu1recplan.py'), run_name='vu1recplan_test')
SAMPLE = ROOT / 'TTT/UN5_2_2/codex-src/w014-out-sample.txt'


class RecordPlanTests(unittest.TestCase):
    def test_supplied_sample_total_and_plan(self):
        counts = V['parse_report'](SAMPLE.read_text(encoding='utf-8'))
        self.assertEqual(counts[0x14], 1453207)
        self.assertEqual(counts[0x17], 3579403)
        self.assertNotIn(0x15, counts)
        plan = V['make_plan'](counts, 12000, 6000, 1900, 8000)
        self.assertEqual(plan['total_runs'], 5032610)
        self.assertEqual(plan['window_runs'], 796830)
        self.assertEqual((plan['skip'], plan['every'], plan['max']), (2516305, 100, 7969))
        output = V['render_plan'](counts, plan)
        self.assertIn('419.384167 VU1 runs/frame', output)
        self.assertIn('Nominal span: 1900.167 frames; nominal end: 7900.167.', output)
        self.assertIn('ASSUMPTION:', output)
        self.assertIn('NOT VERIFIED:', output)

    def test_all_three_commands_count_and_other_commands_do_not(self):
        counts = V['parse_report']('prefix vif1 cmds: 00:999999 14:10 15:20 17:30 4A:999999 vu1 runs 60 xgkicks 999')
        plan = V['make_plan'](counts, 10, 2, 5, 7)
        self.assertEqual(plan['total_runs'], 60)
        self.assertEqual((plan['skip'], plan['every'], plan['max']), (12, 5, 6))

    def test_large_budget_caps_max_to_window_runs(self):
        plan = V['make_plan']({0x15: 5}, 10, 0, 2, 1000)
        self.assertEqual((plan['skip'], plan['every'], plan['max']), (0, 1, 1))

    def test_one_record_budget(self):
        plan = V['make_plan']({0x17: 1001}, 100, 99, 1, 1)
        self.assertEqual((plan['skip'], plan['every'], plan['max']), (990, 11, 1))

    def test_rounding_budget_invariants(self):
        for total in (1, 7, 101, 5032610, 10 ** 30 + 7):
            for frames in (1, 13, 100):
                for budget in (1, 7, 1500):
                    with self.subTest(total=total, frames=frames, budget=budget):
                        plan = V['make_plan']({0x14: total}, 100, 0, frames, budget)
                        self.assertLessEqual(plan['max'], budget)
                        self.assertGreaterEqual(plan['every'], 1)
                        self.assertGreaterEqual(plan['max'], 1)
                        self.assertGreaterEqual(plan['every'] * plan['max'], plan['window_runs'])
                        self.assertLess((plan['max'] - 1) * plan['every'], plan['window_runs'])

    def test_brief_boot_span_against_sample(self):
        counts = V['parse_report'](SAMPLE.read_text(encoding='utf-8'))
        total = sum(counts.get(op, 0) for op, _ in V['OPS'])
        self.assertEqual(V['decimal_ratio'](7 * 1500 * 12000, total), '25.037')

    def test_frame_window_validation(self):
        invalid = [(0, 0, 1, 1), (10, -1, 1, 1), (10, 0, 0, 1),
                   (10, 0, 1, 0), (10, 9, 2, 1), (10, 10, 1, 1), (True, 0, 1, 1)]
        for args in invalid:
            with self.subTest(args=args), self.assertRaises(ValueError):
                V['make_plan']({0x14: 10}, *args)

    def test_zero_or_invalid_run_counts(self):
        for counts in ({}, {0x00: 1000}, {0x14: 0}, {0x14: -1}, {0x17: True}):
            with self.subTest(counts=counts), self.assertRaises(ValueError):
                V['make_plan'](counts, 10, 0, 5, 10)

    def test_reject_bad_ambiguous_and_missing_summaries(self):
        for text in ('', 'nothing here', 'vif1 cmds:', 'vif1 cmds: 14:1 14:2',
                     'vif1 cmds: 14:-1', 'vif1 cmds: 14:1x', 'vif1 cmds: 0x14:10',
                     'vif1 cmds: 14:1\nvif1 cmds: 17:1'):
            with self.subTest(text=text), self.assertRaises(ValueError):
                V['parse_report'](text)

    def test_sensitive_lines_are_ignored(self):
        counts = V['parse_report']('relay_key=synthetic vif1 cmds: 14:9999\nvif1 cmds: 17:7')
        self.assertEqual(counts, {0x17: 7})

    def test_integer_decimal_rounding(self):
        for numerator, denominator, places, expected in (
            (1, 2, 3, '0.500'), (1999, 2000, 3, '1.000'),
            (1, 3, 6, '0.333333'), (10 ** 30 + 1, 1, 3, str(10 ** 30 + 1) + '.000')):
            with self.subTest(expected=expected):
                self.assertEqual(V['decimal_ratio'](numerator, denominator, places), expected)

    def test_cli_sample(self):
        with redirect_stdout(io.StringIO()) as out:
            rc = V['main']([str(SAMPLE), '--run-frames', '12000', '--start-frame', '6000',
                            '--frames', '1900', '--max-records', '8000'])
        self.assertEqual(rc, 0)
        self.assertIn('NIMBUS_PS2_VU1_RECORD_SKIP=2516305', out.getvalue())
        self.assertIn('NIMBUS_PS2_VU1_RECORD_EVERY=100', out.getvalue())
        self.assertIn('NIMBUS_PS2_VU1_RECORD_MAX=7969', out.getvalue())

    def test_cli_stdin_and_invalid_window(self):
        args = ['-', '--run-frames', '10', '--start-frame', '0', '--frames', '5', '--max-records', '7']
        with patch.object(sys, 'stdin', io.StringIO('vif1 cmds: 14:60')), redirect_stdout(io.StringIO()) as out:
            self.assertEqual(V['main'](args), 0)
        self.assertIn('NIMBUS_PS2_VU1_RECORD_EVERY=5', out.getvalue())
        args[args.index('--frames') + 1] = '11'
        with patch.object(sys, 'stdin', io.StringIO('vif1 cmds: 14:60')), \
             patch.object(sys, 'stderr', io.StringIO()):
            with self.assertRaises(SystemExit) as result:
                V['main'](args)
        self.assertEqual(result.exception.code, 2)

    def test_cli_error_does_not_echo_sensitive_log(self):
        args = ['-', '--run-frames', '10', '--start-frame', '0', '--frames', '5', '--max-records', '7']
        with patch.object(sys, 'stdin', io.StringIO('relay_key=synthetic vif1 cmds: 14:9999')), \
             patch.object(sys, 'stderr', io.StringIO()) as err:
            with self.assertRaises(SystemExit) as result:
                V['main'](args)
        self.assertEqual(result.exception.code, 2)
        self.assertNotIn('relay_key', err.getvalue())
        self.assertNotIn('synthetic', err.getvalue())


if __name__ == '__main__':
    unittest.main(verbosity=2)

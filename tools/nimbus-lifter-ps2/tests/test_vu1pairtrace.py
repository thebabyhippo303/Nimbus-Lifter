#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Synthetic trace/source-pattern checks only; no temp files, compiler or runs.
Usage: python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/tests/test_vu1pairtrace.py
UN5 taught the repeated-PC / vi10 snapshot regression exercised here.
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
V = runpy.run_path(str(ROOT / 'MASTER-TOOL-MIRROR/tools/ps2recomp/vu1pairtrace.py'), run_name='vu1pairtrace_test')
G = V['main'].__globals__

MODEL_SOURCE = r"""
/* decoy static void run_interp(int ignored) { } */
static void run_interp(Ps2Machine* m, Vu1* v, uint32_t start) {
  const char* brace_in_string = "}";
  uint32_t pc = start;
  for (uint64_t steps = 0; steps < 12345; steps++) {
    uint32_t lo, hi;
    p_sync(v); q_sync(v);
  }
}
int main(int argc, char** argv) {
  long runs = 0, bad = 0;
  for (;;) {
    runs++;
    if (bad > 20 && !g_jrt) break;
  }
}
"""
NATIVE_SOURCE = r"""#include "vu1_native_common.h"
int vu1n_synthetic(Ps2Machine* m, Vu1* v, uint32_t pc0) {
  VN_ENTER();
  /* 048: 0000000000000000  synthetic | synthetic */
  synthetic();
  /* 04a: 0000000000000000  synthetic | synthetic */
  synthetic();
}
"""


def row(side, pc, changes=None):
    values = {key: 0 for key in V['REGISTERS']}
    values.update(changes or {})
    return f'VPT {side} pc={pc:03x} ' + ' '.join(f'{key}={value:08x}' for key, value in values.items())


def trace(model, native):
    return '\n'.join(row(side, pc, changes) for side, stream in (('I', model), ('N', native)) for pc, changes in stream)


def compare(model, native):
    a, b = V['parse_trace'](trace(model, native))
    return V['first_difference'](a, b)


class PairTraceTests(unittest.TestCase):
    def test_equal_complete_snapshots(self):
        text = trace([(1, {}), (2, {})], [(1, {}), (2, {})])
        a, b = V['parse_trace'](text)
        self.assertEqual(len(a[0]['registers']), 141)
        self.assertEqual(V['first_difference'](a, b)['kind'], 'equal')
        output, rc = V['analyze'](text)
        self.assertEqual(rc, 0)
        self.assertIn('No register differences in 2 aligned pair snapshots', output)
        self.assertIn('NOT VERIFIED:', output)

    def test_vi_first_difference_and_previous_six_pcs(self):
        model = [(pc, {'vi10': 0xc0}) for pc in range(0x40, 0x4b)]
        native = list(model)
        native[-1] = (0x4a, {'vi10': 0xd0})
        result = compare(model, native)
        self.assertEqual(result['pc'], 0x4a)
        self.assertEqual(result['differences'], [('vi10', 0xc0, 0xd0)])
        self.assertEqual(result['previous_model'], list(range(0x44, 0x4a)))
        output = V['render_difference'](result)
        self.assertIn('vi10: model=000000c0 native=000000d0', output)
        self.assertIn('044 045 046 047 048 049', output)

    def test_float_bits_and_q_p_are_compared(self):
        result = compare([(0x4a, {})], [(0x4a, {'q': 0x3f800000, 'p': 0x80000000, 'vf31.w': 0x7fc00000})])
        self.assertEqual([item[0] for item in result['differences']], ['q', 'p', 'vf31.w'])
        self.assertIn('vf31.w: model=00000000 native=7fc00000', V['render_difference'](result))

    def test_repeated_pc_visits_preserve_execution_order(self):
        model = [(pc, {}) for pc in (1, 2, 1, 2, 1)]
        native = list(model)
        native[3] = (2, {'vi1': 7})
        result = compare(model, native)
        self.assertEqual((result['model_index'], result['native_index'], result['pc']), (3, 3, 2))
        self.assertEqual(result['previous_model'], [1, 2, 1])

    def test_prefix_alignment_is_explicitly_partial(self):
        model = [(pc, {}) for pc in (0x10, 0x11, 0x20, 0x21)]
        native = [(pc, {}) for pc in (0x20, 0x21)]
        result = compare(model, native)
        self.assertEqual((result['model_offset'], result['native_offset']), (2, 0))
        output, rc = V['analyze'](trace(model, native))
        self.assertEqual(rc, 1)
        self.assertIn('partial comparison', output)

    def test_first_control_flow_divergence_does_not_resync(self):
        result = compare([(pc, {}) for pc in (1, 2, 3, 4)], [(pc, {}) for pc in (1, 2, 7, 4)])
        self.assertEqual(result['kind'], 'control-flow')
        self.assertEqual((result['model_pc'], result['native_pc']), (3, 7))
        self.assertEqual(result['pairs_compared'], 2)

    def test_trace_length_is_not_equal(self):
        result = compare([(1, {}), (2, {})], [(1, {})])
        self.assertEqual(result['kind'], 'length')
        _, rc = V['analyze'](trace([(1, {}), (2, {})], [(1, {})]))
        self.assertEqual(rc, 1)

    def test_empty_and_no_common_pc_fail(self):
        with self.assertRaises(ValueError):
            V['first_difference']([], [])
        a, b = V['parse_trace'](trace([(1, {}), (2, {}), (3, {})], [(4, {}), (5, {}), (3, {})]))
        with self.assertRaisesRegex(ValueError, 'no common PC'):
            V['first_difference'](a, b, lookahead=2)

    def test_bad_missing_duplicate_or_out_of_range_trace_fields_fail(self):
        good = row('I', 1)
        for broken in (good.replace(' q=00000000', ''), good + ' q=00000000',
                       good.replace('vi1=00000000', 'vi1=00010000'),
                       good.replace('pc=001', 'pc=800'), good + ' unknown=0',
                       good.replace('p=00000000', 'p=wrong')):
            with self.subTest(broken=broken[:40]), self.assertRaises(ValueError):
                V['parse_trace'](broken + '\n' + row('N', 1))
        with self.assertRaisesRegex(ValueError, 'both model and native'):
            V['parse_trace'](row('I', 1))

    def test_unrelated_and_filtered_lines_are_ignored(self):
        text = 'unrelated output\nrelay_key=synthetic ' + row('I', 99) + '\n' + row('I', 1) + '\n' + row('N', 1)
        a, b = V['parse_trace'](text)
        self.assertEqual([item['pc'] for item in a], [1])
        self.assertEqual([item['pc'] for item in b], [1])
        with redirect_stdout(io.StringIO()) as out:
            V['say']('safe\nrelay_key=synthetic\nstill safe')
        self.assertEqual(out.getvalue(), 'safe\nstill safe\n')

    def test_model_insertion_is_before_pair_work_and_after_run_increment(self):
        patched = V['instrument_diff'](MODEL_SOURCE)
        self.assertEqual(patched.count('VPT I pc='), 1)
        self.assertEqual(patched.count('int g_trace = 0;'), 1)
        self.assertLess(patched.index('VPT I pc='), patched.index('uint32_t lo, hi;'))
        self.assertIn('runs++;\n    g_trace = (runs == g_trace_run);', patched)
        self.assertIn('bad > 20 && !g_jrt && runs >= g_trace_run', patched)
        self.assertIn('getenv("TR")', patched)
        self.assertIn('v->r.vf[nimbus_k].u32[nimbus_l]', patched)
        self.assertIn("fputc('\\n', stderr);", patched)
        self.assertNotIn('g_trace', MODEL_SOURCE)

    def test_model_patterns_ignore_comments_strings_and_line_numbers(self):
        patched = V['instrument_diff']('\n' * 500 + MODEL_SOURCE)
        self.assertEqual(patched.count('VPT I pc='), 1)
        self.assertIn('brace_in_string = "}"', patched)

    def test_model_pattern_absence_or_ambiguity_refuses(self):
        cases = [MODEL_SOURCE.replace('run_interp', 'renamed'),
                 MODEL_SOURCE.replace('steps++', 'steps += 1'),
                 MODEL_SOURCE.replace('runs++;', 'runs += 1;'),
                 MODEL_SOURCE.replace('!g_jrt', '!changed'),
                 MODEL_SOURCE + '\nstatic void run_interp(int duplicate) {}\n']
        for source in cases:
            with self.subTest(source=source[-80:]), self.assertRaisesRegex(ValueError, 'cannot instrument'):
                V['instrument_diff'](source)

    def test_native_pair_hooks_use_locals_and_raw_float_bits(self):
        patched, count = V['instrument_native'](NATIVE_SOURCE)
        self.assertEqual(count, 2)
        self.assertEqual(patched.count('VPT N pc='), 2)
        self.assertLess(patched.index('VPT N pc='), patched.index('/* 048:'))
        self.assertIn('extern int g_trace;', patched)
        self.assertIn('vn_f2bits(q)', patched)
        self.assertIn('vn_f2bits(p)', patched)
        self.assertIn('vn_f2bits(vf[nimbus_k][nimbus_l])', patched)
        self.assertNotIn('VPT ', NATIVE_SOURCE)

    def test_native_missing_changed_markers_and_selective_fast_refuse(self):
        cases = [NATIVE_SOURCE.replace('/* 048:', '/* changed:').replace('/* 04a:', '/* changed:'),
                 NATIVE_SOURCE.replace('04a: 0000000000000000', '04a: bad'),
                 NATIVE_SOURCE.replace('048:', '800:'),
                 '#pragma push_macro("VN_ENTER")\n' + NATIVE_SOURCE]
        for source in cases:
            with self.subTest(source=source[:40]), self.assertRaises(ValueError):
                V['instrument_native'](source)

    def test_build_argv_preserves_flags_and_paths_with_spaces(self):
        plan = {'tree': Path('/synthetic/source tree'), 'flags': ['-ffp-contract=off', '-fsigned-char'],
                'programs': [Path('vu1n_synthetic.c')]}
        commands = V['build_commands'](plan, Path('/synthetic/private work'), 'clang-20')
        self.assertEqual(len(commands), 4)
        self.assertIn('-ffp-contract=off', commands[0])
        self.assertIn('-DNIMBUS_PS2_VU1_MODEL_ID="diff"', commands[0])
        self.assertIn('/synthetic/private work/vu1_native.c', commands[0])
        self.assertIn('/synthetic/private work/vu1n_synthetic.o', commands[-1])
        self.assertEqual(commands[-1][-1], '-lm')

    def test_dry_run_instruments_snapshot_without_any_execution_or_writes(self):
        def fake_snapshot(path):
            return b'-ffp-contract=off -fsigned-char\n' if path.name == 'determinism.flags' else MODEL_SOURCE.encode()
        def forbidden(*args, **kwargs):
            raise AssertionError('dry-run attempted a write, copy, compiler or record execution')
        with patch.dict(G, snapshot=fake_snapshot), patch.object(Path, 'is_dir', return_value=False), \
             patch.object(Path, 'mkdir', side_effect=forbidden), patch.object(Path, 'write_text', side_effect=forbidden), \
             patch.object(G['shutil'], 'copy2', side_effect=forbidden), \
             patch.object(G['tempfile'], 'mkdtemp', side_effect=forbidden), \
             patch.object(G['subprocess'], 'run', side_effect=forbidden), \
             patch.object(G['subprocess'], 'Popen', side_effect=forbidden), redirect_stdout(io.StringIO()) as out:
            rc = V['main'](['--tree', '/synthetic/tree', '--lift', '/synthetic/lift',
                            '--record', '/synthetic/input.vrec', '--run-index', '16',
                            '--program', 'vu1n_synthetic.c', '--temp-parent', '/synthetic/tmp', '--dry-run'])
        self.assertEqual(rc, 0)
        self.assertIn('DRY RUN: no files created or changed', out.getvalue())
        self.assertIn('Model patterns matched:', out.getvalue())
        self.assertIn('TR=16', out.getvalue())
        self.assertIn('validation and other-program enumeration deferred', out.getvalue())

    def test_cli_offline_analysis_and_invalid_program(self):
        with patch.object(sys, 'stdin', io.StringIO(trace([(1, {})], [(1, {'vi1': 1})]))), \
             redirect_stdout(io.StringIO()) as out:
            self.assertEqual(V['main'](['--analyze', '-']), 1)
        self.assertIn('vi1: model=00000000 native=00000001', out.getvalue())
        with redirect_stdout(io.StringIO()) as out:
            self.assertEqual(V['main'](['--tree', '/synthetic/tree', '--lift', '/synthetic/lift',
                                       '--record', '/synthetic/record', '--run-index', '16',
                                       '--program', '../other.c', '--dry-run']), 2)
        self.assertIn('basename', out.getvalue())


if __name__ == '__main__':
    unittest.main(verbosity=2)

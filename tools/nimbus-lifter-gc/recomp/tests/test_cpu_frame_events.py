# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Pure synthetic checks for the opt-in CPU/frame collector; no host/perf launch."""
from recomp.workspace import TOOL_ROOT
import copy
import importlib.util
import os
from pathlib import Path
import sys
import tempfile
import threading
from types import SimpleNamespace
import unittest
from unittest import mock


path = TOOL_ROOT / 'tools/nimbus-bench/cpu_frame_events.py'
spec = importlib.util.spec_from_file_location('nimbus_cpu_frame_events', path)
collector = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = collector
spec.loader.exec_module(collector)


def rows():
    return [{'host_wall_s': 70.0 + index, 'emu_s': 69.0 + index,
             'fields': 4000 + index * 60, 'token': (65500 + index * 60) & 65535,
             'observed_mono_s': 1000.0 + index, 'previous_eof_mono_s': 999.998 + index}
            for index in range(19)]


PERF = '''# started in synthetic fixture
8000.5,msec,task-clock,8000500000,100.00,,
33000000000,,cycles:u,8000500000,100.00,,
86000000000,,instructions:u,8000500000,100.00,,
81000000,,L1-icache-load-misses:u,8000500000,100.00,,
3100000,,iTLB-load-misses:u,8000500000,100.00,,
'''


def receipt():
    hud = rows()
    ack = {'ack': 'ack', 'received_hex': '61636b0a00', 'received_repr': repr(b'ack\n\x00')}
    enabled = ack | {'command': 'enable', 'sent_mono_s': 1000.001, 'ack_mono_s': 1000.003}
    disabled = ack | {'command': 'disable', 'sent_mono_s': 1018.001, 'ack_mono_s': 1018.003}
    window = collector.frame_window(hud)
    values = collector.parse_perf(PERF)
    return {'schema': 1, 'qualified': False, 'measurement_valid': True,
            'scene': collector.SCENE, 'thread_scope': 'host_main_TID_no_inherit',
            'cpu_vendor': 'AuthenticAMD', 'display': ':0', 'cgroup': '0::/nimbus-bench.slice/test',
            'speed_policy': 'cleared_to_default_capped', 'input_script': collector.INPUT,
            'warmup_host_wall_s': 70, 'following_HUD_rows': 18, 'host_pid': 1234, 'host_start_ticks': '5678',
            'core': '/core.so', 'renderer': '/renderer.so', 'host_executable': '/nimbus-host',
            'measurement_source': '/cpu_frame_events.py', 'command': ['/run.sh'],
            'input_sha256': {name: 'a' * 64 for name in
                             ('/core.so', '/renderer.so', '/nimbus-host', '/cpu_frame_events.py', '/run.sh')},
            'perf_command': ['sudo', '-n', '/usr/bin/perf', 'stat', '--delay=-1',
                             '--control=fifo:/control,/ack', '--timeout', str(collector.PERF_TIMEOUT_MS),
                             '--no-inherit', '--no-big-num', '-e', ','.join(collector.EVENTS),
                             '-t', '1234', '-x,', '-o', '/perf.csv'],
            'perf_exit': 0, 'host_exit': 0, 'hud_rows': hud, 'enable': enabled, 'disable': disabled,
            'initial_disable': ack | {'command': 'disable', 'sent_mono_s': 998.0, 'ack_mono_s': 998.01},
            'window': window, 'timing': collector.timing_bounds(hud, enabled, disabled),
            'counters': values, 'perf_csv': PERF,
            'per_frame': {name: row['value'] / window['frames'] for name, row in values.items()}}


class CPUFrameEventsTests(unittest.TestCase):
    def test_hud_uses_pe_tokens_and_preserves_vi_fields_as_diagnostics(self):
        line = '[host] t=70.0s emu=69.2s speed=100% max=450% gpuwait=1/2ms fields=4100 pc=80000000 token=ffdc bp=0'
        row = collector.parse_hud(line)
        self.assertEqual(row['token'], 65500)
        self.assertEqual(row['fields'], 4100)
        self.assertIsNone(collector.parse_hud('[host] stopped: emulated92s'))
        with self.assertRaises(ValueError):
            collector.parse_hud('[host] t=70s token=123456 fields=5')

    def test_wrap_is_summed_at_every_hud_interval(self):
        window = collector.frame_window(rows())
        self.assertEqual(window['frames'], 1080)
        self.assertEqual(window['token_deltas'], [60] * 18)
        self.assertAlmostEqual(window['observed_wall_s'], 18)

    def test_vi_fields_are_not_used_as_the_frame_denominator(self):
        hud = rows()
        for index, row in enumerate(hud):
            row['fields'] = 4000 + index * 61
        window = collector.frame_window(hud)
        self.assertEqual(window['frames'], 1080)
        self.assertEqual(window['VI_fields_delta'], 1098)

    def test_one_percent_emulation_and_bad_field_cadence_cannot_pass(self):
        slow = rows()
        for index, row in enumerate(slow):
            row['emu_s'] = 0.7 + index * 0.01
            row['fields'] = 40 + int(index * 0.5994)
        with self.assertRaisesRegex(ValueError, 'capped'):
            collector.frame_window(slow)
        bad_fields = rows()
        for row in bad_fields:
            row['fields'] = 4000
        with self.assertRaisesRegex(ValueError, 'cadence'):
            collector.frame_window(bad_fields)

    def test_lost_hud_reset_zero_frames_and_late_observation_fail(self):
        bad = []
        bad.append(rows()[:-1])
        gap = rows(); gap[5]['host_wall_s'] += 0.6; bad.append(gap)
        reset = rows(); reset[5]['token'] = (reset[4]['token'] - 1) & 65535; bad.append(reset)
        zero = rows()
        for row in zero: row['token'] = 100
        bad.append(zero)
        late = rows(); late[0]['previous_eof_mono_s'] -= 1; bad.append(late)
        for hud in bad:
            with self.subTest(hud=hud), self.assertRaises(ValueError):
                collector.frame_window(hud)

    def test_all_five_raw_perf_metrics_are_required_and_finite(self):
        values = collector.parse_perf(PERF)
        self.assertEqual(set(values), set(collector.METRICS))
        self.assertEqual(values['cycles']['value'], 33000000000)
        for text in (PERF.replace('8000.5', 'NaN', 1), PERF.replace('33000000000', '<not counted>'),
                     PERF.replace('100.00', '50.00', 1), PERF + PERF,
                     '\n'.join(PERF.splitlines()[:-1])):
            with self.subTest(text=text), self.assertRaises(ValueError):
                collector.parse_perf(text)

    def test_ack_bounds_are_recorded_and_late_or_early_controls_fail(self):
        report = receipt()
        timing = collector.timing_bounds(report['hud_rows'], report['enable'], report['disable'])
        self.assertAlmostEqual(timing['counter_wall_lower_s'], 17.998)
        self.assertAlmostEqual(timing['counter_wall_upper_s'], 18.002)
        self.assertFalse(timing['exact_in_host_frame_synchronization'])
        for key, value in (('sent_mono_s', 999.9), ('ack_mono_s', 1000.5), ('ack', 'unexpected')):
            enabled = report['enable'] | {key: value}
            with self.subTest(key=key), self.assertRaises(ValueError):
                collector.timing_bounds(report['hud_rows'], enabled, report['disable'])

    def test_receipt_checks_denominator_normalization_scope_and_transport_status(self):
        good = receipt()
        window, _, _ = collector.validate_receipt(good)
        self.assertEqual(window['frames'], 1080)
        failures = []
        changed = copy.deepcopy(good); changed['window']['frames'] += 1; failures.append(changed)
        changed = copy.deepcopy(good); changed['per_frame']['cycles'] *= 2; failures.append(changed)
        changed = copy.deepcopy(good); changed['per_frame']['cpu_ms'] = float('inf'); failures.append(changed)
        changed = copy.deepcopy(good); changed['perf_exit'] = 1; failures.append(changed)
        changed = copy.deepcopy(good); changed['host_exit'] = -11; failures.append(changed)
        changed = copy.deepcopy(good); changed['thread_scope'] = 'unknown'; failures.append(changed)
        changed = copy.deepcopy(good); changed['window']['emu_s'] = 0.18; failures.append(changed)
        changed = copy.deepcopy(good); changed['timing']['counter_wall_upper_s'] = 999; failures.append(changed)
        changed = copy.deepcopy(good); changed['counters']['cycles']['value'] += 1; failures.append(changed)
        changed = copy.deepcopy(good); del changed['input_sha256']['/core.so']; failures.append(changed)
        changed = copy.deepcopy(good); changed['perf_command'][13] = '4321'; failures.append(changed)
        changed = copy.deepcopy(good); changed['speed_policy'] = '1_percent'; failures.append(changed)
        changed = copy.deepcopy(good); changed['cgroup'] = '0::/other'; failures.append(changed)
        changed = copy.deepcopy(good); del changed['per_frame']['cycles']; failures.append(changed)
        changed = copy.deepcopy(good); changed['enable']['received_hex'] = '61636b0a'; failures.append(changed)
        for report in failures:
            with self.subTest(report=report), self.assertRaises(ValueError):
                collector.validate_receipt(report)

    def test_control_accepts_observed_canonical_ack_even_in_one_byte_reads_and_rejects_stale(self):
        with tempfile.TemporaryDirectory() as temporary:
            control = collector.PerfControl(Path(temporary))
            observed = []

            def responder():
                read_fd = os.open(control.paths[0], os.O_RDONLY)
                write_fd = os.open(control.paths[1], os.O_WRONLY)
                try:
                    observed.append(os.read(read_fd, 128))
                    os.write(write_fd, b'ack\n\x00')
                finally:
                    os.close(read_fd); os.close(write_fd)

            thread = threading.Thread(target=responder, daemon=True)
            thread.start()
            try:
                actual_read = os.read
                def fragmented_read(fd, count):
                    return actual_read(fd, 1 if fd == control.ack else count)
                with mock.patch.object(collector.os, 'read', side_effect=fragmented_read):
                    result = control.command('enable', SimpleNamespace(poll=lambda: None), 1)
                thread.join(1)
                self.assertEqual(observed, [b'enable\n'])
                self.assertEqual(result['ack'], 'ack')
                self.assertEqual(result['received_hex'], '61636b0a00')
                self.assertGreaterEqual(result['ack_mono_s'], result['sent_mono_s'])
                os.write(control.ack, b'ack\n\x00')
                with self.assertRaisesRegex(ValueError, 'stale'):
                    control.command('disable', SimpleNamespace(poll=lambda: None), 1)
            finally:
                control.close()

    def test_control_rejects_trailing_garbage_and_incomplete_unobserved_ack(self):
        for response in (b'ack\n\x00garbage', b'ack\n', b'ack\n\x00ack\n\x00'):
            with self.subTest(response=response), tempfile.TemporaryDirectory() as temporary:
                control = collector.PerfControl(Path(temporary))
                def responder():
                    read_fd = os.open(control.paths[0], os.O_RDONLY)
                    try:
                        os.read(read_fd, 128)
                        os.write(control.ack, response)
                    finally:
                        os.close(read_fd)
                thread = threading.Thread(target=responder, daemon=True)
                thread.start()
                try:
                    with self.assertRaises(ValueError):
                        control.command('enable', SimpleNamespace(poll=lambda: None), 0.1)
                    thread.join(1)
                    self.assertEqual(control.exchanges[-1]['received_hex'], response.hex())
                finally:
                    control.close()


if __name__ == '__main__':
    unittest.main()

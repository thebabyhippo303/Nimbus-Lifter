# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import json
from pathlib import Path
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from recomp.tests.game_gate import (DEFAULT_MAX_LOG_BYTES, assess_result, capture_process,
                                    file_sha256, recording_card_input, resolve_host_runner, run)


class GameGateReportTests(unittest.TestCase):
    def setUp(self):
        self.expected = "0123456789abcdef"
        self.hashes = {
            "core": {"path": "/core.so", "sha256": "a" * 64},
            "recording": {"path": "/run.nimrec", "sha256": "b" * 64},
            "host_runner": {"path": "/sagas-host", "sha256": "c" * 64},
            "run_script": {"path": "/run.sh", "sha256": "d" * 64},
        }
        self.log = (
            "[replay] /run/seg-001.nimrec: from boot, ends at field 4800\n"
            f"[replay] field 4800 RAM hash {self.expected}\n"
            "[host] stopped: emulated 82.17s in 14.06s\n"
        )

    def report(self, **changes):
        values = {
            "log_text": self.log,
            "process_exit": 0,
            "timed_out": False,
            "expected_ram_hash": self.expected,
            "hashes": self.hashes,
            "wall_seconds": 14.06,
        }
        values.update(changes)
        return assess_result(**values)

    def test_matching_completed_replay_qualifies_headless_ram_gate(self):
        report = self.report()
        self.assertTrue(report["pass"])
        self.assertTrue(report["qualified"])
        self.assertEqual(report["final_ram_hash"], self.expected)
        self.assertEqual(report["expected_ram_hash"], self.expected)
        self.assertEqual(report["final_ram_field"], 4800)
        self.assertEqual(report["elapsed"]["host_seconds"], 14.06)
        self.assertIn("no renderer", report["scope"])

    def test_reference_recording_is_completed_but_not_a_qualified_pass(self):
        report = self.report(expected_ram_hash=None, reference_requested=True)
        self.assertTrue(report["completed"])
        self.assertTrue(report["reference_recorded"])
        self.assertFalse(report["qualified"])
        self.assertFalse(report["pass"])
        self.assertEqual(report["errors"], [])

    def test_timeout_missing_ram_and_missing_stop_fail(self):
        timed_out = self.report(timed_out=True)
        self.assertFalse(timed_out["pass"])
        self.assertIn("replay timed out", timed_out["errors"])

        missing_ram = self.report(log_text=(
            "[replay] /run/seg-001.nimrec: from boot, ends at field 4800\n"
            "[host] stopped: emulated 82.17s in 14.06s\n"))
        self.assertFalse(missing_ram["completed"])
        self.assertIn("final RAM hash is missing", missing_ram["errors"])

        missing_stop = self.report(log_text=(
            "[replay] /run/seg-001.nimrec: from boot, ends at field 4800\n"
            f"[replay] field 4800 RAM hash {self.expected}\n"))
        self.assertFalse(missing_stop["completed"])
        self.assertIn("host stopped marker is missing", missing_stop["errors"])

    def test_capture_abort_blocks_qualification_even_with_valid_prefix(self):
        report = self.report(output_limited=True, capture_error="output exceeded limit",
                             log_bytes=4096, max_log_bytes=4096)
        self.assertFalse(report["pass"])
        self.assertFalse(report["completed"])
        self.assertTrue(report["capture_aborted"])
        self.assertTrue(any("capture limit" in error for error in report["errors"]))

    def test_capture_process_bounds_a_real_synthetic_writer(self):
        with tempfile.TemporaryFile(mode='w+b') as log:
            result = capture_process(
                [sys.executable, '-c',
                 'import sys,time; sys.stdout.buffer.write(b"x"*1000000); sys.stdout.flush(); time.sleep(5)'],
                cwd=Path.cwd(), env={}, log_file=log, timeout=5, max_log_bytes=4096)
            log.flush()
            self.assertTrue(result['output_limited'])
            self.assertFalse(result['timed_out'])
            self.assertTrue(result['capture_error'])
            self.assertEqual(result['log_bytes'], 4096)
            self.assertLessEqual(log.tell(), 4096)
            self.assertIsNotNone(result['process_exit'])

    def test_capture_process_timeout_terminates_and_reaps_synthetic_child(self):
        with tempfile.TemporaryFile(mode='w+b') as log:
            result = capture_process(
                [sys.executable, '-c',
                 'import sys,time; print("prefix",flush=True); time.sleep(30)'],
                cwd=Path.cwd(), env={}, log_file=log, timeout=0.2,
                max_log_bytes=DEFAULT_MAX_LOG_BYTES)
            log.flush()
            self.assertTrue(result['timed_out'])
            self.assertFalse(result['output_limited'])
            self.assertTrue(result['capture_error'])
            self.assertIsNotNone(result['process_exit'])
            self.assertLessEqual(log.tell(), DEFAULT_MAX_LOG_BYTES)

    def test_ram_mismatch_and_wrong_final_field_fail(self):
        mismatch = self.report(log_text=(
            "[replay] /run/seg-001.nimrec: from boot, ends at field 4800\n"
            "[replay] field 4800 RAM hash fedcba9876543210\n"
            "[host] stopped: emulated 82.17s in 14.06s\n"))
        self.assertFalse(mismatch["pass"])
        self.assertIn("final RAM hash does not match expected RAM hash", mismatch["errors"])

        wrong_field = self.report(log_text=(
            "[replay] /run/seg-001.nimrec: from boot, ends at field 4800\n"
            f"[replay] field 4799 RAM hash {self.expected}\n"
            "[host] stopped: emulated 82.17s in 14.06s\n"))
        self.assertFalse(wrong_field["completed"])
        self.assertIsNone(wrong_field["final_ram_hash"])
        self.assertIn("final RAM hash field does not match advertised ending field", wrong_field["errors"])


class GameGateHostResolutionTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.host = self.root / 'host'
        self.host.mkdir()

    def tearDown(self):
        self.temporary.cleanup()

    def binary(self, name, *, executable=True):
        path = self.host / name
        path.write_bytes(name.encode())
        path.chmod(0o755 if executable else 0o644)
        return path

    def test_nonempty_nimbus_override_precedes_legacy_override(self):
        nimbus = self.binary('chosen-nimbus')
        legacy = self.binary('chosen-legacy')
        self.assertEqual(resolve_host_runner(self.host, {
            'NIMBUS_HOST_BIN': './chosen-nimbus', 'SAGAS_HOST_BIN': str(legacy)}), nimbus)
        self.assertEqual(resolve_host_runner(self.host, {
            'NIMBUS_HOST_BIN': '', 'SAGAS_HOST_BIN': './chosen-legacy'}), legacy)

    def test_default_new_binary_and_old_only_fallback(self):
        legacy = self.binary('sagas-host')
        self.assertEqual(resolve_host_runner(self.host, {}), legacy)
        nimbus = self.binary('nimbus-host', executable=False)
        self.assertEqual(resolve_host_runner(self.host, {}), legacy)
        nimbus.chmod(0o755)
        self.assertEqual(resolve_host_runner(self.host, {}), nimbus)

    def test_symlink_alias_resolves_to_the_actual_binary_and_bad_override_fails(self):
        nimbus = self.binary('nimbus-host')
        (self.host / 'sagas-host').symlink_to('nimbus-host')
        self.assertEqual(resolve_host_runner(self.host, {'SAGAS_HOST_BIN': './sagas-host'}), nimbus)
        with self.assertRaises(FileNotFoundError):
            resolve_host_runner(self.host, {'NIMBUS_HOST_BIN': './missing', 'SAGAS_HOST_BIN': './sagas-host'})

    def test_bare_host_override_uses_path_relative_to_run_script_directory(self):
        command_dir = self.host / 'commands'
        command_dir.mkdir()
        binary = command_dir / 'custom-host'
        binary.write_bytes(b'owned synthetic host')
        binary.chmod(0o755)
        self.assertEqual(resolve_host_runner(self.host, {
            'NIMBUS_HOST_BIN': 'custom-host', 'PATH': 'commands'}), binary)

    def test_receipt_hash_and_launched_runner_use_the_same_pinned_target(self):
        nimbus = self.binary('nimbus-host')
        self.binary('other-host')
        (self.host / 'sagas-host').symlink_to('nimbus-host')
        (self.host / 'run.sh').write_text('#!/bin/sh\n')
        core, recording = self.root / 'core.so', self.root / 'run.nimrec'
        core.write_bytes(b'owned synthetic core')
        recording.write_bytes(b'owned synthetic recording')
        expected = '0123456789abcdef'
        args = SimpleNamespace(host_root=self.host, core=core, recording=recording,
                               record_reference=False, hybrid='off', expected_ram=expected,
                               out=self.root / 'evidence', timeout=1)

        def launch(command, *, cwd, env, log_file, timeout, max_log_bytes):
            self.assertEqual(env['NIMBUS_HOST_BIN'], str(nimbus))
            self.assertNotIn('--graphics', command)
            alias = self.host / 'sagas-host'
            alias.unlink()
            alias.symlink_to('other-host')
            log_file.write((
                '[replay] synthetic: from boot, ends at field 4\n'
                f'[replay] field 4 RAM hash {expected}\n'
                '[host] stopped: emulated 1.0s in 1.0s\n').encode())
            return {"process_exit": 0, "timed_out": False, "output_limited": False,
                    "capture_error": None, "log_bytes": 100}

        with patch.dict('os.environ', {'SAGAS_HOST_BIN': './sagas-host'}, clear=True), \
             patch('recomp.tests.game_gate.capture_process', side_effect=launch):
            self.assertEqual(run(args), 0)
        receipt = json.loads((args.out / 'receipt.json').read_text())
        self.assertEqual(receipt['hashes']['host_runner'], {
            'path': str(nimbus), 'sha256': file_sha256(nimbus)})
        self.assertTrue(receipt['qualified'])
        self.assertEqual(receipt['gate'], 'headless-game-ram')
        self.assertNotIn('renderer', receipt['hashes'])

    def test_explicit_profile_pins_resolved_path_and_hash_and_mutation_fails(self):
        self.binary('nimbus-host')
        (self.host / 'run.sh').write_text('#!/bin/sh\n')
        core, recording = self.root / 'core.so', self.root / 'run.nimrec'
        core.write_bytes(b'owned synthetic core')
        recording.write_bytes(b'owned synthetic recording')
        profile = self.root / 'host.conf'
        alias = self.root / 'selected.conf'
        alias.symlink_to(profile.name)
        expected = '0123456789abcdef'
        for mutate in (False, True):
            with self.subTest(mutate=mutate):
                profile.write_text('game_id = GZEE70\n')
                before_hash = file_sha256(profile)
                args = SimpleNamespace(host_root=self.host, core=core, recording=recording,
                                       record_reference=False, hybrid='on', expected_ram=expected,
                                       out=self.root / ('mutated' if mutate else 'stable'), timeout=1,
                                       profile=alias)

                def launch(command, *, cwd, env, log_file, timeout, max_log_bytes):
                    self.assertEqual(env['NIMBUS_PROFILE'], str(profile))
                    self.assertNotIn('HY_DISABLE', env)
                    if mutate:
                        profile.write_text('game_id = OTHER\n')
                    log_file.write((
                        '[replay] synthetic: from boot, ends at field 4\n'
                        f'[replay] field 4 RAM hash {expected}\n'
                        '[host] stopped: emulated 1.0s in 1.0s\n').encode())
                    return {"process_exit": 0, "timed_out": False, "output_limited": False,
                            "capture_error": None, "log_bytes": 100}

                with patch.dict('os.environ', {'NIMBUS_PROFILE': '/wrong.conf', 'HY_DISABLE': 'all'}, clear=True), \
                     patch('recomp.tests.game_gate.capture_process', side_effect=launch):
                    self.assertEqual(run(args), 1 if mutate else 0)
                receipt = json.loads((args.out / 'receipt.json').read_text())
                self.assertEqual(receipt['hashes']['profile'], {'path': str(profile), 'sha256': before_hash})
                self.assertEqual(receipt['qualified'], not mutate)
                if mutate:
                    self.assertTrue(any('profile' in error and 'bytes changed' in error for error in receipt['errors']))

    def test_graphics_pins_resolved_renderer_and_rejects_hash_drift(self):
        self.binary('nimbus-host')
        (self.host / 'run.sh').write_text('#!/bin/sh\n')
        core, recording = self.root / 'core.so', self.root / 'run.nimrec'
        core.write_bytes(b'owned synthetic core')
        recording.write_bytes(b'owned synthetic recording')
        renderer = self.root / 'graphics backend.so'
        alias = self.root / 'chosen renderer.so'
        alias.symlink_to(renderer.name)
        expected = '0123456789abcdef'
        for mutate in (False, True):
            with self.subTest(mutate=mutate):
                renderer.write_bytes(b'owned synthetic renderer')
                before_hash = file_sha256(renderer)
                args = SimpleNamespace(host_root=self.host, core=core, recording=recording,
                                       record_reference=False, hybrid='on', expected_ram=expected,
                                       out=self.root / ('renderer-mutated' if mutate else 'renderer-stable'),
                                       timeout=1, graphics=alias)

                def launch(command, *, cwd, env, log_file, timeout, max_log_bytes):
                    self.assertEqual(command.count('--graphics'), 1)
                    self.assertEqual(command[command.index('--graphics') + 1], str(renderer))
                    if mutate:
                        renderer.write_bytes(b'changed synthetic renderer')
                    log_file.write((
                        '[replay] synthetic: from boot, ends at field 4\n'
                        f'[replay] field 4 RAM hash {expected}\n'
                        '[host] stopped: emulated 1.0s in 1.0s\n').encode())
                    return {"process_exit": 0, "timed_out": False, "output_limited": False,
                            "capture_error": None, "log_bytes": 100}

                with patch.dict('os.environ', {}, clear=True), \
                     patch('recomp.tests.game_gate.capture_process', side_effect=launch):
                    self.assertEqual(run(args), 1 if mutate else 0)
                receipt = json.loads((args.out / 'receipt.json').read_text())
                self.assertEqual(receipt['hashes']['renderer'], {'path': str(renderer), 'sha256': before_hash})
                self.assertEqual(receipt['qualified'], not mutate)
                self.assertEqual(receipt['gate'], 'game-ram')
                self.assertTrue(receipt['graphics_requested'])
                self.assertIn('no renderer-loading', receipt['scope'])
                if mutate:
                    self.assertTrue(any('renderer' in error and 'bytes changed' in error for error in receipt['errors']))

    def test_explicit_iso_is_last_and_genuine_recording_card_changes_fail(self):
        self.binary('nimbus-host')
        (self.host / 'run.sh').write_text('#!/bin/sh\n')
        core, recording = self.root / 'core.so', self.root / 'run.nimrec'
        core.write_bytes(b'owned synthetic core')
        card, card_alias = self.root / 'original.card.zst', self.root / 'card alias.zst'
        other_card = self.root / 'other.card.zst'
        other_card.write_bytes(b'other synthetic card')
        recording.write_bytes(b'NIMREC 1\nstart boot\ncard card alias.zst\n---\n\x00\xff')
        iso, iso_alias = self.root / 'disc input.iso', self.root / 'selected.iso'
        iso_alias.symlink_to(iso.name)
        renderer = self.root / 'renderer.so'
        renderer.write_bytes(b'owned synthetic renderer')
        expected = '0123456789abcdef'
        for mutation in (None, 'iso', 'recording_card', 'card_alias'):
            with self.subTest(mutation=mutation):
                iso.write_bytes(b'owned synthetic disc')
                card.write_bytes(b'owned synthetic card')
                if card_alias.is_symlink():
                    card_alias.unlink()
                card_alias.symlink_to(card.name)
                before_iso, before_card = file_sha256(iso), file_sha256(card)
                args = SimpleNamespace(host_root=self.host, core=core, recording=recording,
                                       record_reference=False, hybrid='on', expected_ram=expected,
                                       out=self.root / ('fixture-' + str(mutation)), timeout=1,
                                       graphics=renderer, iso=iso_alias)

                def launch(command, *, cwd, env, log_file, timeout, max_log_bytes):
                    self.assertEqual(command[-2:], ['--iso', str(iso)])
                    self.assertLess(command.index('--graphics'), command.index('--iso'))
                    if mutation == 'iso':
                        iso.write_bytes(b'changed synthetic disc')
                    elif mutation == 'recording_card':
                        card.write_bytes(b'changed synthetic card')
                    elif mutation == 'card_alias':
                        card_alias.unlink()
                        card_alias.symlink_to(other_card.name)
                    log_file.write((
                        '[replay] synthetic: from boot, ends at field 4\n'
                        f'[replay] field 4 RAM hash {expected}\n'
                        '[host] stopped: emulated 1.0s in 1.0s\n').encode())
                    return {"process_exit": 0, "timed_out": False, "output_limited": False,
                            "capture_error": None, "log_bytes": 100}

                with patch.dict('os.environ', {}, clear=True), \
                     patch('recomp.tests.game_gate.capture_process', side_effect=launch):
                    self.assertEqual(run(args), 0 if mutation is None else 1)
                receipt = json.loads((args.out / 'receipt.json').read_text())
                self.assertEqual(receipt['hashes']['iso'], {'path': str(iso), 'sha256': before_iso})
                self.assertEqual(receipt['hashes']['recording_card'], {'path': str(card), 'sha256': before_card})
                self.assertEqual(receipt['qualified'], mutation is None)
                if mutation is not None:
                    self.assertTrue(any('bytes changed' in error for error in receipt['errors']))


class GameGateRecordingHeaderTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.recording = Path(self.temporary.name) / 'seg-001.nimrec'

    def test_header_uses_relative_card_and_stops_before_binary_records(self):
        self.recording.write_bytes(b'NIMREC 1\nstart boot\ncard cards/start.card.zst\n---\n\xff\x00card ignored\n')
        self.assertEqual(recording_card_input(self.recording), self.recording.parent / 'cards/start.card.zst')
        self.recording.write_bytes(b'owned non-NIMREC synthetic fixture')
        self.assertIsNone(recording_card_input(self.recording))

    def test_malformed_ambiguous_and_unbounded_headers_are_rejected(self):
        malformed = (
            b'NIMREC 2\ncard c\n---\n',
            b'NIMREC 1\ncard a\ncard b\n---\n',
            b'NIMREC 1\ncard \n---\n',
            b'NIMREC 1\ncard none\n---\n',
            b'NIMREC 1\ncard /absolute.card\n---\n',
            b'NIMREC 1\ncard\ta\n---\n',
            b'NIMREC 1\ncard a\x00b\n---\n',
            b'NIMREC 1\ncard a\r\n---\n',
            b'NIMREC 1\n---\n',
            b'NIMREC 1\ncard a\n',
            b'NIMREC 1\ncard a\n---extra\n',
            b'NIMREC 1\n' + b'x' * 1399 + b'\ncard a\n---\n',
            b'NIMREC 1\n' + b'comment\n' * 10000 + b'card a\n---\n',
        )
        for header in malformed:
            with self.subTest(prefix=header[:60]):
                self.recording.write_bytes(header)
                with self.assertRaises(ValueError):
                    recording_card_input(self.recording)


if __name__ == "__main__":
    unittest.main()

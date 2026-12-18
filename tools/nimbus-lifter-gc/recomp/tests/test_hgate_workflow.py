# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Exercise hgate with a fake transport and fake gate; never run SSH or a game."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest


TOOLS = Path(__file__).resolve().parents[3]


class HGateWorkflowTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.home = Path(self.temporary.name)
        mirror = self.home / 'nimbus/MASTER-TOOL-MIRROR'
        self.tool = mirror / 'MASTER-TOOL-MIRROR/tools/nimbus-remote'
        self.tool.mkdir(parents=True)
        self.script = self.tool / 'hgate.sh'
        shutil.copyfile(TOOLS / 'MASTER-TOOL-MIRROR/tools/nimbus-remote/hgate.sh', self.script)
        (mirror / 'bootstrap').mkdir()
        shutil.copyfile(TOOLS / 'bootstrap/snapshot.py', mirror / 'bootstrap/snapshot.py')
        gate = mirror / 'tools/recomp/tests/game_gate.py'
        gate.parent.mkdir(parents=True)
        shutil.copyfile(TOOLS / 'tools/recomp/tests/game_gate.py', gate)
        base = self.home / 'sagas-gpu-test'
        for relative in ('nimbus/package/run.sh', 'nimbus/package/nimbus-host',
                         'sagas-gpu-test/comparison-20261020/Sagas-original.iso'):
            path = self.home / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('owned synthetic input')
            path.chmod(0o755)
        profile = self.home / 'nimbus/games/GZEE70/host.conf'
        profile.parent.mkdir(parents=True)
        profile.write_text('game_id = GZEE70\n')
        for name in ('gate', 'train-rec2', 'heavy-fight'):
            directory = base / 'bench-recordings' / name
            directory.mkdir(parents=True)
            for file in ('seg-001.nimrec', 'seg-001.card.zst'):
                (directory / file).write_bytes(b'owned synthetic recording input')
        self.core = base / 'core with spaces; literal/core.so'
        self.core.parent.mkdir(parents=True)
        self.core.write_bytes(b'owned synthetic core')
        self.alias = base / 'core alias.so'
        self.alias.symlink_to(self.core)
        self.capture = self.home / 'rrun.json'
        self.calls = self.home / 'gate-calls.jsonl'
        fake_gate = self.home / 'fake-gate.py'
        fake_gate.write_text('''import json, os, pathlib, sys
with open(os.environ['HGATE_CALLS'], 'a') as out:
    out.write(json.dumps({'args': sys.argv[1:], 'host': os.environ['NIMBUS_HOST_BIN']}) + '\\n')
out = pathlib.Path(sys.argv[sys.argv.index('--out') + 1])
out.mkdir(parents=True)
(out / 'receipt.json').write_text('{}')
sys.exit(1 if 'train-rec2' in sys.argv[sys.argv.index('--recording') + 1] else 0)
''')
        rrun = self.tool / 'rrun.py'
        rrun.write_text(f'#!{sys.executable}\n' + '''import json, os, subprocess, sys
with open(os.environ['HGATE_CAPTURE'], 'w') as out:
    json.dump({'args': sys.argv[1:], 'host': os.environ['NIMBUS_BUILD_HOST']}, out)
if os.environ.get('HGATE_SIMULATE'):
    command = sys.argv[sys.argv.index('--') + 1:]
    command[4] = os.environ['HGATE_FAKE_GATE']
    sys.exit(subprocess.run(command, check=False).returncode)
sys.exit(23)
''')
        rrun.chmod(0o755)
        self.env = {key: value for key, value in os.environ.items()
                    if key not in ('NIMBUS_BUILD_HOST', 'NIMBUS_GATE_HOST', 'NIMBUS_HOST_BIN',
                                   'NIMBUS_SOURCE_ROOT', 'SAGAS_HOST_BIN')}
        self.env.update(HOME=str(self.home), HGATE_CAPTURE=str(self.capture),
                        HGATE_CALLS=str(self.calls), HGATE_FAKE_GATE=str(fake_gate))

    def run_wrapper(self, **env):
        return subprocess.run(['bash', str(self.script), str(self.alias), str(self.core)],
                              env=self.env | env, text=True, capture_output=True, check=False)

    def test_desk_default_specific_sync_realpaths_and_transport_failure(self):
        result = self.run_wrapper()
        self.assertEqual(result.returncode, 23, result.stderr)
        capture = json.loads(self.capture.read_text())
        self.assertEqual(capture['host'], 'desk')
        args = capture['args']
        self.assertNotIn('--bench', args)
        self.assertIn('--pull', args)
        self.assertEqual(args[-2:], [str(self.core), str(self.core)])
        synced = [args[index + 1] for index, value in enumerate(args) if value == '--sync']
        self.assertIn(str(self.home / 'nimbus/games/GZEE70/host.conf'), synced)
        self.assertIn(str(self.home / 'nimbus/package/nimbus-host'), synced)
        self.assertNotIn(str(self.home / 'nimbus'), synced)
        self.assertNotIn(str(self.home / 'sagas-gpu-test'), synced)

    def test_explicit_mini_override_keeps_bench_lock(self):
        result=self.run_wrapper(NIMBUS_GATE_HOST='mini')
        self.assertEqual(result.returncode,23)
        capture=json.loads(self.capture.read_text())
        self.assertEqual(capture['host'],'mini')
        self.assertIn('--bench',capture['args'])

    def test_other_hosts_are_rejected_before_transport(self):
        for variable in ('NIMBUS_GATE_HOST', 'NIMBUS_BUILD_HOST'):
            for host in ('mom', 'other.example'):
                with self.subTest(variable=variable, host=host):
                    result = self.run_wrapper(**{variable: host})
                    self.assertEqual(result.returncode, 2)
                    self.assertIn('require desk', result.stderr)
                    self.assertFalse(self.capture.exists())

    def test_all_replays_for_each_core_continue_after_a_gate_failure(self):
        result = self.run_wrapper(HGATE_SIMULATE='1')
        self.assertEqual(result.returncode, 1, result.stderr)
        calls = [json.loads(line) for line in self.calls.read_text().splitlines()]
        self.assertEqual(len(calls), 6)
        wanted = ['5b772406f43b022b', '732e5ca3f4d7f090', '6682bfe9a1479e08'] * 2
        outputs = []
        for call, expected in zip(calls, wanted):
            args = call['args']
            self.assertEqual(args[args.index('--expected-ram') + 1], expected)
            self.assertEqual(args[args.index('--core') + 1], str(self.core))
            self.assertEqual(args[args.index('--hybrid') + 1], 'on')
            self.assertEqual(args[args.index('--profile') + 1], str(self.home / 'nimbus/games/GZEE70/host.conf'))
            self.assertEqual(call['host'], str(self.home / 'nimbus/package/nimbus-host'))
            outputs.append(Path(args[args.index('--out') + 1]))
        self.assertEqual(len(set(outputs)), 6)
        self.assertTrue(all((path / 'receipt.json').exists() for path in outputs))


if __name__ == '__main__':
    unittest.main()

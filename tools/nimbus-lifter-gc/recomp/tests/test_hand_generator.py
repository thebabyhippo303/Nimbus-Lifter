# Copyright (c) 2026 The Nimbus Project. All rights reserved.
from recomp.workspace import SOURCE_ROOT
from pathlib import Path
import hashlib
import json
import importlib.util
import os
import shutil
import struct
import subprocess
import tempfile
import unittest
from types import SimpleNamespace

from recomp.backend.cprint import emit
from recomp.backend.header import emit as header
from recomp.frontend.dol import Image, Section
from recomp.frontend.ranges import FunctionRange
from recomp.hand.gen.gen_br import generate
from recomp.hand.gen.api import verify_generated
from recomp.ir.effects import runtime_table
from recomp.ir.build import build
from recomp.ir.ops import Node


class HandGeneratorTests(unittest.TestCase):
    def test_bounded_entry_generator_refuses_bad_ranges(self):
        data = bytes.fromhex('386300014E800020')
        image = Image((Section(0, 0x80001000, data, True),), 0x80001000)
        function = build(image, FunctionRange(0x80001000, 0x80001008))
        for entries in ((), (0x80000ffc,), (0x80001008,), (0x80001001,), (0x80001004, 0x80001004)):
            with self.assertRaisesRegex(ValueError, 'handled entries'):
                generate(function, 'bounds', handled_entries=entries)
        result, _ = generate(function, 'bounds', handled_entries=(0x80001004,))
        self.assertIn('if ((cpu->pc != 0x80001004u) ||', result)

    @unittest.skipUnless(os.environ.get('NIMBUS_PREVIOUS_BR'), 'previous owned gen_br snapshot required')
    def test_v1_rendering_remains_byte_identical(self):
        spec = importlib.util.spec_from_file_location('recomp.hand.gen.previous_br', os.environ['NIMBUS_PREVIOUS_BR'])
        previous = importlib.util.module_from_spec(spec); spec.loader.exec_module(previous)
        for words in ([0x38630001, 0x4e800020], [0x48000005, 0x90850000, 0x7c6803a6, 0x4e800021, 0x4e800020]):
            data = struct.pack('>' + 'I' * len(words), *words)
            image = Image((Section(0, 0x80001000, data, True),), 0x80001000)
            fn = build(image, FunctionRange(0x80001000, 0x80001000 + len(data)))
            self.assertEqual(generate(fn, 'v1-regression'), previous.generate(fn, 'v1-regression'))

    @unittest.skipUnless(shutil.which('clang-20'), 'clang-20 required')
    def test_indirect_marker_is_preserved_at_identical_observable_state(self):
        words = [0x48000005, 0x90850000, 0x7c6803a6, 0x4e800021, 0x4e800020]
        data = struct.pack('>' + 'I' * len(words), *words)
        image = Image((Section(0, 0x80001000, data, True),), 0x80001000)
        function = build(image, FunctionRange(0x80001000, 0x80001000 + len(data)))
        unit, _ = generate(function, 'indirect-test', version=2)
        root = Path(__file__).resolve().parents[1]; runtime = SOURCE_ROOT / 'runtime/nimbus-cpu-r2'
        with tempfile.TemporaryDirectory() as tmp:
            stage = Path(tmp); (stage / 'funcs').mkdir()
            declaration = ('void observe_marker(u32, u32);\n#undef NIMBUS_TEST_INDIRECT\n'
                           '#define NIMBUS_TEST_INDIRECT(target, continuation) observe_marker(target, continuation)')
            (stage / 'generated.h').write_text(header([function.range], image.entry, 'indirect-test',
                                                     (function.range.symbol,), declaration))
            base, _ = emit(function, 'indirect-test', function.range.symbol + '_base')
            (stage / 'funcs/unit.c').write_text(base + '\n' + unit)
            for forced in (0, 1):
                exe = stage / ('marker' + str(forced))
                command = ['clang-20', '-D_GNU_SOURCE', '-DNIMBUS_NO_FASTMEM=1', '-DNIMBUS_NO_LEGACY_NAMES=1',
                           '-DNIMBUS_HAND_FORCE_FALLBACK=' + str(forced), '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                           '-ffp-contract=off', '-fno-fast-math', '-frounding-math',
                           '-I' + str(runtime / 'include'), '-I' + str(root / 'hand'), '-I' + str(stage),
                           str(stage / 'funcs/unit.c'), str(Path(__file__).with_name('hand_indirect_driver.c')),
                           str(runtime / 'src/nimbus_cpu.c'), '-lm', '-o', str(exe)]
                result = subprocess.run(command, capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stderr)
                result = subprocess.run([str(exe)], capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn('PASS 64 full observation', result.stdout)

        def change(nodes):
            out = []
            for node in nodes:
                if node.op == 'observe_indirect':
                    out.extend([node, Node('write', ('pc', node.args[0]))])
                elif node.op == 'if':
                    from dataclasses import replace
                    out.append(replace(node, args=(node.args[0], tuple(change(node.args[1])), tuple(change(node.args[2])))))
                else: out.append(node)
            return out
        for row in function.instructions: row.nodes = change(row.nodes)
        with self.assertRaisesRegex(ValueError, 'immediate-resume'):
            generate(function, 'bad-marker', version=2)

    def test_emission_regenerates_and_rejects_source_or_version_drift(self):
        data = bytes.fromhex('386300014E800020')
        image = Image((Section(0, 0x80001000, data, True),), 0x80001000)
        function = build(image, FunctionRange(0x80001000, 0x80001008))
        effects = runtime_table()
        identity = hashlib.sha256(json.dumps({'generator': 'gen_br', 'version': 1,
            'guest': hashlib.sha256(data).hexdigest(), 'budget': function.budget,
            'effects': effects.sha256}, sort_keys=True).encode()).hexdigest()
        source, _ = generate(function, identity, effects)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'unit.c'; path.write_text(source)
            entry = SimpleNamespace(provenance={'section_g_kind': 'generated', 'generator': 'gen_br', 'version': 1},
                                    sources=[str(path)], guest_bytes=data, symbol=function.range.symbol)
            verify_generated(entry, function, effects)
            path.write_text(source + '\n/* changed */\n')
            with self.assertRaisesRegex(ValueError, 'body changed'):
                verify_generated(entry, function, effects)
            entry.provenance['version'] = 999
            with self.assertRaisesRegex(ValueError, 'version changed'):
                verify_generated(entry, function, effects)

    @unittest.skipUnless(shutil.which('clang-20'), 'clang-20 required')
    def test_transaction_commit_and_late_refusal_preserve_full_state(self):
        # lwz/stw/lhz/sth with overlap; fdivs; a final store that may be MMIO; blr.
        words = [0x80a30000, 0x90a30004, 0xa0c30006, 0xb0c30000,
                 (59 << 26) | (1 << 16) | (2 << 11) | (18 << 1), 0x90c40000, 0x4e800020]
        data = struct.pack('>' + 'I' * len(words), *words)
        image = Image((Section(0, 0x80001000, data, True),), 0x80001000)
        function = build(image, FunctionRange(0x80001000, 0x80001000 + len(data)))
        unit, _ = generate(function, 'transaction-test')
        root = Path(__file__).resolve().parents[1]
        runtime = SOURCE_ROOT / 'runtime/nimbus-cpu-r2'
        with tempfile.TemporaryDirectory() as tmp:
            stage = Path(tmp); (stage / 'funcs').mkdir()
            declaration = 'void tx_audit(NimbusCPU *, int);\n#define NIMBUS_HAND_TX_AUDIT(cpu, accepted) tx_audit(cpu, accepted)'
            (stage / 'generated.h').write_text(header([function.range], image.entry, 'transaction-test',
                                                     (function.range.symbol,), declaration))
            base, _ = emit(function, 'transaction-test', function.range.symbol + '_base')
            (stage / 'funcs' / 'unit.c').write_text(base + '\n' + unit)
            for forced in (0, 1):
                with self.subTest(forced=forced):
                    exe = stage / ('test' + str(forced))
                    command = ['clang-20', '-D_GNU_SOURCE', '-DNIMBUS_NO_FASTMEM=1', '-DNIMBUS_NO_LEGACY_NAMES=1',
                               '-DNIMBUS_HAND_FORCE_FALLBACK=' + str(forced), '-std=c11', '-O2',
                               '-Wall', '-Wextra', '-Werror', '-ffp-contract=off', '-fno-fast-math', '-frounding-math',
                               '-I' + str(runtime / 'include'), '-I' + str(root / 'hand'), '-I' + str(stage),
                               str(stage / 'funcs/unit.c'), str(Path(__file__).with_name('hand_transaction_driver.c')),
                               str(runtime / 'src/nimbus_cpu.c'), '-lm', '-o', str(exe)]
                    result = subprocess.run(command, capture_output=True, text=True)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    result = subprocess.run([str(exe)], capture_output=True, text=True)
                    self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                    self.assertIn('PASS 144 cases', result.stdout)

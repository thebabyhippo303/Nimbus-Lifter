# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""The runtime's cold helpers keep the caller's registers, all 256 bits of them, in what the compiler really makes."""
from pathlib import Path
import platform
import re
import shutil
import subprocess
import tempfile
import unittest

RUNTIME = Path(__file__).resolve().parents[4] / 'runtime/nimbus-cpu-r2'
FLAGS = ['-O2', '-march=x86-64-v3', '-std=gnu11', '-ffp-contract=off', '-fno-strict-aliasing', '-DNIMBUS_NO_FASTMEM', '-Iinclude']
PROGRAM = ['tests/test_cold_helpers.c', 'tests/host_syms.c', 'src/nimbus_cpu.c']


@unittest.skipUnless(platform.machine() in ('x86_64', 'AMD64') and shutil.which('clang-20'), 'needs clang-20 on x86-64')
class ColdHelperTests(unittest.TestCase):
    def run_tool(self, *command):
        done = subprocess.run(command, cwd=RUNTIME, capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
        return done.stdout

    def test_values_in_256_bit_registers_survive_every_helper(self):
        if 'avx2' not in Path('/proc/cpuinfo').read_text():
            self.skipTest('this processor has no AVX2')
        with tempfile.TemporaryDirectory() as temporary:
            program = f'{temporary}/cold'
            self.run_tool('clang-20', *FLAGS, *PROGRAM, '-lm', '-o', program)
            self.assertIn('test_cold_helpers: PASS', self.run_tool(program))

    def test_no_helper_wipes_registers_before_it_returns(self):
        for target in ('x86_64-linux-gnu', 'x86_64-w64-mingw32'):
            with self.subTest(target=target), tempfile.TemporaryDirectory() as temporary:
                source, listing = Path(temporary, 'helper.c'), Path(temporary, 'helper.s')
                head = (RUNTIME / 'include/nimbus_cpu.h').read_text()
                macros = head[head.index('#if defined(__clang__) && defined(__x86_64__)\n#define NIMBUS_KEEPS_REGISTERS'):]
                source.write_text(macros[:macros.index('#endif') + 6] + '''
static NIMBUS_COLD_HELPER double helper(double a, double b, double c) { return a * b + (c - a) * (c - b); }
double caller(double a, double b, double c) { return helper(a, b, c); }
__attribute__((noinline, NIMBUS_KEEPS_REGISTERS)) double exported(double a, double b, double c) { return a * b + (c - a) * (c - b); }
''')
                self.run_tool('clang-20', f'--target={target}', '-O2', '-march=x86-64-v3', '-S', str(source), '-o', str(listing))
                text = listing.read_text()
                self.assertRegex(text, r'\bret')
                self.assertRegex(text, r'%ymm', 'the helpers no longer save full registers: this check proves nothing')
                self.assertIsNone(re.search(r'vzeroupper', text), text)


if __name__ == '__main__':
    unittest.main()

# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""psfast.py: a rewritten paired multiply-add gives what the runtime's helper gives, however the chain spelled its flags."""
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import unittest

GC = Path(__file__).resolve().parents[2]
RUNTIME = Path(__file__).resolve().parents[4] / 'runtime/nimbus-cpu-r2'
NAMES = {(0, 0): 'ps_madd', (1, 0): 'ps_msub', (0, 1): 'ps_nmadd', (1, 1): 'ps_nmsub'}
# the C printer writes 7 and true, the chain printer 0x7u and 0x1u (PSMTXInverse's ps_nmadd lost its sign that way)
SPELLINGS = [('{}', ('false', 'true')), ('0x{:X}u', ('0x0u', '0x1u')), ('{}u', ('0u', '1u')), ('{}', ('0', '1'))]


def function(address, statements):
    text = [f'void func_{address:08X}(CPUState* ctx) {{']
    for i, (name, call) in enumerate(statements):
        pc = address + 4 * i
        text += [f'    ctx->pc = 0x{pc:08X}u;', f'    // {pc:08X}: {name}',
                 f'    if (!ppc_fp_available_inline(ctx, 0x{pc:08X}u)) {{ return; }}', f'    {call}', '']
    return '\n'.join(text + ['}', ''])


def sources():
    out = {}
    for form, flags in SPELLINGS:
        for (sub, neg), name in NAMES.items():
            address = 0x80001000 + 0x100 * len(out)
            d, a, c, b = (form.format(n) for n in (6, 11, 3, 6))
            out[address] = function(address, [(name, f'ppc_ps_madd_op(ctx, {d}, {a}, {c}, {b}, {flags[sub]}, {flags[neg]});')])
    return out


class PsFastTests(unittest.TestCase):
    def rewrite(self, root):
        (root / 'in').mkdir()
        for address, text in sources().items():
            (root / 'in' / f'func_{address:08X}.c').write_text('#include "generated.h"\n' + text)
        subprocess.run([sys.executable, str(GC / 'chain/cg/psfast.py'), str(root / 'in'), str(root / 'out'), '--portable'], check=True,
                       capture_output=True)
        return {a: (root / 'out' / f'func_{a:08X}.c').read_text() for a in sources()}

    def test_the_flags_survive_every_spelling(self):
        with tempfile.TemporaryDirectory() as tmp:
            for address, text in self.rewrite(Path(tmp)).items():
                name = re.search(r'// [0-9A-F]{8}: (\w+)', text)[1]
                flags = re.search(r'nimbus_fp_ps_madd\(.*?, (\d), (\d), &t0', text)
                self.assertEqual(NAMES[int(flags[1]), int(flags[2])], name, text)

    @unittest.skipUnless(platform.machine() in ('x86_64', 'AMD64', 'aarch64', 'arm64') and shutil.which('clang-20'), 'needs clang-20')
    def test_the_rewritten_function_computes_what_the_helper_does(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            fast = self.rewrite(root)
            shutil.copy(GC / 'chain/cg/cg_ps.h', root / 'cg_ps.h')
            (root / 'generated.h').write_text('#include "nimbus_cpu.h"\n#include "nimbus_fp_inline.h"\ntypedef NimbusCPU CPUState;\n'
                                              '#define ppc_fp_available_inline nimbus_ppc_fp_available_inline\n'
                                              '#define ppc_ps_madd_op nimbus_ppc_ps_madd_op\n')
            calls = []
            for address, text in sources().items():
                (root / f'slow_{address:08X}.c').write_text(text.replace('void func_', 'void slow_'))
                (root / f'func_{address:08X}.c').write_text(fast[address])
                calls.append(f'{{slow_{address:08X}, func_{address:08X}, 0x{address:08X}u}}')
            includes = '\n'.join(f'#include "slow_{a:08X}.c"\n#include "func_{a:08X}.c"' for a in fast)
            (root / 'main.c').write_text(f'''#include "generated.h"
#include <stdio.h>
#include <string.h>
{includes}
static const struct {{ void (*slow)(CPUState*), (*fast)(CPUState*); u32 pc; }} cases[] = {{ {", ".join(calls)} }};
static CPUState start, a, b;
int main(void) {{
    const f64 v[] = {{ 1.0704, -1.0703562, 0.0, -0.0, 2.5, -1.879264, 1e30, 1e-30 }};
    unsigned bad = 0, n = 0;
    start.msr = 0x2000u; start.hid2 = 0xE0000000u;
    for (unsigned k = 0; k < sizeof cases / sizeof *cases; k++) for (unsigned i = 0; i < 4096; i++, n++) {{
        a = start; a.pc = cases[k].pc;
        a.fpr[11] = (f32)v[i & 7]; a.ps1[11] = (f32)v[i >> 3 & 7]; a.fpr[3] = (f32)v[i >> 6 & 7]; a.ps1[3] = (f32)v[(i >> 6 ^ i) & 7];
        a.fpr[6] = (f32)v[i >> 9 & 7]; a.ps1[6] = (f32)v[(i >> 9 ^ i >> 3) & 7];
        b = a; cases[k].slow(&a); cases[k].fast(&b);
        if (memcmp(&a, &b, sizeof a)) bad++;
    }}
    printf("%u of %u differ\\n", bad, n);
    return bad != 0;
}}
''')
            isa = ['-march=x86-64-v3'] if platform.machine() in ('x86_64', 'AMD64') else []
            build = subprocess.run(['clang-20', '-O2', *isa, '-std=gnu11', '-ffp-contract=off', '-fno-strict-aliasing', '-DNIMBUS_NO_FASTMEM', '-w',
                                    f'-I{RUNTIME}/include', f'-I{root}', str(root / 'main.c'), str(RUNTIME / 'src/nimbus_cpu.c'),
                                    str(RUNTIME / 'tests/host_syms.c'), '-lm', '-o', str(root / 'test')], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(root / 'test')], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)


if __name__ == '__main__':
    unittest.main()

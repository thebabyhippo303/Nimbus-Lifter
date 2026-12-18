# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compile the emitted replacement table with its owned bridge fallback ABI."""

import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from recomp.backend import replacements
from recomp.backend.bridge_adapter import emit_compat, emit_allocator_trace_header
from recomp.replacements import Entry, Registry


HEADER = '''#include <stdint.h>
typedef uint32_t u32;
typedef struct NimbusCPU { u32 ram_size; } NimbusCPU;
typedef NimbusCPU CPUState;
int ppc_host_call(CPUState *, u32);
int nimbus_call_original(CPUState *, u32);
'''


class BridgeCompatExecutionTests(unittest.TestCase):
    def test_failed_wrapper_runs_once_then_original_fallback(self):
        entry = Entry(0x80001000, "matched_c", "hy_80001000", True, False,
                      "synthetic wrapper charge", {})
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "generated.h").write_text(HEADER)
            (root / "replacements.c").write_text(
                replacements.emit(Registry([entry]), [entry.address]))
            (root / "bridge_compat_nimbus.c").write_text(emit_compat())
            (root / "nimbus_allocator_trace.h").write_text(emit_allocator_trace_header())
            driver = Path(__file__).with_name("bridge_compat_driver.c")
            compile_result = subprocess.run(
                ["clang-20", "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                 "-I", str(root), str(root / "replacements.c"),
                 str(root / "bridge_compat_nimbus.c"), str(driver),
                 "-o", str(root / "driver")], capture_output=True, text=True)
            self.assertEqual(compile_result.returncode, 0, compile_result.stderr)
            env = dict(os.environ)
            env.pop("HY_DISABLE", None)
            execution = subprocess.run([str(root / "driver")], env=env,
                                       capture_output=True, text=True)
            self.assertEqual(execution.returncode, 0, execution.stderr)


if __name__ == "__main__":
    unittest.main()

# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compiled allocator trace checks: opt-in output, direct RAM facts and call order."""

from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from recomp.backend.bridge_adapter import emit_allocator_trace_header, emit_allocator_trace_impl


DRIVER = r'''
#include <stdint.h>
#include <stdlib.h>
typedef uint32_t u32;
typedef unsigned char u8;
typedef struct CPUState {
    u8 *ram;
    u32 ram_size;
    u32 gpr[32];
    u32 pc, lr;
    long long downcount;
} CPUState;
static inline u32 ppc_ram_offset(u32 address) { return address - 0x80000000u; }
#include "nimbus_allocator_trace.h"
''' + emit_allocator_trace_impl() + r'''
static void store_be(u8 *ram, u32 address, u32 value) {
    u32 offset = ppc_ram_offset(address);
    ram[offset] = (u8)(value >> 24);
    ram[offset + 1] = (u8)(value >> 16);
    ram[offset + 2] = (u8)(value >> 8);
    ram[offset + 3] = (u8)value;
}
static int wrapper(CPUState *cpu) {
    cpu->gpr[3] = 0x81112222u;
    cpu->pc = cpu->lr;
    return 1;
}
int main(void) {
    CPUState cpu = {0};
    cpu.ram_size = 0x00400000u;
    cpu.ram = calloc(cpu.ram_size, 1);
    if (!cpu.ram) return 2;
    store_be(cpu.ram, 0x80372A00u, 1u);
    store_be(cpu.ram, 0x803DCBB0u, 8u);
    store_be(cpu.ram, 0x803DCA08u, 0x81140000u);
    cpu.pc = 0x80184348u;
    cpu.lr = 0x800E05A4u;
    cpu.gpr[3] = 0x3Cu;
    cpu.gpr[4] = 8u;
    cpu.gpr[30] = 0xABCDEFu;
    cpu.downcount = 55;
    if (!NIMBUS_BRIDGE_CALL(&cpu, wrapper)) return 3;
    cpu.pc = 0x80181960u;
    NIMBUS_ALLOC_TRACE(&cpu, 0x80181960u, "callback-marshal");
    cpu.gpr[3] = 0x81140020u;
    NIMBUS_ALLOC_TRACE(&cpu, 0x80181960u, "callback-return");
    cpu.lr = 0x800E05A4u;
    NIMBUS_ALLOC_TRACE(&cpu, 0x80181960u, "callback-restored");
    NIMBUS_ALLOC_TRACE(&cpu, 0x80003000u, "unselected");
    cpu.gpr[4] = 0x80000100u;
    store_be(cpu.ram, 0x80000100u, 0x30u);
    store_be(cpu.ram, 0x80000104u, 0x37300000u);
    store_be(cpu.ram, 0x8000010Cu, 0x40u);
    NIMBUS_ALLOC_TRACE(&cpu, 0x800E04B4u, "fallback-enter");
    free(cpu.ram);
    return cpu.gpr[3] == 0x81140020u ? 0 : 4;
}
'''


class AllocatorTraceTests(unittest.TestCase):
    def test_opt_in_trace_and_callback_phase_order(self):
        clang = shutil.which("clang-20") or shutil.which("clang")
        if clang is None:
            self.skipTest("Clang is unavailable")
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "nimbus_allocator_trace.h").write_text(emit_allocator_trace_header())
            source = root / "driver.c"
            source.write_text(DRIVER)
            outputs = []
            for enabled in (False, True):
                program = root / ("trace_on" if enabled else "trace_off")
                command = [clang, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                           "-I", str(root)]
                if enabled:
                    command.append("-DNIMBUS_ALLOCATOR_TRACE")
                result = subprocess.run([*command, str(source), "-o", str(program)],
                                        capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, result.stderr)
                execution = subprocess.run([str(program)], capture_output=True, text=True)
                self.assertEqual(execution.returncode, 0, execution.stderr)
                outputs.append(execution.stderr)
            self.assertEqual(outputs[0], "")
            lines = [line for line in outputs[1].splitlines()
                     if line.startswith("[nimbus-allocator-trace]")]
            self.assertEqual(len(lines), 6)
            self.assertEqual([line.split("phase=")[1].split()[0] for line in lines],
                             ["wrapper-enter", "wrapper-return", "callback-marshal",
                              "callback-return", "callback-restored", "fallback-enter"])
            self.assertIn("r3=0000003C", lines[0])
            self.assertIn("r3=81112222", lines[1])
            self.assertIn("r3=81140020", lines[3])
            self.assertTrue(all("heap=00000001 heapid=00000008 arena=81140000 valid=7" in line
                                for line in lines))
            curve = [line for line in outputs[1].splitlines()
                     if line.startswith("[nimbus-curve-input]")]
            self.assertEqual(len(curve), 1)
            self.assertIn("ptr=80000100 word0=00000030 count4=37300000 word12=00000040 valid=7",
                          curve[0])


if __name__ == "__main__":
    unittest.main()

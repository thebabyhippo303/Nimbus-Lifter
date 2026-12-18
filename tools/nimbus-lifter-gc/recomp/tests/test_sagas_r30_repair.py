# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compile the hash-checked private repair against synthetic guest-call observers."""

import ctypes
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from recomp.tools.stage_sagas_r30_repair import ORIGINAL, repair_wrapper_bytes


HEADER = r"""
#ifndef TEST_TW_PRELUDE_H
#define TEST_TW_PRELUDE_H
#include <stdint.h>
#include <stdlib.h>
typedef uint32_t u32;
typedef int32_t s32;
typedef int16_t s16;
typedef uint32_t GPTR;
typedef float f32;
typedef double f64;
typedef struct CPUState {
    u32 gpr[32];
    s32 downcount;
    u32 pc;
    u32 lr;
} CPUState;
s32 mock_ld_s32(CPUState*, u32);
f32 mock_ld_f32(CPUState*, u32);
u32 hy_call_i(CPUState*, u32, int, const u32*, int, const f64*);
void hy_call_v(CPUState*, u32, int, const u32*, int, const f64*);
#define LD_s32(ctx, address) mock_ld_s32((ctx), (address))
#define LD_f32(ctx, address) mock_ld_f32((ctx), (address))
#define HY_CANON32(value) (value)
#define HY_F64_OF_F32(value) ((f64)(value))
#define HY_ASSERT(ctx, condition) do { (void)(ctx); if (!(condition)) abort(); } while (0)
#endif
"""

HARNESS = r"""
#include "tw_prelude.h"
static s32 mode;
static u32 old_result;
static u32 last_restore;
static int restore_count;
extern int hy_802A3370(CPUState*);

s32 mock_ld_s32(CPUState* ctx, u32 address) {
    (void)ctx;
    return address == 0x803AD9F4u ? mode : 0;
}
f32 mock_ld_f32(CPUState* ctx, u32 address) {
    (void)ctx; (void)address;
    return 1.0f;
}
u32 hy_call_i(CPUState* ctx, u32 target, int ni, const u32* args, int nf, const f64* floats) {
    (void)ctx; (void)ni; (void)args; (void)nf; (void)floats;
    if (target == 0x80241310u) return old_result;
    if (target == 0x80247CC8u || target == 0x8024735Cu) return 9u;
    return 0u;
}
void hy_call_v(CPUState* ctx, u32 target, int ni, const u32* args, int nf, const f64* floats) {
    (void)ctx; (void)nf; (void)floats;
    if (target == 0x80240FFCu && ni == 2 && args[0] == 6u) {
        last_restore = args[1];
        ++restore_count;
    }
}
int run_case(s32 branch_mode, u32 incoming_r30, u32 helper_old, u32* observed) {
    CPUState ctx = {0};
    mode = branch_mode;
    old_result = helper_old;
    last_restore = 0;
    restore_count = 0;
    ctx.gpr[1] = 0x80010000u;
    ctx.gpr[30] = incoming_r30;
    ctx.lr = 0x80003300u;
    if (hy_802A3370(&ctx) != 1 || ctx.pc != ctx.lr || ctx.gpr[30] != incoming_r30) return -1;
    *observed = last_restore;
    return restore_count;
}
"""


class SagasR30RepairTests(unittest.TestCase):
    def test_key_six_restore_uses_branch_specific_guest_r30(self):
        clang = shutil.which("clang-20") or shutil.which("clang")
        if clang is None:
            self.skipTest("Clang is unavailable")
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "tw_prelude.h").write_text(HEADER)
            wrapper = root / "tw_802A3370.c"
            wrapper.write_bytes(repair_wrapper_bytes(ORIGINAL.read_bytes()))
            harness = root / "harness.c"
            harness.write_text(HARNESS)
            library = root / "repair.so"
            result = subprocess.run([clang, "-std=c11", "-O2", "-fPIC", "-shared",
                                     "-Wall", "-Wextra", "-Werror", "-Wno-unused", "-Wno-unused-parameter",
                                     "-I", str(root), str(wrapper), str(harness), "-o", str(library)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            run_case = ctypes.CDLL(str(library)).run_case
            run_case.argtypes = (ctypes.c_int32, ctypes.c_uint32, ctypes.c_uint32,
                                 ctypes.POINTER(ctypes.c_uint32))
            run_case.restype = ctypes.c_int
            incoming, helper_old = 0x13579BDF, 0x2468ACE0
            observed = ctypes.c_uint32()
            self.assertEqual(run_case(0, incoming, helper_old, ctypes.byref(observed)), 2)
            self.assertEqual(observed.value, helper_old)
            self.assertEqual(run_case(1, incoming, helper_old, ctypes.byref(observed)), 1)
            self.assertEqual(observed.value, incoming)


if __name__ == "__main__":
    unittest.main()

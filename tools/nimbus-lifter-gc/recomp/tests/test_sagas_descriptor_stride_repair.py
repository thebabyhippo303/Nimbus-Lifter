# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Exercise the repaired descriptor-table traversal with synthetic guest RAM."""

import ctypes
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from recomp.tools.stage_sagas_descriptor_stride_repair import ORIGINAL, repair_wrapper_bytes


HEADER = r"""
#ifndef TEST_TW_PRELUDE_H
#define TEST_TW_PRELUDE_H
#include <stdint.h>
#include <stdlib.h>
typedef uint32_t u32;
typedef int32_t s32;
typedef uint16_t u16;
typedef uint32_t GPTR;
typedef double f64;
typedef struct CPUState { u32 gpr[32]; s32 downcount; u32 pc; u32 lr; } CPUState;
u32 mock_ld(CPUState*, u32);
void mock_st(CPUState*, u32, u32);
u16 mock_ld_u16(CPUState*, u32);
u32 hy_call_i(CPUState*, u32, int, const u32*, int, const f64*);
void hy_call_v(CPUState*, u32, int, const u32*, int, const f64*);
void hy_memcpy_guest(CPUState*, u32, u32, u32);
#define LD_u32(ctx, address) mock_ld((ctx), (address))
#define LD_s32(ctx, address) ((s32)mock_ld((ctx), (address)))
#define LD_u16(ctx, address) mock_ld_u16((ctx), (address))
#define ST_u32(ctx, address, value) mock_st((ctx), (address), (value))
#define ST_s32(ctx, address, value) mock_st((ctx), (address), (u32)(value))
#define HY_ASSERT(ctx, condition) do { (void)(ctx); if (!(condition)) abort(); } while (0)
#endif
"""

HARNESS = r"""
#include "tw_prelude.h"
#define TABLE 0x90000000u
#define FIRST 0x90000100u
#define SECOND 0x90000200u
static struct { u32 address, value; } ram[256];
static int ram_used, construct_count;
static u32 construct_args[4];
extern int hy_8001E35C(CPUState*);

u32 mock_ld(CPUState* ctx, u32 address) {
    (void)ctx;
    for (int i = ram_used - 1; i >= 0; --i)
        if (ram[i].address == address) return ram[i].value;
    return 0;
}
void mock_st(CPUState* ctx, u32 address, u32 value) {
    (void)ctx;
    if (ram_used == 256) abort();
    ram[ram_used].address = address;
    ram[ram_used++].value = value;
}
u16 mock_ld_u16(CPUState* ctx, u32 address) {
    return address == TABLE ? 2u : (u16)mock_ld(ctx, address);
}
void hy_memcpy_guest(CPUState* ctx, u32 dst, u32 src, u32 size) {
    (void)ctx; (void)dst; (void)src; (void)size;
}
u32 hy_call_i(CPUState* ctx, u32 target, int ni, const u32* args, int nf, const f64* floats) {
    (void)ctx; (void)ni; (void)nf; (void)floats;
    if (target == 0x8025216Cu || target == 0x801B1214u) return 1u;
    if (target == 0x80205AA4u) return TABLE;
    if (target == 0x801842C4u) return 0x91000000u + (u32)construct_count * 32u;
    if (target == 0x800E04B4u) {
        if (construct_count == 4) abort();
        construct_args[construct_count++] = args[1];
        return args[0];
    }
    if (target == 0x80184348u) return 0x92000000u;
    return 0;
}
void hy_call_v(CPUState* ctx, u32 target, int ni, const u32* args, int nf, const f64* floats) {
    (void)ctx; (void)target; (void)ni; (void)args; (void)nf; (void)floats;
}
int run_case(u32* first, u32* second) {
    CPUState ctx = {0};
    ram_used = construct_count = 0;
    mock_st(&ctx, TABLE + 4u, FIRST);
    mock_st(&ctx, TABLE + 8u, SECOND);
    mock_st(&ctx, FIRST + 4u, 1u);
    mock_st(&ctx, SECOND + 4u, 1u);
    ctx.gpr[1] = 0x80010000u;
    ctx.gpr[3] = 0x80300000u;
    ctx.lr = 0x8001C3FCu;
    if (hy_8001E35C(&ctx) != 1 || ctx.pc != ctx.lr) return -1;
    *first = construct_args[0];
    *second = construct_args[1];
    return construct_count;
}
"""


class SagasDescriptorStrideRepairTests(unittest.TestCase):
    def test_guest_table_entries_are_visited_in_order(self):
        clang = shutil.which("clang-20") or shutil.which("clang")
        if clang is None:
            self.skipTest("Clang is unavailable")
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "tw_prelude.h").write_text(HEADER)
            wrapper = root / "tw_8001E35C.c"
            wrapper.write_bytes(repair_wrapper_bytes(ORIGINAL.read_bytes()))
            harness = root / "harness.c"
            harness.write_text(HARNESS)
            library = root / "repair.so"
            result = subprocess.run([clang, "-std=gnu11", "-O2", "-fPIC", "-shared",
                                     "-Wall", "-Wextra", "-Werror", "-Wno-unused",
                                     "-I", str(root), str(wrapper), str(harness), "-o", str(library)],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            run_case = ctypes.CDLL(str(library)).run_case
            run_case.argtypes = (ctypes.POINTER(ctypes.c_uint32), ctypes.POINTER(ctypes.c_uint32))
            run_case.restype = ctypes.c_int
            first, second = ctypes.c_uint32(), ctypes.c_uint32()
            self.assertEqual(run_case(ctypes.byref(first), ctypes.byref(second)), 2)
            self.assertEqual((first.value, second.value), (0x90000100, 0x90000200))


if __name__ == "__main__":
    unittest.main()

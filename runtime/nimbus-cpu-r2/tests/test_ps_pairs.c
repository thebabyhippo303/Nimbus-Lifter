// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* test_ps_pairs: the two-lane paired-single forms (nimbus_fp_inline.h, cg_ps.h) against the lane-by-lane definitions,
 * bit for bit, in all four rounding modes with denormals kept and flushed.
 *
 * cc -O2 -mfma -std=gnu11 -ffp-contract=off -fno-strict-aliasing -frounding-math -DNIMBUS_NO_FASTMEM -Iinclude
 *    -I../../tools/nimbus-lifter-gc/chain/cg tests/test_ps_pairs.c tests/host_syms.c src/nimbus_cpu.c -lm
 * usage: test_ps_pairs [rounds] */
#include <fenv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "cpu/cpu.h"
#include "nimbus_fp_inline.h"
#include "cg_ps.h"

#ifndef NIMBUS_FP_PAIRS
int main(void) { puts("test_ps_pairs: SKIP, built without FMA3: the pair forms are off"); return 0; }
#else
static u64 state = 0x9E3779B97F4A7C15ull;
static u64 rnd(void) {
    u64 z = (state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}
static f64 dbl(u64 b) { f64 d; memcpy(&d, &b, 8); return d; }
static u64 raw(f64 d) { u64 b; memcpy(&b, &d, 8); return b; }
static u32 word(void) {
    static const u32 sp[] = {0, 1, 0x007FFFFF, 0x00800000, 0x00800001, 0x7F7FFFFF, 0x7F800000, 0x7F800001, 0x7FC00000, 0x3F800000, 0x3F800001, 0x40400000};
    const u64 r = rnd();
    switch (r & 7) {
    case 0: return sp[(r >> 8) % 12] | ((u32)(r >> 40) & 0x80000000u);
    case 1: return (u32)(r >> 32) & 0x807FFFFFu;
    case 2: { const f32 f = (f32)(s32)((r >> 32) % 4097) - 2048.0f; u32 b; memcpy(&b, &f, 4); return b; }
    case 3: case 4: case 5: return ((u32)(r >> 32) & 0x807FFFFFu) | ((110u + (u32)((r >> 8) % 34)) << 23);
    default: return (u32)(r >> 32);
    }
}
/* a register value: mostly singles, sometimes any double */
static f64 value(int single) {
    const u64 r = rnd();
    if (single || (r & 3)) return nimbus_psq_f32(word());
    switch ((r >> 2) & 7) {
    case 0: return dbl(rnd() & 0x800FFFFFFFFFFFFFull);
    case 1: return dbl((rnd() & 0x800FFFFFFFFFFFFFull) | 0x7FF0000000000000ull);
    case 2: return dbl((rnd() & 0x8000000000000000ull) | (rnd() & 1 ? 0x000FFFFFFFFFFFFFull : 1ull));
    case 3: return dbl((raw(nimbus_psq_f32(word())) & ~0x1FFFFFFFull) | 0x10000000ull);
    case 4: return dbl((rnd() & 0x800FFFFFFFFFFFFFull) | ((890ull + rnd() % 20) << 52));
    default: return dbl(rnd());
    }
}
static u64 checks, ties, nans;
static void same(const char* op, int mode, int flush, f64 x0, f64 x1, u32 xc, f64 y0, f64 y1, u32 yc, const f64* in) {
    checks++;
    if (raw(x0) == raw(y0) && raw(x1) == raw(y1) && xc == yc) return;
    printf("FAIL %s rounding %d flush %d: pair %016llx %016llx class %02x, lanes %016llx %016llx class %02x\n  in", op, mode, flush,
           (unsigned long long)raw(x0), (unsigned long long)raw(x1), xc, (unsigned long long)raw(y0), (unsigned long long)raw(y1), yc);
    for (int i = 0; i < 6; i++) printf(" %016llx", (unsigned long long)raw(in[i]));
    puts(""); exit(1);
}
int main(int argc, char** argv) {
    const long rounds = argc > 1 ? atol(argv[1]) : 2000000;
    static const int host[4] = {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD};
    if (mmap(NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED) { perror("mmap"); return 1; }
    static NimbusCPU cpu;
    for (int mode = 0; mode < 4; mode++) for (int flush = 0; flush < 2; flush++) {
        fesetround(host[mode]);
        _mm_setcsr((_mm_getcsr() & ~0x8040u) | (flush ? 0x8040u : 0));
        for (long n = 0; n < rounds; n++) {
            f64 v[6], x0, x1, y0, y1; u32 xc, yc;
            for (int i = 0; i < 6; i++) v[i] = value(0);
#define TWO(op) nimbus_fp_ps_##op(v[0], v[1], v[2], v[3], &x0, &x1, &xc); nimbus_fp1_ps_##op(v[0], v[1], v[2], v[3], &y0, &y1, &yc); same(#op, mode, flush, x0, x1, xc, y0, y1, yc, v);
            TWO(add) TWO(sub) TWO(mul)
            nimbus_fp_ps_muls0(v[0], v[1], v[2], &x0, &x1, &xc); nimbus_fp1_ps_muls0(v[0], v[1], v[2], &y0, &y1, &yc); same("muls0", mode, flush, x0, x1, xc, y0, y1, yc, v);
            const int sub = (int)(n & 1), neg = (int)(n >> 1 & 1);
            nimbus_fp_ps_madd((u32)mode, v[0], v[1], v[2], v[3], v[4], v[5], sub, neg, &x0, &x1, &xc);
            nimbus_fp1_ps_madd((u32)mode, v[0], v[1], v[2], v[3], v[4], v[5], sub, neg, &y0, &y1, &yc); same("madd", mode, flush, x0, x1, xc, y0, y1, yc, v);
            nans += y0 != y0;
            v[2] = value(1); v[3] = value(1);
            nimbus_fp_ps_mul_s(v[0], v[1], v[2], v[3], &x0, &x1, &xc); nimbus_fp1_ps_mul(v[0], v[1], v[2], v[3], &y0, &y1, &yc); same("mul_s", mode, flush, x0, x1, xc, y0, y1, yc, v);
            nimbus_fp_ps_muls0_s(v[0], v[1], v[2], &x0, &x1, &xc); nimbus_fp1_ps_muls0(v[0], v[1], v[2], &y0, &y1, &yc); same("muls0_s", mode, flush, x0, x1, xc, y0, y1, yc, v);
            nimbus_fp_ps_madd_s((u32)mode, v[0], v[1], v[2], v[3], v[4], v[5], sub, neg, &x0, &x1, &xc);
            nimbus_fp1_ps_madd((u32)mode, v[0], v[1], v[2], v[3], v[4], v[5], sub, neg, &y0, &y1, &yc); same("madd_s", mode, flush, x0, x1, xc, y0, y1, yc, v);
            ties += (raw(__builtin_fma(v[0], v[2], sub ? -v[4] : v[4])) & 0x1FFFFFFFull) == 0x10000000ull;
            /* memory: a pair at any word address, the last words of RAM included */
            const u32 at = (n & 15) ? (u32)(rnd() % 0x10000) * 4u : NIMBUS_FIXED_RAM_SIZE - 8u, ea = ((n & 16) ? 0xC0000000u : 0x80000000u) + at;
            u32 w[2] = {word(), word()}, got[2], want[2];
            nimbus_mem_write32(&cpu, ea, w[0]); nimbus_mem_write32(&cpu, ea + 4u, w[1]);
            cgps_loadf2(&cpu, ea, &x0, &x1); y0 = CGPS_LOADF(&cpu, ea); y1 = CGPS_LOADF(&cpu, ea + 4u); same("load", mode, flush, x0, x1, 0, y0, y1, 0, v);
            CGPS_STOREF(&cpu, ea, v[0]); CGPS_STOREF(&cpu, ea + 4u, v[1]); memcpy(want, NIMBUS_FIXED_RAM + at, 8);
            memset(NIMBUS_FIXED_RAM + at, 0xA5, 8); cgps_storef2(&cpu, ea, v[0], v[1]); memcpy(got, NIMBUS_FIXED_RAM + at, 8);
            same("store", mode, flush, got[0], got[1], 0, want[0], want[1], 0, v);
        }
    }
    printf("test_ps_pairs: PASS, %llu comparisons (%llu ties, %llu NaN results)\n", (unsigned long long)checks, (unsigned long long)ties, (unsigned long long)nans);
    return 0;
}
#endif

// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* nimbus_fp_inline.h - paired-single floating-point helpers for recompiled code, as small static inline value
 * functions: callers pass operand lanes and the FPSCR word and receive both result lanes and the new FPRF class, so
 * a generated file can use them on host locals the way it uses the out-of-line operations on registers.
 *
 * The rules themselves (NaN propagation, the multiplier rounding, the fused single result, lane rounding and the
 * FPRF classes) are the runtime's own, defined once in nimbus_cpu.h and used by src/nimbus_cpu.c too.
 */
#ifndef NIMBUS_FP_INLINE_H
#define NIMBUS_FP_INLINE_H

#include "nimbus_prelude.h"
#include "nimbus_cpu.h"

#define NIMBUS_FP_F64_EXP NIMBUS_F64_EXP
#define NIMBUS_FP_F64_FRAC NIMBUS_F64_FRAC
#define NIMBUS_FP_F64_QUIET NIMBUS_F64_QUIET_BIT
#define NIMBUS_FP_F64_DEFAULT_NAN (NIMBUS_F64_EXP | NIMBUS_F64_QUIET_BIT)
#define NIMBUS_FP_FPSCR_RN NIMBUS_FPSCR_RN
#define NIMBUS_FP_FPSCR_FPRF NIMBUS_FPSCR_FPRF
#define NIMBUS_FP_FPSCR_FPRF_SHIFT NIMBUS_FPSCR_FPRF_SHIFT

static inline int nimbus_fp_is_nan(f64 v) { return v != v; }
/* leading zero bits of x; 64 for zero */
static inline int nimbus_fp_clz64(u64 x) { return x ? __builtin_clzll(x) : 64; }
static inline f64 nimbus_fp_quieten(f64 v) { return nimbus_f64_quiet(v); }
static inline f64 nimbus_fp_default_nan(void) { return nimbus_f64_default_nan(); }
static inline f64 nimbus_fp_round_multiplier(f64 value) { return nimbus_gekko_multiplier(value); }
static inline u32 nimbus_fp_fprf_class(int neg, int exp_max, int exp_zero, int frac_zero) {
    return nimbus_fprf_class(neg != 0, exp_max != 0, exp_zero != 0, frac_zero != 0);
}
static inline u32 nimbus_fp_classify_f32(f32 value) { return nimbus_ppc_classify_f32_(value); }
/* the FPSCR word with its FPRF field replaced by cls */
static inline u32 nimbus_fp_set_fprf(u32 fpscr, u32 cls) { return nimbus_fpscr_with_fprf(fpscr, cls & 0x1Fu); }
static inline f64 nimbus_fp_lane2(f64 x, f64 y, f64 r) { return nimbus_lane2(x, y, r); }
static inline f64 nimbus_fp_lane3(f64 x, f64 y, f64 z, f64 r) { return nimbus_lane3(x, y, z, r); }
static inline f64 nimbus_fp_fma_single_value(u32 fpscr, f64 a, f64 c, f64 addend) {
    return nimbus_fused_single(fpscr, a, c, addend);
}

/* a paired result: both lanes rounded to single, the FPRF class from lane 0 */
static inline void nimbus_fp_store_pair_values(f64 ps0, f64 ps1, f64* out0, f64* out1, u32* fprf) {
    const f32 s0 = (f32)ps0, s1 = (f32)ps1;
    *out0 = (f64)s0;
    *out1 = (f64)s1;
    *fprf = nimbus_ppc_classify_f32_(s0);
}

static inline void nimbus_fp_ps_add(f64 a0, f64 a1, f64 b0, f64 b1, f64* d0, f64* d1, u32* fprf) {
    nimbus_fp_store_pair_values(nimbus_lane2(a0, b0, a0 + b0), nimbus_lane2(a1, b1, a1 + b1), d0, d1, fprf);
}
static inline void nimbus_fp_ps_sub(f64 a0, f64 a1, f64 b0, f64 b1, f64* d0, f64* d1, u32* fprf) {
    nimbus_fp_store_pair_values(nimbus_lane2(a0, b0, a0 - b0), nimbus_lane2(a1, b1, a1 - b1), d0, d1, fprf);
}
static inline void nimbus_fp_ps_mul(f64 a0, f64 a1, f64 c0, f64 c1, f64* d0, f64* d1, u32* fprf) {
    const f64 p0 = a0 * nimbus_gekko_multiplier(c0), p1 = a1 * nimbus_gekko_multiplier(c1);
    nimbus_fp_store_pair_values(nimbus_lane2(a0, c0, p0), nimbus_lane2(a1, c1, p1), d0, d1, fprf);
}
/* both lanes times lane 0 of c */
static inline void nimbus_fp_ps_muls0(f64 a0, f64 a1, f64 c0, f64* d0, f64* d1, u32* fprf) {
    const f64 m = nimbus_gekko_multiplier(c0);
    nimbus_fp_store_pair_values(nimbus_lane2(a0, c0, a0 * m), nimbus_lane2(a1, c0, a1 * m), d0, d1, fprf);
}
/* (a * c) +- b per lane with the single rounding rules (NaN order a, b, c); the negate forms round first and then
   flip the sign of a non-NaN */
static inline void nimbus_fp_ps_madd(u32 fpscr, f64 a0, f64 a1, f64 c0, f64 c1, f64 b0, f64 b1, int subtract,
                                     int negative, f64* d0, f64* d1, u32* fprf) {
    f64 lane[2] = {nimbus_lane3(a0, b0, c0, nimbus_fused_single(fpscr, a0, c0, subtract ? -b0 : b0)),
                   nimbus_lane3(a1, b1, c1, nimbus_fused_single(fpscr, a1, c1, subtract ? -b1 : b1))};
    if (negative) {
        for (int i = 0; i < 2; i++) {
            lane[i] = (f64)(f32)lane[i];
            if (lane[i] == lane[i]) lane[i] = -lane[i];
        }
    }
    nimbus_fp_store_pair_values(lane[0], lane[1], d0, d1, fprf);
}

#endif /* NIMBUS_FP_INLINE_H */

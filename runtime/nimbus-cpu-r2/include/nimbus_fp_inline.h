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

/* ---- the operations lane by lane: the definition of every result ---- */
static inline void nimbus_fp1_ps_add(f64 a0, f64 a1, f64 b0, f64 b1, f64* d0, f64* d1, u32* fprf) {
    nimbus_fp_store_pair_values(nimbus_lane2(a0, b0, a0 + b0), nimbus_lane2(a1, b1, a1 + b1), d0, d1, fprf);
}
static inline void nimbus_fp1_ps_sub(f64 a0, f64 a1, f64 b0, f64 b1, f64* d0, f64* d1, u32* fprf) {
    nimbus_fp_store_pair_values(nimbus_lane2(a0, b0, a0 - b0), nimbus_lane2(a1, b1, a1 - b1), d0, d1, fprf);
}
static inline void nimbus_fp1_ps_mul(f64 a0, f64 a1, f64 c0, f64 c1, f64* d0, f64* d1, u32* fprf) {
    const f64 p0 = a0 * nimbus_gekko_multiplier(c0), p1 = a1 * nimbus_gekko_multiplier(c1);
    nimbus_fp_store_pair_values(nimbus_lane2(a0, c0, p0), nimbus_lane2(a1, c1, p1), d0, d1, fprf);
}
/* both lanes times lane 0 of c */
static inline void nimbus_fp1_ps_muls0(f64 a0, f64 a1, f64 c0, f64* d0, f64* d1, u32* fprf) {
    const f64 m = nimbus_gekko_multiplier(c0);
    nimbus_fp_store_pair_values(nimbus_lane2(a0, c0, a0 * m), nimbus_lane2(a1, c0, a1 * m), d0, d1, fprf);
}
/* (a * c) +- b per lane with the single rounding rules (NaN order a, b, c); the negate forms round first and then
   flip the sign of a non-NaN */
static inline void nimbus_fp1_ps_madd(u32 fpscr, f64 a0, f64 a1, f64 c0, f64 c1, f64 b0, f64 b1, int subtract,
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

/* ---- both lanes in one host operation (x86-64 with FMA3, which implies SSE4.2) ----
 * The packed instructions round, flush and propagate per lane exactly as their scalar forms. A lane that needs a rule
 * of its own (a NaN result, a double-denormal multiplier, a fused result halfway between two singles) sends the pair
 * to the lane-by-lane form above, out of line. The _s forms take a multiplier known to hold rounded singles, which
 * the 25-bit multiplier rounding leaves unchanged. */
#if defined(__x86_64__) && defined(__FMA__) && !defined(NIMBUS_FP_NO_PAIRS)
#include <immintrin.h>
#define NIMBUS_FP_PAIRS 1

static NIMBUS_INLINE __m128d nimbus_fp2_round(__m128d v) { return _mm_cvtps_pd(_mm_cvtpd_ps(v)); }
static NIMBUS_INLINE int nimbus_fp2_nan(__m128d v) { return _mm_movemask_pd(_mm_cmpunord_pd(v, v)); }
static NIMBUS_INLINE void nimbus_fp2_out(__m128d v, f64* d0, f64* d1, u32* fprf) {
    const f64 lane0 = _mm_cvtsd_f64(v);
    *d0 = lane0;
    *d1 = _mm_cvtsd_f64(_mm_unpackhi_pd(v, v));
    *fprf = nimbus_ppc_classify_f32_((f32)lane0);
}
/* nimbus_multiplier25 on both lanes; *odd: a lane is a double denormal, which has its own rounding */
static NIMBUS_INLINE __m128d nimbus_fp2_multiplier(__m128d c, int* odd) {
    const __m128i b = _mm_castpd_si128(c);
    const __m128i mag = _mm_and_si128(b, _mm_set1_epi64x(0x7FFFFFFFFFFFFFFFll));
    const __m128i den = _mm_and_si128(_mm_cmpgt_epi64(_mm_set1_epi64x(0x0010000000000000ll), mag),
                                      _mm_cmpgt_epi64(mag, _mm_setzero_si128()));
    *odd = _mm_movemask_pd(_mm_castsi128_pd(den));
    return _mm_castsi128_pd(_mm_and_si128(_mm_add_epi64(b, _mm_set1_epi64x(0x8000000ll)), _mm_set1_epi64x(~0xFFFFFFFll)));
}

#define NIMBUS_FP2_SLOW(name)                                                                                           \
    static NIMBUS_COLD_HELPER __m128d nimbus_fp2_##name##_slow_(__m128d a, __m128d b) {                                \
        f64 d0, d1;                                                                                                     \
        u32 cls;                                                                                                        \
        nimbus_fp1_ps_##name(a[0], a[1], b[0], b[1], &d0, &d1, &cls);                                                   \
        return _mm_set_pd(d1, d0);                                                                                      \
    }
NIMBUS_FP2_SLOW(add)
NIMBUS_FP2_SLOW(sub)
NIMBUS_FP2_SLOW(mul)
#undef NIMBUS_FP2_SLOW
static NIMBUS_COLD_HELPER __m128d nimbus_fp2_madd_slow_(u32 fpscr, __m128d a, __m128d c, __m128d b, int subtract,
                                                        int negative) {
    f64 d0, d1;
    u32 cls;
    nimbus_fp1_ps_madd(fpscr, a[0], a[1], c[0], c[1], b[0], b[1], subtract, negative, &d0, &d1, &cls);
    return _mm_set_pd(d1, d0);
}

static NIMBUS_INLINE void nimbus_fp_ps_add(f64 a0, f64 a1, f64 b0, f64 b1, f64* d0, f64* d1, u32* fprf) {
    const __m128d a = _mm_set_pd(a1, a0), b = _mm_set_pd(b1, b0);
    __m128d r = nimbus_fp2_round(_mm_add_pd(a, b));
    if (NIMBUS_UNLIKELY(nimbus_fp2_nan(r))) r = nimbus_fp2_add_slow_(a, b);
    nimbus_fp2_out(r, d0, d1, fprf);
}
static NIMBUS_INLINE void nimbus_fp_ps_sub(f64 a0, f64 a1, f64 b0, f64 b1, f64* d0, f64* d1, u32* fprf) {
    const __m128d a = _mm_set_pd(a1, a0), b = _mm_set_pd(b1, b0);
    __m128d r = nimbus_fp2_round(_mm_sub_pd(a, b));
    if (NIMBUS_UNLIKELY(nimbus_fp2_nan(r))) r = nimbus_fp2_sub_slow_(a, b);
    nimbus_fp2_out(r, d0, d1, fprf);
}
static NIMBUS_INLINE void nimbus_fp2_mul_(__m128d a, __m128d c, int single, f64* d0, f64* d1, u32* fprf) {
    int odd = 0;
    const __m128d m = single ? c : nimbus_fp2_multiplier(c, &odd);
    __m128d r = nimbus_fp2_round(_mm_mul_pd(a, m));
    if (NIMBUS_UNLIKELY(nimbus_fp2_nan(r) | odd)) r = nimbus_fp2_mul_slow_(a, c);
    nimbus_fp2_out(r, d0, d1, fprf);
}
static NIMBUS_INLINE void nimbus_fp_ps_mul(f64 a0, f64 a1, f64 c0, f64 c1, f64* d0, f64* d1, u32* fprf) {
    nimbus_fp2_mul_(_mm_set_pd(a1, a0), _mm_set_pd(c1, c0), 0, d0, d1, fprf);
}
static NIMBUS_INLINE void nimbus_fp_ps_mul_s(f64 a0, f64 a1, f64 c0, f64 c1, f64* d0, f64* d1, u32* fprf) {
    nimbus_fp2_mul_(_mm_set_pd(a1, a0), _mm_set_pd(c1, c0), 1, d0, d1, fprf);
}
static NIMBUS_INLINE void nimbus_fp_ps_muls0(f64 a0, f64 a1, f64 c0, f64* d0, f64* d1, u32* fprf) {
    nimbus_fp2_mul_(_mm_set_pd(a1, a0), _mm_set1_pd(c0), 0, d0, d1, fprf);
}
static NIMBUS_INLINE void nimbus_fp_ps_muls0_s(f64 a0, f64 a1, f64 c0, f64* d0, f64* d1, u32* fprf) {
    nimbus_fp2_mul_(_mm_set_pd(a1, a0), _mm_set1_pd(c0), 1, d0, d1, fprf);
}
static NIMBUS_INLINE void nimbus_fp2_madd_(u32 fpscr, __m128d a, __m128d c, __m128d b, int subtract, int negative,
                                           int single, f64* d0, f64* d1, u32* fprf) {
    const __m128d sign = _mm_castsi128_pd(_mm_set1_epi64x((long long)0x8000000000000000ull));
    int odd = 0;
    const __m128d m = single ? c : nimbus_fp2_multiplier(c, &odd);
    const __m128d wide = _mm_fmadd_pd(a, m, subtract ? _mm_xor_pd(b, sign) : b);
    const __m128i tie = _mm_cmpeq_epi64(_mm_and_si128(_mm_castpd_si128(wide), _mm_set1_epi64x(0x1FFFFFFFll)),
                                        _mm_set1_epi64x(0x10000000ll));
    const int rare = _mm_movemask_pd(_mm_or_pd(_mm_castsi128_pd(tie), _mm_cmpunord_pd(wide, wide)));
    __m128d r = nimbus_fp2_round(wide);
    if (negative) r = _mm_xor_pd(r, sign);
    if (NIMBUS_UNLIKELY(rare | odd)) r = nimbus_fp2_madd_slow_(fpscr, a, c, b, subtract, negative);
    nimbus_fp2_out(r, d0, d1, fprf);
}
static NIMBUS_INLINE void nimbus_fp_ps_madd(u32 fpscr, f64 a0, f64 a1, f64 c0, f64 c1, f64 b0, f64 b1, int subtract,
                                            int negative, f64* d0, f64* d1, u32* fprf) {
    nimbus_fp2_madd_(fpscr, _mm_set_pd(a1, a0), _mm_set_pd(c1, c0), _mm_set_pd(b1, b0), subtract, negative, 0, d0, d1, fprf);
}
static NIMBUS_INLINE void nimbus_fp_ps_madd_s(u32 fpscr, f64 a0, f64 a1, f64 c0, f64 c1, f64 b0, f64 b1, int subtract,
                                              int negative, f64* d0, f64* d1, u32* fprf) {
    nimbus_fp2_madd_(fpscr, _mm_set_pd(a1, a0), _mm_set_pd(c1, c0), _mm_set_pd(b1, b0), subtract, negative, 1, d0, d1, fprf);
}
#else
#define nimbus_fp_ps_add nimbus_fp1_ps_add
#define nimbus_fp_ps_sub nimbus_fp1_ps_sub
#define nimbus_fp_ps_mul nimbus_fp1_ps_mul
#define nimbus_fp_ps_mul_s nimbus_fp1_ps_mul
#define nimbus_fp_ps_muls0 nimbus_fp1_ps_muls0
#define nimbus_fp_ps_muls0_s nimbus_fp1_ps_muls0
#define nimbus_fp_ps_madd nimbus_fp1_ps_madd
#define nimbus_fp_ps_madd_s nimbus_fp1_ps_madd
#endif

#endif /* NIMBUS_FP_INLINE_H */

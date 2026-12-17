// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// Allegrex FPU (COP1, single precision only) helpers for generated code. All functions take and return binary32 bit
// patterns and the guest FCR31; none touches the host floating-point environment (no fesetround, no libm), so the
// directed rounding modes are produced from round-to-nearest results plus an exact residual (see nimbus_psp_fpu.c).
//
// FCR31 bits used: RM = bits 1..0 (0 RN, 1 RZ, 2 RU (+inf), 3 RD (-inf)), C = bit 23 (condition), FS = bit 24
// (flush denormal inputs/results to zero when set). Exception flags/causes/enables are NOT modelled (ASSUMPTION: the
// game never enables FP exceptions; the lifter traps on ctc1 that sets an enable bit -- see NOTES-RUNTIME.md).
//
// Fast path for generated code: when RM == 0 and FS == 0 the plain C expressions (a+b, a*b, a/b, sqrtf) give the same
// bits as these helpers EXCEPT for NaN results, which the helpers canonicalise to NIMBUS_FPU_QNAN. The lifter may
// inline `nimbus_fpu_fix(fb(a+b))` instead of calling nimbus_fpu_add when it knows RM == 0 && FS == 0.
#pragma once
#include <stdint.h>
#include "nimbus_psp_rt_api.h"
#ifdef __cplusplus
extern "C" {
#endif
#define NIMBUS_FPU_QNAN 0x7FC00000u   /* ASSUMPTION: canonical NaN for FPU arithmetic results (no oracle) */
#define NIMBUS_FPU_FCR31_C (1u << 23)
#define NIMBUS_FPU_FCR31_FS (1u << 24)
static inline uint32_t nimbus_fpu_fix(uint32_t b) {      /* canonical NaN, nothing else */
  return ((b & 0x7FFFFFFFu) > 0x7F800000u) ? NIMBUS_FPU_QNAN : b;
}
NIMBUS_PSP_RT_API uint32_t nimbus_fpu_add(uint32_t fcr31, uint32_t a, uint32_t b);
NIMBUS_PSP_RT_API uint32_t nimbus_fpu_sub(uint32_t fcr31, uint32_t a, uint32_t b);
NIMBUS_PSP_RT_API uint32_t nimbus_fpu_mul(uint32_t fcr31, uint32_t a, uint32_t b);
NIMBUS_PSP_RT_API uint32_t nimbus_fpu_div(uint32_t fcr31, uint32_t a, uint32_t b);
NIMBUS_PSP_RT_API uint32_t nimbus_fpu_sqrt(uint32_t fcr31, uint32_t a);
static inline uint32_t nimbus_fpu_abs(uint32_t a) { return a & 0x7FFFFFFFu; }   /* bit operation (ASSUMPTION) */
static inline uint32_t nimbus_fpu_neg(uint32_t a) { return a ^ 0x80000000u; }   /* bit operation (ASSUMPTION) */
NIMBUS_PSP_RT_API uint32_t nimbus_fpu_cvt_s_w(uint32_t fcr31, uint32_t i);                 /* int32 -> float, current RM */
NIMBUS_PSP_RT_API uint32_t nimbus_fpu_cvt_w_s(uint32_t fcr31, uint32_t a);                 /* float -> int32, current RM */
NIMBUS_PSP_RT_API uint32_t nimbus_fpu_round_w_s(uint32_t fcr31, uint32_t a);               /* nearest, ties to even */
NIMBUS_PSP_RT_API uint32_t nimbus_fpu_trunc_w_s(uint32_t fcr31, uint32_t a);
NIMBUS_PSP_RT_API uint32_t nimbus_fpu_ceil_w_s(uint32_t fcr31, uint32_t a);
NIMBUS_PSP_RT_API uint32_t nimbus_fpu_floor_w_s(uint32_t fcr31, uint32_t a);
/* c.cond.s: cond = instruction bits 3..0 (F UN EQ UEQ OLT ULT OLE ULE SF NGLE SEQ NGL LT NGE LE NGT). Returns the new
 * FCR31 with C (bit 23) set or cleared. The signalling variants (cond >= 8) give the same result (no traps). */
NIMBUS_PSP_RT_API uint32_t nimbus_fpu_c_cond(uint32_t fcr31, uint32_t cond, uint32_t a, uint32_t b);
#ifdef __cplusplus
}
#endif

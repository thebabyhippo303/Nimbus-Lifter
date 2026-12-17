// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// PS2 (R5900 COP1 and VU) float model, Nimbus 1.8 lane CORE.
//
// PS2 floats have no Inf/NaN: exponent 0xFF is an ordinary (huge) number, denormals read and write as signed zero,
// results round toward zero and overflow saturates to +/-Fmax (0x7FFFFFFF). This model computes in host double:
//  - ps2f_to_d() maps any PS2 bit pattern (incl. exponent 0xFF) to its exact double value;
//  - ops run in IEEE double (exact for mul; add/sub exact unless the exponent gap exceeds 29 bits, where the
//    lost bits are below the truncation point anyway, matching the PS2 adder that keeps no sticky bit);
//  - d_to_ps2f() truncates (chop) to 23 mantissa bits with pure integer code, flushes underflow to signed zero and
//    saturates overflow to Fmax.
// The integer conversion makes results identical on x86-64, arm64 and Windows (build with determinism.flags:
// -ffp-contract=off keeps the double multiply and add separate). Division/sqrt use one double rounding before the
// chop; a quotient within half a double ulp of a float boundary can differ from hardware by one ulp (documented).
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#ifdef __cplusplus
extern "C" {
#endif

#define PS2F_MAX 0x7FFFFFFFu
/* flags reported by d_to_ps2f_fl (VU MAC/STATUS and FPU) */
enum { PS2F_Z = 1, PS2F_S = 2, PS2F_U = 4, PS2F_O = 8 };

static inline double ps2_u64_to_d(uint64_t b) { double d; memcpy(&d, &b, 8); return d; }
static inline uint64_t ps2_d_to_u64(double d) { uint64_t b; memcpy(&b, &d, 8); return b; }

static inline double ps2f_to_d(uint32_t u) {
  uint32_t e = (u >> 23) & 0xFFu;
  uint64_t s = (uint64_t)(u >> 31) << 63;
  if (e == 0) return ps2_u64_to_d(s);
  return ps2_u64_to_d(s | ((uint64_t)(e - 127u + 1023u) << 52) | ((uint64_t)(u & 0x7FFFFFu) << 29));
}

/* chop to PS2 single; *fl gets Z/S/U/O */
static inline uint32_t d_to_ps2f_fl(double d, uint32_t* fl) {
  uint64_t b = ps2_d_to_u64(d);
  uint32_t s = (uint32_t)(b >> 63) << 31;
  int32_t e = (int32_t)((b >> 52) & 0x7FFu);
  uint32_t f = 0;
  if (e == 0) { /* zero (double denormals never occur from PS2 inputs at these magnitudes; treat as underflow) */
    if ((b << 1) != 0) f |= PS2F_U;
    f |= PS2F_Z | (s ? PS2F_S : 0);
    *fl = f; return s;
  }
  int32_t pe = e - 1023 + 127;
  if (pe >= 256) { *fl = PS2F_O | (s ? PS2F_S : 0); return s | PS2F_MAX; }
  if (pe <= 0) { *fl = PS2F_U | PS2F_Z | (s ? PS2F_S : 0); return s; }
  *fl = s ? PS2F_S : 0;
  return s | ((uint32_t)pe << 23) | (uint32_t)((b >> 29) & 0x7FFFFFu);
}
static inline uint32_t d_to_ps2f(double d) { uint32_t fl; return d_to_ps2f_fl(d, &fl); }

/* clean an input pattern: denormal -> signed zero (exponent 0xFF stays: it is a number on PS2) */
static inline uint32_t ps2f_clean(uint32_t u) { return ((u >> 23) & 0xFFu) ? u : (u & 0x80000000u); }

static inline uint32_t ps2f_add(uint32_t a, uint32_t b) { return d_to_ps2f(ps2f_to_d(a) + ps2f_to_d(b)); }
static inline uint32_t ps2f_sub(uint32_t a, uint32_t b) { return d_to_ps2f(ps2f_to_d(a) - ps2f_to_d(b)); }
static inline uint32_t ps2f_mul(uint32_t a, uint32_t b) { return d_to_ps2f(ps2f_to_d(a) * ps2f_to_d(b)); }
/* div: x/0 -> +/-Fmax (sign = xor), 0/0 -> +/-Fmax as well (hardware sets the I/D flag) */
static inline uint32_t ps2f_div(uint32_t a, uint32_t b) {
  if (((b >> 23) & 0xFFu) == 0) return ((a ^ b) & 0x80000000u) | PS2F_MAX;
  return d_to_ps2f(ps2f_to_d(a) / ps2f_to_d(b));
}
static inline uint32_t ps2f_sqrt(uint32_t b) {
  if (((b >> 23) & 0xFFu) == 0) return 0;
  return d_to_ps2f(sqrt(ps2f_to_d(b & 0x7FFFFFFFu)));
}
static inline uint32_t ps2f_rsqrt(uint32_t a, uint32_t b) {
  if (((b >> 23) & 0xFFu) == 0) return (a & 0x80000000u) | PS2F_MAX;
  return d_to_ps2f(ps2f_to_d(a) / sqrt(ps2f_to_d(b & 0x7FFFFFFFu)));
}
static inline uint32_t ps2f_madd(uint32_t acc, uint32_t a, uint32_t b) { return ps2f_add(acc, ps2f_mul(a, b)); }
static inline uint32_t ps2f_msub(uint32_t acc, uint32_t a, uint32_t b) { return ps2f_sub(acc, ps2f_mul(a, b)); }
static inline int ps2f_lt(uint32_t a, uint32_t b) { return ps2f_to_d(a) < ps2f_to_d(b); }
static inline int ps2f_le(uint32_t a, uint32_t b) { return ps2f_to_d(a) <= ps2f_to_d(b); }
static inline int ps2f_eq(uint32_t a, uint32_t b) { return ps2f_to_d(a) == ps2f_to_d(b); }
static inline uint32_t ps2f_max(uint32_t a, uint32_t b) { return ps2f_to_d(a) > ps2f_to_d(b) ? a : b; }
static inline uint32_t ps2f_min(uint32_t a, uint32_t b) { return ps2f_to_d(a) < ps2f_to_d(b) ? a : b; }
/* cvt.w.s: truncate toward zero, saturate */
static inline uint32_t ps2f_cvtw(uint32_t a) {
  double d = ps2f_to_d(a);
  if (d >= 2147483647.0) return 0x7FFFFFFFu;
  if (d <= -2147483648.0) return 0x80000000u;
  return (uint32_t)(int32_t)d;
}
/* cvt.s.w: int -> float, chopped */
static inline uint32_t ps2f_cvts(uint32_t w) { return d_to_ps2f((double)(int32_t)w); }

#ifdef __cplusplus
}
#endif

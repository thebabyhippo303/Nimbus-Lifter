// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// Allegrex FPU helpers. Directed rounding without touching the host FP environment: compute the round-to-nearest
// result r with one IEEE operation, determine the sign of (exact - r) exactly, then step r by one ulp when the mode
// requires it.
//   add/sub: TwoSum error term (exact in binary32 RN arithmetic when the sum does not overflow)
//   mul:     the binary64 product of two binary32 values is exact (24 + 24 <= 53 bits)
//   div:     remainder a - q*b evaluated in binary64 (q*b exact; its sign gives the direction)
//   sqrt:    a - s*s in binary64 (s*s exact)
//   cvt.s.w: the int32 is exact in binary64
// Overflow to +-inf under RN means the exact value is finite, i.e. smaller in magnitude than the result.
#include "nimbus_psp_fpu.h"
#include <string.h>

typedef uint32_t u32;
static inline float bf(u32 b) { float f; memcpy(&f, &b, 4); return f; }
static inline u32 fb(float f) { u32 b; memcpy(&b, &f, 4); return b; }
static inline int isnan_(u32 b) { return (b & 0x7FFFFFFFu) > 0x7F800000u; }
static inline int isinf_(u32 b) { return (b & 0x7FFFFFFFu) == 0x7F800000u; }
static inline u32 flush(u32 fcr, u32 b) {
  return ((fcr & NIMBUS_FPU_FCR31_FS) && !(b & 0x7F800000u)) ? (b & 0x80000000u) : b;
}
static inline u32 next_up(u32 b) {
  if ((b & 0x7FFFFFFFu) == 0) return 1u;
  return (b & 0x80000000u) ? b - 1u : (b == 0x7F800000u ? b : b + 1u);
}
static inline u32 next_down(u32 b) {
  if ((b & 0x7FFFFFFFu) == 0) return 0x80000001u;
  return (b & 0x80000000u) ? (b == 0xFF800000u ? b : b + 1u) : b - 1u;
}
/* r = RN result bits, dir = sign(exact - r) (-1, 0, +1). */
static u32 finish(u32 fcr, u32 r, int dir) {
  if (isnan_(r)) return NIMBUS_FPU_QNAN;
  if (dir) {
    switch (fcr & 3u) {
    case 1: if ((dir < 0) != ((r & 0x80000000u) != 0) && (r & 0x7FFFFFFFu)) r = dir < 0 ? next_down(r) : next_up(r); break;
    case 2: if (dir > 0) r = next_up(r); break;
    case 3: if (dir < 0) r = next_down(r); break;
    default: break;
    }
  }
  return flush(fcr, r);
}
static inline int sgn_d(double d) { return d > 0 ? 1 : d < 0 ? -1 : 0; }

uint32_t nimbus_fpu_add(uint32_t fcr, uint32_t a, uint32_t b) {
  a = flush(fcr, a); b = flush(fcr, b);
  const float x = bf(a), y = bf(b), s = x + y;
  const u32 sb = fb(s);
  if (isnan_(sb)) return NIMBUS_FPU_QNAN;
  if (isinf_(sb)) return finish(fcr, sb, (isinf_(a) || isinf_(b)) ? 0 : (s > 0 ? -1 : 1));
  const float bb = s - x;
  const float err = (x - (s - bb)) + (y - bb);
  u32 r = sb;
  if ((r & 0x7FFFFFFFu) == 0 && (fcr & 3u) == 3 && err == 0 && ((a ^ b) & 0x80000000u)) r = 0x80000000u;  /* x + -x = -0 in RD */
  return finish(fcr, r, err > 0 ? 1 : err < 0 ? -1 : 0);
}
uint32_t nimbus_fpu_sub(uint32_t fcr, uint32_t a, uint32_t b) {
  return nimbus_fpu_add(fcr, a, isnan_(b) ? b : b ^ 0x80000000u);
}
uint32_t nimbus_fpu_mul(uint32_t fcr, uint32_t a, uint32_t b) {
  a = flush(fcr, a); b = flush(fcr, b);
  const double p = (double)bf(a) * (double)bf(b);
  const float r = (float)p;
  if (p != p) return NIMBUS_FPU_QNAN;
  return finish(fcr, fb(r), isinf_(a) || isinf_(b) ? 0 : sgn_d(p - (double)r));
}
uint32_t nimbus_fpu_div(uint32_t fcr, uint32_t a, uint32_t b) {
  a = flush(fcr, a); b = flush(fcr, b);
  const float x = bf(a), y = bf(b), q = x / y;
  const u32 qb = fb(q);
  if (isnan_(qb)) return NIMBUS_FPU_QNAN;
  int dir = 0;
  if (!(isinf_(a) || isinf_(b) || (b & 0x7FFFFFFFu) == 0 || (a & 0x7FFFFFFFu) == 0)) {
    if (isinf_(qb)) dir = q > 0 ? -1 : 1;
    else if ((qb & 0x7FFFFFFFu) == 0) dir = ((a ^ b) & 0x80000000u) ? -1 : 1;
    else {
      const double rem = (double)x - (double)q * (double)y;
      dir = sgn_d(rem) * (y > 0 ? 1 : -1);
    }
  }
  return finish(fcr, qb, dir);
}
uint32_t nimbus_fpu_sqrt(uint32_t fcr, uint32_t a) {
  a = flush(fcr, a);
  const float x = bf(a), s = __builtin_sqrtf(x);
  const u32 sb = fb(s);
  if (isnan_(sb)) return NIMBUS_FPU_QNAN;
  if ((a & 0x7FFFFFFFu) == 0 || isinf_(a)) return flush(fcr, sb);
  return finish(fcr, sb, sgn_d((double)x - (double)s * (double)s));
}
uint32_t nimbus_fpu_cvt_s_w(uint32_t fcr, uint32_t i) {
  const double d = (double)(int32_t)i;
  const float r = (float)d;
  return finish(fcr, fb(r), sgn_d(d - (double)r));
}
/* float -> int32 with an explicit mode; NaN and out-of-range give 0x7FFFFFFF (MIPS invalid default; ASSUMPTION). */
static u32 to_w(u32 fcr, u32 a, unsigned mode) {
  a = flush(fcr, a);
  if (isnan_(a) || isinf_(a)) return 0x7FFFFFFFu;
  const double d = (double)bf(a);
  if (d >= 4294967296.0 || d <= -4294967296.0) return 0x7FFFFFFFu;   /* far out of int32 range (and of int64 casts) */
  double t = (double)(long long)d;                         /* truncation */
  switch (mode) {
  case 0: { const double f = d - t;                       /* nearest, ties to even */
            if (f > 0.5 || (f == 0.5 && ((long long)t & 1))) t += 1.0;
            else if (f < -0.5 || (f == -0.5 && ((long long)t & 1))) t -= 1.0;
            break; }
  case 2: if (t < d) t += 1.0; break;
  case 3: if (t > d) t -= 1.0; break;
  default: break;
  }
  if (t > 2147483647.0 || t < -2147483648.0) return 0x7FFFFFFFu;
  return (u32)(int32_t)(long long)t;
}
uint32_t nimbus_fpu_cvt_w_s(uint32_t fcr, uint32_t a) { return to_w(fcr, a, fcr & 3u); }
uint32_t nimbus_fpu_round_w_s(uint32_t fcr, uint32_t a) { return to_w(fcr, a, 0); }
uint32_t nimbus_fpu_trunc_w_s(uint32_t fcr, uint32_t a) { return to_w(fcr, a, 1); }
uint32_t nimbus_fpu_ceil_w_s(uint32_t fcr, uint32_t a) { return to_w(fcr, a, 2); }
uint32_t nimbus_fpu_floor_w_s(uint32_t fcr, uint32_t a) { return to_w(fcr, a, 3); }
uint32_t nimbus_fpu_c_cond(uint32_t fcr, uint32_t cond, uint32_t a, uint32_t b) {
  a = flush(fcr, a); b = flush(fcr, b);
  const float x = bf(a), y = bf(b);
  const int un = isnan_(a) || isnan_(b);
  const int t = (un && (cond & 1u)) || (!un && (((cond & 2u) && x == y) || ((cond & 4u) && x < y)));
  return t ? (fcr | NIMBUS_FPU_FCR31_C) : (fcr & ~NIMBUS_FPU_FCR31_C);
}

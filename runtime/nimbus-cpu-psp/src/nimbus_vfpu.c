// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// VFPU library: every VFPU instruction the Allegrex decoder knows (tools/psprecomp/vfpu_table.py, 269 entries), with
// prefix handling, control registers, FTZ/NaN rules and deterministic transcendentals. No libm: the only floating-point
// operations are IEEE-754 basic operations (+ - * / sqrt and conversions), which are correctly rounded on every
// conforming host. Build flags (CMakeLists.txt / tests/run_tests.sh): -ffp-contract=off -fno-fast-math
// -fexcess-precision=standard -fno-math-errno -fwrapv -fno-strict-aliasing. `nm` must show no libm symbol.
//
// Facts used (pspdev VFPU documentation, https://pspdev.github.io/vfpu-docs, read 2026-11-05; facts only):
//  * rounding is fixed to round-to-nearest; denormal results become zero and denormal inputs are treated as zero;
//  * prefix operations: negate / abs / swizzle / constant on rs and rt, clamp [0,1] or [-1,1] and write mask on rd;
//    allowed constants 0, 1, 2, 3, 1/2, 1/3, 1/4, 1/6 (and negatives); vpfxs/vpfxt keep 20 bits, vpfxd 12 bits;
//  * per-instruction "allowed prefixes" (full / swizzle-only / masking-only / not supported), used verbatim below;
//  * operation definitions (vsin = sin(pi/2 x), vasin = asin(x)*2/pi, vexp2/vrexp2 saturation bounds, vsbn/vsbz,
//    vcmp condition numbers and CC bits 0..3 + OR (bit 4) + AND (bit 5), vcmov cc_sel 6 = per lane, vrot immediate
//    table, vcst index table, packing ops vi2uc/vi2c/vi2us/vi2s/vs2i/vus2i/vc2i/vuc2ifs/vt4444/vt5551/vt5650,
//    vf2h "discards the most significant mantissa bits" for NaN, vsrt/vbfy, vqmul, vcrsp, vhdp, vmmul/vtfm index forms);
//  * control registers 128 PFXS, 129 PFXT, 130 PFXD, 131 CC, 135 REV (read only), 136.. RCX (PRNG state).
// Everything the documentation does not state is an ASSUMPTION, listed in NOTES-RUNTIME.md.
#include "nimbus_vfpu_lib.h"
#include <string.h>

typedef uint32_t u32;
typedef uint64_t u64;
#define NV_INLINE static inline __attribute__((always_inline))
#define NV_NOINLINE static __attribute__((noinline))
#ifndef NIMBUS_VFPU_MEMBASE
#define NIMBUS_VFPU_MEMBASE(c) ((c)->mem)          /* nimbus_psp_ctx.h: c->mem == NimbusPspMachineHead.mem_base */
#endif
#define NV_MASK NIMBUS_PSP_ADDR_MASK

#include "nimbus_vfpu_gen.inc"
#include "nimbus_vfpu_consts.inc"

NV_INLINE float bf(u32 b) { float f; memcpy(&f, &b, 4); return f; }
NV_INLINE u32 fb(float f) { u32 b; memcpy(&b, &f, 4); return b; }
NV_INLINE double bd(u64 b) { double d; memcpy(&d, &b, 8); return d; }
NV_INLINE u32* VV(NimbusPspCtx* c) { return (u32*)(void*)c->v; }

/* ---- FTZ / NaN ---- */
NV_INLINE u32 nv_in(u32 b) { return (b & 0x7F800000u) ? b : (b & 0x80000000u); }
NV_INLINE int nv_isnan(u32 b) { return (b & 0x7FFFFFFFu) > 0x7F800000u; }
NV_INLINE u32 nv_out(u32 b) {
  const u32 e = b & 0x7F800000u;
  if (e == 0) return b & 0x80000000u;
#ifndef NIMBUS_VFPU_NEGATIVE_CONTROL_NO_NAN_CANON          /* test-only switch: proves the vectors catch host NaN drift */
  if (e == 0x7F800000u && (b & 0x007FFFFFu)) return NIMBUS_VFPU_QNAN;
#endif
  return b;
}
NV_INLINE float F(u32 b) { return bf(nv_in(b)); }
NV_INLINE double Dd(u32 b) { return (double)bf(nv_in(b)); }
NV_INLINE u32 OF(float f) { return nv_out(fb(f)); }
NV_INLINE u32 OD(double d) { return nv_out(fb((float)d)); }
#define ONE 0x3F800000u
#define MONE 0xBF800000u

/* ---- ordered helpers (flushed inputs) ---- */
NV_INLINE u32 nv_min(u32 a, u32 b) {          /* fminf: a NaN loses to a number; -0 < +0 (assumption) */
  a = nv_in(a); b = nv_in(b);
  if (nv_isnan(a)) return nv_isnan(b) ? NIMBUS_VFPU_QNAN : b;
  if (nv_isnan(b)) return a;
  if (bf(a) == bf(b)) return (a | b) & 0x80000000u ? (a & 0x80000000u ? a : b) : a;
  return bf(a) < bf(b) ? a : b;
}
NV_INLINE u32 nv_max(u32 a, u32 b) {
  a = nv_in(a); b = nv_in(b);
  if (nv_isnan(a)) return nv_isnan(b) ? NIMBUS_VFPU_QNAN : b;
  if (nv_isnan(b)) return a;
  if (bf(a) == bf(b)) return (a & 0x80000000u) ? b : a;
  return bf(a) > bf(b) ? a : b;
}
/* Output saturation, defined as the docs' fminf(fmaxf(x, lo), 1.0f): a NaN becomes lo (ASSUMPTION, see NOTES). */
NV_INLINE u32 nv_sat0(u32 r) { return nv_min(nv_max(r, 0u), ONE); }
NV_INLINE u32 nv_sat1(u32 r) { return nv_min(nv_max(r, MONE), ONE); }

/* ---- prefixes ---- */
enum { PS_NONE = 0, PS_SWZ = 1, PS_FULL = 2 };          /* source prefix support */
enum { PD_NONE = 0, PD_MASK = 1, PD_FULL = 2 };         /* destination prefix support */
static const u32 nv_pfx_cst[8] = {0x00000000u, 0x3F800000u, 0x40000000u, 0x3F000000u,   /* 0 1 2 1/2 */
                                  0x40400000u, 0x3EAAAAABu, 0x3E800000u, 0x3E2AAAABu};  /* 3 1/3 1/4 1/6 */
typedef struct { u32 s, t, d; } Pfx;
NV_INLINE Pfx nv_pfx(NimbusPspCtx* c, u32 fs, u32 ft, u32 fd) {
  Pfx p;
  p.s = fs == NIMBUS_VFPU_PFX_NONE ? c->vfpu_ctrl[NPV_PFXS] : (fs & 0xFFFFFu);
  p.t = ft == NIMBUS_VFPU_PFX_NONE ? c->vfpu_ctrl[NPV_PFXT] : (ft & 0xFFFFFu);
  p.d = fd == NIMBUS_VFPU_PFX_NONE ? c->vfpu_ctrl[NPV_PFXD] : (fd & 0xFFFu);
  return p;
}
NV_INLINE void nv_consume(NimbusPspCtx* c) {
  c->vfpu_ctrl[NPV_PFXS] = NIMBUS_VFPU_PFX_IDENTITY;
  c->vfpu_ctrl[NPV_PFXT] = NIMBUS_VFPU_PFX_IDENTITY;
  c->vfpu_ctrl[NPV_PFXD] = 0;
}
/* Read an n-element vector operand through a source prefix. */
NV_INLINE void nv_src(const u32* v, u32 field, int n, u32 pfx, int mode, u32 out[4]) {
  const uint8_t* line = nv_line[n][field & 127];
  if (mode == PS_NONE || (mode == PS_FULL && pfx == NIMBUS_VFPU_PFX_IDENTITY) || (mode == PS_SWZ && (pfx & 0xFFu) == 0xE4u)) {
    for (int i = 0; i < n; i++) out[i] = v[line[i]];
    return;
  }
  for (int i = 0; i < n; i++) {
    const u32 swz = (pfx >> (2 * i)) & 3u;
    if (mode == PS_SWZ) { out[i] = v[line[swz]]; continue; }
    const u32 ab = (pfx >> (8 + i)) & 1u, cs = (pfx >> (12 + i)) & 1u, ng = (pfx >> (16 + i)) & 1u;
    u32 x;
    if (cs) x = nv_pfx_cst[swz + 4 * ab];
    else { x = v[line[swz]]; if (ab) x &= 0x7FFFFFFFu; }
    if (ng) x ^= 0x80000000u;
    out[i] = x;
  }
}
/* Write n results through a destination prefix. `idx` = destination element indices. */
NV_INLINE void nv_dst(u32* v, const uint8_t* idx, int n, u32 pfx, int mode, const u32* r) {
  if (mode == PD_NONE || pfx == 0) { for (int i = 0; i < n; i++) v[idx[i]] = r[i]; return; }
  for (int i = 0; i < n; i++) {
    if (i < 4 && ((pfx >> (8 + i)) & 1u)) continue;
    u32 x = r[i];
    if (mode == PD_FULL && i < 4) {
      const u32 sat = (pfx >> (2 * i)) & 3u;
      if (sat == 1) x = nv_sat0(x);
      else if (sat == 3) x = nv_sat1(x);            /* sat == 2: no clamp (ASSUMPTION) */
    }
    v[idx[i]] = x;
  }
}

/* ---- transcendental kernels (binary64 internally, one final rounding) ---- */
NV_INLINE double horner(const u64* c, int n, double z) {
  double s = bd(c[n - 1]);
  for (int i = n - 2; i >= 0; i--) s = s * z + bd(c[i]);
  return s;
}
NV_INLINE double S_(double r) { return r * horner(nv_sin_c, 11, r * r); }   /* sin(pi/2 r) */
NV_INLINE double C_(double r) { return horner(nv_cos_c, 11, r * r); }       /* cos(pi/2 r) */
/* x (flushed, finite) -> nearest integer n (ties to even) and r = x - n in [-1/2, 1/2]; quadrant = n mod 4. */
NV_INLINE void nv_reduce(u32 x, double* r, int* q) {
  const double d = (double)bf(x);
  if ((x & 0x7FFFFFFFu) >= 0x4C000000u) { *r = 0.0; *q = 0; return; }       /* |x| >= 2^25: a multiple of 4 */
  const double big = 6755399441055744.0;                                    /* 1.5 * 2^52 */
  const double n = (d + big) - big;
  *r = d - n;
  *q = (int)((long long)n & 3);
}
NV_NOINLINE u32 nv_sincos(u32 x, int want_cos) {
  x = nv_in(x);
  if ((x & 0x7F800000u) == 0x7F800000u) return NIMBUS_VFPU_QNAN;
  double r; int q;
  nv_reduce(x, &r, &q);
  if (want_cos) q = (q + 1) & 3;                    /* cos(pi/2 x) = sin(pi/2 (x + 1)) */
  double y;
  switch (q) { case 0: y = S_(r); break; case 1: y = C_(r); break; case 2: y = -S_(r); break; default: y = -C_(r); }
  u32 o = OD(y);
  if ((o & 0x7FFFFFFFu) == 0) o = (!want_cos && x == 0x80000000u) ? 0x80000000u : 0;   /* zeros: +0 except sin(-0) */
  return o;
}
uint32_t nimbus_vfpu_sin(uint32_t x) { return nv_sincos(x, 0); }
uint32_t nimbus_vfpu_cos(uint32_t x) { return nv_sincos(x, 1); }

NV_INLINE double nv_asin_small(double a) { return a * horner(nv_asin_c, 34, a * a); }   /* |a| <= 1/2 */
uint32_t nimbus_vfpu_asin(uint32_t x) {
  x = nv_in(x);
  if (nv_isnan(x) || (x & 0x7FFFFFFFu) > ONE) return NIMBUS_VFPU_QNAN;
  const double a = (double)bf(x & 0x7FFFFFFFu);
  double y;
  if (a <= 0.5) y = nv_asin_small(a) * bd(NV_D_2_PI);
  else y = (bd(NV_D_PI_2) - 2.0 * nv_asin_small(__builtin_sqrt((1.0 - a) * 0.5))) * bd(NV_D_2_PI);
  return OD(y) | (x & 0x80000000u);
}
NV_INLINE double nv_pow2i(int n) { return bd((u64)(n + 1023) << 52); }   /* -1022 <= n <= 1023 */
NV_INLINE u32 nv_exp2_core(double d) {                                    /* -128 < d < 128 */
  const double big = 6755399441055744.0;
  const double n = (d + big) - big;
  const double f = d - n;
  return OD(horner(nv_exp2_c, 18, f) * nv_pow2i((int)n));
}
uint32_t nimbus_vfpu_exp2(uint32_t x) {
  x = nv_in(x);
  if (nv_isnan(x)) return NIMBUS_VFPU_QNAN;
  const float f = bf(x);
  if (f >= 128.0f) return 0x7F800000u;
  if (f <= -127.0f) return 0;
  return nv_exp2_core((double)f);
}
uint32_t nimbus_vfpu_rexp2(uint32_t x) {
  x = nv_in(x);
  if (nv_isnan(x)) return NIMBUS_VFPU_QNAN;
  const float f = bf(x);
  if (f >= 127.0f) return 0;
  if (f <= -128.0f) return 0x7F800000u;
  return nv_exp2_core(-(double)f);
}
uint32_t nimbus_vfpu_log2(uint32_t x) {
  x = nv_in(x);
  if (nv_isnan(x)) return NIMBUS_VFPU_QNAN;
  if ((x & 0x7FFFFFFFu) == 0) return 0xFF800000u;            /* log2(+-0) = -inf */
  if (x & 0x80000000u) return NIMBUS_VFPU_QNAN;
  if (x == 0x7F800000u) return x;
  int e = (int)(x >> 23) - 127;
  double m = (double)bf((x & 0x007FFFFFu) | ONE);            /* [1, 2) */
  if (m > bd(NV_D_SQRT2)) { m *= 0.5; e += 1; }
  const double s = (m - 1.0) / (m + 1.0);
  const double ln = 2.0 * s * horner(nv_atanh_c, 14, s * s);
  return OD((double)e + ln * bd(NV_D_LOG2E));
}
uint32_t nimbus_vfpu_rcp(uint32_t x) { return OF(1.0f / F(x)); }
uint32_t nimbus_vfpu_rsq(uint32_t x) {
  x = nv_in(x);
  if (nv_isnan(x)) return NIMBUS_VFPU_QNAN;
  if ((x & 0x7FFFFFFFu) == 0) return (x & 0x80000000u) | 0x7F800000u;   /* 1/sqrt(+-0) = +-inf */
  if (x & 0x80000000u) return NIMBUS_VFPU_QNAN;
  return OD(1.0 / __builtin_sqrt((double)bf(x)));
}
uint32_t nimbus_vfpu_sqrt(uint32_t x) { return OF(__builtin_sqrtf(F(x))); }
uint32_t nimbus_vfpu_add(uint32_t a, uint32_t b) { return OF(F(a) + F(b)); }
uint32_t nimbus_vfpu_mul(uint32_t a, uint32_t b) { return OF(F(a) * F(b)); }
uint32_t nimbus_vfpu_div(uint32_t a, uint32_t b) { return OF(F(a) / F(b)); }
uint32_t nimbus_vfpu_cst(uint32_t i) { return nv_vcst[i & 31]; }

/* ---- half precision ---- */
uint32_t nimbus_vfpu_h2f(uint32_t h) {
  const u32 s = (h & 0x8000u) << 16, e = (h >> 10) & 0x1Fu, m = h & 0x3FFu;
  if (e == 31) return s | 0x7F800000u | (m << 13);
  if (e == 0) {
    if (m == 0) return s;
    return s | fb((float)m * (1.0f / 16777216.0f));            /* m * 2^-24, exact */
  }
  return s | ((e + 112) << 23) | (m << 13);
}
uint32_t nimbus_vfpu_f2h(uint32_t x) {
  x = nv_in(x);
  const u32 s = (x >> 16) & 0x8000u, ax = x & 0x7FFFFFFFu;
  if (ax > 0x7F800000u) return s | 0x7C00u | (ax & 0x3FFu);       /* NaN: low mantissa bits kept (docs note) */
  if (ax == 0x7F800000u) return s | 0x7C00u;
  if (ax >= 0x477FF000u) return s | 0x7C00u;                     /* rounds to >= 65520: overflow to inf */
  if (ax < 0x33000000u) return s;                                /* < 2^-25: rounds to 0 */
  const int e = (int)(ax >> 23) - 127;
  u32 mant = (ax & 0x7FFFFFu) | 0x800000u;
  int shift;                                                     /* bits to drop from the 24-bit significand */
  u32 he;
  if (e < -14) { shift = 13 + (-14 - e); he = 0; } else { shift = 13; he = (u32)(e + 15); }
  const u32 keep = mant >> shift, rem = mant & ((1u << shift) - 1u), half = 1u << (shift - 1);
  u32 r = keep + ((rem > half || (rem == half && (keep & 1u))) ? 1u : 0u);
  if (he == 0) return s | r;                                     /* subnormal half (r may carry into exponent 1) */
  u32 hbits = (he << 10) + (r - 0x400u);                         /* r in [0x400, 0x800] */
  return s | hbits;
}

/* ---- float <-> int ---- */
enum { RN_ = 0, RZ_ = 1, RU_ = 2, RD_ = 3 };
NV_INLINE double nv_round_d(double d, int mode) {    /* |d| < 2^52 */
  const double big = 4503599627370496.0;            /* 2^52 */
  if (mode == RN_) {
    if (d >= 0) return (d + big) - big;
    return -((-d + big) - big);
  }
  double t = (double)(long long)d;                  /* truncation */
  if (mode == RU_ && t < d) t += 1.0;
  if (mode == RD_ && t > d) t -= 1.0;
  return t;
}
NV_INLINE u32 nv_f2i(u32 x, u32 scale, int mode) {
  x = nv_in(x);
  if (nv_isnan(x)) return 0x7FFFFFFFu;                            /* ASSUMPTION: NaN -> INT_MAX */
  if ((x & 0x7F800000u) == 0x7F800000u) return (x & 0x80000000u) ? 0x80000000u : 0x7FFFFFFFu;
  double d = (double)bf(x) * nv_pow2i((int)scale);
  if (d >= 2147483648.0) return 0x7FFFFFFFu;
  if (d <= -2147483649.0) return 0x80000000u;
  d = nv_round_d(d, mode);
  if (d >= 2147483648.0) return 0x7FFFFFFFu;
  if (d < -2147483648.0) return 0x80000000u;
  return (u32)(int32_t)(long long)d;
}
NV_INLINE u32 nv_i2f(u32 x, u32 scale) { return OD((double)(int32_t)x * bd((u64)(1023 - (int)scale) << 52)); }

/* ---- PRNG (vrnds/vrndi/vrndf1/vrndf2): ASSUMPTION, not the hardware generator. xorshift128 over RCX0..RCX3. ---- */
NV_INLINE u32 nv_rand(NimbusPspCtx* c) {
  u32* s = &c->vfpu_ctrl[NPV_RCX0];
  if ((s[0] | s[1] | s[2] | s[3]) == 0) s[0] = 0x9E3779B9u;
  u32 t = s[0] ^ (s[0] << 11);
  s[0] = s[1]; s[1] = s[2]; s[2] = s[3];
  s[3] = s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8);
  return s[3];
}
static void nv_seed(NimbusPspCtx* c, u32 seed) {
  u32* s = &c->vfpu_ctrl[NPV_RCX0];
  u64 z = seed;
  for (int i = 0; i < 4; i++) {                                    /* splitmix64 expansion */
    z += 0x9E3779B97F4A7C15ull;
    u64 q = z;
    q = (q ^ (q >> 30)) * 0xBF58476D1CE4E5B9ull;
    q = (q ^ (q >> 27)) * 0x94D049BB133111EBull;
    s[i] = (u32)(q ^ (q >> 31));
  }
}
void nimbus_vfpu_ctrl_reset(NimbusPspCtx* c) {
  memset(c->vfpu_ctrl, 0, sizeof c->vfpu_ctrl);
  c->vfpu_ctrl[NPV_PFXS] = NIMBUS_VFPU_PFX_IDENTITY;
  c->vfpu_ctrl[NPV_PFXT] = NIMBUS_VFPU_PFX_IDENTITY;
  nv_seed(c, 0);
}
int nimbus_vfpu_host_env_ok(void) {
  volatile float tiny = 1.17549435e-38f, half = 0.5f, a = 1.0f, b = 16777216.0f;
  const float d = tiny * half;                     /* denormal unless FTZ */
  volatile float din = 5.87747175e-39f;            /* 2^-127: denormal input */
  const float r = b + a;                            /* 2^24 + 1 -> 2^24 under RNE */
  const float r2 = (b + 2.0f) + a;                  /* 2^24 + 3 -> 2^24 + 4 under RNE (tie to even) */
  return fb(d) == 0x00400000u && fb(din * 2.0f) == 0x00800000u && fb(r) == 0x4B800000u && fb(r2) == 0x4B800002u;
}

/* ---- register tables ---- */
const uint8_t* nimbus_vfpu_vec_regs(uint32_t f, int n) { return nv_vec[n & 7 ? (n > 4 ? 4 : n) : 1][f & 127]; }
const uint8_t* nimbus_vfpu_line_regs(uint32_t f, int n) { return nv_line[n & 7 ? (n > 4 ? 4 : n) : 1][f & 127]; }
const uint8_t* nimbus_vfpu_mtx_regs(uint32_t f, int n) { return nv_mtx[n & 7 ? (n > 4 ? 4 : n) : 1][f & 127]; }

/* ---- reductions: exact binary64 products, summed left to right, one rounding to binary32 (ASSUMPTION: the hardware
 * accumulates wider than binary32; its exact width/order is unknown) ---- */
NV_INLINE u32 nv_dotn(const u32* a, const u32* b, int n) {
  double s = Dd(a[0]) * Dd(b[0]);
  for (int i = 1; i < n; i++) s += Dd(a[i]) * Dd(b[i]);
  return OD(s);
}
void nimbus_vfpu_fast_vdot(uint32_t* v, int n, const uint8_t* rd, const uint8_t* rs, const uint8_t* rt) {
  u32 a[4], b[4];
  for (int i = 0; i < n; i++) { a[i] = v[rs[i]]; b[i] = v[rt[i]]; }
  v[rd[0]] = nv_dotn(a, b, n);
}
void nimbus_vfpu_fast_vtfm(uint32_t* v, int n, const uint8_t* rd, const uint8_t* rs, const uint8_t* rt) {
  u32 b[4], o[4];
  for (int j = 0; j < n; j++) b[j] = v[rt[j]];
  for (int i = 0; i < n; i++) {
    u32 a[4];
    for (int j = 0; j < n; j++) a[j] = v[rs[n * i + j]];
    o[i] = nv_dotn(a, b, n);
  }
  for (int i = 0; i < n; i++) v[rd[i]] = o[i];
}

/* ---- the generic executor; `base` and `n` are compile-time constants in every generated wrapper ---- */
enum {
#define NV_ENUM(cn, s, mask, val, base, n) NVB_##cn,
  NIMBUS_VFPU_OP_LIST(NV_ENUM)
#undef NV_ENUM
  NVB__COUNT
};
enum { B_BVF = 1, B_BVFL, B_BVT, B_BVTL, B_LV, B_LVL, B_LVR, B_MFVC, B_MTVC, B_SV, B_SVL, B_SVR, B_VABS, B_VADD,
       B_VASIN, B_VAVG, B_VBFY1, B_VBFY2, B_VC2I, B_VCMOVF, B_VCMOVT, B_VCMP, B_VCOS, B_VCRS, B_VCRSP, B_VCST, B_VDET,
       B_VDIV, B_VDOT, B_VEXP2, B_VF2H, B_VF2ID, B_VF2IN, B_VF2IU, B_VF2IZ, B_VFAD, B_VFIM, B_VFLUSH, B_VH2F, B_VHDP,
       B_VHTFM2, B_VHTFM3, B_VHTFM4, B_VI2C, B_VI2F, B_VI2S, B_VI2UC, B_VI2US, B_VIDT, B_VIIM, B_VLGB, B_VLOG2,
       B_VMAX, B_VMFVC, B_VMIDT, B_VMIN, B_VMMOV, B_VMMUL, B_VMONE, B_VMOV, B_VMSCL, B_VMTVC, B_VMUL, B_VMZERO,
       B_VNEG, B_VNOP, B_VNRCP, B_VNSIN, B_VOCP, B_VONE, B_VPFXD, B_VPFXS, B_VPFXT, B_VQMUL, B_VRCP, B_VREXP2,
       B_VRNDF1, B_VRNDF2, B_VRNDI, B_VRNDS, B_VROT, B_VRSQ, B_VS2I, B_VSAT0, B_VSAT1, B_VSBN, B_VSBZ, B_VSCL,
       B_VSCMP, B_VSGE, B_VSGN, B_VSIN, B_VSLT, B_VSOCP, B_VSQRT, B_VSRT1, B_VSRT2, B_VSRT3, B_VSRT4, B_VSUB,
       B_VSYNC, B_VT4444, B_VT5551, B_VT5650, B_VTFM2, B_VTFM3, B_VTFM4, B_VUC2IFS, B_VUS2I, B_VWBN, B_VZERO };

NV_INLINE u32 ctrl_read(NimbusPspCtx* c, u32 cr) {
  if (cr < 128) return VV(c)[nv_vec[1][cr][0]];                 /* mfv: data register (single-element field) */
  cr -= 128;
  return cr < 16 ? c->vfpu_ctrl[cr] : 0;                        /* unknown control numbers read 0 (ASSUMPTION) */
}
NV_INLINE void ctrl_write(NimbusPspCtx* c, u32 cr, u32 x) {
  if (cr < 128) { VV(c)[nv_vec[1][cr][0]] = x; return; }
  cr -= 128;
  switch (cr) {
  case NPV_PFXS: case NPV_PFXT: c->vfpu_ctrl[cr] = x & 0xFFFFFu; break;
  case NPV_PFXD: c->vfpu_ctrl[cr] = x & 0xFFFu; break;
  case NPV_CC: c->vfpu_ctrl[cr] = x & 0x3Fu; break;
  case NPV_REV: break;                                   /* read only */
  default: if (cr < 16) c->vfpu_ctrl[cr] = x; break;            /* INF4/RSV5/RSV6/RCX0..7: raw (ASSUMPTION) */
  }
}
NV_INLINE int nv_cmp(u32 cond, u32 a, u32 b) {
  a = nv_in(a); b = nv_in(b);
  const float x = bf(a), y = bf(b);
  switch (cond & 15u) {
  case 0: return 0;                       /* FL */
  case 1: return x == y;                  /* EQ */
  case 2: return x < y;                   /* LT */
  case 3: return x <= y;                  /* LE */
  case 4: return 1;                       /* TR */
  case 5: return !(x == y);               /* NE (true when unordered: ASSUMPTION) */
  case 6: return x >= y;                  /* GE */
  case 7: return x > y;                   /* GT */
  case 8: return (a & 0x7FFFFFFFu) == 0;  /* EZ */
  case 9: return nv_isnan(a);             /* EN */
  case 10: return (a & 0x7FFFFFFFu) == 0x7F800000u;           /* EI */
  case 11: return (a & 0x7F800000u) == 0x7F800000u;           /* ES: NaN or inf */
  case 12: return (a & 0x7FFFFFFFu) != 0;                     /* NZ */
  case 13: return !nv_isnan(a);                               /* NN */
  case 14: return (a & 0x7FFFFFFFu) != 0x7F800000u;           /* NI */
  default: return (a & 0x7F800000u) != 0x7F800000u;           /* NS */
  }
}
/* vrot immediate (docs table): bits 1..0 = cosine lane, bits 3..2 = sine lane (equal -> every other lane gets sine),
 * bit 4 = negate the sine. Lanes >= n are dropped (pair form = first two lanes of the table). */
NV_INLINE void nv_vrot(u32 imm, u32 x, int n, u32 out[4]) {
  const u32 s0 = nimbus_vfpu_sin(x), co = nimbus_vfpu_cos(x);
  const u32 s = (imm & 16u) ? (s0 ^ 0x80000000u) : s0;
  const int ci = (int)(imm & 3u), si = (int)((imm >> 2) & 3u);
  for (int i = 0; i < n; i++) out[i] = (i == ci) ? co : (si == ci || i == si) ? s : 0u;
}

/* Optimised builds specialise nv_run per mnemonic (base/n constant -> the switch folds away); -O0 builds share one copy
 * so debug builds stay small and fast to compile. Both run the same source, so results are identical. */
#if defined(__OPTIMIZE__)
#define NV_RUN_ATTR static inline __attribute__((always_inline))
#else
#define NV_RUN_ATTR static __attribute__((noinline))
#endif
NV_RUN_ATTR void nv_run(NimbusPspCtx* c, u32 w, int base, int n, u32 fs, u32 ft, u32 fd) {
  u32* v = VV(c);
  const u32 fdr = w & 127u, fsr = (w >> 8) & 127u, ftr = (w >> 16) & 127u;
  u32 a[4], b[4], r[16];
  Pfx p;
#define PFX() (p = nv_pfx(c, fs, ft, fd))
#define SRC(field, k, mode, out) nv_src(v, (field), (k), p.s, (mode), (out))
#define SRCT(field, k, mode, out) nv_src(v, (field), (k), p.t, (mode), (out))
#define DST(k, mode) nv_dst(v, nv_vec[(k) > 4 ? 4 : (k)][fdr], (k), p.d, (mode), r)
#define DONE() nv_consume(c)
  switch (base) {
  /* -- element-wise binary, full prefixes -- */
  case B_VADD: case B_VSUB: case B_VMUL: case B_VMIN: case B_VMAX: case B_VSGE: case B_VSLT: case B_VSCMP: case B_VSBN:
    PFX(); SRC(fsr, n, PS_FULL, a); SRCT(ftr, n, PS_FULL, b);
    for (int i = 0; i < n; i++) {
      switch (base) {
      case B_VADD: r[i] = OF(F(a[i]) + F(b[i])); break;
      case B_VSUB: r[i] = OF(F(a[i]) - F(b[i])); break;
      case B_VMUL: r[i] = OF(F(a[i]) * F(b[i])); break;
      case B_VMIN: r[i] = nv_min(a[i], b[i]); break;
      case B_VMAX: r[i] = nv_max(a[i], b[i]); break;
      case B_VSGE: r[i] = F(a[i]) >= F(b[i]) ? ONE : 0u; break;
      case B_VSLT: r[i] = F(a[i]) < F(b[i]) ? ONE : 0u; break;
      case B_VSCMP: r[i] = F(a[i]) < F(b[i]) ? MONE : F(a[i]) > F(b[i]) ? ONE : 0u; break;
      default: {                                                            /* vsbn */
        const u32 x = nv_in(a[i]);
        r[i] = ((x & 0x7FFFFFFFu) == 0 || (x & 0x7F800000u) == 0x7F800000u) ? x
             : (x & 0x807FFFFFu) | (((b[i] + 127u) & 0xFFu) << 23);
      }
      }
    }
    DST(n, PD_FULL); DONE(); return;
  case B_VDIV:                                                              /* docs: no prefixes */
    PFX(); SRC(fsr, n, PS_NONE, a); SRCT(ftr, n, PS_NONE, b);
    for (int i = 0; i < n; i++) r[i] = OF(F(a[i]) / F(b[i]));
    DST(n, PD_NONE); DONE(); return;
  case B_VSCL:                                                              /* rt: single, no prefix */
    PFX(); SRC(fsr, n, PS_FULL, a); b[0] = v[nv_vec[1][ftr][0]];
    for (int i = 0; i < n; i++) r[i] = OF(F(a[i]) * F(b[0]));
    DST(n, PD_FULL); DONE(); return;
  case B_VDOT:
    PFX(); SRC(fsr, n, PS_FULL, a); SRCT(ftr, n, PS_FULL, b);
    r[0] = nv_dotn(a, b, n); DST(1, PD_FULL); DONE(); return;
  case B_VHDP: {                                                            /* rs: no prefix */
    PFX(); SRC(fsr, n, PS_NONE, a); SRCT(ftr, n, PS_FULL, b);
    double s = Dd(b[n - 1]);
    if (n > 1) { s = Dd(a[0]) * Dd(b[0]); for (int i = 1; i < n - 1; i++) s += Dd(a[i]) * Dd(b[i]); s += Dd(b[n - 1]); }
    r[0] = OD(s); DST(1, PD_FULL); DONE(); return;
  }
  case B_VDET:                                                              /* rs full, rt none */
    PFX(); SRC(fsr, 2, PS_FULL, a); SRCT(ftr, 2, PS_NONE, b);
    r[0] = OD(Dd(a[0]) * Dd(b[1]) - Dd(a[1]) * Dd(b[0])); DST(1, PD_FULL); DONE(); return;
  case B_VCRS:                                                              /* s/t none, d full */
    PFX(); SRC(fsr, 3, PS_NONE, a); SRCT(ftr, 3, PS_NONE, b);
    r[0] = OF(F(a[1]) * F(b[2])); r[1] = OF(F(a[2]) * F(b[0])); r[2] = OF(F(a[0]) * F(b[1]));
    DST(3, PD_FULL); DONE(); return;
  case B_VCRSP:
    PFX(); SRC(fsr, 3, PS_NONE, a); SRCT(ftr, 3, PS_NONE, b);
    r[0] = OD(Dd(a[1]) * Dd(b[2]) - Dd(a[2]) * Dd(b[1]));
    r[1] = OD(Dd(a[2]) * Dd(b[0]) - Dd(a[0]) * Dd(b[2]));
    r[2] = OD(Dd(a[0]) * Dd(b[1]) - Dd(a[1]) * Dd(b[0]));
    DST(3, PD_NONE); DONE(); return;
  case B_VQMUL: {
    PFX(); SRC(fsr, 4, PS_NONE, a); SRCT(ftr, 4, PS_NONE, b);
    const double s0 = Dd(a[0]), s1 = Dd(a[1]), s2 = Dd(a[2]), s3 = Dd(a[3]);
    const double t0 = Dd(b[0]), t1 = Dd(b[1]), t2 = Dd(b[2]), t3 = Dd(b[3]);
    r[0] = OD(s3 * t0 - s2 * t1 + s1 * t2 + s0 * t3);
    r[1] = OD(s3 * t1 + s2 * t0 + s1 * t3 - s0 * t2);
    r[2] = OD(s3 * t2 + s2 * t3 - s1 * t0 + s0 * t1);
    r[3] = OD(s3 * t3 - s2 * t2 - s1 * t1 - s0 * t0);
    DST(4, PD_NONE); DONE(); return;
  }
  /* -- element-wise unary -- */
  case B_VMOV: case B_VABS: case B_VNEG: case B_VSAT0: case B_VSAT1: case B_VRCP: case B_VRSQ: case B_VSIN: case B_VCOS:
  case B_VEXP2: case B_VLOG2: case B_VSQRT: case B_VASIN: case B_VNRCP: case B_VNSIN: case B_VREXP2: case B_VSGN:
  case B_VOCP: case B_VLGB: case B_VSBZ: {
    const int sm = (base == B_VABS || base == B_VNEG) ? PS_SWZ
                 : (base == B_VNRCP || base == B_VNSIN || base == B_VREXP2 || base == B_VOCP) ? PS_NONE : PS_FULL;
    const int dm = (base == B_VSAT0 || base == B_VSAT1) ? PD_MASK : PD_FULL;
    PFX(); SRC(fsr, n, sm, a);
    for (int i = 0; i < n; i++) {
      const u32 x = a[i];
      switch (base) {
      case B_VMOV: r[i] = x; break;
      case B_VABS: r[i] = x & 0x7FFFFFFFu; break;
      case B_VNEG: r[i] = x ^ 0x80000000u; break;
      case B_VSAT0: r[i] = nv_sat0(nv_in(x)); break;
      case B_VSAT1: r[i] = nv_sat1(nv_in(x)); break;
      case B_VRCP: r[i] = nimbus_vfpu_rcp(x); break;
      case B_VNRCP: { const u32 y = nimbus_vfpu_rcp(x); r[i] = y == NIMBUS_VFPU_QNAN ? y : y ^ 0x80000000u; break; }
      case B_VRSQ: r[i] = nimbus_vfpu_rsq(x); break;
      case B_VSIN: r[i] = nimbus_vfpu_sin(x); break;
      case B_VNSIN: { const u32 y = nimbus_vfpu_sin(x); r[i] = y == NIMBUS_VFPU_QNAN ? y : y ^ 0x80000000u; break; }
      case B_VCOS: r[i] = nimbus_vfpu_cos(x); break;
      case B_VEXP2: r[i] = nimbus_vfpu_exp2(x); break;
      case B_VREXP2: r[i] = nimbus_vfpu_rexp2(x); break;
      case B_VLOG2: r[i] = nimbus_vfpu_log2(x); break;
      case B_VSQRT: r[i] = nimbus_vfpu_sqrt(x); break;
      case B_VASIN: r[i] = nimbus_vfpu_asin(x); break;
      case B_VSGN: { const u32 y = nv_in(x); r[i] = nv_isnan(y) || !(y & 0x7FFFFFFFu) ? 0u : (y & 0x80000000u) ? MONE : ONE; break; }
      case B_VOCP: r[i] = OF(1.0f - F(x)); break;
      case B_VLGB: {
        const u32 y = nv_in(x);
        if (nv_isnan(y)) r[i] = NIMBUS_VFPU_QNAN;
        else if ((y & 0x7FFFFFFFu) == 0) r[i] = 0xFF800000u;
        else if ((y & 0x7F800000u) == 0x7F800000u) r[i] = 0x7F800000u;
        else r[i] = fb((float)((int)((y >> 23) & 0xFFu) - 127));
        break;
      }
      default: {                                                             /* vsbz */
        const u32 y = nv_in(x);
        r[i] = ((y & 0x7FFFFFFFu) == 0 || nv_isnan(y)) ? y : (y & 0x007FFFFFu) | ONE;
      }
      }
    }
    DST(n, dm); DONE(); return;
  }
  case B_VSRT1: case B_VSRT2: case B_VSRT3: case B_VSRT4: case B_VBFY1: case B_VBFY2:
    PFX(); SRC(fsr, n, PS_NONE, a);
    switch (base) {
    case B_VSRT1: r[0] = nv_min(a[0], a[1]); r[1] = nv_max(a[0], a[1]); r[2] = nv_min(a[2], a[3]); r[3] = nv_max(a[2], a[3]); break;
    case B_VSRT2: r[0] = nv_min(a[0], a[3]); r[1] = nv_min(a[1], a[2]); r[2] = nv_max(a[1], a[2]); r[3] = nv_max(a[0], a[3]); break;
    case B_VSRT3: r[0] = nv_max(a[0], a[1]); r[1] = nv_min(a[0], a[1]); r[2] = nv_max(a[2], a[3]); r[3] = nv_min(a[2], a[3]); break;
    case B_VSRT4: r[0] = nv_max(a[0], a[3]); r[1] = nv_max(a[1], a[2]); r[2] = nv_min(a[1], a[2]); r[3] = nv_min(a[0], a[3]); break;
    case B_VBFY1:
      r[0] = OF(F(a[0]) + F(a[1])); r[1] = OF(F(a[0]) - F(a[1]));
      if (n == 4) { r[2] = OF(F(a[2]) + F(a[3])); r[3] = OF(F(a[2]) - F(a[3])); }
      break;
    default: r[0] = OF(F(a[0]) + F(a[2])); r[1] = OF(F(a[1]) + F(a[3])); r[2] = OF(F(a[0]) - F(a[2])); r[3] = OF(F(a[1]) - F(a[3]));
    }
    DST(n, PD_FULL); DONE(); return;
  case B_VFAD: case B_VAVG: {
    PFX(); SRC(fsr, n, PS_FULL, a);
    double s = Dd(a[0]);
    for (int i = 1; i < n; i++) s += Dd(a[i]);
    r[0] = base == B_VFAD ? OD(s) : OD(s / (double)n);
    DST(1, PD_FULL); DONE(); return;
  }
  case B_VSOCP:                                                             /* docs: no prefixes */
    PFX(); SRC(fsr, n, PS_NONE, a);
    for (int i = 0; i < n; i++) {
      r[2 * i] = nv_sat0(OF(1.0f - F(a[i])));
      r[2 * i + 1] = nv_sat0(nv_in(a[i]));
    }
    DST(2 * n, PD_NONE); DONE(); return;
  /* -- conversions -- */
  case B_VI2F:
    PFX(); SRC(fsr, n, PS_SWZ, a);
    for (int i = 0; i < n; i++) r[i] = nv_i2f(a[i], ftr & 31u);
    DST(n, PD_FULL); DONE(); return;
  case B_VF2IN: case B_VF2IZ: case B_VF2IU: case B_VF2ID: {
    const int mode = base == B_VF2IN ? RN_ : base == B_VF2IZ ? RZ_ : base == B_VF2IU ? RU_ : RD_;
    PFX(); SRC(fsr, n, PS_FULL, a);
    for (int i = 0; i < n; i++) r[i] = nv_f2i(a[i], ftr & 31u, mode);
    DST(n, PD_MASK); DONE(); return;
  }
  case B_VI2UC: case B_VI2C:
    PFX(); SRC(fsr, 4, PS_SWZ, a);
    r[0] = 0;
    for (int i = 0; i < 4; i++) {
      const u32 x = a[i];
      const u32 byte = base == B_VI2UC ? ((x & 0x80000000u) ? 0u : (x >> 23) & 0xFFu) : (x >> 24) & 0xFFu;
      r[0] |= byte << (8 * i);
    }
    DST(1, PD_MASK); DONE(); return;
  case B_VI2US: case B_VI2S:
    PFX(); SRC(fsr, n, PS_SWZ, a);
    for (int i = 0; i < n / 2; i++) {
      u32 o = 0;
      for (int k = 0; k < 2; k++) {
        const u32 x = a[2 * i + k];
        const u32 h = base == B_VI2US ? ((x & 0x80000000u) ? 0u : (x >> 15) & 0xFFFFu) : (x >> 16) & 0xFFFFu;
        o |= h << (16 * k);
      }
      r[i] = o;
    }
    DST(n / 2, PD_MASK); DONE(); return;
  case B_VF2H:
    PFX(); SRC(fsr, n, PS_FULL, a);
    for (int i = 0; i < n / 2; i++) r[i] = nimbus_vfpu_f2h(a[2 * i]) | (nimbus_vfpu_f2h(a[2 * i + 1]) << 16);
    DST(n / 2, PD_MASK); DONE(); return;
  case B_VH2F:
    PFX(); SRC(fsr, n, PS_NONE, a);
    for (int i = 0; i < n; i++) { r[2 * i] = nimbus_vfpu_h2f(a[i] & 0xFFFFu); r[2 * i + 1] = nimbus_vfpu_h2f(a[i] >> 16); }
    DST(2 * n, PD_FULL); DONE(); return;
  case B_VS2I: case B_VUS2I:
    PFX(); SRC(fsr, n, PS_NONE, a);
    for (int i = 0; i < n; i++) {
      if (base == B_VS2I) { r[2 * i] = a[i] << 16; r[2 * i + 1] = a[i] & 0xFFFF0000u; }
      else { r[2 * i] = (a[i] << 15) & 0x7FFFFFFFu; r[2 * i + 1] = ((a[i] >> 16) << 15) & 0x7FFFFFFFu; }
    }
    DST(2 * n, PD_MASK); DONE(); return;
  case B_VC2I: case B_VUC2IFS:
    PFX(); SRC(fsr, 1, PS_NONE, a);
    for (int i = 0; i < 4; i++) {
      const u32 by = (a[0] >> (8 * i)) & 0xFFu;
      r[i] = base == B_VC2I ? by << 24 : (by << 23) | (by << 15) | (by << 7) | (by >> 1);
    }
    DST(4, PD_MASK); DONE(); return;
  case B_VT4444: case B_VT5551: case B_VT5650:
    PFX(); SRC(fsr, 4, PS_SWZ, a);
    for (int i = 0; i < 2; i++) {
      u32 o = 0;
      for (int k = 0; k < 2; k++) {
        const u32 x = a[2 * i + k];
        u32 h;
        if (base == B_VT4444) h = ((x >> 4) & 0xFu) | ((x >> 8) & 0xF0u) | ((x >> 12) & 0xF00u) | ((x >> 16) & 0xF000u);
        else if (base == B_VT5551) h = ((x >> 3) & 0x1Fu) | ((x >> 6) & 0x3E0u) | ((x >> 9) & 0x7C00u) | ((x >> 16) & 0x8000u);
        else h = ((x >> 3) & 0x1Fu) | ((x >> 5) & 0x7E0u) | ((x >> 8) & 0xF800u);
        o |= h << (16 * k);
      }
      r[i] = o;
    }
    DST(2, PD_NONE); DONE(); return;
  case B_VROT:
    PFX(); a[0] = v[nv_vec[1][fsr][0]];
    nv_vrot(ftr & 31u, a[0], n, r);
    DST(n, PD_NONE); DONE(); return;
  /* -- constants / generators -- */
  case B_VZERO: case B_VONE: case B_VIDT: case B_VCST: {
    PFX();
    const uint8_t* id = nv_vec[n][fdr];
    for (int i = 0; i < n; i++) {
      if (base == B_VZERO) r[i] = 0;
      else if (base == B_VONE) r[i] = ONE;
      else if (base == B_VCST) r[i] = nv_vcst[ftr & 31u];
      else r[i] = ((id[i] >> 2) & 3u) == (id[i] & 3u) ? ONE : 0u;          /* diagonal element of its matrix */
    }
    DST(n, PD_FULL); DONE(); return;
  }
  case B_VIIM: case B_VFIM: {
    PFX();
    const u32 imm = w & 0xFFFFu;
    r[0] = base == B_VIIM ? fb((float)(int16_t)imm) : nimbus_vfpu_h2f(imm);
    nv_dst(v, nv_vec[1][ftr], 1, p.d, PD_FULL, r);                        /* rd field is bits 22..16 */
    DONE(); return;
  }
  case B_VRNDI: case B_VRNDF1: case B_VRNDF2:
    PFX();
    for (int i = 0; i < n; i++) {
      const u32 x = nv_rand(c);
      r[i] = base == B_VRNDI ? x : ((x & 0x007FFFFFu) | (base == B_VRNDF1 ? ONE : 0x40000000u));
    }
    DST(n, PD_NONE); DONE(); return;
  case B_VRNDS:
    nv_seed(c, v[nv_vec[1][fsr][0]]); DONE(); return;
  /* -- matrices (docs: no prefixes on any operand) -- */
  case B_VMMUL: {
    const uint8_t *S = nv_mtx[n][fsr], *T = nv_mtx[n][ftr], *Dm = nv_mtx[n][fdr];
    for (int i = 0; i < n; i++)
      for (int k = 0; k < n; k++) {
        u32 x[4], y[4];
        for (int j = 0; j < n; j++) { x[j] = v[S[n * k + j]]; y[j] = v[T[n * i + j]]; }
        r[n * i + k] = nv_dotn(x, y, n);
      }
    for (int e = 0; e < n * n; e++) v[Dm[e]] = r[e];
    DONE(); return;
  }
  case B_VTFM2: case B_VTFM3: case B_VTFM4: case B_VHTFM2: case B_VHTFM3: case B_VHTFM4: {
    const int h = base == B_VHTFM2 || base == B_VHTFM3 || base == B_VHTFM4;
    const uint8_t* S = nv_mtx[n][fsr];
    const uint8_t* T = nv_vec[h ? n - 1 : n][ftr];
    for (int j = 0; j < n - h; j++) b[j] = v[T[j]];
    if (h) b[n - 1] = ONE;                                                  /* rs row . (rt, 1) */
    for (int i = 0; i < n; i++) {
      for (int j = 0; j < n; j++) a[j] = v[S[n * i + j]];
      if (h) {
        double s = Dd(a[n - 1]);
        if (n > 1) { s = Dd(a[0]) * Dd(b[0]); for (int j = 1; j < n - 1; j++) s += Dd(a[j]) * Dd(b[j]); s += Dd(a[n - 1]); }
        r[i] = OD(s);
      } else r[i] = nv_dotn(a, b, n);
    }
    { const uint8_t* Dv = nv_vec[n][fdr]; for (int i = 0; i < n; i++) v[Dv[i]] = r[i]; }
    DONE(); return;
  }
  case B_VMSCL: {
    const uint8_t *S = nv_mtx[n][fsr], *Dm = nv_mtx[n][fdr];
    const u32 k = v[nv_vec[1][ftr][0]];
    for (int e = 0; e < n * n; e++) r[e] = OF(F(v[S[e]]) * F(k));
    for (int e = 0; e < n * n; e++) v[Dm[e]] = r[e];
    DONE(); return;
  }
  case B_VMMOV: case B_VMIDT: case B_VMZERO: case B_VMONE: {
    const uint8_t *S = nv_mtx[n][fsr], *Dm = nv_mtx[n][fdr];
    for (int e = 0; e < n * n; e++)
      r[e] = base == B_VMMOV ? v[S[e]] : base == B_VMZERO ? 0u : base == B_VMONE ? ONE : (e / n == e % n ? ONE : 0u);
    for (int e = 0; e < n * n; e++) v[Dm[e]] = r[e];
    DONE(); return;
  }
  /* -- compare / conditional move -- */
  case B_VCMP: {
    PFX(); SRC(fsr, n, PS_FULL, a); SRCT(ftr, n, PS_FULL, b);
    u32 cc = c->vfpu_ctrl[NPV_CC], any = 0, all = 1;
    for (int i = 0; i < n; i++) {
      const u32 bit = (u32)nv_cmp(w & 15u, a[i], b[i]);
      cc = (cc & ~(1u << i)) | (bit << i);
      any |= bit; all &= bit;
    }
    cc = (cc & ~0x30u) | (any << 4) | (all << 5);
    c->vfpu_ctrl[NPV_CC] = cc & 0x3Fu;
    DONE(); return;
  }
  case B_VCMOVT: case B_VCMOVF: {
    PFX(); SRC(fsr, n, PS_FULL, a);
    const u32 sel = (w >> 16) & 7u, cc = c->vfpu_ctrl[NPV_CC];
    const uint8_t* Dv = nv_vec[n][fdr];
    for (int i = 0; i < n; i++) {
      int bit;
      if (sel == 6) bit = (int)((cc >> i) & 1u);
      else if (sel == 7) continue;                                         /* unspecified: no move (ASSUMPTION) */
      else bit = (int)((cc >> sel) & 1u);
      if (bit == (base == B_VCMOVT)) v[Dv[i]] = a[i];
    }
    DONE(); return;
  }
  /* -- control / moves -- */
  case B_VPFXS: c->vfpu_ctrl[NPV_PFXS] = w & 0xFFFFFu; return;
  case B_VPFXT: c->vfpu_ctrl[NPV_PFXT] = w & 0xFFFFFu; return;
  case B_VPFXD: c->vfpu_ctrl[NPV_PFXD] = w & 0xFFFu; return;
  case B_VNOP: DONE(); return;                                              /* docs: vnop consumes prefixes */
  case B_VFLUSH: case B_VSYNC: return;
  case B_MFVC: { const u32 g = (w >> 16) & 31u; const u32 x = ctrl_read(c, w & 0xFFu); if (g) c->r[g] = x; return; }
  case B_MTVC: ctrl_write(c, w & 0xFFu, c->r[(w >> 16) & 31u]); return;
  case B_VMFVC: v[nv_vec[1][fdr][0]] = ctrl_read(c, (w >> 8) & 0xFFu); return;
  case B_VMTVC: ctrl_write(c, w & 0xFFu, v[nv_vec[1][fsr][0]]); return;
  /* -- memory: little-endian guest, little-endian hosts; misaligned addresses are aligned down (see header) -- */
  case B_LV: case B_SV: {
    const u32 g = (w >> 21) & 31u;
    const u32 addr = c->r[g] + (u32)(int32_t)(int16_t)(w & 0xFFFCu);
    uint8_t* mem = NIMBUS_VFPU_MEMBASE(c);
    if (n == 1) {
      const u32 reg = nv_vec[1][((w >> 16) & 31u) | ((w & 3u) << 5)][0];
      uint8_t* hp = mem + ((addr & ~3u) & NV_MASK);
      if (base == B_LV) memcpy(&v[reg], hp, 4); else memcpy(hp, &v[reg], 4);
    } else {
      const uint8_t* q = nv_vec[4][((w >> 16) & 31u) | ((w & 1u) << 5)];
      uint8_t* hp = mem + ((addr & ~15u) & NV_MASK);
      if (base == B_LV) for (int i = 0; i < 4; i++) memcpy(&v[q[i]], hp + 4 * i, 4);
      else for (int i = 0; i < 4; i++) memcpy(hp + 4 * i, &v[q[i]], 4);    /* sv.q bit 1 (wb) ignored: cache hint */
    }
    return;
  }
  /* 1.7 (ULUS10234 stores bone / transform vectors with svr.q): left/right quad forms for a word-aligned address that need not be
   * quad-aligned. k = word index of the address inside its 16-byte line. lvr/svr move elements 0..3-k with the words addr..end of the
   * line; lvl/svl move elements 3-k..3 with the words start of the line..addr (element 3 at addr). The pair lvl A+12 / lvr A (svl / svr)
   * moves a whole quad at any word-aligned A; every element not covered keeps its value. Low two address bits are ignored. */
  case B_LVL: case B_LVR: case B_SVL: case B_SVR: {
    const u32 g = (w >> 21) & 31u;
    const u32 addr = (c->r[g] + (u32)(int32_t)(int16_t)(w & 0xFFFCu)) & ~3u;
    uint8_t* mem = NIMBUS_VFPU_MEMBASE(c);
    const uint8_t* q = nv_vec[4][((w >> 16) & 31u) | ((w & 1u) << 5)];
    const u32 k = (addr >> 2) & 3u;
    if (base == B_LVR || base == B_SVR) {
      for (u32 i = 0; i < 4u - k; i++) { uint8_t* hp = mem + ((addr + 4u * i) & NV_MASK); if (base == B_LVR) memcpy(&v[q[i]], hp, 4); else memcpy(hp, &v[q[i]], 4); }
    } else {
      for (u32 i = 0; i <= k; i++) { uint8_t* hp = mem + ((addr - 4u * i) & NV_MASK); if (base == B_LVL) memcpy(&v[q[3 - i]], hp, 4); else memcpy(hp, &v[q[3 - i]], 4); }
    }
    return;
  }
  default: return;                                                          /* branches, vwbn */
  }
#undef PFX
#undef SRC
#undef SRCT
#undef DST
#undef DONE
}

/* ---- the ABI: one function per mnemonic, dynamic and folded-prefix forms ---- */
#define NV_FN(cn, s, mask, val, base, n)                                                                  \
  NIMBUS_PSP_RT_API void nimbus_vfpu_##cn##_pfx(NimbusPspCtx* c, uint32_t w, uint32_t ps, uint32_t pt, uint32_t pd) { \
    nv_run(c, w, B_##base, n, ps, pt, pd);                                                                 \
  }                                                                                                        \
  NIMBUS_PSP_RT_API void nimbus_vfpu_##cn(NimbusPspCtx* c, uint32_t w) {                                   \
    nimbus_vfpu_##cn##_pfx(c, w, NIMBUS_VFPU_PFX_NONE, NIMBUS_VFPU_PFX_NONE, NIMBUS_VFPU_PFX_NONE);        \
  }
NIMBUS_VFPU_OP_LIST(NV_FN)
#undef NV_FN

/* include/nimbus_vfpu.h (lifter lane) declares bcond without the export attribute; adding it here is intended. */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdll-attribute-on-redeclaration"
#endif
NIMBUS_PSP_RT_API int nimbus_vfpu_bcond(NimbusPspCtx* c, uint32_t w) {
  const u32 bit = (c->vfpu_ctrl[NPV_CC] >> ((w >> 18) & 7u)) & 1u;
  return ((w >> 16) & 1u) ? (int)bit : (int)!bit;                          /* bit 16: 1 = bvt/bvtl, 0 = bvf/bvfl */
}
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

/* ---- interpreter lookup ---- */
typedef struct { u32 mask, val; const char* name; void (*fn)(NimbusPspCtx*, uint32_t); int base; } NvEntry;
static const NvEntry nv_table[] = {
#define NV_ROW(cn, s, mask, val, base, n) {mask, val, s, nimbus_vfpu_##cn, B_##base},
  NIMBUS_VFPU_OP_LIST(NV_ROW)
#undef NV_ROW
};
static const NvEntry* nv_find(u32 w) {
  for (size_t i = 0; i < sizeof nv_table / sizeof nv_table[0]; i++)
    if ((w & nv_table[i].mask) == nv_table[i].val) return &nv_table[i];
  return NULL;
}
const char* nimbus_vfpu_mnemonic(uint32_t w) { const NvEntry* e = nv_find(w); return e ? e->name : NULL; }
int nimbus_vfpu_exec(NimbusPspCtx* c, uint32_t w) {
  const NvEntry* e = nv_find(w);
  if (!e) return NIMBUS_VFPU_EXEC_UNKNOWN;
  switch (e->base) {
  case B_BVF: case B_BVFL: case B_BVT: case B_BVTL: return NIMBUS_VFPU_EXEC_BRANCH;
  case B_VWBN: return NIMBUS_VFPU_EXEC_UNSUPPORTED;
  case B_LVL: case B_LVR: case B_SVL: case B_SVR: break;                   /* 1.7: implemented (nv_run); any word address */
  case B_LV: case B_SV: {
    const u32 addr = c->r[(w >> 21) & 31u] + (u32)(int32_t)(int16_t)(w & 0xFFFCu);
    const u32 al = (w >> 26) == 0x32u || (w >> 26) == 0x3Au ? 3u : 15u;   /* lv.s / sv.s : quads */
    if (addr & al) return NIMBUS_VFPU_EXEC_ALIGN;
    break;
  }
  default: break;
  }
  e->fn(c, w);
  return NIMBUS_VFPU_EXEC_OK;
}

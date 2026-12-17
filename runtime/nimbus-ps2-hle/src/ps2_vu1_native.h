// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// Native VU1 helpers (Nimbus 1.8, ORCH, owner 2026-11-08 01:4x: "no interpreter / FIFO / delayed clocks - hardcoded"). The VU1
// programs the game uploads are compiled by tools/ps2recomp/vu1native.py into straight-line SIMD C against this header: the
// register file lives in locals for the run, every pair is plain float32 vector arithmetic (FTZ/DAZ on the thread stands in
// for the VU's no-denormal rule; +-Inf/NaN results are folded to +-Fmax like the hardware's saturation), Q/P results and flag
// reads are resolved at generation time by program position (no cycle counter at run time), branches are gotos, XGKICK calls
// the GS. The persistent state between runs (MSCNT continues a program) is the host's NimbusPs2VuRegs + pc.
#pragma once
#include "ps2_vu1_model.h"   /* Vu1 (persistent registers + pc), Ps2Machine, ps2_vu1_kick, ps2_vif1_tops/itops */
#include <math.h>

typedef float    v4f __attribute__((vector_size(16)));
typedef uint32_t v4u __attribute__((vector_size(16)));
typedef int32_t  v4i __attribute__((vector_size(16)));
#define VN_INL static inline __attribute__((always_inline))

#define VN_FMAX 0x7F7FFFFFu
/* owner rule 1 (2026-11-08): float ops map straight to the hardware vector instructions, no software saturation folds.
 * VN_SATURATE=1 re-enables the +-Fmax fold of Inf/NaN results (bit ops, branch-free) if a scene ever needs it. */
#ifndef VN_SATURATE
#define VN_SATURATE 0
#endif
#if VN_SATURATE
VN_INL v4f vn_fix(v4f x) { v4u u = (v4u)x; v4u bad = (v4u)((u & 0x7F800000u) == 0x7F800000u); return (v4f)((u & ~bad) | (bad & ((u & 0x80000000u) | VN_FMAX))); }
VN_INL float vn_fix1(float x) { uint32_t u; memcpy(&u, &x, 4); if ((u & 0x7F800000u) == 0x7F800000u) u = (u & 0x80000000u) | VN_FMAX; memcpy(&x, &u, 4); return x; }
#else
#define vn_fix(x) (x)
#define vn_fix1(x) (x)
#endif
VN_INL float vn_bits2f(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
VN_INL uint32_t vn_f2bits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
VN_INL v4f vn_splat(float s) { return (v4f){ s, s, s, s }; }
VN_INL v4f vn_load(const void* p) { v4f r; memcpy(&r, p, 16); return r; }
VN_INL void vn_store(void* p, v4f x) { memcpy(p, &x, 16); }
#define VN_BC(b, lane) __builtin_shufflevector((b), (b), (lane), (lane), (lane), (lane))
/* dest mask xyzw = bits 8,4,2,1 -> lanes 0..3; constant masks fold to one blend */
VN_INL v4f vn_blend(v4f old, v4f nw, unsigned dest) {
  v4u m = { dest & 8 ? 0xFFFFFFFFu : 0u, dest & 4 ? 0xFFFFFFFFu : 0u, dest & 2 ? 0xFFFFFFFFu : 0u, dest & 1 ? 0xFFFFFFFFu : 0u };
  return (v4f)(((v4u)nw & m) | ((v4u)old & ~m));
}
VN_INL v4f vn_max(v4f a, v4f b) { return (v4f)__builtin_elementwise_max(a, b); }   /* -0 < +0 ordering differences are invisible */
VN_INL v4f vn_min(v4f a, v4f b) { return (v4f)__builtin_elementwise_min(a, b); }
VN_INL v4f vn_abs(v4f a) { return (v4f)((v4u)a & 0x7FFFFFFFu); }
/* MAC flags of a result (Z | S per lane, hardware nibble layout: lane 0 = bit 3) for the lanes in dest; O/U from the fold.
 * Lane masks are collapsed to one bit each in a single instruction; the scalar loop pulled every lane out of the register with a branch per flag. */
#if defined(__SSE2__)
#include <emmintrin.h>
#define VN_MASK4(v) ((uint32_t)_mm_movemask_ps((__m128)(v)))
#elif defined(__aarch64__)
#include <arm_neon.h>
VN_INL uint32_t vn_mask4_(v4u v) { const v4u b = { 1u, 2u, 4u, 8u }; return vaddvq_u32((uint32x4_t)(v & b)); }
#define VN_MASK4(v) vn_mask4_((v4u)(v))
#else
VN_INL uint32_t vn_mask4_(v4u v) { return (v[0] ? 1u : 0u) | (v[1] ? 2u : 0u) | (v[2] ? 4u : 0u) | (v[3] ? 8u : 0u); }
#define VN_MASK4(v) vn_mask4_((v4u)(v))
#endif
VN_INL uint32_t vn_mac(v4f r, v4f raw, unsigned dest) {
  /* lane k -> bit 3-k: 0b0001 <-> 0b1000, 0b0010 <-> 0b0100 */
  static const uint8_t rev[16] = { 0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15 };
  v4u u = (v4u)r, w = (v4u)raw;
  const uint32_t lanes = rev[dest & 15u];
  const uint32_t z = VN_MASK4((u & 0x7FFFFFFFu) == 0) & lanes, s = VN_MASK4(u >> 31 != 0) & lanes, o = VN_MASK4((w & 0x7F800000u) == 0x7F800000u) & lanes;
  return (uint32_t)rev[z] | (uint32_t)rev[s] << 4 | (uint32_t)rev[o] << 12;
}
VN_INL uint32_t vn_status_of(uint32_t mac, uint32_t status) {
  uint32_t st = 0; if (mac & 0x000Fu) st |= 1; if (mac & 0x00F0u) st |= 2; if (mac & 0x0F00u) st |= 4; if (mac & 0xF000u) st |= 8;
  return (status & 0xFF0u) | st | (st << 6);
}
/* FDIV unit */
VN_INL float vn_div(float n, float d) {
  uint32_t dn = vn_f2bits(d), nn = vn_f2bits(n);
  if (!(dn & 0x7F800000u)) return vn_bits2f(((nn ^ dn) & 0x80000000u) | VN_FMAX);
  return vn_fix1(n / d);
}
VN_INL float vn_sqrt(float d) { return sqrtf(fabsf(d)); }
VN_INL float vn_rsqrt(float n, float d) {
  uint32_t dn = vn_f2bits(d), nn = vn_f2bits(n);
  if (!(dn & 0x7F800000u)) return vn_bits2f((nn & 0x80000000u) | VN_FMAX);
  return vn_fix1(n / sqrtf(fabsf(d)));
}
/* ITOF / FTOI */
VN_INL v4f vn_itof(v4f src, float sc) { v4i s = (v4i)src; v4f r = { (float)s[0] * sc, (float)s[1] * sc, (float)s[2] * sc, (float)s[3] * sc }; return r; }
VN_INL v4f vn_ftoi(v4f src, float sc) {
  v4f x = src * sc; v4i r;
  for (int k = 0; k < 4; k++) r[k] = x[k] >= 2147483647.0f ? 0x7FFFFFFF : x[k] <= -2147483648.0f ? (int32_t)0x80000000u : (int32_t)x[k];
  return (v4f)r;
}
/* CLIPW: 6 new clip bits */
VN_INL uint32_t vn_clipw(v4f fs, float w) {
  w = fabsf(w);
  return (uint32_t)(fs[0] > w) | ((uint32_t)(fs[0] < -w) << 1) | ((uint32_t)(fs[1] > w) << 2) | ((uint32_t)(fs[1] < -w) << 3) | ((uint32_t)(fs[2] > w) << 4) | ((uint32_t)(fs[2] < -w) << 5);
}
/* R register */
VN_INL uint32_t vn_rnext(uint32_t r) { uint32_t b = ((r >> 4) ^ (r >> 22)) & 1u; return 0x3F800000u | (((r << 1) | b) & 0x7FFFFFu); }
/* EFU */
VN_INL float vn_esq(v4f fs) { return fs[0] * fs[0] + fs[1] * fs[1] + fs[2] * fs[2]; }

/* denormals: FTZ/DAZ for the thread that runs VU1 programs (the VU has no denormals) */
#if defined(__x86_64__) || defined(__i386__)
#include <xmmintrin.h>
VN_INL void vn_thread_fp_init(void) { _mm_setcsr(_mm_getcsr() | 0x8040u); }
#elif defined(__aarch64__)
VN_INL void vn_thread_fp_init(void) { uint64_t fpcr; __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr)); fpcr |= 1ull << 24; __asm__ volatile("msr fpcr, %0" : : "r"(fpcr)); }
#else
VN_INL void vn_thread_fp_init(void) {}
#endif

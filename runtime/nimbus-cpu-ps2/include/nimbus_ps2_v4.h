// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// 4-lane PS2 float helpers shared by the VU1 fast path (nimbus-ps2-hle/src/ps2_vu1_fast.h) and the VU0 macro FMAC
// (nimbus_ps2_vu0_impl.h, CORE run 5 doc 8 #6). Moved verbatim from ps2_vu1_fast.h (proven lane-by-lane equal to ps2f_to_d /
// d_to_ps2f_fl by tests/test_vu1_fast.c part D: all 2^32 inputs for to_d, 40M doubles for from_d/chop_d).
#ifndef NIMBUS_PS2_V4_H
#define NIMBUS_PS2_V4_H
#include <stdint.h>
#include <string.h>
typedef uint32_t v4w __attribute__((vector_size(16)));
typedef int32_t v4i __attribute__((vector_size(16)));
typedef uint32_t v8w __attribute__((vector_size(32)));
typedef double v4d __attribute__((vector_size(32)));
static inline __attribute__((always_inline)) v4d v4_to_d(v4w u) {
  v4w e = (u >> 23) & 0xFF, s = u & 0x80000000u, m = u & 0x7FFFFFu;
  v4w nz = (v4w)(e != 0);
  v4w hi = s | ((((e + 896) << 20) | (m >> 3)) & nz), lo = (m << 29) & nz;
  v8w x = __builtin_shufflevector(lo, hi, 0, 4, 1, 5, 2, 6, 3, 7);
  return (v4d)x;
}
static inline __attribute__((always_inline)) v4w v4_from_d(v4d d, v4w* fl) {
  v8w x = (v8w)d;
  v4w lo = __builtin_shufflevector(x, x, 0, 2, 4, 6), hi = __builtin_shufflevector(x, x, 1, 3, 5, 7);
  v4w s = hi >> 31, e = (hi >> 20) & 0x7FF;
  v4i pe = (v4i)e - 896;
  v4w under = (v4w)(pe <= 0), over = (v4w)(pe >= 256);
  v4w nzb = (v4w)(((hi << 1) | lo) != 0);                        /* double not +-0 */
  v4w s31 = s << 31;
  v4w norm = s31 | ((v4w)pe << 23) | ((hi & 0xFFFFFu) << 3) | (lo >> 29);
  *fl = (s << 1) | (under & (1 | (nzb & 4))) | (over & 8);
  return (norm & ~(under | over)) | (s31 & under) | ((s31 | 0x7FFFFFFFu) & over);
}
/* ps2f_to_d(d_to_ps2f(d)) in one step (the chopped product inside MADD/MSUB): pe <= 0 -> signed zero; pe >= 256 -> +-Fmax as a
 * double; else the double with its low 29 mantissa bits cleared */
static inline __attribute__((always_inline)) v4d v4_chop_d(v4d d) {
  v8w x = (v8w)d;
  v4w lo = __builtin_shufflevector(x, x, 0, 2, 4, 6), hi = __builtin_shufflevector(x, x, 1, 3, 5, 7);
  v4i pe = (v4i)((hi >> 20) & 0x7FF) - 896;
  v4w under = (v4w)(pe <= 0), over = (v4w)(pe >= 256), s31 = hi & 0x80000000u;
  v4w h2 = (hi & ~(under | over)) | (s31 & under) | ((s31 | (1151u << 20) | 0xFFFFFu) & over);
  v4w l2 = (lo & 0xE0000000u & ~(under | over)) | (0xE0000000u & over);
  v8w y = __builtin_shufflevector(l2, h2, 0, 4, 1, 5, 2, 6, 3, 7);
  return (v4d)y;
}
static const v4w k_destmask[16] = {
  { 0, 0, 0, 0 }, { 0, 0, 0, ~0u }, { 0, 0, ~0u, 0 }, { 0, 0, ~0u, ~0u }, { 0, ~0u, 0, 0 }, { 0, ~0u, 0, ~0u }, { 0, ~0u, ~0u, 0 }, { 0, ~0u, ~0u, ~0u },
  { ~0u, 0, 0, 0 }, { ~0u, 0, 0, ~0u }, { ~0u, 0, ~0u, 0 }, { ~0u, 0, ~0u, ~0u }, { ~0u, ~0u, 0, 0 }, { ~0u, ~0u, 0, ~0u }, { ~0u, ~0u, ~0u, 0 }, { ~0u, ~0u, ~0u, ~0u } };
/* 16-byte blend: out = dest lanes from src, other lanes from old; one 16-byte store (no store-forwarding stall at commit) */
static inline __attribute__((always_inline)) void blend16(void* out, const void* old, v4w src, uint32_t dest) {
  v4w o; memcpy(&o, old, 16);
  v4w m = k_destmask[dest & 15], r = (src & m) | (o & ~m);
  memcpy(out, &r, 16);
}
#endif

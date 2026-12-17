// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// COP2 (VU0 macro mode) instruction body, Nimbus 1.8 lane CORE (run 4: FPS lever, inline constant-operand VU0).
// Moved verbatim from src/nimbus_ps2_vu0.c (identifiers prefixed): src/nimbus_ps2_vu0.c calls it with a run-time word (old path,
// lift.py --no-vu0-inline), lifted code calls it with a compile-time word so the compiler folds the decode to the one op
// (same ps2f chop math, byte-identical results).
#ifndef NIMBUS_PS2_VU0_IMPL_H
#define NIMBUS_PS2_VU0_IMPL_H
#include <string.h>
#include "nimbus_ps2_lift.h"
#include "nimbus_ps2_math.h"
#include "nimbus_ps2_v4.h"
typedef NimbusPs2VuRegs NimVu0;
#define NIMVU0_VF(n) (vu->vf[(n)])

static inline void nimvu0_trap(NimbusPs2Ctx* c, uint32_t w, uint32_t pc) { nimbus_ps2_trap(c, NIMBUS_PS2_TRAP_VU, pc, w); }

/* flags for field i (0 = x .. 3 = w) */
static inline uint32_t nimvu0_macbits(int i, uint32_t fl) {
  uint32_t b = 0, sh = 3u - (uint32_t)i;
  if (fl & PS2F_Z) b |= 1u << sh;
  if (fl & PS2F_S) b |= 1u << (4 + sh);
  if (fl & PS2F_U) b |= 1u << (8 + sh);
  if (fl & PS2F_O) b |= 1u << (12 + sh);
  return b;
}
static inline void nimvu0_set_flags(NimVu0* vu, uint32_t mac) {
  uint32_t st = 0;
  if (mac & 0x000Fu) st |= 1u;
  if (mac & 0x00F0u) st |= 2u;
  if (mac & 0x0F00u) st |= 4u;
  if (mac & 0xF000u) st |= 8u;
  vu->mac = mac;
  vu->status = (vu->status & 0xFC0u & ~0x30u) | (vu->status & 0x30u) | st | (st << 6);
}

/* generic FMAC op over dest fields: res[i] = op(acc_or_zero, a[i], b[i]) */
enum { NIMVU0_ADD, NIMVU0_SUB, NIMVU0_MUL, NIMVU0_MADD, NIMVU0_MSUB };
#ifndef NIMBUS_PS2_VU0_SCALAR
/* CORE run 5 (doc 8 #6): 4-lane form, same expression and chop order as the scalar loop below (x op y in double; MADD/MSUB =
 * acc +- double(chop(x*y))), dest lanes only, same MAC/STATUS bits. -DNIMBUS_PS2_VU0_SCALAR = old scalar loop. */
static inline __attribute__((always_inline)) void nimvu0_fmac(NimVu0* vu, uint32_t dest, NimbusPs2Reg128* out, const uint32_t a[4], const uint32_t b[4], int op) {
  v4w ua, ub; memcpy(&ua, a, 16); memcpy(&ub, b, 16);
  v4d x = v4_to_d(ua), y = v4_to_d(ub), r;
  switch (op) {
    case NIMVU0_ADD: r = x + y; break;
    case NIMVU0_SUB: r = x - y; break;
    case NIMVU0_MUL: r = x * y; break;
    default: { v4w uc; memcpy(&uc, vu->acc.u32, 16); v4d p = v4_chop_d(x * y), cc = v4_to_d(uc); r = op == NIMVU0_MADD ? cc + p : cc - p; break; }
  }
  v4w fl, res = v4_from_d(r, &fl);
  blend16(out, out, res, dest);
  fl &= k_destmask[dest & 15];
  v4w sp = (fl & 1) | ((fl & 2) << 3) | ((fl & 4) << 6) | ((fl & 8) << 9);
  nimvu0_set_flags(vu, (sp[0] << 3) | (sp[1] << 2) | (sp[2] << 1) | sp[3]);
}
#else
static inline void nimvu0_fmac(NimVu0* vu, uint32_t dest, NimbusPs2Reg128* out, const uint32_t a[4], const uint32_t b[4], int op) {
  uint32_t mac = 0;
  NimbusPs2Reg128 r = *out;
  int i;
  for (i = 0; i < 4; i++) {
    if (!(dest & (8u >> i))) continue;
    double x = ps2f_to_d(a[i]), y = ps2f_to_d(b[i]), v;
    switch (op) {
      case NIMVU0_ADD: v = x + y; break;
      case NIMVU0_SUB: v = x - y; break;
      case NIMVU0_MUL: v = x * y; break;
      case NIMVU0_MADD: v = ps2f_to_d(vu->acc.u32[i]) + ps2f_to_d(d_to_ps2f(x * y)); break;
      default: v = ps2f_to_d(vu->acc.u32[i]) - ps2f_to_d(d_to_ps2f(x * y)); break;
    }
    uint32_t fl;
    r.u32[i] = d_to_ps2f_fl(v, &fl);
    mac |= nimvu0_macbits(i, fl);
  }
  *out = r;
  nimvu0_set_flags(vu, mac);
}
#endif

static inline void nimvu0_wr_vf(NimVu0* vu, int n, NimbusPs2Reg128 v) { if (n) vu->vf[n] = v; }

static inline void nimvu0_vdiv_q(NimVu0* vu, uint32_t num, uint32_t den, int is_rsqrt, int is_sqrt) {
  uint32_t st = vu->status & ~0x30u;
  if (is_sqrt) {
    if (den & 0x80000000u && ((den >> 23) & 0xFF)) st |= 0x10u | 0x400u; /* I + IS (negative) */
    vu->q = ps2f_sqrt(den);
  } else if (((den >> 23) & 0xFFu) == 0) {
    if (((num >> 23) & 0xFFu) == 0) st |= 0x10u | 0x400u; else st |= 0x20u | 0x800u;
    vu->q = ((num ^ (is_rsqrt ? 0 : den)) & 0x80000000u) | PS2F_MAX;
  } else {
    if (is_rsqrt && (den & 0x80000000u)) st |= 0x10u | 0x400u;
    vu->q = is_rsqrt ? ps2f_rsqrt(num, den) : ps2f_div(num, den);
  }
  vu->status = st;
}

static inline uint8_t* nimvu0_mem(NimbusPs2Ctx* c, uint32_t qaddr) {
  return c->mem + 0x11004000u + ((qaddr & 0xFFu) << 4); /* VU0 data memory: 4 KB = 256 qwords */
}

static inline __attribute__((always_inline)) void nimbus_ps2_vu0_body(NimbusPs2Ctx* c, uint32_t w, uint32_t pc) {
  NimVu0* vu = &c->vu0;
  uint32_t dest = (w >> 21) & 0xF;
  int ft = (w >> 16) & 31, fs = (w >> 11) & 31, fd = (w >> 6) & 31;
  uint32_t fct = w & 0x3F, bc = w & 3;
  uint32_t a[4], b[4];
  int i;
  c->flags |= NIMBUS_PS2_CTX_F_VU0;
  if (!((w >> 25) & 1)) { nimvu0_trap(c, w, pc); return; }
#ifdef NIMBUS_PS2_VU0_VF0_RESET
  vu->vf[0].u32[0] = vu->vf[0].u32[1] = vu->vf[0].u32[2] = 0; vu->vf[0].u32[3] = 0x3F800000u;
#endif
  /* CORE run 5 (doc 8 #6): vf0 = (0,0,0,1) is set at context init (ps2_kernel.c) and never written: every VU0 write goes through
   * nimvu0_wr_vf (n == 0 suppressed), lifted lqc2/qmtc2 to vf0 are discarded (lift.py). -DNIMBUS_PS2_VU0_VF0_RESET = old per-op reset. */
  for (i = 0; i < 4; i++) a[i] = NIMVU0_VF(fs).u32[i];
  if (fct < 0x3C) {
    NimbusPs2Reg128 r = NIMVU0_VF(fd);
    uint32_t scal = 0;
    int op = -1, have_b = 1;
    if (fct < 0x1C) {
      uint32_t grp = fct >> 2;
      for (i = 0; i < 4; i++) b[i] = NIMVU0_VF(ft).u32[bc];
      switch (grp) {
        case 0: op = NIMVU0_ADD; break; case 1: op = NIMVU0_SUB; break; case 2: op = NIMVU0_MADD; break; case 3: op = NIMVU0_MSUB; break;
        case 6: op = NIMVU0_MUL; break;
        case 4: case 5: /* vmax/vmini bc */
          for (i = 0; i < 4; i++) if (dest & (8u >> i)) r.u32[i] = grp == 4 ? ps2f_max(a[i], b[i]) : ps2f_min(a[i], b[i]);
          nimvu0_wr_vf(vu, fd, r); return;
      }
    } else {
      switch (fct) {
        case 0x1C: scal = vu->q; op = NIMVU0_MUL; break;            /* vmulq */
        case 0x1D: case 0x1F:                                   /* vmaxi / vminii */
          for (i = 0; i < 4; i++) if (dest & (8u >> i)) r.u32[i] = fct == 0x1D ? ps2f_max(a[i], vu->i) : ps2f_min(a[i], vu->i);
          nimvu0_wr_vf(vu, fd, r); return;
        case 0x1E: scal = vu->i; op = NIMVU0_MUL; break;            /* vmuli */
        case 0x20: scal = vu->q; op = NIMVU0_ADD; break;            /* vaddq */
        case 0x21: scal = vu->q; op = NIMVU0_MADD; break;           /* vmaddq */
        case 0x22: scal = vu->i; op = NIMVU0_ADD; break;            /* vaddi */
        case 0x23: scal = vu->i; op = NIMVU0_MADD; break;           /* vmaddi */
        case 0x24: scal = vu->q; op = NIMVU0_SUB; break;            /* vsubq */
        case 0x25: scal = vu->q; op = NIMVU0_MSUB; break;           /* vmsubq */
        case 0x26: scal = vu->i; op = NIMVU0_SUB; break;            /* vsubi */
        case 0x27: scal = vu->i; op = NIMVU0_MSUB; break;           /* vmsubi */
        case 0x28: op = NIMVU0_ADD; have_b = 2; break;              /* vadd */
        case 0x29: op = NIMVU0_MADD; have_b = 2; break;             /* vmadd */
        case 0x2A: op = NIMVU0_MUL; have_b = 2; break;              /* vmul */
        case 0x2B: case 0x2F:                                   /* vmax / vmini */
          for (i = 0; i < 4; i++) if (dest & (8u >> i)) r.u32[i] = fct == 0x2B ? ps2f_max(a[i], NIMVU0_VF(ft).u32[i]) : ps2f_min(a[i], NIMVU0_VF(ft).u32[i]);
          nimvu0_wr_vf(vu, fd, r); return;
        case 0x2C: op = NIMVU0_SUB; have_b = 2; break;              /* vsub */
        case 0x2D: op = NIMVU0_MSUB; have_b = 2; break;             /* vmsub */
        case 0x2E: { /* vopmsub fd: fd.xyz = ACC.xyz - fs.yzx * ft.zxy */
          uint32_t aa[4] = { a[1], a[2], a[0], 0 }, bb[4] = { NIMVU0_VF(ft).u32[2], NIMVU0_VF(ft).u32[0], NIMVU0_VF(ft).u32[1], 0 };
          nimvu0_fmac(vu, 0xE, &r, aa, bb, NIMVU0_MSUB); nimvu0_wr_vf(vu, fd, r); return;
        }
        case 0x30: case 0x31: case 0x34: case 0x35: { /* viadd visub viand vior: id=fd(10..6) is=fs it=ft */
          int id = fd & 15, is = fs & 15, it = ft & 15;
          uint16_t x = vu->vi[is], y = vu->vi[it], v;
          v = fct == 0x30 ? (uint16_t)(x + y) : fct == 0x31 ? (uint16_t)(x - y) : fct == 0x34 ? (uint16_t)(x & y) : (uint16_t)(x | y);
          if (id) vu->vi[id] = v;
          return;
        }
        case 0x32: { /* viaddi it, is, imm5 */
          int32_t imm = (int32_t)((w >> 6) & 31); if (imm & 16) imm -= 32;
          if (ft & 15) vu->vi[ft & 15] = (uint16_t)(vu->vi[fs & 15] + imm);
          return;
        }
        default: nimvu0_trap(c, w, pc); return; /* vcallms / vcallmsr (VU0 micro mode) and reserved */
      }
      if (have_b == 1) for (i = 0; i < 4; i++) b[i] = scal;
    }
    if (have_b == 2) for (i = 0; i < 4; i++) b[i] = NIMVU0_VF(ft).u32[i];
    if (op < 0) { nimvu0_trap(c, w, pc); return; }
    nimvu0_fmac(vu, dest, &r, a, b, op);
    nimvu0_wr_vf(vu, fd, r);
    return;
  }
  /* special2 */
  uint32_t op2 = ((w >> 4) & 0x7C) | bc;
  NimbusPs2Reg128 r;
  if (op2 < 0x10 || (op2 >= 0x18 && op2 < 0x1C)) { /* vadda/vsuba/vmadda/vmsuba/vmula bc */
    for (i = 0; i < 4; i++) b[i] = NIMVU0_VF(ft).u32[bc];
    int opx = op2 < 4 ? NIMVU0_ADD : op2 < 8 ? NIMVU0_SUB : op2 < 0xC ? NIMVU0_MADD : op2 < 0x10 ? NIMVU0_MSUB : NIMVU0_MUL;
    r = vu->acc; nimvu0_fmac(vu, dest, &r, a, b, opx); vu->acc = r;
    return;
  }
  switch (op2) {
    case 0x10: case 0x11: case 0x12: case 0x13: { /* vitof0/4/12/15 */
      static const double sc[4] = { 1.0, 1.0 / 16.0, 1.0 / 4096.0, 1.0 / 32768.0 };
      r = NIMVU0_VF(ft);
      for (i = 0; i < 4; i++) if (dest & (8u >> i)) r.u32[i] = d_to_ps2f((double)NIMVU0_VF(fs).s32[i] * sc[op2 - 0x10]);
      nimvu0_wr_vf(vu, ft, r); return;
    }
    case 0x14: case 0x15: case 0x16: case 0x17: { /* vftoi0/4/12/15 */
      static const double sc[4] = { 1.0, 16.0, 4096.0, 32768.0 };
      r = NIMVU0_VF(ft);
      for (i = 0; i < 4; i++) if (dest & (8u >> i)) {
        double v = ps2f_to_d(NIMVU0_VF(fs).u32[i]) * sc[op2 - 0x14];
        r.u32[i] = v >= 2147483647.0 ? 0x7FFFFFFFu : v <= -2147483648.0 ? 0x80000000u : (uint32_t)(int32_t)v;
      }
      nimvu0_wr_vf(vu, ft, r); return;
    }
    case 0x1C: case 0x1E: case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26: case 0x27: {
      uint32_t s = (op2 == 0x1C || op2 == 0x20 || op2 == 0x21 || op2 == 0x24 || op2 == 0x25) ? vu->q : vu->i;
      int opx = (op2 == 0x1C || op2 == 0x1E) ? NIMVU0_MUL : (op2 == 0x20 || op2 == 0x22) ? NIMVU0_ADD : (op2 == 0x21 || op2 == 0x23) ? NIMVU0_MADD
              : (op2 == 0x24 || op2 == 0x26) ? NIMVU0_SUB : NIMVU0_MSUB;
      for (i = 0; i < 4; i++) b[i] = s;
      r = vu->acc; nimvu0_fmac(vu, dest, &r, a, b, opx); vu->acc = r;
      return;
    }
    case 0x1D: /* vabs */
      r = NIMVU0_VF(ft);
      for (i = 0; i < 4; i++) if (dest & (8u >> i)) r.u32[i] = NIMVU0_VF(fs).u32[i] & 0x7FFFFFFFu;
      nimvu0_wr_vf(vu, ft, r); return;
    case 0x1F: { /* vclipw.xyz fs, ft.w */
      double wv = ps2f_to_d(NIMVU0_VF(ft).u32[3] & 0x7FFFFFFFu), x = ps2f_to_d(a[0]), y = ps2f_to_d(a[1]), z = ps2f_to_d(a[2]);
      uint32_t cf = (x > wv) | ((x < -wv) << 1) | ((y > wv) << 2) | ((y < -wv) << 3) | ((z > wv) << 4) | ((z < -wv) << 5);
      vu->clip = ((vu->clip << 6) | cf) & 0xFFFFFFu;
      return;
    }
    case 0x28: case 0x29: case 0x2A: case 0x2C: case 0x2D: { /* vadda vmadda vmula vsuba vmsuba */
      for (i = 0; i < 4; i++) b[i] = NIMVU0_VF(ft).u32[i];
      int opx = op2 == 0x28 ? NIMVU0_ADD : op2 == 0x29 ? NIMVU0_MADD : op2 == 0x2A ? NIMVU0_MUL : op2 == 0x2C ? NIMVU0_SUB : NIMVU0_MSUB;
      r = vu->acc; nimvu0_fmac(vu, dest, &r, a, b, opx); vu->acc = r;
      return;
    }
    case 0x2E: { /* vopmula.xyz ACC, fs, ft: ACC.xyz = fs.yzx * ft.zxy */
      uint32_t aa[4] = { a[1], a[2], a[0], 0 }, bb[4] = { NIMVU0_VF(ft).u32[2], NIMVU0_VF(ft).u32[0], NIMVU0_VF(ft).u32[1], 0 };
      r = vu->acc; nimvu0_fmac(vu, 0xE, &r, aa, bb, NIMVU0_MUL); vu->acc = r;
      return;
    }
    case 0x2F: return; /* vnop */
    case 0x30: /* vmove ft, fs */
      r = NIMVU0_VF(ft);
      for (i = 0; i < 4; i++) if (dest & (8u >> i)) r.u32[i] = a[i];
      nimvu0_wr_vf(vu, ft, r); return;
    case 0x31: /* vmr32 ft, fs: rotate fields */
      r = NIMVU0_VF(ft);
      if (dest & 8) r.u32[0] = a[1];
      if (dest & 4) r.u32[1] = a[2];
      if (dest & 2) r.u32[2] = a[3];
      if (dest & 1) r.u32[3] = a[0];
      nimvu0_wr_vf(vu, ft, r); return;
    case 0x34: case 0x36: { /* vlqi ft, (is++) / vlqd ft, (--is) */
      int is = fs & 15;
      if (op2 == 0x36 && is) vu->vi[is]--;
      const uint8_t* p = nimvu0_mem(c, vu->vi[is]);
      r = NIMVU0_VF(ft);
      for (i = 0; i < 4; i++) if (dest & (8u >> i)) memcpy(&r.u32[i], p + 4 * i, 4);
      nimvu0_wr_vf(vu, ft, r);
      if (op2 == 0x34 && is) vu->vi[is]++;
      return;
    }
    case 0x35: case 0x37: { /* vsqi fs, (it++) / vsqd fs, (--it) */
      int it = ft & 15;
      if (op2 == 0x37 && it) vu->vi[it]--;
      uint8_t* p = nimvu0_mem(c, vu->vi[it]);
      for (i = 0; i < 4; i++) if (dest & (8u >> i)) memcpy(p + 4 * i, &NIMVU0_VF(fs).u32[i], 4);
      if (op2 == 0x35 && it) vu->vi[it]++;
      return;
    }
    case 0x38: case 0x39: case 0x3A: { /* vdiv / vsqrt / vrsqrt: fsf = bits 22..21, ftf = bits 24..23 */
      uint32_t fsf = (w >> 21) & 3, ftf = (w >> 23) & 3;
      nimvu0_vdiv_q(vu, NIMVU0_VF(fs).u32[fsf], NIMVU0_VF(ft).u32[ftf], op2 == 0x3A, op2 == 0x39);
      return;
    }
    case 0x3B: return; /* vwaitq: Q is produced synchronously */
    case 0x3C: { /* vmtir it, fs.fsf */
      uint32_t fsf = (w >> 21) & 3;
      if (ft & 15) vu->vi[ft & 15] = (uint16_t)NIMVU0_VF(fs).u32[fsf];
      return;
    }
    case 0x3D: /* vmfir.dest ft, is */
      r = NIMVU0_VF(ft);
      for (i = 0; i < 4; i++) if (dest & (8u >> i)) r.s32[i] = (int16_t)vu->vi[fs & 15];
      nimvu0_wr_vf(vu, ft, r); return;
    case 0x3E: { /* vilwr.dest it, (is) */
      const uint8_t* p = nimvu0_mem(c, vu->vi[fs & 15]);
      for (i = 0; i < 4; i++) if (dest & (8u >> i)) { uint32_t v; memcpy(&v, p + 4 * i, 4); if (ft & 15) vu->vi[ft & 15] = (uint16_t)v; break; }
      return;
    }
    case 0x3F: { /* viswr.dest it, (is) */
      uint8_t* p = nimvu0_mem(c, vu->vi[fs & 15]);
      for (i = 0; i < 4; i++) if (dest & (8u >> i)) { uint32_t v = vu->vi[ft & 15]; memcpy(p + 4 * i, &v, 4); }
      return;
    }
    case 0x40: { /* vrnext.dest ft, R */
      uint32_t x = vu->r;
      uint32_t bit = ((x >> 4) ^ (x >> 22)) & 1u;
      vu->r = 0x3F800000u | (((x << 1) | bit) & 0x7FFFFFu);
    }
    /* fallthrough */
    case 0x41: /* vrget.dest ft, R */
      r = NIMVU0_VF(ft);
      for (i = 0; i < 4; i++) if (dest & (8u >> i)) r.u32[i] = vu->r;
      nimvu0_wr_vf(vu, ft, r); return;
    case 0x42: vu->r = 0x3F800000u | (NIMVU0_VF(fs).u32[(w >> 21) & 3] & 0x7FFFFFu); return; /* vrinit R, fs.fsf */
    case 0x43: vu->r = 0x3F800000u | ((vu->r ^ NIMVU0_VF(fs).u32[(w >> 21) & 3]) & 0x7FFFFFu); return; /* vrxor */
    default: nimvu0_trap(c, w, pc); return;
  }
}
#endif

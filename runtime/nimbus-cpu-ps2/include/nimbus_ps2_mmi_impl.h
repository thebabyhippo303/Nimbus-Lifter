// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// R5900 MMI-space instruction body, Nimbus 1.8 lane CORE (run 4: FPS lever, inline constant-operand MMI). Moved verbatim from
// src/nimbus_ps2_mmi.c (identifiers prefixed nimmmi_); the runtime's nimbus_ps2_mmi() calls it with a run-time word (old path),
// lifted code with a compile-time word (folded to the one op, identical results).
#ifndef NIMBUS_PS2_MMI_IMPL_H
#define NIMBUS_PS2_MMI_IMPL_H
#include <string.h>
#include "nimbus_ps2_lift.h"
typedef NimbusPs2Reg128 nimmmi_Q;
#define nimmmi_RS (c->r[rs])
#define nimmmi_RT (c->r[rt])
static inline __attribute__((always_inline)) nimmmi_Q nimmmi_zq(void) { nimmmi_Q q; memset(&q, 0, sizeof q); return q; }
static inline __attribute__((always_inline)) int16_t nimmmi_sat16(int32_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)v; }
static inline __attribute__((always_inline)) int8_t nimmmi_sat8(int32_t v) { return v > 127 ? 127 : v < -128 ? -128 : (int8_t)v; }
static inline __attribute__((always_inline)) int32_t nimmmi_sat32(int64_t v) { return v > 2147483647LL ? 2147483647 : v < -2147483648LL ? (int32_t)0x80000000u : (int32_t)v; }
static inline __attribute__((always_inline)) uint32_t nimmmi_usat32(uint64_t v) { return v > 0xFFFFFFFFull ? 0xFFFFFFFFu : (uint32_t)v; }

static inline __attribute__((always_inline)) void nimmmi_setlohi(NimbusPs2Ctx* c, int pipe, uint64_t prod) {
  c->lo.s64[pipe] = (int64_t)(int32_t)(uint32_t)prod;
  c->hi.s64[pipe] = (int64_t)(int32_t)(uint32_t)(prod >> 32);
}
static inline __attribute__((always_inline)) uint64_t nimmmi_getacc(NimbusPs2Ctx* c, int pipe) {
  return ((uint64_t)c->hi.u32[pipe * 2] << 32) | c->lo.u32[pipe * 2];
}
static inline __attribute__((always_inline)) void nimmmi_wr_rd32(NimbusPs2Ctx* c, int rd, uint32_t v) { if (rd) c->r[rd].s64[0] = (int64_t)(int32_t)v; }
static inline __attribute__((always_inline)) void nimmmi_wr_rd128(NimbusPs2Ctx* c, int rd, nimmmi_Q v) { if (rd) c->r[rd] = v; }

static inline __attribute__((always_inline)) void nimmmi_div32(NimbusPs2Ctx* c, int pipe, uint32_t a, uint32_t b) {
  int32_t x = (int32_t)a, y = (int32_t)b, lo, hi;
  if (y == 0) { lo = x < 0 ? 1 : -1; hi = x; }
  else if (x == (int32_t)0x80000000 && y == -1) { lo = x; hi = 0; }
  else { lo = x / y; hi = x % y; }
  c->lo.s64[pipe] = lo; c->hi.s64[pipe] = hi;
}
static inline __attribute__((always_inline)) void nimmmi_divu32(NimbusPs2Ctx* c, int pipe, uint32_t a, uint32_t b) {
  if (b == 0) { c->lo.s64[pipe] = -1; c->hi.s64[pipe] = (int32_t)a; return; }
  c->lo.s64[pipe] = (int32_t)(a / b); c->hi.s64[pipe] = (int32_t)(a % b);
}

static inline __attribute__((always_inline)) void nimmmi_trap(NimbusPs2Ctx* c, uint32_t w, uint32_t pc) { nimbus_ps2_trap(c, NIMBUS_PS2_TRAP_UNSUPPORTED, pc, w); }

static inline __attribute__((always_inline)) int nimmmi_mmi0(NimbusPs2Ctx* c, int rs, int rt, int rd, int sub) {
  nimmmi_Q s = nimmmi_RS, t = nimmmi_RT, d = nimmmi_zq();
  int i;
  switch (sub) {
    case 0x00: for (i = 0; i < 4; i++) d.u32[i] = s.u32[i] + t.u32[i]; break;                       /* paddw */
    case 0x01: for (i = 0; i < 4; i++) d.u32[i] = s.u32[i] - t.u32[i]; break;                       /* psubw */
    case 0x02: for (i = 0; i < 4; i++) d.u32[i] = s.s32[i] > t.s32[i] ? ~0u : 0; break;             /* pcgtw */
    case 0x03: for (i = 0; i < 4; i++) d.s32[i] = s.s32[i] > t.s32[i] ? s.s32[i] : t.s32[i]; break;/* pmaxw */
    case 0x04: for (i = 0; i < 8; i++) d.u16[i] = (uint16_t)(s.u16[i] + t.u16[i]); break;          /* paddh */
    case 0x05: for (i = 0; i < 8; i++) d.u16[i] = (uint16_t)(s.u16[i] - t.u16[i]); break;          /* psubh */
    case 0x06: for (i = 0; i < 8; i++) d.u16[i] = s.s16[i] > t.s16[i] ? 0xFFFF : 0; break;         /* pcgth */
    case 0x07: for (i = 0; i < 8; i++) d.s16[i] = s.s16[i] > t.s16[i] ? s.s16[i] : t.s16[i]; break;/* pmaxh */
    case 0x08: for (i = 0; i < 16; i++) d.u8[i] = (uint8_t)(s.u8[i] + t.u8[i]); break;             /* paddb */
    case 0x09: for (i = 0; i < 16; i++) d.u8[i] = (uint8_t)(s.u8[i] - t.u8[i]); break;             /* psubb */
    case 0x0A: for (i = 0; i < 16; i++) d.u8[i] = s.s8[i] > t.s8[i] ? 0xFF : 0; break;             /* pcgtb */
    case 0x10: for (i = 0; i < 4; i++) d.s32[i] = nimmmi_sat32((int64_t)s.s32[i] + t.s32[i]); break;      /* paddsw */
    case 0x11: for (i = 0; i < 4; i++) d.s32[i] = nimmmi_sat32((int64_t)s.s32[i] - t.s32[i]); break;      /* psubsw */
    case 0x12: d.u32[0] = t.u32[0]; d.u32[1] = s.u32[0]; d.u32[2] = t.u32[1]; d.u32[3] = s.u32[1]; break; /* pextlw */
    case 0x13: d.u32[0] = t.u32[0]; d.u32[1] = t.u32[2]; d.u32[2] = s.u32[0]; d.u32[3] = s.u32[2]; break; /* ppacw */
    case 0x14: for (i = 0; i < 8; i++) d.s16[i] = nimmmi_sat16((int32_t)s.s16[i] + t.s16[i]); break;      /* paddsh */
    case 0x15: for (i = 0; i < 8; i++) d.s16[i] = nimmmi_sat16((int32_t)s.s16[i] - t.s16[i]); break;      /* psubsh */
    case 0x16: for (i = 0; i < 4; i++) { d.u16[2 * i] = t.u16[i]; d.u16[2 * i + 1] = s.u16[i]; } break; /* pextlh */
    case 0x17: for (i = 0; i < 4; i++) { d.u16[i] = t.u16[2 * i]; d.u16[i + 4] = s.u16[2 * i]; } break; /* ppach */
    case 0x18: for (i = 0; i < 16; i++) d.s8[i] = nimmmi_sat8((int32_t)s.s8[i] + t.s8[i]); break;         /* paddsb */
    case 0x19: for (i = 0; i < 16; i++) d.s8[i] = nimmmi_sat8((int32_t)s.s8[i] - t.s8[i]); break;         /* psubsb */
    case 0x1A: for (i = 0; i < 8; i++) { d.u8[2 * i] = t.u8[i]; d.u8[2 * i + 1] = s.u8[i]; } break; /* pextlb */
    case 0x1B: for (i = 0; i < 8; i++) { d.u8[i] = t.u8[2 * i]; d.u8[i + 8] = s.u8[2 * i]; } break; /* ppacb */
    case 0x1E: /* pext5: 1-5-5-5 -> 8-8-8-8 */
      for (i = 0; i < 4; i++) {
        uint32_t v = t.u32[i];
        d.u32[i] = ((v & 0x1F) << 3) | (((v >> 5) & 0x1F) << 11) | (((v >> 10) & 0x1F) << 19) | (((v >> 15) & 1) << 31);
      }
      break;
    case 0x1F: /* ppac5 */
      for (i = 0; i < 4; i++) {
        uint32_t v = t.u32[i];
        d.u32[i] = ((v >> 3) & 0x1F) | (((v >> 11) & 0x1F) << 5) | (((v >> 19) & 0x1F) << 10) | ((v >> 31) << 15);
      }
      break;
    default: return 0;
  }
  nimmmi_wr_rd128(c, rd, d);
  return 1;
}

static inline __attribute__((always_inline)) int nimmmi_mmi1(NimbusPs2Ctx* c, int rs, int rt, int rd, int sub) {
  nimmmi_Q s = nimmmi_RS, t = nimmmi_RT, d = nimmmi_zq();
  int i;
  switch (sub) {
    case 0x01: for (i = 0; i < 4; i++) d.s32[i] = t.s32[i] == (int32_t)0x80000000 ? 0x7FFFFFFF : (t.s32[i] < 0 ? -t.s32[i] : t.s32[i]); break; /* pabsw */
    case 0x02: for (i = 0; i < 4; i++) d.u32[i] = s.u32[i] == t.u32[i] ? ~0u : 0; break;           /* pceqw */
    case 0x03: for (i = 0; i < 4; i++) d.s32[i] = s.s32[i] < t.s32[i] ? s.s32[i] : t.s32[i]; break;/* pminw */
    case 0x04: /* padsbh */
      for (i = 0; i < 4; i++) d.u16[i] = (uint16_t)(s.u16[i] - t.u16[i]);
      for (i = 4; i < 8; i++) d.u16[i] = (uint16_t)(s.u16[i] + t.u16[i]);
      break;
    case 0x05: for (i = 0; i < 8; i++) d.s16[i] = t.s16[i] == -32768 ? 32767 : (t.s16[i] < 0 ? -t.s16[i] : t.s16[i]); break; /* pabsh */
    case 0x06: for (i = 0; i < 8; i++) d.u16[i] = s.u16[i] == t.u16[i] ? 0xFFFF : 0; break;        /* pceqh */
    case 0x07: for (i = 0; i < 8; i++) d.s16[i] = s.s16[i] < t.s16[i] ? s.s16[i] : t.s16[i]; break;/* pminh */
    case 0x0A: for (i = 0; i < 16; i++) d.u8[i] = s.u8[i] == t.u8[i] ? 0xFF : 0; break;            /* pceqb */
    case 0x10: for (i = 0; i < 4; i++) d.u32[i] = nimmmi_usat32((uint64_t)s.u32[i] + t.u32[i]); break;    /* padduw */
    case 0x11: for (i = 0; i < 4; i++) d.u32[i] = s.u32[i] > t.u32[i] ? s.u32[i] - t.u32[i] : 0; break; /* psubuw */
    case 0x12: d.u32[0] = t.u32[2]; d.u32[1] = s.u32[2]; d.u32[2] = t.u32[3]; d.u32[3] = s.u32[3]; break; /* pextuw */
    case 0x14: for (i = 0; i < 8; i++) { uint32_t v = (uint32_t)s.u16[i] + t.u16[i]; d.u16[i] = v > 0xFFFF ? 0xFFFF : (uint16_t)v; } break; /* padduh */
    case 0x15: for (i = 0; i < 8; i++) d.u16[i] = s.u16[i] > t.u16[i] ? (uint16_t)(s.u16[i] - t.u16[i]) : 0; break; /* psubuh */
    case 0x16: for (i = 0; i < 4; i++) { d.u16[2 * i] = t.u16[i + 4]; d.u16[2 * i + 1] = s.u16[i + 4]; } break; /* pextuh */
    case 0x18: for (i = 0; i < 16; i++) { uint32_t v = (uint32_t)s.u8[i] + t.u8[i]; d.u8[i] = v > 0xFF ? 0xFF : (uint8_t)v; } break; /* paddub */
    case 0x19: for (i = 0; i < 16; i++) d.u8[i] = s.u8[i] > t.u8[i] ? (uint8_t)(s.u8[i] - t.u8[i]) : 0; break; /* psubub */
    case 0x1A: for (i = 0; i < 8; i++) { d.u8[2 * i] = t.u8[i + 8]; d.u8[2 * i + 1] = s.u8[i + 8]; } break; /* pextub */
    case 0x1B: { /* qfsrv: {rs:rt} >> sa */
      unsigned sh = c->sa & 0x7F;
      uint8_t buf[32];
      memcpy(buf, &t, 16); memcpy(buf + 16, &s, 16);
      if ((sh & 7) == 0) { memcpy(&d, buf + (sh >> 3), 16); }
      else {
        /* generic bit shift over 256 bits */
        uint64_t w[4]; memcpy(w, buf, 32);
        unsigned q = sh >> 6, r = sh & 63;
        uint64_t o[2];
        for (i = 0; i < 2; i++) {
          uint64_t lo = (q + i < 4) ? w[q + i] : 0, hi = (q + i + 1 < 4) ? w[q + i + 1] : 0;
          o[i] = r ? (lo >> r) | (hi << (64 - r)) : lo;
        }
        memcpy(&d, o, 16);
      }
      break;
    }
    default: return 0;
  }
  nimmmi_wr_rd128(c, rd, d);
  return 1;
}

static inline __attribute__((always_inline)) int nimmmi_mmi2(NimbusPs2Ctx* c, int rs, int rt, int rd, int sub) {
  nimmmi_Q s = nimmmi_RS, t = nimmmi_RT, d = nimmmi_zq();
  int i;
  switch (sub) {
    case 0x00: case 0x04: { /* pmaddw / pmsubw */
      for (i = 0; i < 2; i++) {
        int64_t acc = (int64_t)(((uint64_t)c->hi.u32[2 * i] << 32) | c->lo.u32[2 * i]);
        int64_t p = (int64_t)s.s32[2 * i] * t.s32[2 * i];
        int64_t r = sub == 0 ? acc + p : acc - p;
        c->lo.s64[i] = (int32_t)(uint32_t)r; c->hi.s64[i] = (int32_t)(uint32_t)((uint64_t)r >> 32);
        d.s64[i] = r;
      }
      break;
    }
    case 0x02: for (i = 0; i < 2; i++) d.s64[i] = (int32_t)(t.u32[2 * i] << (s.u32[2 * i] & 31)); break;  /* psllvw */
    case 0x03: for (i = 0; i < 2; i++) d.s64[i] = (int32_t)(t.u32[2 * i] >> (s.u32[2 * i] & 31)); break;  /* psrlvw */
    case 0x08: d = c->hi; break;  /* pmfhi */
    case 0x09: d = c->lo; break;  /* pmflo */
    case 0x0A: for (i = 0; i < 4; i++) { d.u16[2 * i] = t.u16[i]; d.u16[2 * i + 1] = s.u16[i + 4]; } break; /* pinth */
    case 0x0C: /* pmultw */
      for (i = 0; i < 2; i++) {
        int64_t r = (int64_t)s.s32[2 * i] * t.s32[2 * i];
        c->lo.s64[i] = (int32_t)(uint32_t)r; c->hi.s64[i] = (int32_t)(uint32_t)((uint64_t)r >> 32);
        d.s64[i] = r;
      }
      break;
    case 0x0D: /* pdivw */
      for (i = 0; i < 2; i++) nimmmi_div32(c, i, s.u32[2 * i], t.u32[2 * i]);
      return 1;
    case 0x0E: d.u64[0] = t.u64[0]; d.u64[1] = s.u64[0]; break; /* pcpyld */
    case 0x10: case 0x14: { /* pmaddh / pmsubh */
      int32_t acc[8] = { c->lo.s32[0], c->lo.s32[1], c->hi.s32[0], c->hi.s32[1], c->lo.s32[2], c->lo.s32[3], c->hi.s32[2], c->hi.s32[3] };
      int32_t r[8];
      for (i = 0; i < 8; i++) { int32_t p = (int32_t)s.s16[i] * t.s16[i]; r[i] = sub == 0x10 ? (int32_t)((uint32_t)acc[i] + (uint32_t)p) : (int32_t)((uint32_t)acc[i] - (uint32_t)p); }
      c->lo.s32[0] = r[0]; c->lo.s32[1] = r[1]; c->hi.s32[0] = r[2]; c->hi.s32[1] = r[3];
      c->lo.s32[2] = r[4]; c->lo.s32[3] = r[5]; c->hi.s32[2] = r[6]; c->hi.s32[3] = r[7];
      d.s32[0] = r[0]; d.s32[1] = r[2]; d.s32[2] = r[4]; d.s32[3] = r[6];
      break;
    }
    case 0x11: case 0x15: { /* phmadh / phmsbh */
      for (i = 0; i < 4; i++) {
        int32_t a = (int32_t)s.s16[2 * i + 1] * t.s16[2 * i + 1], b = (int32_t)s.s16[2 * i] * t.s16[2 * i];
        int32_t r = sub == 0x11 ? (int32_t)((uint32_t)a + (uint32_t)b) : (int32_t)((uint32_t)a - (uint32_t)b);
        d.s32[i] = r;
      }
      c->lo.s32[0] = d.s32[0]; c->hi.s32[0] = d.s32[1]; c->lo.s32[2] = d.s32[2]; c->hi.s32[2] = d.s32[3];
      c->lo.s32[1] = 0; c->hi.s32[1] = 0; c->lo.s32[3] = 0; c->hi.s32[3] = 0;
      break;
    }
    case 0x12: d.u64[0] = s.u64[0] & t.u64[0]; d.u64[1] = s.u64[1] & t.u64[1]; break; /* pand */
    case 0x13: d.u64[0] = s.u64[0] ^ t.u64[0]; d.u64[1] = s.u64[1] ^ t.u64[1]; break; /* pxor */
    case 0x1A: /* pexeh */
      d = t; d.u16[0] = t.u16[2]; d.u16[2] = t.u16[0]; d.u16[4] = t.u16[6]; d.u16[6] = t.u16[4]; break;
    case 0x1B: /* prevh */
      d.u16[0] = t.u16[3]; d.u16[1] = t.u16[2]; d.u16[2] = t.u16[1]; d.u16[3] = t.u16[0];
      d.u16[4] = t.u16[7]; d.u16[5] = t.u16[6]; d.u16[6] = t.u16[5]; d.u16[7] = t.u16[4]; break;
    case 0x1C: { /* pmulth */
      int32_t r[8];
      for (i = 0; i < 8; i++) r[i] = (int32_t)s.s16[i] * t.s16[i];
      c->lo.s32[0] = r[0]; c->lo.s32[1] = r[1]; c->hi.s32[0] = r[2]; c->hi.s32[1] = r[3];
      c->lo.s32[2] = r[4]; c->lo.s32[3] = r[5]; c->hi.s32[2] = r[6]; c->hi.s32[3] = r[7];
      d.s32[0] = r[0]; d.s32[1] = r[2]; d.s32[2] = r[4]; d.s32[3] = r[6];
      break;
    }
    case 0x1D: { /* pdivbw */
      int16_t dv = t.s16[0];
      for (i = 0; i < 4; i++) {
        int32_t x = s.s32[i];
        if (dv == 0) { c->lo.s32[i] = x < 0 ? 1 : -1; c->hi.s32[i] = x; }
        else if (x == (int32_t)0x80000000 && dv == -1) { c->lo.s32[i] = x; c->hi.s32[i] = 0; }
        else { c->lo.s32[i] = x / dv; c->hi.s32[i] = (int16_t)(x % dv); }
      }
      return 1;
    }
    case 0x1E: d = t; d.u32[0] = t.u32[2]; d.u32[2] = t.u32[0]; break; /* pexew */
    case 0x1F: d.u32[0] = t.u32[1]; d.u32[1] = t.u32[2]; d.u32[2] = t.u32[0]; d.u32[3] = t.u32[3]; break; /* prot3w */
    default: return 0;
  }
  nimmmi_wr_rd128(c, rd, d);
  return 1;
}

static inline __attribute__((always_inline)) int nimmmi_mmi3(NimbusPs2Ctx* c, int rs, int rt, int rd, int sub) {
  nimmmi_Q s = nimmmi_RS, t = nimmmi_RT, d = nimmmi_zq();
  int i;
  switch (sub) {
    case 0x00: /* pmadduw */
      for (i = 0; i < 2; i++) {
        uint64_t acc = ((uint64_t)c->hi.u32[2 * i] << 32) | c->lo.u32[2 * i];
        uint64_t r = acc + (uint64_t)s.u32[2 * i] * t.u32[2 * i];
        c->lo.s64[i] = (int32_t)(uint32_t)r; c->hi.s64[i] = (int32_t)(uint32_t)(r >> 32);
        d.u64[i] = r;
      }
      break;
    case 0x03: for (i = 0; i < 2; i++) d.s64[i] = t.s32[2 * i] >> (s.u32[2 * i] & 31); break; /* psravw */
    case 0x08: c->hi = s; return 1; /* pmthi */
    case 0x09: c->lo = s; return 1; /* pmtlo */
    case 0x0A: for (i = 0; i < 4; i++) { d.u16[2 * i] = t.u16[2 * i]; d.u16[2 * i + 1] = s.u16[2 * i]; } break; /* pinteh */
    case 0x0C: /* pmultuw */
      for (i = 0; i < 2; i++) {
        uint64_t r = (uint64_t)s.u32[2 * i] * t.u32[2 * i];
        c->lo.s64[i] = (int32_t)(uint32_t)r; c->hi.s64[i] = (int32_t)(uint32_t)(r >> 32);
        d.u64[i] = r;
      }
      break;
    case 0x0D: for (i = 0; i < 2; i++) nimmmi_divu32(c, i, s.u32[2 * i], t.u32[2 * i]); return 1; /* pdivuw */
    case 0x0E: d.u64[0] = s.u64[1]; d.u64[1] = t.u64[1]; break; /* pcpyud */
    case 0x12: d.u64[0] = s.u64[0] | t.u64[0]; d.u64[1] = s.u64[1] | t.u64[1]; break; /* por */
    case 0x13: d.u64[0] = ~(s.u64[0] | t.u64[0]); d.u64[1] = ~(s.u64[1] | t.u64[1]); break; /* pnor */
    case 0x1A: /* pexch */
      d = t; d.u16[0] = t.u16[1]; d.u16[1] = t.u16[0]; d.u16[4] = t.u16[5]; d.u16[5] = t.u16[4]; break;
    case 0x1B: /* pcpyh */
      for (i = 0; i < 4; i++) { d.u16[i] = t.u16[0]; d.u16[i + 4] = t.u16[4]; }
      break;
    case 0x1E: d = t; d.u32[1] = t.u32[2]; d.u32[2] = t.u32[1]; break; /* pexcw */
    default: return 0;
  }
  nimmmi_wr_rd128(c, rd, d);
  return 1;
}

static inline __attribute__((always_inline)) int nimmmi_pmfhl(NimbusPs2Ctx* c, int rd, int sub) {
  nimmmi_Q d = nimmmi_zq(), lo = c->lo, hi = c->hi;
  int i;
  switch (sub) {
    case 0: d.u32[0] = lo.u32[0]; d.u32[1] = hi.u32[0]; d.u32[2] = lo.u32[2]; d.u32[3] = hi.u32[2]; break; /* .lw */
    case 1: d.u32[0] = lo.u32[1]; d.u32[1] = hi.u32[1]; d.u32[2] = lo.u32[3]; d.u32[3] = hi.u32[3]; break; /* .uw */
    case 2: /* .slw */
      for (i = 0; i < 2; i++) {
        int64_t v = (int64_t)(((uint64_t)hi.u32[2 * i] << 32) | lo.u32[2 * i]);
        d.s64[i] = nimmmi_sat32(v);
      }
      break;
    case 3: /* .lh */
      d.u16[0] = lo.u16[0]; d.u16[1] = lo.u16[2]; d.u16[2] = hi.u16[0]; d.u16[3] = hi.u16[2];
      d.u16[4] = lo.u16[4]; d.u16[5] = lo.u16[6]; d.u16[6] = hi.u16[4]; d.u16[7] = hi.u16[6];
      break;
    case 4: /* .sh */
      d.s16[0] = nimmmi_sat16(lo.s32[0]); d.s16[1] = nimmmi_sat16(lo.s32[1]); d.s16[2] = nimmmi_sat16(hi.s32[0]); d.s16[3] = nimmmi_sat16(hi.s32[1]);
      d.s16[4] = nimmmi_sat16(lo.s32[2]); d.s16[5] = nimmmi_sat16(lo.s32[3]); d.s16[6] = nimmmi_sat16(hi.s32[2]); d.s16[7] = nimmmi_sat16(hi.s32[3]);
      break;
    default: return 0;
  }
  nimmmi_wr_rd128(c, rd, d);
  return 1;
}

static inline __attribute__((always_inline)) void nimbus_ps2_mmi_body(NimbusPs2Ctx* c, uint32_t w, uint32_t pc) {
  int rs = (w >> 21) & 31, rt = (w >> 16) & 31, rd = (w >> 11) & 31, sa = (w >> 6) & 31, fct = w & 63;
  int ok = 1;
  switch (fct) {
    case 0x00: case 0x01: case 0x20: case 0x21: { /* madd maddu madd1 maddu1 */
      int pipe = fct >= 0x20;
      uint64_t acc = nimmmi_getacc(c, pipe), p;
      if (fct & 1) p = (uint64_t)c->r[rs].u32[0] * c->r[rt].u32[0];
      else p = (uint64_t)((int64_t)c->r[rs].s32[0] * c->r[rt].s32[0]);
      acc += p;
      nimmmi_setlohi(c, pipe, acc);
      nimmmi_wr_rd32(c, rd, (uint32_t)acc);
      break;
    }
    case 0x04: { /* plzcw: leading sign bits minus one, per word */
      int i;
      for (i = 0; i < 2; i++) {
        uint32_t v = c->r[rs].u32[i];
        if (v & 0x80000000u) v = ~v;
        uint32_t n = v ? (uint32_t)__builtin_clz(v) : 32u;
        if (rd) c->r[rd].u32[i] = n - 1u;
      }
      break;
    }
    case 0x08: ok = nimmmi_mmi0(c, rs, rt, rd, sa); break;
    case 0x28: ok = nimmmi_mmi1(c, rs, rt, rd, sa); break;
    case 0x09: ok = nimmmi_mmi2(c, rs, rt, rd, sa); break;
    case 0x29: ok = nimmmi_mmi3(c, rs, rt, rd, sa); break;
    case 0x10: if (rd) c->r[rd].u64[0] = c->hi.u64[1]; break; /* mfhi1 */
    case 0x11: c->hi.u64[1] = c->r[rs].u64[0]; break;         /* mthi1 */
    case 0x12: if (rd) c->r[rd].u64[0] = c->lo.u64[1]; break; /* mflo1 */
    case 0x13: c->lo.u64[1] = c->r[rs].u64[0]; break;         /* mtlo1 */
    case 0x18: { uint64_t p = (uint64_t)((int64_t)c->r[rs].s32[0] * c->r[rt].s32[0]); nimmmi_setlohi(c, 1, p); nimmmi_wr_rd32(c, rd, (uint32_t)p); break; } /* mult1 */
    case 0x19: { uint64_t p = (uint64_t)c->r[rs].u32[0] * c->r[rt].u32[0]; nimmmi_setlohi(c, 1, p); nimmmi_wr_rd32(c, rd, (uint32_t)p); break; } /* multu1 */
    case 0x1A: nimmmi_div32(c, 1, c->r[rs].u32[0], c->r[rt].u32[0]); break;  /* div1 */
    case 0x1B: nimmmi_divu32(c, 1, c->r[rs].u32[0], c->r[rt].u32[0]); break; /* divu1 */
    case 0x30: ok = nimmmi_pmfhl(c, rd, sa); break;
    case 0x31: /* pmthl.lw */
      if (sa != 0) { ok = 0; break; }
      c->lo.u32[0] = c->r[rs].u32[0]; c->hi.u32[0] = c->r[rs].u32[1];
      c->lo.u32[2] = c->r[rs].u32[2]; c->hi.u32[2] = c->r[rs].u32[3];
      break;
    case 0x34: case 0x36: case 0x37: { /* psllh psrlh psrah */
      nimmmi_Q t = c->r[rt], d; int i; unsigned n = sa & 15;
      for (i = 0; i < 8; i++)
        d.u16[i] = fct == 0x34 ? (uint16_t)(t.u16[i] << n) : fct == 0x36 ? (uint16_t)(t.u16[i] >> n) : (uint16_t)(t.s16[i] >> n);
      nimmmi_wr_rd128(c, rd, d);
      break;
    }
    case 0x3C: case 0x3E: case 0x3F: { /* psllw psrlw psraw */
      nimmmi_Q t = c->r[rt], d; int i; unsigned n = sa & 31;
      for (i = 0; i < 4; i++)
        d.u32[i] = fct == 0x3C ? t.u32[i] << n : fct == 0x3E ? t.u32[i] >> n : (uint32_t)(t.s32[i] >> n);
      nimmmi_wr_rd128(c, rd, d);
      break;
    }
    default: ok = 0;
  }
  if (!ok) nimmmi_trap(c, w, pc);
}
#endif

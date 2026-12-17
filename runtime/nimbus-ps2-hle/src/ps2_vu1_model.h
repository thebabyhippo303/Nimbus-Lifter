// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// VU1 model (Nimbus 1.8, ORCH "VU1 AOT"): the interpreter's state type, timing helpers, upper()/lower() bodies and the pre-decoded
// pair handlers of ps2_vu1_fast.h, as one header so that the host (ps2_vu1.c) and the lifted core's generated VU1 programs
// (tools/ps2recomp/vu1aot.py -> vu1_aot.c in the lift directory) compile the SAME bodies with the same determinism flags. Nothing
// here owns state: the host owns the Vu1 instance, the XGKICK path (ps2_vu1_kick: counters, VERIFY recording, PATH1) and the
// lazy-flags switch (ps2_vu1_eager). NIMBUS_PS2_VU1_MODEL_ID (sha256 of this file, -D at build) lets the host refuse an AOT core
// generated against a different model.
#pragma once
#include "ps2_hle.h"
#include <stdlib.h>
#include <stdio.h>
#include "nimbus_ps2_math.h"

void ps2_gif_path1(Ps2Machine* m, uint32_t qaddr);
uint32_t ps2_vif1_tops(Ps2Machine* m);
uint32_t ps2_vif1_itops(Ps2Machine* m);
extern int ps2_vu1_eager;                        /* -1 unresolved, 0 lazy retirement (default), 1 NIMBUS_PS2_VU1_EAGER_FLAGS=1 */
void ps2_vu1_resolve_eager(void);
void ps2_vu1_kick(Ps2Machine* m, uint32_t qaddr, uint64_t cycle);   /* XGKICK: m->xgkicks++, VERIFY recording (cycle = the VU1 cycle at the kick), PATH1 */

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpsabi"
#pragma GCC diagnostic ignored "-Wunused-function"
typedef struct FlagHist { uint64_t cycle; uint32_t mac, status, clip;  uint64_t seq; } FlagHist;
typedef struct Vu1 {
  NimbusPs2VuRegs r;
  uint32_t pc;
  uint64_t cycle;
  uint64_t vf_ready[32];
  FlagHist hist[8]; uint32_t hn; uint64_t hseq, r_seq;            /* ring of flag states with their visibility cycle */
  uint32_t mac_now, status_now, clip_now;   /* most recent (in-flight) values */
  uint32_t q_pending, q_valid; uint64_t q_ready;
  uint32_t p_pending, p_valid; uint64_t p_ready; uint32_t p;
  uint64_t runs, insns;
} Vu1;

static uint8_t* dmem(Ps2Machine* m) { return m->M + 0x1100C000u; }
static const uint8_t* imem(Ps2Machine* m) { return m->M + 0x11008000u; }

static void q_sync(Vu1* v) { if (v->q_valid && v->cycle >= v->q_ready) { v->r.q = v->q_pending; v->q_valid = 0; } }
static void p_sync(Vu1* v) { if (v->p_valid && v->cycle >= v->p_ready) { v->p = v->p_pending; v->p_valid = 0; } }
static void need_vf(Vu1* v, int n) { if (n && v->vf_ready[n] > v->cycle) v->cycle = v->vf_ready[n]; }
static void flags_visible(Vu1* v, uint32_t* mac, uint32_t* st, uint32_t* clip) {
  /* latest-ISSUED history entry whose visibility cycle <= now (issue order, not ring index: CORE run 3 fix) */
  uint32_t bm = v->r.mac, bs = v->r.status, bc = v->r.clip; uint64_t best = 0;
  for (uint32_t k = 0; k < 8; k++) {
    FlagHist* h = &v->hist[k];
    if (h->cycle && h->cycle <= v->cycle && h->seq > best) { best = h->seq; bm = h->mac; bs = h->status; bc = h->clip; }
  }
  *mac = bm; *st = bs; *clip = bc;
}
static void flags_retire(Vu1* v) {
  /* fold every visible history entry into the architectural registers, in issue order (keeps the ring small) */
  for (;;) {
    FlagHist* b = NULL;
    for (uint32_t k = 0; k < 8; k++) { FlagHist* h = &v->hist[k]; if (h->cycle && h->cycle <= v->cycle && (!b || h->seq < b->seq)) b = h; }
    if (!b) break;
    if (b->seq > v->r_seq) { v->r.mac = b->mac; v->r.status = b->status; v->r.clip = b->clip; v->r_seq = b->seq; }
    b->cycle = 0;
  }
}
/* CORE run 4 (FPS lever d): lazy retirement. Folding visible entries at every push was 11% of a fight frame. Without it the ring
 * keeps visible entries until they are overwritten (the overwrite folds them, oldest first) or the program ends (flags_retire);
 * readers (flags_visible) take the newest visible entry, which is always still in the ring and newer than anything folded, so every
 * observed MAC/STATUS/CLIP value is unchanged. NIMBUS_PS2_VU1_EAGER_FLAGS=1 = old path. */
static void flags_push_at(Vu1* v, uint64_t vis) {
  /* entries carry their issue sequence; FMAC visibility is issue + 4, FDIV D/I at the Q result */
  if (ps2_vu1_eager < 0) ps2_vu1_resolve_eager();
  if (ps2_vu1_eager) flags_retire(v);
  FlagHist* h = &v->hist[v->hn++ & 7];
  if (h->cycle && h->seq > v->r_seq) { v->r.mac = h->mac; v->r.status = h->status; v->r.clip = h->clip; v->r_seq = h->seq; }
  h->cycle = vis; h->seq = ++v->hseq; h->mac = v->mac_now; h->status = v->status_now; h->clip = v->clip_now;
}
static void flags_push(Vu1* v) { flags_push_at(v, v->cycle + 4); }

static inline uint32_t macbits(int i, uint32_t fl) {
  uint32_t b = 0, sh = 3u - (uint32_t)i;
  if (fl & PS2F_Z) b |= 1u << sh;
  if (fl & PS2F_S) b |= 1u << (4 + sh);
  if (fl & PS2F_U) b |= 1u << (8 + sh);
  if (fl & PS2F_O) b |= 1u << (12 + sh);
  return b;
}

/* ---- upper ---- */
typedef struct UpperOut { int kind; int reg; NimbusPs2Reg128 val; uint32_t dest; } UpperOut;   /* kind 0 none, 1 vf, 2 acc */
enum { OP_ADD, OP_SUB, OP_MUL, OP_MADD, OP_MSUB };

static void fmac(Vu1* v, uint32_t dest, const uint32_t a[4], const uint32_t b[4], int op, const NimbusPs2Reg128* acc, NimbusPs2Reg128* out) {
  uint32_t mac = 0;
  for (int i = 0; i < 4; i++) {
    if (!(dest & (8u >> i))) continue;
    double x = ps2f_to_d(a[i]), y = ps2f_to_d(b[i]), r;
    switch (op) {
      case OP_ADD: r = x + y; break; case OP_SUB: r = x - y; break; case OP_MUL: r = x * y; break;
      case OP_MADD: r = ps2f_to_d(acc->u32[i]) + ps2f_to_d(d_to_ps2f(x * y)); break;
      default: r = ps2f_to_d(acc->u32[i]) - ps2f_to_d(d_to_ps2f(x * y)); break;
    }
    uint32_t fl; out->u32[i] = d_to_ps2f_fl(r, &fl); mac |= macbits(i, fl);
  }
  uint32_t st = 0;
  if (mac & 0x000Fu) st |= 1; if (mac & 0x00F0u) st |= 2; if (mac & 0x0F00u) st |= 4; if (mac & 0xF000u) st |= 8;
  v->mac_now = mac;
  v->status_now = (v->status_now & 0xFF0u) | st | (st << 6);
  flags_push(v);
}

static int upper(Ps2Machine* m, Vu1* v, uint32_t w, UpperOut* o) {
  NimbusPs2VuRegs* r = &v->r;
  uint32_t dest = (w >> 21) & 0xF, bc = w & 3, fct = w & 0x3F;
  int ft = (w >> 16) & 31, fs = (w >> 11) & 31, fd = (w >> 6) & 31;
  uint32_t a[4], b[4];
  o->kind = 0; o->dest = dest;
  need_vf(v, fs); need_vf(v, ft);
  for (int i = 0; i < 4; i++) a[i] = r->vf[fs].u32[i];
  if (fct < 0x3C) {
    NimbusPs2Reg128 res = r->vf[fd];
    int op = -1;
    if (fct < 0x1C) {
      uint32_t g = fct >> 2;
      for (int i = 0; i < 4; i++) b[i] = r->vf[ft].u32[bc];
      if (g == 4 || g == 5) {   /* max/mini bc: no flags */
        for (int i = 0; i < 4; i++) if (dest & (8u >> i)) res.u32[i] = g == 4 ? ps2f_max(a[i], b[i]) : ps2f_min(a[i], b[i]);
        o->kind = 1; o->reg = fd; o->val = res; return 1;
      }
      op = g == 0 ? OP_ADD : g == 1 ? OP_SUB : g == 2 ? OP_MADD : g == 3 ? OP_MSUB : g == 6 ? OP_MUL : -1;
      if (g == 2 || g == 3 || g == 6) {}
      if (op < 0) return 0;
    } else {
      uint32_t s = 0; int two = 0;
      switch (fct) {
        case 0x1C: q_sync(v); s = r->q; op = OP_MUL; break;
        case 0x1D: case 0x1F:
          for (int i = 0; i < 4; i++) if (dest & (8u >> i)) res.u32[i] = fct == 0x1D ? ps2f_max(a[i], r->i) : ps2f_min(a[i], r->i);
          o->kind = 1; o->reg = fd; o->val = res; return 1;
        case 0x1E: s = r->i; op = OP_MUL; break;
        case 0x20: q_sync(v); s = r->q; op = OP_ADD; break;
        case 0x21: q_sync(v); s = r->q; op = OP_MADD; break;
        case 0x22: s = r->i; op = OP_ADD; break;
        case 0x23: s = r->i; op = OP_MADD; break;
        case 0x24: q_sync(v); s = r->q; op = OP_SUB; break;
        case 0x25: q_sync(v); s = r->q; op = OP_MSUB; break;
        case 0x26: s = r->i; op = OP_SUB; break;
        case 0x27: s = r->i; op = OP_MSUB; break;
        case 0x28: op = OP_ADD; two = 1; break;
        case 0x29: op = OP_MADD; two = 1; break;
        case 0x2A: op = OP_MUL; two = 1; break;
        case 0x2B: case 0x2F:
          for (int i = 0; i < 4; i++) if (dest & (8u >> i)) res.u32[i] = fct == 0x2B ? ps2f_max(a[i], r->vf[ft].u32[i]) : ps2f_min(a[i], r->vf[ft].u32[i]);
          o->kind = 1; o->reg = fd; o->val = res; return 1;
        case 0x2C: op = OP_SUB; two = 1; break;
        case 0x2D: op = OP_MSUB; two = 1; break;
        case 0x2E: { uint32_t aa[4] = { a[1], a[2], a[0], 0 }, bb[4] = { r->vf[ft].u32[2], r->vf[ft].u32[0], r->vf[ft].u32[1], 0 };
                     fmac(v, 0xE, aa, bb, OP_MSUB, &r->acc, &res); o->kind = 1; o->reg = fd; o->val = res; o->dest = 0xE; return 1; }   /* opmsub */
        default: return 0;
      }
      if (two) for (int i = 0; i < 4; i++) b[i] = r->vf[ft].u32[i];
      else for (int i = 0; i < 4; i++) b[i] = s;
    }
    fmac(v, dest, a, b, op, &r->acc, &res);
    o->kind = 1; o->reg = fd; o->val = res;
    return 1;
  }
  uint32_t op2 = ((w >> 4) & 0x7C) | bc;
  NimbusPs2Reg128 res;
  if (op2 < 0x10 || (op2 >= 0x18 && op2 < 0x1C)) {
    for (int i = 0; i < 4; i++) b[i] = r->vf[ft].u32[bc];
    int op = op2 < 4 ? OP_ADD : op2 < 8 ? OP_SUB : op2 < 0xC ? OP_MADD : op2 < 0x10 ? OP_MSUB : OP_MUL;
    res = r->acc; fmac(v, dest, a, b, op, &r->acc, &res); o->kind = 2; o->val = res; return 1;
  }
  switch (op2) {
    case 0x10: case 0x11: case 0x12: case 0x13: {
      static const double sc[4] = { 1.0, 1.0 / 16.0, 1.0 / 4096.0, 1.0 / 32768.0 };
      res = r->vf[ft];
      for (int i = 0; i < 4; i++) if (dest & (8u >> i)) res.u32[i] = d_to_ps2f((double)r->vf[fs].s32[i] * sc[op2 - 0x10]);
      o->kind = 1; o->reg = ft; o->val = res; return 1;
    }
    case 0x14: case 0x15: case 0x16: case 0x17: {
      static const double sc[4] = { 1.0, 16.0, 4096.0, 32768.0 };
      res = r->vf[ft];
      for (int i = 0; i < 4; i++) if (dest & (8u >> i)) {
        double x = ps2f_to_d(r->vf[fs].u32[i]) * sc[op2 - 0x14];
        res.u32[i] = x >= 2147483647.0 ? 0x7FFFFFFFu : x <= -2147483648.0 ? 0x80000000u : (uint32_t)(int32_t)x;
      }
      o->kind = 1; o->reg = ft; o->val = res; return 1;
    }
    case 0x1C: case 0x1E: case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26: case 0x27: {
      int isq = (op2 == 0x1C || op2 == 0x20 || op2 == 0x21 || op2 == 0x24 || op2 == 0x25);
      if (isq) q_sync(v);
      uint32_t s = isq ? r->q : r->i;
      int op = (op2 == 0x1C || op2 == 0x1E) ? OP_MUL : (op2 == 0x20 || op2 == 0x22) ? OP_ADD : (op2 == 0x21 || op2 == 0x23) ? OP_MADD
             : (op2 == 0x24 || op2 == 0x26) ? OP_SUB : OP_MSUB;
      for (int i = 0; i < 4; i++) b[i] = s;
      res = r->acc; fmac(v, dest, a, b, op, &r->acc, &res); o->kind = 2; o->val = res; return 1;
    }
    case 0x1D: res = r->vf[ft]; for (int i = 0; i < 4; i++) if (dest & (8u >> i)) res.u32[i] = a[i] & 0x7FFFFFFFu; o->kind = 1; o->reg = ft; o->val = res; return 1;
    case 0x1F: { /* clipw.xyz fs, ft.w */
      double wv = ps2f_to_d(r->vf[ft].u32[3] & 0x7FFFFFFFu), x = ps2f_to_d(a[0]), y = ps2f_to_d(a[1]), z = ps2f_to_d(a[2]);
      uint32_t cf = (uint32_t)(x > wv) | ((uint32_t)(x < -wv) << 1) | ((uint32_t)(y > wv) << 2) | ((uint32_t)(y < -wv) << 3) | ((uint32_t)(z > wv) << 4) | ((uint32_t)(z < -wv) << 5);
      v->clip_now = ((v->clip_now << 6) | cf) & 0xFFFFFFu;
      flags_push(v);
      return 1;
    }
    case 0x28: case 0x29: case 0x2A: case 0x2C: case 0x2D: {
      for (int i = 0; i < 4; i++) b[i] = r->vf[ft].u32[i];
      int op = op2 == 0x28 ? OP_ADD : op2 == 0x29 ? OP_MADD : op2 == 0x2A ? OP_MUL : op2 == 0x2C ? OP_SUB : OP_MSUB;
      res = r->acc; fmac(v, dest, a, b, op, &r->acc, &res); o->kind = 2; o->val = res; return 1;
    }
    case 0x2E: { uint32_t aa[4] = { a[1], a[2], a[0], 0 }, bb[4] = { r->vf[ft].u32[2], r->vf[ft].u32[0], r->vf[ft].u32[1], 0 };
                 res = r->acc; fmac(v, 0xE, aa, bb, OP_MUL, &r->acc, &res); o->kind = 2; o->val = res; o->dest = 0xE; return 1; }
    case 0x2F: return 1;   /* nop */
    default: return 0;
  }
  (void)m;
}

/* ---- lower ---- */
static int16_t vi(Vu1* v, int n) { return (int16_t)(n ? v->r.vi[n & 15] : 0); }
static void set_vi(Vu1* v, int n, uint32_t x) { if (n & 15) v->r.vi[n & 15] = (uint16_t)x; }

static uint32_t efu_arg(Vu1* v, int fs, uint32_t f) { return v->r.vf[fs].u32[f]; }

/* returns: 0 ok, 1 branch taken (target in *tgt), -1 unimplemented */
static int lower(Ps2Machine* m, Vu1* v, uint32_t w, uint32_t pc, uint32_t* tgt, int* wr_vf, NimbusPs2Reg128* wr_val) {
  NimbusPs2VuRegs* r = &v->r;
  uint32_t op = w >> 25, dest = (w >> 21) & 0xF;
  int it = (w >> 16) & 31, is = (w >> 11) & 31, id = (w >> 6) & 31;
  int32_t imm11 = (int32_t)(w & 0x7FF); if (imm11 & 0x400) imm11 -= 0x800;
  uint32_t imm15 = ((w >> 10) & 0x7800u) | (w & 0x7FFu);
  uint8_t* D = dmem(m);
  *wr_vf = 0;
  switch (op) {
    case 0x00: { /* LQ */
      need_vf(v, 0);
      uint32_t a = ((uint32_t)(uint16_t)vi(v, is) + (uint32_t)imm11) & 0x3FF;
      NimbusPs2Reg128 x = r->vf[it];
      for (int k = 0; k < 4; k++) if (dest & (8u >> k)) memcpy(&x.u32[k], D + 16 * a + 4 * k, 4);
      *wr_vf = it; *wr_val = x; return 0;
    }
    case 0x01: { /* SQ fs, imm(it) */
      need_vf(v, is);
      uint32_t a = ((uint32_t)(uint16_t)vi(v, it) + (uint32_t)imm11) & 0x3FF;
      for (int k = 0; k < 4; k++) if (dest & (8u >> k)) memcpy(D + 16 * a + 4 * k, &r->vf[is].u32[k], 4);
      return 0;
    }
    case 0x04: { uint32_t a = ((uint32_t)(uint16_t)vi(v, is) + (uint32_t)imm11) & 0x3FF;   /* ILW */
      for (int k = 0; k < 4; k++) if (dest & (8u >> k)) { uint32_t x; memcpy(&x, D + 16 * a + 4 * k, 4); set_vi(v, it, x & 0xFFFF); break; }
      return 0; }
    case 0x05: { uint32_t a = ((uint32_t)(uint16_t)vi(v, is) + (uint32_t)imm11) & 0x3FF;   /* ISW */
      for (int k = 0; k < 4; k++) if (dest & (8u >> k)) { uint32_t x = (uint16_t)vi(v, it); memcpy(D + 16 * a + 4 * k, &x, 4); }
      return 0; }
    case 0x08: set_vi(v, it, (uint32_t)(uint16_t)vi(v, is) + imm15); return 0;   /* IADDIU */
    case 0x09: set_vi(v, it, (uint32_t)(uint16_t)vi(v, is) - imm15); return 0;   /* ISUBIU */
    case 0x10: case 0x11: case 0x12: case 0x13: case 0x1C: { /* FCEQ FCSET FCAND FCOR FCGET */
      uint32_t mac, st, clip; flags_visible(v, &mac, &st, &clip);
      uint32_t imm = w & 0xFFFFFF;
      if (op == 0x10) set_vi(v, 1, (clip & 0xFFFFFF) == imm);
      else if (op == 0x11) { v->clip_now = imm; flags_push(v); }
      else if (op == 0x12) set_vi(v, 1, (clip & imm) != 0);
      else if (op == 0x13) set_vi(v, 1, ((clip | imm) & 0xFFFFFF) == 0xFFFFFF);
      else set_vi(v, it, clip & 0xFFF);
      return 0;
    }
    case 0x14: case 0x15: case 0x16: case 0x17: { /* FSEQ FSSET FSAND FSOR */
      uint32_t mac, st, clip; flags_visible(v, &mac, &st, &clip);
      uint32_t imm12 = ((w >> 10) & 0x800u) | (w & 0x7FFu);
      if (op == 0x14) set_vi(v, it, (st & 0xFFF) == imm12);
      else if (op == 0x15) { v->status_now = (v->status_now & 0x3F) | (imm12 & 0xFC0); flags_push(v); }
      else if (op == 0x16) set_vi(v, it, st & imm12);
      else set_vi(v, it, ((st | imm12) & 0xFFF) == 0xFFF);
      return 0;
    }
    case 0x18: case 0x1A: case 0x1B: { /* FMEQ FMAND FMOR */
      uint32_t mac, st, clip; flags_visible(v, &mac, &st, &clip);
      uint32_t x = (uint16_t)vi(v, is);
      if (op == 0x18) set_vi(v, it, (mac & 0xFFFF) == x);
      else if (op == 0x1A) set_vi(v, it, mac & x);
      else set_vi(v, it, ((mac | x) & 0xFFFF) == 0xFFFF);
      return 0;
    }
    case 0x20: *tgt = (pc + 1 + (uint32_t)imm11) & 0x7FF; return 1;                                 /* B */
    case 0x21: set_vi(v, it, pc + 2); *tgt = (pc + 1 + (uint32_t)imm11) & 0x7FF; return 1;          /* BAL */
    case 0x24: *tgt = (uint32_t)(uint16_t)vi(v, is) & 0x7FF; return 1;                             /* JR */
    case 0x25: *tgt = (uint32_t)(uint16_t)vi(v, is) & 0x7FF; set_vi(v, it, pc + 2); return 1;       /* JALR */
    case 0x28: if (vi(v, it) == vi(v, is)) { *tgt = (pc + 1 + (uint32_t)imm11) & 0x7FF; return 1; } return 0;
    case 0x29: if (vi(v, it) != vi(v, is)) { *tgt = (pc + 1 + (uint32_t)imm11) & 0x7FF; return 1; } return 0;
    case 0x2C: if (vi(v, is) < 0) { *tgt = (pc + 1 + (uint32_t)imm11) & 0x7FF; return 1; } return 0;
    case 0x2D: if (vi(v, is) > 0) { *tgt = (pc + 1 + (uint32_t)imm11) & 0x7FF; return 1; } return 0;
    case 0x2E: if (vi(v, is) <= 0) { *tgt = (pc + 1 + (uint32_t)imm11) & 0x7FF; return 1; } return 0;
    case 0x2F: if (vi(v, is) >= 0) { *tgt = (pc + 1 + (uint32_t)imm11) & 0x7FF; return 1; } return 0;
    case 0x40: break;
    default: return -1;
  }
  uint32_t f = w & 0x3F;
  if (f == 0x30) { set_vi(v, id, (uint32_t)(uint16_t)vi(v, is) + (uint32_t)(uint16_t)vi(v, it)); return 0; }
  if (f == 0x31) { set_vi(v, id, (uint32_t)(uint16_t)vi(v, is) - (uint32_t)(uint16_t)vi(v, it)); return 0; }
  if (f == 0x32) { int32_t s5 = id & 16 ? id - 32 : id; set_vi(v, it, (uint32_t)((int32_t)vi(v, is) + s5)); return 0; }
  if (f == 0x34) { set_vi(v, id, (uint16_t)vi(v, is) & (uint16_t)vi(v, it)); return 0; }
  if (f == 0x35) { set_vi(v, id, (uint16_t)vi(v, is) | (uint16_t)vi(v, it)); return 0; }
  if (f < 0x3C) return -1;
  uint32_t op2 = ((w >> 4) & 0x7C) | (w & 3);
  uint32_t fsf = (w >> 21) & 3, ftf = (w >> 23) & 3;
  NimbusPs2Reg128 x;
  switch (op2) {
    case 0x30: need_vf(v, is); x = r->vf[it]; for (int k = 0; k < 4; k++) if (dest & (8u >> k)) x.u32[k] = r->vf[is].u32[k]; *wr_vf = it; *wr_val = x; return 0;   /* MOVE */
    case 0x31: need_vf(v, is); x = r->vf[it];   /* MR32 */
      if (dest & 8) x.u32[0] = r->vf[is].u32[1]; if (dest & 4) x.u32[1] = r->vf[is].u32[2];
      if (dest & 2) x.u32[2] = r->vf[is].u32[3]; if (dest & 1) x.u32[3] = r->vf[is].u32[0];
      *wr_vf = it; *wr_val = x; return 0;
    case 0x34: case 0x36: { /* LQI / LQD */
      if (op2 == 0x36) set_vi(v, is, (uint32_t)(uint16_t)vi(v, is) - 1);
      uint32_t a = (uint32_t)(uint16_t)vi(v, is) & 0x3FF;
      x = r->vf[it]; for (int k = 0; k < 4; k++) if (dest & (8u >> k)) memcpy(&x.u32[k], D + 16 * a + 4 * k, 4);
      if (op2 == 0x34) set_vi(v, is, (uint32_t)(uint16_t)vi(v, is) + 1);
      *wr_vf = it; *wr_val = x; return 0;
    }
    case 0x35: case 0x37: { /* SQI / SQD */
      need_vf(v, is);
      if (op2 == 0x37) set_vi(v, it, (uint32_t)(uint16_t)vi(v, it) - 1);
      uint32_t a = (uint32_t)(uint16_t)vi(v, it) & 0x3FF;
      for (int k = 0; k < 4; k++) if (dest & (8u >> k)) memcpy(D + 16 * a + 4 * k, &r->vf[is].u32[k], 4);
      if (op2 == 0x35) set_vi(v, it, (uint32_t)(uint16_t)vi(v, it) + 1);
      return 0;
    }
    case 0x38: case 0x39: case 0x3A: { /* DIV / SQRT / RSQRT -> Q */
      need_vf(v, is); need_vf(v, it);
      if (v->q_valid) { if (v->cycle < v->q_ready) v->cycle = v->q_ready; q_sync(v); }
      uint32_t num = r->vf[is].u32[fsf], den = r->vf[it].u32[ftf], q;
      uint32_t st = v->status_now & ~0x30u;
      if (op2 == 0x39) { if ((den & 0x80000000u) && (den & 0x7F800000u)) st |= 0x410u; q = ps2f_sqrt(den); }
      else if (!(den & 0x7F800000u)) { st |= (num & 0x7F800000u) ? 0x820u : 0x410u; q = ((op2 == 0x3A ? num : (num ^ den)) & 0x80000000u) | PS2F_MAX; }
      else { if (op2 == 0x3A && (den & 0x80000000u)) st |= 0x410u; q = op2 == 0x3A ? ps2f_rsqrt(num, den) : ps2f_div(num, den); }
      v->status_now = st;
      v->q_pending = q; v->q_valid = 1; v->q_ready = v->cycle + (op2 == 0x3A ? 13 : 7);
      flags_push_at(v, v->q_ready);   /* D/I (and their sticky bits) become visible with the result (CORE run 3 fix) */
      return 0;
    }
    case 0x3B: if (v->q_valid) { if (v->cycle < v->q_ready) v->cycle = v->q_ready; q_sync(v); } return 0;   /* WAITQ */
    case 0x3C: need_vf(v, is); set_vi(v, it, r->vf[is].u32[fsf] & 0xFFFF); return 0;   /* MTIR */
    case 0x3D: x = r->vf[it]; for (int k = 0; k < 4; k++) if (dest & (8u >> k)) x.s32[k] = vi(v, is); *wr_vf = it; *wr_val = x; return 0;   /* MFIR */
    case 0x3E: { uint32_t a = (uint32_t)(uint16_t)vi(v, is) & 0x3FF;   /* ILWR */
      for (int k = 0; k < 4; k++) if (dest & (8u >> k)) { uint32_t y; memcpy(&y, D + 16 * a + 4 * k, 4); set_vi(v, it, y & 0xFFFF); break; }
      return 0; }
    case 0x3F: { uint32_t a = (uint32_t)(uint16_t)vi(v, is) & 0x3FF;   /* ISWR */
      for (int k = 0; k < 4; k++) if (dest & (8u >> k)) { uint32_t y = (uint16_t)vi(v, it); memcpy(D + 16 * a + 4 * k, &y, 4); }
      return 0; }
    case 0x40: { uint32_t q = r->r; uint32_t b = ((q >> 4) ^ (q >> 22)) & 1u; r->r = 0x3F800000u | (((q << 1) | b) & 0x7FFFFFu); }
    /* fallthrough */
    case 0x41: x = r->vf[it]; for (int k = 0; k < 4; k++) if (dest & (8u >> k)) x.u32[k] = r->r; *wr_vf = it; *wr_val = x; return 0;   /* RNEXT / RGET */
    case 0x42: r->r = 0x3F800000u | (r->vf[is].u32[fsf] & 0x7FFFFFu); return 0;
    case 0x43: r->r = 0x3F800000u | ((r->r ^ r->vf[is].u32[fsf]) & 0x7FFFFFu); return 0;
    case 0x64: { p_sync(v); x = r->vf[it]; for (int k = 0; k < 4; k++) if (dest & (8u >> k)) x.u32[k] = v->p; *wr_vf = it; *wr_val = x; return 0; }   /* MFP */
    case 0x68: set_vi(v, it, ps2_vif1_tops(m)); return 0;    /* XTOP */
    case 0x69: set_vi(v, it, ps2_vif1_itops(m)); return 0;   /* XITOP */
    case 0x6C: ps2_vu1_kick(m, (uint32_t)(uint16_t)vi(v, is) & 0x3FF, v->cycle); return 0;   /* XGKICK */
    case 0x7B: if (v->p_valid) { if (v->cycle < v->p_ready) v->cycle = v->p_ready; p_sync(v); } return 0;   /* WAITP */
    case 0x70: case 0x71: case 0x72: case 0x73: case 0x76: case 0x78: case 0x79: case 0x7A: { /* ESADD ERSADD ELENG ERLENG ESUM ESQRT ERSQRT ERCPR */
      need_vf(v, is);
      double px = ps2f_to_d(r->vf[is].u32[0]), py = ps2f_to_d(r->vf[is].u32[1]), pz = ps2f_to_d(r->vf[is].u32[2]), pw = ps2f_to_d(r->vf[is].u32[3]);
      double sq = (double)ps2f_to_d(d_to_ps2f(px * px)) + ps2f_to_d(d_to_ps2f(py * py)) + ps2f_to_d(d_to_ps2f(pz * pz));
      double f1 = ps2f_to_d(efu_arg(v, is, fsf)), res; int lat;
      switch (op2) {
        case 0x70: res = sq; lat = 11; break;
        case 0x71: res = sq != 0.0 ? 1.0 / sq : 0.0; lat = 18; break;
        case 0x72: res = sqrt(sq); lat = 18; break;
        case 0x73: res = sq != 0.0 ? 1.0 / sqrt(sq) : 0.0; lat = 24; break;
        case 0x76: res = px + py + pz + pw; lat = 12; break;
        case 0x78: res = sqrt(fabs(f1)); lat = 12; break;
        case 0x79: res = f1 != 0.0 ? 1.0 / sqrt(fabs(f1)) : 0.0; lat = 18; break;
        default: res = f1 != 0.0 ? 1.0 / f1 : 0.0; lat = 12; break;
      }
      if (v->p_valid) { if (v->cycle < v->p_ready) v->cycle = v->p_ready; p_sync(v); }
      v->p_pending = d_to_ps2f(res); v->p_valid = 1; v->p_ready = v->cycle + (uint64_t)lat;
      return 0;
    }
    default: return -1;   /* ESIN / EATAN* / EEXP: need bit-exact polynomial approximations (trap until a program uses them) */
  }
}

static void vu1_finish(Vu1* v) {
  /* end of program: the pipeline drains, every result becomes architectural */
  v->cycle += 64; flags_retire(v); q_sync(v); p_sync(v);   /* >= the longest latency (EFU 54, RSQRT 13): CORE run 3 fix */
  memset(v->vf_ready, 0, sizeof v->vf_ready);
}

// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// VU1 micro-mode fast path (Nimbus 1.8, lane CORE helper "VU1 AOT", run 4h). Included by ps2_vu1.c only (uses its statics).
//
// A pre-decoded pair cache: every 64-bit micro memory pair is decoded once into an FPair (resolved register fields, immediates,
// PC-relative branch target, E/I bits, one handler pointer for the upper and one for the lower op). The cache is tag-checked per
// executed pair against the raw 64-bit word in micro memory, so any writer (VIF MPG, EE stores to the 0x11008000 window, state
// load) is picked up without hooks in other files. Execution keeps the interpreter's model exactly: same per-pair order
// (insns++, P/Q sync, upper with its field stalls, I bit / lower, commit lower then upper, vf_ready = post-lower cycle + 4,
// cycle++, branch delay slot, E bit), same flag ring (flags_push / flags_visible / flags_retire), same float code
// (nimbus_ps2_math.h: ps2f_to_d / d_to_ps2f_fl chop model). Ops without a specialised handler (and every invalid encoding) use
// the generic handlers, which call the interpreter's own upper() / lower() with the raw word, so they are exact by construction.
// Result: the Vu1 struct (registers, flag ring, cycle, latencies), VU1 data memory and the XGKICK sequence are bit-identical to
// the interpreter after every run (tests/test_vu1_fast.c compares all of them; NIMBUS_PS2_VU1_VERIFY=1 does it in the game).
//
// Design ideas (not code) taken from ps2-native-recomp (MIT, exoteric33 / Samir Nuri): decode-once of VU micro programs and
// per-op specialised FMAC bodies (recomp/vurecomp_gen.cpp, runtime/include/ps2/vu_ops.hpp). Their float model (SIMD float clamp)
// is NOT used: Nimbus keeps its own chop-in-double model so results equal the interpreter bit for bit.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpsabi"   /* 32-byte vector helpers are always_inline: no ABI crossing */

#include <stddef.h>
_Static_assert(offsetof(Vu1, status_now) == offsetof(Vu1, mac_now) + 4, "mac_now/status_now adjacent");
_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "little-endian host");
#define FINL inline __attribute__((always_inline))
struct FPair;
typedef int (*Vu1UpFn)(Vu1* v, const struct FPair* e, UpperOut* o);
typedef int (*Vu1LoFn)(Ps2Machine* m, Vu1* v, const struct FPair* e, uint32_t pc, uint32_t* tgt, int* wr_vf, NimbusPs2Reg128* wr_val);
typedef struct FPair {          /* 32 bytes */
  uint64_t raw;                 /* tag: lo | hi << 32 as stored in micro memory */
  int32_t imm;                  /* lower immediate: imm11 (sign-extended) / imm15 / imm12 / imm24 */
  uint16_t tgt;                 /* PC-relative branch target */
  uint8_t uop, lop;             /* handler enums (FU_LIST / FL_LIST): one switch in vu1_run_fast, handlers inlined */
  uint8_t fs, ft, fd, dest, bc; /* upper fields */
  uint8_t it, is, id, ldest, fsf, ftf;   /* lower fields */
  uint8_t ebit, valid;
} FPair;
_Static_assert(sizeof(FPair) == 32, "FPair 32 bytes");
#define E_UW(e) ((uint32_t)((e)->raw >> 32) & 0x07FFFFFFu)
#define E_LW(e) ((uint32_t)(e)->raw)
static uint64_t g_fc_decodes;

/* one FMAC: identical arithmetic to fmac() (same expression per op, same rounding helpers), dest lanes only, result into out */
#define FOP_ADD 0
#define FOP_SUB 1
#define FOP_MUL 2
#define FOP_MADD 3
#define FOP_MSUB 4
/* 4-lane forms of ps2f_to_d / d_to_ps2f_fl (nimbus_ps2_math.h) on 32-bit integer lanes (GCC/clang vector extensions: one SSE2
 * register on x86-64, one NEON register on arm64; the doubles are two registers). Integer-only selects, no float compares, no
 * FMA; lane by lane they return the same bits and flags as the scalar functions (tests/test_vu1_fast.c, synthetic part, covers
 * exponent 0/255, under/overflow):
 *   to_d:   e == 0 -> signed zero; else sign | (e + 896) << 52 | mant << 29   (split into the high/low words of the double);
 *   from_d: pe = e - 1023 + 127; pe <= 0 -> signed zero, Z|U(if the double is not +-0)|S; pe >= 256 -> sign|Fmax, O|S;
 *           else sign | pe << 23 | top 23 mantissa bits (chop), S. (double exponent 0 lands in pe <= 0 as in the scalar code.) */
#include "nimbus_ps2_v4.h"   /* v4w/v4d, v4_to_d, v4_from_d, v4_chop_d, k_destmask, blend16 (CORE run 5: shared with VU0) */
/* flags_push(v) for the fast path: same ring update, inlined (ps2_vu1_eager is resolved before any run starts) */
/* (takes the new mac/status/clip as values: re-reading the just-stored mac_now/status_now pair as one 8-byte load stalled) */
static inline __attribute__((always_inline)) void fpush3(Vu1* v, uint32_t mac, uint32_t status, uint32_t clip) {
  if (ps2_vu1_eager) flags_retire(v);
  FlagHist* h = &v->hist[v->hn++ & 7];
  if (h->cycle && h->seq > v->r_seq) { v->r.mac = h->mac; v->r.status = h->status; v->r.clip = h->clip; v->r_seq = h->seq; }
  h->cycle = v->cycle + 4; h->seq = ++v->hseq; h->mac = mac; h->status = status; h->clip = clip;
}
/* one FMAC on 4 lanes: same arithmetic as fmac() (x op y in double; madd/msub: acc +- double(chop(x*y))), dest lanes only */
static inline __attribute__((always_inline)) void ffmac(Vu1* v, uint32_t dest, const uint32_t* a, const uint32_t* b, int bstride,
                                                       const int op, const uint32_t* acc, const uint32_t* old, uint32_t* out) {
  v4w ua, ub;
  memcpy(&ua, a, 16);
  if (bstride) memcpy(&ub, b, 16); else { uint32_t s = b[0]; ub = (v4w){ s, s, s, s }; }
  v4d x = v4_to_d(ua), y = v4_to_d(ub), r;
  switch (op) {
    case FOP_ADD: r = x + y; break; case FOP_SUB: r = x - y; break; case FOP_MUL: r = x * y; break;
    default: {
      v4w uc; memcpy(&uc, acc, 16);
      v4d p = v4_chop_d(x * y), c = v4_to_d(uc);
      r = op == FOP_MADD ? c + p : c - p; break;
    }
  }
  v4w fl, res = v4_from_d(r, &fl);
  blend16(out, old, res, dest);
  fl &= k_destmask[dest & 15];
  v4w sp = (fl & 1) | ((fl & 2) << 3) | ((fl & 4) << 6) | ((fl & 8) << 9);   /* k_macspread */
  uint32_t mac = (sp[0] << 3) | (sp[1] << 2) | (sp[2] << 1) | sp[3];
  uint32_t st = (fl[0] | fl[1] | fl[2] | fl[3]) & 0xF;   /* Z S U O = any lane: same as the mac nibble tests in fmac() */
  uint32_t stn = (v->status_now & 0xFF0u) | st | (st << 6);
  { uint64_t ms = (uint64_t)mac | ((uint64_t)stn << 32); memcpy(&v->mac_now, &ms, 8); }   /* one store: later loads of the pair forward */
  fpush3(v, mac, stn, v->clip_now);
}

/* ---- upper handlers ---- */
static FINL int fu_generic(Vu1* v, const FPair* e, UpperOut* o) { return upper((Ps2Machine*)0, v, E_UW(e), o); }
static FINL int fu_nop0(Vu1* v, const FPair* e, UpperOut* o) { (void)v; o->kind = 0; o->dest = e->dest; return 1; }
static FINL int fu_nop(Vu1* v, const FPair* e, UpperOut* o) { need_vf(v, e->fs); need_vf(v, e->ft); o->kind = 0; o->dest = e->dest; return 1; }

/* src: 0 bc broadcast, 1 Q, 2 I, 3 full vector; dst: 1 vf[fd], 2 acc */
#define FU_FMAC(NAME, OP, SRC, DST)                                                                                   \
  static FINL int NAME(Vu1* v, const FPair* e, UpperOut* o) {                                                              \
    NimbusPs2VuRegs* r = &v->r;                                                                                       \
    need_vf(v, e->fs); need_vf(v, e->ft);                                                                             \
    uint32_t s; const uint32_t* b; int bs;                                                                            \
    if (SRC == 0) { b = &r->vf[e->ft].u32[e->bc]; bs = 0; }                                                           \
    else if (SRC == 1) { q_sync(v); s = r->q; b = &s; bs = 0; }                                                       \
    else if (SRC == 2) { s = r->i; b = &s; bs = 0; }                                                                  \
    else { b = r->vf[e->ft].u32; bs = 1; }                                                                            \
    o->dest = e->dest;                                                                                                \
    if (DST == 1) { o->kind = 1; o->reg = e->fd; } else o->kind = 2;                                                  \
    ffmac(v, e->dest, r->vf[e->fs].u32, b, bs, OP, r->acc.u32, DST == 1 ? r->vf[e->fd].u32 : r->acc.u32, o->val.u32); \
    return 1;                                                                                                         \
  }
#define FU_FMAC_ALL(OPN, OP) \
  FU_FMAC(fu_##OPN##_bc, OP, 0, 1) FU_FMAC(fu_##OPN##_q, OP, 1, 1) FU_FMAC(fu_##OPN##_i, OP, 2, 1) FU_FMAC(fu_##OPN##_v, OP, 3, 1) \
  FU_FMAC(fu_##OPN##a_bc, OP, 0, 2) FU_FMAC(fu_##OPN##a_q, OP, 1, 2) FU_FMAC(fu_##OPN##a_i, OP, 2, 2) FU_FMAC(fu_##OPN##a_v, OP, 3, 2)
FU_FMAC_ALL(add, FOP_ADD)
FU_FMAC_ALL(sub, FOP_SUB)
FU_FMAC_ALL(mul, FOP_MUL)
FU_FMAC_ALL(madd, FOP_MADD)
FU_FMAC_ALL(msub, FOP_MSUB)
static const Vu1UpFn k_fu_fmac[5][2][4] = {
  { { fu_add_bc, fu_add_q, fu_add_i, fu_add_v }, { fu_adda_bc, fu_adda_q, fu_adda_i, fu_adda_v } },
  { { fu_sub_bc, fu_sub_q, fu_sub_i, fu_sub_v }, { fu_suba_bc, fu_suba_q, fu_suba_i, fu_suba_v } },
  { { fu_mul_bc, fu_mul_q, fu_mul_i, fu_mul_v }, { fu_mula_bc, fu_mula_q, fu_mula_i, fu_mula_v } },
  { { fu_madd_bc, fu_madd_q, fu_madd_i, fu_madd_v }, { fu_madda_bc, fu_madda_q, fu_madda_i, fu_madda_v } },
  { { fu_msub_bc, fu_msub_q, fu_msub_i, fu_msub_v }, { fu_msuba_bc, fu_msuba_q, fu_msuba_i, fu_msuba_v } },
};

/* max / mini: no flags. src 0 bc, 2 I, 3 vector */
#define FU_MM(NAME, ISMAX, SRC)                                                                                        \
  static FINL int NAME(Vu1* v, const FPair* e, UpperOut* o) {                                                              \
    NimbusPs2VuRegs* r = &v->r;                                                                                       \
    need_vf(v, e->fs); need_vf(v, e->ft);                                                                             \
    const uint32_t* a = r->vf[e->fs].u32; uint32_t d = e->dest;                                                       \
    o->val = r->vf[e->fd];                                                                                            \
    for (int i = 0; i < 4; i++) if (d & (8u >> i)) {                                                                  \
      uint32_t b = SRC == 0 ? r->vf[e->ft].u32[e->bc] : SRC == 2 ? r->i : r->vf[e->ft].u32[i];                         \
      o->val.u32[i] = ISMAX ? ps2f_max(a[i], b) : ps2f_min(a[i], b);                                                  \
    }                                                                                                                 \
    o->kind = 1; o->reg = e->fd; o->dest = d; return 1;                                                               \
  }
FU_MM(fu_max_bc, 1, 0) FU_MM(fu_max_i, 1, 2) FU_MM(fu_max_v, 1, 3)
FU_MM(fu_min_bc, 0, 0) FU_MM(fu_min_i, 0, 2) FU_MM(fu_min_v, 0, 3)

static FINL int fu_opmsub(Vu1* v, const FPair* e, UpperOut* o) {
  NimbusPs2VuRegs* r = &v->r;
  need_vf(v, e->fs); need_vf(v, e->ft);
  const uint32_t* a = r->vf[e->fs].u32; const uint32_t* t = r->vf[e->ft].u32;
  uint32_t aa[4] = { a[1], a[2], a[0], 0 }, bb[4] = { t[2], t[0], t[1], 0 };
  ffmac(v, 0xE, aa, bb, 1, FOP_MSUB, r->acc.u32, r->vf[e->fd].u32, o->val.u32);
  o->kind = 1; o->reg = e->fd; o->dest = 0xE; return 1;
}
static FINL int fu_opmula(Vu1* v, const FPair* e, UpperOut* o) {
  NimbusPs2VuRegs* r = &v->r;
  need_vf(v, e->fs); need_vf(v, e->ft);
  const uint32_t* a = r->vf[e->fs].u32; const uint32_t* t = r->vf[e->ft].u32;
  uint32_t aa[4] = { a[1], a[2], a[0], 0 }, bb[4] = { t[2], t[0], t[1], 0 };
  ffmac(v, 0xE, aa, bb, 1, FOP_MUL, r->acc.u32, r->acc.u32, o->val.u32);
  o->kind = 2; o->dest = 0xE; return 1;
}
static FINL int fu_clipw(Vu1* v, const FPair* e, UpperOut* o) {
  NimbusPs2VuRegs* r = &v->r;
  need_vf(v, e->fs); need_vf(v, e->ft);
  const uint32_t* a = r->vf[e->fs].u32;
  double wv = ps2f_to_d(r->vf[e->ft].u32[3] & 0x7FFFFFFFu), x = ps2f_to_d(a[0]), y = ps2f_to_d(a[1]), z = ps2f_to_d(a[2]);
  uint32_t cf = (uint32_t)(x > wv) | ((uint32_t)(x < -wv) << 1) | ((uint32_t)(y > wv) << 2) | ((uint32_t)(y < -wv) << 3) | ((uint32_t)(z > wv) << 4) | ((uint32_t)(z < -wv) << 5);
  uint32_t cn = ((v->clip_now << 6) | cf) & 0xFFFFFFu;
  v->clip_now = cn;
  fpush3(v, v->mac_now, v->status_now, cn);
  o->kind = 0; o->dest = e->dest; return 1;
}
static FINL int fu_abs(Vu1* v, const FPair* e, UpperOut* o) {
  NimbusPs2VuRegs* r = &v->r;
  need_vf(v, e->fs); need_vf(v, e->ft);
  o->val = r->vf[e->ft];
  for (int i = 0; i < 4; i++) if (e->dest & (8u >> i)) o->val.u32[i] = r->vf[e->fs].u32[i] & 0x7FFFFFFFu;
  o->kind = 1; o->reg = e->ft; o->dest = e->dest; return 1;
}
#define FU_ITOF(NAME, SC)                                                                                             \
  static FINL int NAME(Vu1* v, const FPair* e, UpperOut* o) {                                                              \
    NimbusPs2VuRegs* r = &v->r;                                                                                       \
    need_vf(v, e->fs); need_vf(v, e->ft);                                                                             \
    o->val = r->vf[e->ft];                                                                                            \
    for (int i = 0; i < 4; i++) if (e->dest & (8u >> i)) o->val.u32[i] = d_to_ps2f((double)r->vf[e->fs].s32[i] * (SC)); \
    o->kind = 1; o->reg = e->ft; o->dest = e->dest; return 1;                                                         \
  }
FU_ITOF(fu_itof0, 1.0) FU_ITOF(fu_itof4, 1.0 / 16.0) FU_ITOF(fu_itof12, 1.0 / 4096.0) FU_ITOF(fu_itof15, 1.0 / 32768.0)
#define FU_FTOI(NAME, SC)                                                                                             \
  static FINL int NAME(Vu1* v, const FPair* e, UpperOut* o) {                                                              \
    NimbusPs2VuRegs* r = &v->r;                                                                                       \
    need_vf(v, e->fs); need_vf(v, e->ft);                                                                             \
    o->val = r->vf[e->ft];                                                                                            \
    for (int i = 0; i < 4; i++) if (e->dest & (8u >> i)) {                                                            \
      double x = ps2f_to_d(r->vf[e->fs].u32[i]) * (SC);                                                               \
      o->val.u32[i] = x >= 2147483647.0 ? 0x7FFFFFFFu : x <= -2147483648.0 ? 0x80000000u : (uint32_t)(int32_t)x;      \
    }                                                                                                                 \
    o->kind = 1; o->reg = e->ft; o->dest = e->dest; return 1;                                                         \
  }
FU_FTOI(fu_ftoi0, 1.0) FU_FTOI(fu_ftoi4, 16.0) FU_FTOI(fu_ftoi12, 4096.0) FU_FTOI(fu_ftoi15, 32768.0)

static Vu1UpFn fdecode_upper(uint32_t w) {
  uint32_t fct = w & 0x3F, bc = w & 3;
  if (fct < 0x3C) {
    if (fct < 0x1C) {
      uint32_t g = fct >> 2;
      if (g == 4) return fu_max_bc;
      if (g == 5) return fu_min_bc;
      int op = g == 0 ? FOP_ADD : g == 1 ? FOP_SUB : g == 2 ? FOP_MADD : g == 3 ? FOP_MSUB : g == 6 ? FOP_MUL : -1;
      return op < 0 ? fu_generic : k_fu_fmac[op][0][0];
    }
    switch (fct) {
      case 0x1C: return k_fu_fmac[FOP_MUL][0][1];
      case 0x1D: return fu_max_i;
      case 0x1F: return fu_min_i;
      case 0x1E: return k_fu_fmac[FOP_MUL][0][2];
      case 0x20: return k_fu_fmac[FOP_ADD][0][1];
      case 0x21: return k_fu_fmac[FOP_MADD][0][1];
      case 0x22: return k_fu_fmac[FOP_ADD][0][2];
      case 0x23: return k_fu_fmac[FOP_MADD][0][2];
      case 0x24: return k_fu_fmac[FOP_SUB][0][1];
      case 0x25: return k_fu_fmac[FOP_MSUB][0][1];
      case 0x26: return k_fu_fmac[FOP_SUB][0][2];
      case 0x27: return k_fu_fmac[FOP_MSUB][0][2];
      case 0x28: return k_fu_fmac[FOP_ADD][0][3];
      case 0x29: return k_fu_fmac[FOP_MADD][0][3];
      case 0x2A: return k_fu_fmac[FOP_MUL][0][3];
      case 0x2B: return fu_max_v;
      case 0x2F: return fu_min_v;
      case 0x2C: return k_fu_fmac[FOP_SUB][0][3];
      case 0x2D: return k_fu_fmac[FOP_MSUB][0][3];
      case 0x2E: return fu_opmsub;
      default: return fu_generic;   /* invalid: upper() returns 0 -> trap, exactly as the interpreter */
    }
  }
  uint32_t op2 = ((w >> 4) & 0x7C) | bc;
  if (op2 < 0x10 || (op2 >= 0x18 && op2 < 0x1C)) {
    int op = op2 < 4 ? FOP_ADD : op2 < 8 ? FOP_SUB : op2 < 0xC ? FOP_MADD : op2 < 0x10 ? FOP_MSUB : FOP_MUL;
    return k_fu_fmac[op][1][0];
  }
  switch (op2) {
    case 0x10: return fu_itof0; case 0x11: return fu_itof4; case 0x12: return fu_itof12; case 0x13: return fu_itof15;
    case 0x14: return fu_ftoi0; case 0x15: return fu_ftoi4; case 0x16: return fu_ftoi12; case 0x17: return fu_ftoi15;
    case 0x1C: return k_fu_fmac[FOP_MUL][1][1];
    case 0x1E: return k_fu_fmac[FOP_MUL][1][2];
    case 0x20: return k_fu_fmac[FOP_ADD][1][1];
    case 0x21: return k_fu_fmac[FOP_MADD][1][1];
    case 0x22: return k_fu_fmac[FOP_ADD][1][2];
    case 0x23: return k_fu_fmac[FOP_MADD][1][2];
    case 0x24: return k_fu_fmac[FOP_SUB][1][1];
    case 0x25: return k_fu_fmac[FOP_MSUB][1][1];
    case 0x26: return k_fu_fmac[FOP_SUB][1][2];
    case 0x27: return k_fu_fmac[FOP_MSUB][1][2];
    case 0x1D: return fu_abs;
    case 0x1F: return fu_clipw;
    case 0x28: return k_fu_fmac[FOP_ADD][1][3];
    case 0x29: return k_fu_fmac[FOP_MADD][1][3];
    case 0x2A: return k_fu_fmac[FOP_MUL][1][3];
    case 0x2C: return k_fu_fmac[FOP_SUB][1][3];
    case 0x2D: return k_fu_fmac[FOP_MSUB][1][3];
    case 0x2E: return fu_opmula;
    case 0x2F: return fu_nop;
    default: return fu_generic;
  }
}

/* ---- lower handlers (bodies follow lower() case by case; same helper calls in the same order) ---- */
#define FL_ARGS Ps2Machine* m, Vu1* v, const FPair* e, uint32_t pc, uint32_t* tgt, int* wr_vf, NimbusPs2Reg128* wr_val
#define FL_UNUSED (void)m; (void)pc; (void)tgt
static FINL int fl_generic(FL_ARGS) { return lower(m, v, E_LW(e), pc, tgt, wr_vf, wr_val); }
static FINL int fl_loi(FL_ARGS) { FL_UNUSED; (void)wr_val; v->r.i = E_LW(e); *wr_vf = 0; return 0; }
static FINL int fl_nop(FL_ARGS) { FL_UNUSED; (void)v; (void)e; (void)wr_val; *wr_vf = 0; return 0; }   /* move.(dest) vf0, vf0 */
static FINL int fl_lq(FL_ARGS) {
  FL_UNUSED;
  uint32_t a = ((uint32_t)(uint16_t)vi(v, e->is) + (uint32_t)e->imm) & 0x3FF;
  v4w d; memcpy(&d, dmem(m) + 16 * a, 16);
  blend16(wr_val, &v->r.vf[e->it], d, e->ldest);
  *wr_vf = e->it; return 0;
}
static FINL int fl_sq(FL_ARGS) {
  FL_UNUSED; (void)wr_val;
  need_vf(v, e->is);
  uint32_t a = ((uint32_t)(uint16_t)vi(v, e->it) + (uint32_t)e->imm) & 0x3FF;
  uint8_t* D = dmem(m) + 16 * a;
  for (int k = 0; k < 4; k++) if (e->ldest & (8u >> k)) memcpy(D + 4 * k, &v->r.vf[e->is].u32[k], 4);
  *wr_vf = 0; return 0;
}
static FINL int fl_ilw(FL_ARGS) {
  FL_UNUSED; (void)wr_val;
  uint32_t a = ((uint32_t)(uint16_t)vi(v, e->is) + (uint32_t)e->imm) & 0x3FF;
  const uint8_t* D = dmem(m) + 16 * a;
  for (int k = 0; k < 4; k++) if (e->ldest & (8u >> k)) { uint32_t x; memcpy(&x, D + 4 * k, 4); set_vi(v, e->it, x & 0xFFFF); break; }
  *wr_vf = 0; return 0;
}
static FINL int fl_isw(FL_ARGS) {
  FL_UNUSED; (void)wr_val;
  uint32_t a = ((uint32_t)(uint16_t)vi(v, e->is) + (uint32_t)e->imm) & 0x3FF;
  uint8_t* D = dmem(m) + 16 * a;
  for (int k = 0; k < 4; k++) if (e->ldest & (8u >> k)) { uint32_t x = (uint16_t)vi(v, e->it); memcpy(D + 4 * k, &x, 4); }
  *wr_vf = 0; return 0;
}
static FINL int fl_iaddiu(FL_ARGS) { FL_UNUSED; (void)wr_val; set_vi(v, e->it, (uint32_t)(uint16_t)vi(v, e->is) + (uint32_t)e->imm); *wr_vf = 0; return 0; }
static FINL int fl_isubiu(FL_ARGS) { FL_UNUSED; (void)wr_val; set_vi(v, e->it, (uint32_t)(uint16_t)vi(v, e->is) - (uint32_t)e->imm); *wr_vf = 0; return 0; }
static FINL int fl_fcand(FL_ARGS) {
  FL_UNUSED; (void)wr_val;
  uint32_t mac, st, clip; flags_visible(v, &mac, &st, &clip);
  set_vi(v, 1, (clip & (uint32_t)e->imm) != 0); *wr_vf = 0; return 0;
}
static FINL int fl_b(FL_ARGS) { (void)m; (void)pc; (void)v; (void)wr_val; *wr_vf = 0; *tgt = e->tgt; return 1; }
static FINL int fl_bal(FL_ARGS) { (void)m; (void)wr_val; set_vi(v, e->it, pc + 2); *wr_vf = 0; *tgt = e->tgt; return 1; }
static FINL int fl_jr(FL_ARGS) { (void)m; (void)pc; (void)wr_val; *wr_vf = 0; *tgt = (uint32_t)(uint16_t)vi(v, e->is) & 0x7FF; return 1; }
static FINL int fl_jalr(FL_ARGS) { (void)m; (void)wr_val; *wr_vf = 0; *tgt = (uint32_t)(uint16_t)vi(v, e->is) & 0x7FF; set_vi(v, e->it, pc + 2); return 1; }
#define FL_BR(NAME, COND) static int NAME(FL_ARGS) { (void)m; (void)pc; (void)wr_val; *wr_vf = 0; if (COND) { *tgt = e->tgt; return 1; } return 0; }
FL_BR(fl_ibeq, vi(v, e->it) == vi(v, e->is))
FL_BR(fl_ibne, vi(v, e->it) != vi(v, e->is))
FL_BR(fl_ibltz, vi(v, e->is) < 0)
FL_BR(fl_ibgtz, vi(v, e->is) > 0)
FL_BR(fl_iblez, vi(v, e->is) <= 0)
FL_BR(fl_ibgez, vi(v, e->is) >= 0)
static FINL int fl_iadd(FL_ARGS) { FL_UNUSED; (void)wr_val; set_vi(v, e->id, (uint32_t)(uint16_t)vi(v, e->is) + (uint32_t)(uint16_t)vi(v, e->it)); *wr_vf = 0; return 0; }
static FINL int fl_isub(FL_ARGS) { FL_UNUSED; (void)wr_val; set_vi(v, e->id, (uint32_t)(uint16_t)vi(v, e->is) - (uint32_t)(uint16_t)vi(v, e->it)); *wr_vf = 0; return 0; }
static FINL int fl_iaddi(FL_ARGS) { FL_UNUSED; (void)wr_val; set_vi(v, e->it, (uint32_t)((int32_t)vi(v, e->is) + e->imm)); *wr_vf = 0; return 0; }
static FINL int fl_iand(FL_ARGS) { FL_UNUSED; (void)wr_val; set_vi(v, e->id, (uint16_t)vi(v, e->is) & (uint16_t)vi(v, e->it)); *wr_vf = 0; return 0; }
static FINL int fl_ior(FL_ARGS) { FL_UNUSED; (void)wr_val; set_vi(v, e->id, (uint16_t)vi(v, e->is) | (uint16_t)vi(v, e->it)); *wr_vf = 0; return 0; }
static FINL int fl_move(FL_ARGS) {
  FL_UNUSED;
  need_vf(v, e->is);
  v4w d; memcpy(&d, &v->r.vf[e->is], 16);
  blend16(wr_val, &v->r.vf[e->it], d, e->ldest);
  *wr_vf = e->it; return 0;
}
static FINL int fl_mr32(FL_ARGS) {
  FL_UNUSED;
  need_vf(v, e->is);
  NimbusPs2Reg128 x = v->r.vf[e->it]; const uint32_t* s = v->r.vf[e->is].u32; uint32_t d = e->ldest;
  if (d & 8) x.u32[0] = s[1]; if (d & 4) x.u32[1] = s[2]; if (d & 2) x.u32[2] = s[3]; if (d & 1) x.u32[3] = s[0];
  *wr_vf = e->it; *wr_val = x; return 0;
}
static FINL int fl_lqi(FL_ARGS) {
  FL_UNUSED;
  uint32_t a = (uint32_t)(uint16_t)vi(v, e->is) & 0x3FF;
  v4w d; memcpy(&d, dmem(m) + 16 * a, 16);
  blend16(wr_val, &v->r.vf[e->it], d, e->ldest);
  set_vi(v, e->is, (uint32_t)(uint16_t)vi(v, e->is) + 1);
  *wr_vf = e->it; return 0;
}
static FINL int fl_sqi(FL_ARGS) {
  FL_UNUSED; (void)wr_val;
  need_vf(v, e->is);
  uint32_t a = (uint32_t)(uint16_t)vi(v, e->it) & 0x3FF;
  uint8_t* D = dmem(m) + 16 * a;
  for (int k = 0; k < 4; k++) if (e->ldest & (8u >> k)) memcpy(D + 4 * k, &v->r.vf[e->is].u32[k], 4);
  set_vi(v, e->it, (uint32_t)(uint16_t)vi(v, e->it) + 1);
  *wr_vf = 0; return 0;
}
static FINL int fl_waitq(FL_ARGS) { FL_UNUSED; (void)e; (void)wr_val; if (v->q_valid) { if (v->cycle < v->q_ready) v->cycle = v->q_ready; q_sync(v); } *wr_vf = 0; return 0; }
static FINL int fl_mtir(FL_ARGS) { FL_UNUSED; (void)wr_val; need_vf(v, e->is); set_vi(v, e->it, v->r.vf[e->is].u32[e->fsf] & 0xFFFF); *wr_vf = 0; return 0; }
static FINL int fl_mfir(FL_ARGS) {
  FL_UNUSED;
  NimbusPs2Reg128 x = v->r.vf[e->it];
  for (int k = 0; k < 4; k++) if (e->ldest & (8u >> k)) x.s32[k] = vi(v, e->is);
  *wr_vf = e->it; *wr_val = x; return 0;
}
static FINL int fl_xgkick(FL_ARGS) { (void)pc; (void)tgt; (void)wr_val; ps2_vu1_kick(m, (uint32_t)(uint16_t)vi(v, e->is) & 0x3FF, v->cycle); *wr_vf = 0; return 0; }
static FINL int fl_xtop(FL_ARGS) { FL_UNUSED; (void)wr_val; set_vi(v, e->it, ps2_vif1_tops(m)); *wr_vf = 0; return 0; }
static FINL int fl_xitop(FL_ARGS) { FL_UNUSED; (void)wr_val; set_vi(v, e->it, ps2_vif1_itops(m)); *wr_vf = 0; return 0; }

static FINL int fl_lqd(FL_ARGS) {
  FL_UNUSED;
  set_vi(v, e->is, (uint32_t)(uint16_t)vi(v, e->is) - 1);
  uint32_t a = (uint32_t)(uint16_t)vi(v, e->is) & 0x3FF;
  v4w d; memcpy(&d, dmem(m) + 16 * a, 16);
  blend16(wr_val, &v->r.vf[e->it], d, e->ldest);
  *wr_vf = e->it; return 0;
}
static FINL int fl_sqd(FL_ARGS) {
  FL_UNUSED; (void)wr_val;
  need_vf(v, e->is);
  set_vi(v, e->it, (uint32_t)(uint16_t)vi(v, e->it) - 1);
  uint32_t a = (uint32_t)(uint16_t)vi(v, e->it) & 0x3FF;
  uint8_t* D = dmem(m) + 16 * a;
  for (int k = 0; k < 4; k++) if (e->ldest & (8u >> k)) memcpy(D + 4 * k, &v->r.vf[e->is].u32[k], 4);
  *wr_vf = 0; return 0;
}
/* DIV / SQRT / RSQRT -> Q: the body of lower() case 0x38..0x3A with the op fixed */
static FINL int fl_fdiv(Vu1* v, const FPair* e, int* wr_vf, const uint32_t op2) {
  NimbusPs2VuRegs* r = &v->r;
  need_vf(v, e->is); need_vf(v, e->it);
  if (v->q_valid) { if (v->cycle < v->q_ready) v->cycle = v->q_ready; q_sync(v); }
  uint32_t num = r->vf[e->is].u32[e->fsf], den = r->vf[e->it].u32[e->ftf], q;
  uint32_t st = v->status_now & ~0x30u;
  if (op2 == 0x39) { if ((den & 0x80000000u) && (den & 0x7F800000u)) st |= 0x410u; q = ps2f_sqrt(den); }
  else if (!(den & 0x7F800000u)) { st |= (num & 0x7F800000u) ? 0x820u : 0x410u; q = ((op2 == 0x3A ? num : (num ^ den)) & 0x80000000u) | PS2F_MAX; }
  else { if (op2 == 0x3A && (den & 0x80000000u)) st |= 0x410u; q = op2 == 0x3A ? ps2f_rsqrt(num, den) : ps2f_div(num, den); }
  v->status_now = st;
  v->q_pending = q; v->q_valid = 1; v->q_ready = v->cycle + (op2 == 0x3A ? 13 : 7);
  flags_push_at(v, v->q_ready);
  *wr_vf = 0; return 0;
}
static FINL int fl_div(FL_ARGS) { FL_UNUSED; (void)wr_val; return fl_fdiv(v, e, wr_vf, 0x38); }
static FINL int fl_sqrt(FL_ARGS) { FL_UNUSED; (void)wr_val; return fl_fdiv(v, e, wr_vf, 0x39); }
static FINL int fl_rsqrt(FL_ARGS) { FL_UNUSED; (void)wr_val; return fl_fdiv(v, e, wr_vf, 0x3A); }
static FINL int fl_waitp(FL_ARGS) { FL_UNUSED; (void)e; (void)wr_val; if (v->p_valid) { if (v->cycle < v->p_ready) v->cycle = v->p_ready; p_sync(v); } *wr_vf = 0; return 0; }
static FINL int fl_mfp(FL_ARGS) {
  FL_UNUSED;
  p_sync(v);
  v4w d = { v->p, v->p, v->p, v->p };
  blend16(wr_val, &v->r.vf[e->it], d, e->ldest);
  *wr_vf = e->it; return 0;
}

static Vu1LoFn fdecode_lower(uint32_t w) {
  uint32_t op = w >> 25;
  switch (op) {
    case 0x00: return fl_lq;
    case 0x01: return fl_sq;
    case 0x04: return fl_ilw;
    case 0x05: return fl_isw;
    case 0x08: return fl_iaddiu;
    case 0x09: return fl_isubiu;
    case 0x12: return fl_fcand;
    case 0x20: return fl_b;
    case 0x21: return fl_bal;
    case 0x24: return fl_jr;
    case 0x25: return fl_jalr;
    case 0x28: return fl_ibeq;
    case 0x29: return fl_ibne;
    case 0x2C: return fl_ibltz;
    case 0x2D: return fl_ibgtz;
    case 0x2E: return fl_iblez;
    case 0x2F: return fl_ibgez;
    case 0x40: break;
    default: return fl_generic;   /* other flag ops, invalid encodings: interpreter body (traps exactly the same way) */
  }
  uint32_t f = w & 0x3F;
  if (f == 0x30) return fl_iadd;
  if (f == 0x31) return fl_isub;
  if (f == 0x32) return fl_iaddi;
  if (f == 0x34) return fl_iand;
  if (f == 0x35) return fl_ior;
  if (f < 0x3C) return fl_generic;
  uint32_t op2 = ((w >> 4) & 0x7C) | (w & 3);
  int it = (w >> 16) & 31, is = (w >> 11) & 31;
  switch (op2) {
    case 0x30: return (it == 0 && is == 0) ? fl_nop : fl_move;   /* it == 0: result dropped; is == 0: need_vf(0) is a no-op */
    case 0x31: return fl_mr32;
    case 0x34: return fl_lqi;
    case 0x35: return fl_sqi;
    case 0x3B: return fl_waitq;
    case 0x3C: return fl_mtir;
    case 0x3D: return fl_mfir;
    case 0x68: return fl_xtop;
    case 0x69: return fl_xitop;
    case 0x6C: return fl_xgkick;
    case 0x36: return fl_lqd;
    case 0x37: return fl_sqd;
    case 0x38: return fl_div;
    case 0x39: return fl_sqrt;
    case 0x3A: return fl_rsqrt;
    case 0x64: return fl_mfp;
    case 0x7B: return fl_waitp;
    default: return fl_generic;   /* ILWR/ISWR, R*, EFU, invalid */
  }
}

#define FMAC_NAMES(X, OPN) X(OPN##_bc) X(OPN##_q) X(OPN##_i) X(OPN##_v) X(OPN##a_bc) X(OPN##a_q) X(OPN##a_i) X(OPN##a_v)
#define FU_LIST(X) X(generic) X(nop0) X(nop) FMAC_NAMES(X, add) FMAC_NAMES(X, sub) FMAC_NAMES(X, mul) FMAC_NAMES(X, madd) FMAC_NAMES(X, msub) \
  X(max_bc) X(max_i) X(max_v) X(min_bc) X(min_i) X(min_v) X(opmsub) X(opmula) X(clipw) X(abs) \
  X(itof0) X(itof4) X(itof12) X(itof15) X(ftoi0) X(ftoi4) X(ftoi12) X(ftoi15)
#define FL_LIST(X) X(generic) X(loi) X(nop) X(lq) X(sq) X(ilw) X(isw) X(iaddiu) X(isubiu) X(fcand) X(b) X(bal) X(jr) X(jalr) \
  X(ibeq) X(ibne) X(ibltz) X(ibgtz) X(iblez) X(ibgez) X(iadd) X(isub) X(iaddi) X(iand) X(ior) X(move) X(mr32) X(lqi) X(sqi) \
  X(waitq) X(mtir) X(mfir) X(xgkick) X(xtop) X(xitop) X(lqd) X(sqd) X(div) X(sqrt) X(rsqrt) X(waitp) X(mfp)
#define X_ENUM_U(n) FU_##n,
#define X_ENUM_L(n) FL_##n,
#define X_PTR_U(n) fu_##n,
#define X_PTR_L(n) fl_##n,
enum { FU_LIST(X_ENUM_U) FU_COUNT };
enum { FL_LIST(X_ENUM_L) FL_COUNT };
static const Vu1UpFn k_fu_ptr[FU_COUNT] = { FU_LIST(X_PTR_U) };
static const Vu1LoFn k_fl_ptr[FL_COUNT] = { FL_LIST(X_PTR_L) };
static uint8_t fu_index(Vu1UpFn f) { for (int k = 0; k < FU_COUNT; k++) if (k_fu_ptr[k] == f) return (uint8_t)k; abort(); }
static uint8_t fl_index(Vu1LoFn f) { for (int k = 0; k < FL_COUNT; k++) if (k_fl_ptr[k] == f) return (uint8_t)k; abort(); }

static void fdecode(FPair* e, uint32_t pc, uint64_t raw) {
  uint32_t lo = (uint32_t)raw, hi = (uint32_t)(raw >> 32), uw = hi & 0x07FFFFFFu;
  memset(e, 0, sizeof *e);
  e->raw = raw;
  e->dest = (uw >> 21) & 0xF; e->bc = uw & 3; e->ft = (uw >> 16) & 31; e->fs = (uw >> 11) & 31; e->fd = (uw >> 6) & 31;
  Vu1UpFn up = fdecode_upper(uw);
  if (up == fu_nop && e->fs == 0 && e->ft == 0) up = fu_nop0;
  e->uop = fu_index(up);
  e->ebit = (hi & 0x40000000u) != 0;
  if (hi & 0x80000000u) e->lop = FL_loi;
  else {
    uint32_t op = lo >> 25;
    e->ldest = (lo >> 21) & 0xF; e->it = (lo >> 16) & 31; e->is = (lo >> 11) & 31; e->id = (lo >> 6) & 31;
    e->fsf = (lo >> 21) & 3; e->ftf = (lo >> 23) & 3;
    int32_t imm11 = (int32_t)(lo & 0x7FF); if (imm11 & 0x400) imm11 -= 0x800;
    e->tgt = (uint16_t)((pc + 1 + (uint32_t)imm11) & 0x7FF);
    if (op == 0x08 || op == 0x09) e->imm = (int32_t)(((lo >> 10) & 0x7800u) | (lo & 0x7FFu));
    else if (op == 0x12) e->imm = (int32_t)(lo & 0xFFFFFF);
    else if (op == 0x40 && (lo & 0x3F) == 0x32) { int32_t s5 = e->id & 16 ? e->id - 32 : e->id; e->imm = s5; }
    else e->imm = imm11;
    e->lop = fl_index(fdecode_lower(lo));
  }
  e->valid = 1;
  g_fc_decodes++;
}

#pragma GCC diagnostic pop

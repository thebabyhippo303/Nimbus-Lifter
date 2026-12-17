// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// VFPU helper ABI v1 (ADR-1, 2026-11-05; was DRAFT v0, lifter lane) used by generated code. The lifter emits one call per VFPU instruction:
//
//   nimbus_vfpu_<op>(c, word)                         dynamic form: prefixes come from c->vfpu_ctrl[PFXS/PFXT/PFXD]
//   nimbus_vfpu_<op>_pfx(c, word, pfxs, pfxt, pfxd)   folded form: the vpfxs/vpfxt/vpfxd words that directly precede
//                                                     the op in the same block are passed as constants (raw
//                                                     instruction words) and are NOT executed separately; an
//                                                     operand passed as NIMBUS_VFPU_PFX_NONE was not folded and
//                                                     the helper must take that prefix from c->vfpu_ctrl instead
//   int nimbus_vfpu_bcond(c, word)                    bvf/bvt/bvfl/bvtl condition (VFPU CC bit test), 1 = taken
//
// <op> is the decoder mnemonic with '.' replaced by '_' (vadd.q -> nimbus_vfpu_vadd_q). Prefix ops themselves
// (vpfxs/vpfxt/vpfxd) in dynamic form store the word's 24-bit payload into vfpu_ctrl. Every consuming op resets the
// prefix state it consumed (dynamic form) -- so after a folded op the ctrl prefix registers are left at identity,
// exactly as if the prefixes had executed and been consumed.
// Memory forms (lv.s/lv.q/lvl.q/lvr.q/sv.s/sv.q/svl.q/svr.q) compute the address from c->r[] and access guest memory
// through c->mem + (addr & NIMBUS_PSP_ADDR_MASK) (nimbus_psp_ctx.h). mfv/mtv/mfvc/mtvc/vmfvc/vmtvc move between c->r[] and c->v[]/ctrl.
// Implementations: runtime/nimbus-cpu-psp (VFPU lane); no libm (ADR-2). The prototypes actually needed by a build
// are emitted into the generated preamble with NIMBUS_VFPU_DECL / NIMBUS_VFPU_DECL_PFX.
#pragma once
#include <stdint.h>
#include "nimbus_psp_ctx.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { NIMBUS_VFPU_ABI = 1 };
/* Prefix / CC state lives in NimbusPspCtx.vfpu_ctrl indexed by enum NimbusPspVfpuCtrl (NPV_PFXS ..., nimbus_psp_ctx.h). */
enum {                                   /* aliases of NPV_* (index into NimbusPspCtx.vfpu_ctrl = VFPU cr 128..143) */
  NIMBUS_VFPU_PFXS = NPV_PFXS, NIMBUS_VFPU_PFXT = NPV_PFXT, NIMBUS_VFPU_PFXD = NPV_PFXD, NIMBUS_VFPU_CC = NPV_CC,
  NIMBUS_VFPU_INF4 = NPV_INF4, NIMBUS_VFPU_REV = NPV_REV, NIMBUS_VFPU_RCX0 = NPV_RCX0 /* .. RCX7 = NPV_RCX7 */
};
#define NIMBUS_VFPU_PFX_NONE 0xFFFFFFFFu  /* folded form: this prefix was not folded -> use c->vfpu_ctrl */
#define NIMBUS_VFPU_DECL(name) void nimbus_vfpu_##name(NimbusPspCtx* c, uint32_t word)
#define NIMBUS_VFPU_DECL_PFX(name) \
  void nimbus_vfpu_##name##_pfx(NimbusPspCtx* c, uint32_t word, uint32_t pfxs, uint32_t pfxt, uint32_t pfxd)
int nimbus_vfpu_bcond(NimbusPspCtx* c, uint32_t word);
#ifdef __cplusplus
}
#endif

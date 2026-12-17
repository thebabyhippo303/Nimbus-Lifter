// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// COP2 = VU0 in macro mode (R5900 executes VU0 upper/lower ops directly), Nimbus 1.8 lane CORE.
// Float math: nimbus_ps2_math.h (PS2 range, chop rounding, Fmax saturation). MAC/STATUS flags are maintained for
// every FMAC op (add/sub/mul/madd/msub/opmula/opmsub and their ACC/bc/q/i forms); Q/I/R/CLIP registers modelled.
// VU0 micro mode (vcallms/vcallmsr) and anything unlisted traps loudly. Encodings: R5900/VU user manuals; cross-checked
// against repos/Play/Source/ee/MA_VU*.cpp and VUShared.cpp (BSD-2).
#include <string.h>
#include "nimbus_ps2_lift.h"
#include "nimbus_ps2_math.h"

#include "nimbus_ps2_vu0_impl.h"
typedef NimVu0 VU;
#define VF(n) NIMVU0_VF(n)
#define vtrap nimvu0_trap
#define set_flags nimvu0_set_flags
void nimbus_ps2_vu0(NimbusPs2Ctx* c, uint32_t w, uint32_t pc) { nimbus_ps2_vu0_body(c, w, pc); }

/* cfc2/ctc2: integer and control registers of VU0 (vi0..vi15, 16 STATUS, 17 MAC, 18 CLIP, 20 R, 21 I, 22 Q,
 * 27 CMSAR0, 28 FBRST, 29 VPU-STAT, 31 CMSAR1). */
uint32_t nimbus_ps2_cfc2(NimbusPs2Ctx* c, uint32_t reg, uint32_t pc) {
  VU* vu = &c->vu0;
  if (reg < 16) return reg ? vu->vi[reg] : 0;
  switch (reg) {
    case 16: return vu->status;
    case 17: return vu->mac;
    case 18: return vu->clip;
    case 20: return vu->r;
    case 21: return vu->i;
    case 22: return vu->q;
    case 27: return vu->cmsar0;
    case 28: return 0;               /* FBRST reads 0 */
    case 29: return 0;               /* VPU-STAT: VU0 and VU1 idle (VU1 runs synchronously at kick) */
    default: nimbus_ps2_trap(c, NIMBUS_PS2_TRAP_VU, pc, 0xC2000000u | reg); return 0;
  }
}

void nimbus_ps2_vu1_start(NimbusPs2Ctx* c, uint32_t addr); /* nimbus-ps2-hle: runs a VU1 microprogram (CMSAR1 write) */

void nimbus_ps2_ctc2(NimbusPs2Ctx* c, uint32_t reg, uint32_t v, uint32_t pc) {
  VU* vu = &c->vu0;
  if (reg < 16) { if (reg) vu->vi[reg] = (uint16_t)v; return; }
  switch (reg) {
    case 16: vu->status = (vu->status & 0x3Fu) | (v & 0xFC0u); return; /* only the sticky bits are writable */
    case 18: vu->clip = v & 0xFFFFFFu; return;
    case 20: vu->r = 0x3F800000u | (v & 0x7FFFFFu); return;
    case 21: vu->i = v; return;
    case 22: vu->q = v; return;
    case 27: vu->cmsar0 = v & 0xFFFFu; return;
    case 28: return;                /* FBRST: VU resets are no-ops for synchronously run units */
    case 31: nimbus_ps2_vu1_start(c, v & 0xFFFFu); return;
    default: nimbus_ps2_trap(c, NIMBUS_PS2_TRAP_VU, pc, 0xC2800000u | reg); return;
  }
}

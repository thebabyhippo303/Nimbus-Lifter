// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// R5900 MMI space (primary opcode 0x1C): the 128-bit multimedia instructions, pipeline-1 multiply/divide, madd family,
// plzcw, pmfhl/pmthl. Nimbus 1.8 lane CORE. Every encoding not implemented here traps loudly (NIMBUS_PS2_TRAP_UNSUPPORTED).
// Semantics written from the R5900 core manual descriptions; cross-checked against repos/Play/Source/ee/MA_EE.cpp (BSD-2).
#include <string.h>
#include "nimbus_ps2_lift.h"

#include "nimbus_ps2_mmi_impl.h"
void nimbus_ps2_mmi(NimbusPs2Ctx* c, uint32_t w, uint32_t pc) { nimbus_ps2_mmi_body(c, w, pc); }

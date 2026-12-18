/* Copyright (c) 2026 The Nimbus Project. All rights reserved.
 * INACTIVE independent scalar hand candidate. Semantic source: OWN raw007/IR
 * for [0x802E5CE8,0x802E5D38), frozen Nimbus CPU R2. No legacy body reused.
 * Serialized CPU/GP producer contract, matching the runtime's plain GP globals.
 */
#include "nimbus_hand.h"

#if defined(NIMBUS_HAND_GX_POSMTX_AUDIT)
extern void nimbus_hand_gx_posmtx_audit(NimbusCPU *, int);
#define NIMBUS_HAND_GX_POSMTX_OBSERVE(cpu, ok) nimbus_hand_gx_posmtx_audit((cpu), (ok))
#else
#define NIMBUS_HAND_GX_POSMTX_OBSERVE(cpu, ok) ((void)0)
#endif

typedef struct {
    u8 packet[53];
    f64 lane[12];
    u32 header;
    unsigned queue_start;
} NimbusHand802E5CE8Stage;

static bool nimbus_hand_802E5CE8_prepare(NimbusCPU *cpu, NimbusHand802E5CE8Stage *out) {
    if (NIMBUS_HAND_FORCE_FALLBACK) return false;
    const u32 required_hid2 = NIMBUS_PPC_HID2_PSE | NIMBUS_PPC_HID2_LSQE;
    if (!cpu->ram || cpu->exception || !nimbus_hand_fp(cpu) ||
            (cpu->hid2 & required_hid2) != required_hid2 || cpu->gqr[0] != 0u ||
            !nimbus_hand_ram(cpu, cpu->gpr[3], 48u, 4u)) return false;
    const u32 offset = nimbus_ppc_ram_offset(cpu->gpr[3]);
    if (offset > NIMBUS_FIXED_RAM_SIZE-48u || !sagas_gp_direct ||
            sagas_gp_n > NIMBUS_GP_CAP-53u) return false;
    /* This is guaranteed plain main RAM. No speculative runtime/MMIO/host
     * callback is allowed while deciding whether the hand path can run. */
    memcpy(out->packet+5, NIMBUS_FIXED_RAM+offset, 48u);
    for (unsigned i = 0; i < 12u; ++i) {
        const u8 *word = out->packet+5u+4u*i;
        const u32 bits = ((u32)word[0] << 24) | ((u32)word[1] << 16) |
                         ((u32)word[2] << 8) | (u32)word[3];
        const u32 exponent = bits & 0x7F800000u;
        if (exponent == 0x7F800000u ||
                (exponent == 0u && (bits & 0x007FFFFFu))) return false;
        /* Normal f32 or signed zero widens/narrows exactly in every mode. */
        out->lane[i] = nimbus_psq_f32(bits);
    }
    out->header = (cpu->gpr[4] << 2) | 0x000B0000u;
    out->packet[0] = 0x10u;
    out->packet[1] = (u8)(out->header >> 24);
    out->packet[2] = (u8)(out->header >> 16);
    out->packet[3] = (u8)(out->header >> 8);
    out->packet[4] = (u8)out->header;
    out->queue_start = sagas_gp_n;
    return true;
}

void func_802E5CE8(NimbusCPU *cpu) {
    NimbusHand802E5CE8Stage staged;
    if (!nimbus_hand_802E5CE8_prepare(cpu, &staged)) {
        NIMBUS_HAND_GX_POSMTX_OBSERVE(cpu, 0);
        func_802E5CE8_base(cpu);
        return;
    }
    NIMBUS_HAND_GX_POSMTX_OBSERVE(cpu, 1);
    /* No fallible operation remains. Under the exact frozen GP_TRY predicate,
     * the base would append all 53 bytes and invoke no external callback. */
    memcpy(sagas_gp_buf+staged.queue_start, staged.packet, sizeof staged.packet);
    sagas_gp_n = staged.queue_start+53u;
    cpu->gpr[0] = staged.header;
    cpu->gpr[4] = 0xCC008000u;
    cpu->gpr[5] = 0xCC010000u;
    for (unsigned i = 0; i < 6u; ++i) {
        cpu->fpr[5u-i] = staged.lane[2u*i];
        cpu->ps1[5u-i] = staged.lane[2u*i+1u];
    }
    cpu->downcount -= 20;
    cpu->pc = cpu->lr & 0xFFFFFFFCu;
}
#undef NIMBUS_HAND_GX_POSMTX_OBSERVE

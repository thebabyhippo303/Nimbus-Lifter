#include "nimbus_hand.h"
/* Copyright (c) 2026 The Nimbus Project. All rights reserved.
 * Source fragment embedded by the own-IR hand generator, not an extra unit include.
 * Guest stores remain pending until every speculative path guard has succeeded.
 * Main-RAM accesses retain the published runtime's accessor/fault contract.
 */
#ifndef NIMBUS_HAND_TX_V1
#define NIMBUS_HAND_TX_V1
#define NIMBUS_HAND_TX_STORES 256u
#ifndef NIMBUS_HAND_TX_AUDIT
#define NIMBUS_HAND_TX_AUDIT(cpu, accepted) ((void)0)
#endif
typedef struct {
    NimbusCPU cpu; /* First member: a CPU pointer can recover its enclosing frame. */
    unsigned count;
    bool failed;
    fenv_t environment;
    struct { u32 address, size; u64 value; } stores[NIMBUS_HAND_TX_STORES];
} NimbusHandTx;

static inline bool nimbus_hand_tx_begin(NimbusHandTx *tx, const NimbusCPU *cpu) {
    if (NIMBUS_HAND_FORCE_FALLBACK || !cpu->ram || cpu->exception ||
            !(cpu->msr & NIMBUS_MSR_FP) || nimbus_ppc_mem_write_journal || cpu->ram_write_counter)
        return false;
    if (fegetenv(&tx->environment)) return false;
    memcpy(&tx->cpu, cpu, sizeof(tx->cpu));
    tx->count = 0; tx->failed = false;
    return true;
}

static inline bool nimbus_hand_tx_span(const NimbusHandTx *tx, u32 address, u32 size) {
    const u32 offset = nimbus_ppc_ram_offset(address);
    return (size == 1u || size == 2u || size == 4u || size == 8u) &&
           !(address & (size - 1u)) && size <= tx->cpu.ram_size &&
           offset <= tx->cpu.ram_size - size && offset <= NIMBUS_FIXED_RAM_SIZE - size;
}

static inline bool nimbus_hand_tx_read(NimbusHandTx *tx, u32 address, u32 size, u64 *result) {
    if (!nimbus_hand_tx_span(tx, address, size)) { tx->failed = true; return false; }
    u64 raw;
    switch (size) {
    case 1: raw = nimbus_mem_read8(&tx->cpu, address); break;
    case 2: raw = nimbus_mem_read16(&tx->cpu, address); break;
    case 4: raw = nimbus_mem_read32(&tx->cpu, address); break;
    default: raw = nimbus_mem_read64(&tx->cpu, address); break;
    }
    const u32 offset = nimbus_ppc_ram_offset(address);
    u64 value = 0;
    for (u32 lane = 0; lane < size; ++lane) {
        u32 byte = (u32)(raw >> (8u * (size - 1u - lane))) & 255u;
        const u32 at = offset + lane;
        for (unsigned index = tx->count; index; --index) {
            const u32 start = nimbus_ppc_ram_offset(tx->stores[index - 1u].address);
            const u32 width = tx->stores[index - 1u].size;
            if (at >= start && at - start < width) {
                byte = (u32)(tx->stores[index - 1u].value >> (8u * (width - 1u - (at - start)))) & 255u;
                break;
            }
        }
        value = (value << 8) | byte;
    }
    *result = value;
    return true;
}

static inline bool nimbus_hand_tx_write(NimbusHandTx *tx, u32 address, u32 size, u64 value) {
    if (!nimbus_hand_tx_span(tx, address, size) || tx->count == NIMBUS_HAND_TX_STORES) {
        tx->failed = true; return false;
    }
    tx->stores[tx->count].address = address;
    tx->stores[tx->count].size = size;
    tx->stores[tx->count].value = value;
    ++tx->count;
    return true;
}

static inline void nimbus_hand_tx_commit(NimbusCPU *cpu, NimbusHandTx *tx) {
    for (unsigned index = 0; index < tx->count; ++index) {
        const u32 address = tx->stores[index].address;
        const u64 value = tx->stores[index].value;
        switch (tx->stores[index].size) {
        case 1: nimbus_mem_write8(&tx->cpu, address, (u8)value); break;
        case 2: nimbus_mem_write16(&tx->cpu, address, (u16)value); break;
        case 4: nimbus_mem_write32(&tx->cpu, address, (u32)value); break;
        default: nimbus_mem_write64(&tx->cpu, address, value); break;
        }
    }
    memcpy(cpu, &tx->cpu, sizeof(*cpu));
}

static inline void nimbus_hand_tx_abort(NimbusHandTx *tx) {
    /* No guest CPU/RAM/GP writes have happened. Restore floating environment
     * before the base sees the entry state, including a late refusal. */
    (void)fesetenv(&tx->environment);
}
#endif

/* Nimbus 0.1.0; options a94cff53c65d83e5496ada79a8cadc53c9c1cafa139e200d0cc28716214f30c9. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_802C9310(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_6 = cpu->gpr[6];
    u32 n_gpr_7 = cpu->gpr[7];
    u32 n_gpr_8 = cpu->gpr[8];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_10 = cpu->gpr[10];
    u32 n_gpr_11 = cpu->gpr[11];
    u32 n_gpr_31 = cpu->gpr[31];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_1 = cpu->fpr[1];
    f64 n_fpr_2 = cpu->fpr[2];
    f64 n_fpr_3 = cpu->fpr[3];
    f64 n_fpr_4 = cpu->fpr[4];
    f64 n_fpr_5 = cpu->fpr[5];
    f64 n_fpr_6 = cpu->fpr[6];
    f64 n_fpr_7 = cpu->fpr[7];
    f64 n_fpr_8 = cpu->fpr[8];
    f64 n_fpr_9 = cpu->fpr[9];
    f64 n_fpr_10 = cpu->fpr[10];
    f64 n_fpr_11 = cpu->fpr[11];
    f64 n_fpr_12 = cpu->fpr[12];
    f64 n_fpr_13 = cpu->fpr[13];
    f64 n_fpr_26 = cpu->fpr[26];
    f64 n_fpr_27 = cpu->fpr[27];
    f64 n_fpr_28 = cpu->fpr[28];
    f64 n_fpr_29 = cpu->fpr[29];
    f64 n_fpr_30 = cpu->fpr[30];
    f64 n_fpr_31 = cpu->fpr[31];
    f64 n_ps1_0 = cpu->ps1[0];
    f64 n_ps1_1 = cpu->ps1[1];
    f64 n_ps1_2 = cpu->ps1[2];
    f64 n_ps1_3 = cpu->ps1[3];
    f64 n_ps1_4 = cpu->ps1[4];
    f64 n_ps1_5 = cpu->ps1[5];
    f64 n_ps1_6 = cpu->ps1[6];
    f64 n_ps1_7 = cpu->ps1[7];
    f64 n_ps1_8 = cpu->ps1[8];
    f64 n_ps1_9 = cpu->ps1[9];
    f64 n_ps1_10 = cpu->ps1[10];
    f64 n_ps1_11 = cpu->ps1[11];
    f64 n_ps1_12 = cpu->ps1[12];
    f64 n_ps1_13 = cpu->ps1[13];
    f64 n_ps1_26 = cpu->ps1[26];
    f64 n_ps1_27 = cpu->ps1[27];
    f64 n_ps1_28 = cpu->ps1[28];
    f64 n_ps1_29 = cpu->ps1[29];
    f64 n_ps1_30 = cpu->ps1[30];
    f64 n_ps1_31 = cpu->ps1[31];
    u32 n_cr_0 = ((cpu->cr >> 28) & 15u);
    u32 n_cr_1 = ((cpu->cr >> 24) & 15u);
    u32 n_cr_2 = ((cpu->cr >> 20) & 15u);
    u32 n_cr_3 = ((cpu->cr >> 16) & 15u);
    u32 n_cr_4 = ((cpu->cr >> 12) & 15u);
    u32 n_cr_5 = ((cpu->cr >> 8) & 15u);
    u32 n_cr_6 = ((cpu->cr >> 4) & 15u);
    u32 n_cr_7 = ((cpu->cr >> 0) & 15u);
    u32 n_xer_so = ((cpu->xer >> 31) & 1u);
    u32 n_lr = cpu->lr;
    s64 n_downcount = cpu->downcount;
    switch (cpu->pc) {
        case 0x802C9310u: goto n_802C9310;
        case 0x802C9314u: goto n_802C9314;
        case 0x802C9318u: goto n_802C9318;
        case 0x802C931Cu: goto n_802C931C;
        case 0x802C9320u: goto n_802C9320;
        case 0x802C9324u: goto n_802C9324;
        case 0x802C9328u: goto n_802C9328;
        case 0x802C932Cu: goto n_802C932C;
        case 0x802C9330u: goto n_802C9330;
        case 0x802C9334u: goto n_802C9334;
        case 0x802C9338u: goto n_802C9338;
        case 0x802C933Cu: goto n_802C933C;
        case 0x802C9340u: goto n_802C9340;
        case 0x802C9344u: goto n_802C9344;
        case 0x802C9348u: goto n_802C9348;
        case 0x802C934Cu: goto n_802C934C;
        case 0x802C9350u: goto n_802C9350;
        case 0x802C9354u: goto n_802C9354;
        case 0x802C9358u: goto n_802C9358;
        case 0x802C935Cu: goto n_802C935C;
        case 0x802C9360u: goto n_802C9360;
        case 0x802C9364u: goto n_802C9364;
        case 0x802C9368u: goto n_802C9368;
        case 0x802C936Cu: goto n_802C936C;
        case 0x802C9370u: goto n_802C9370;
        case 0x802C9374u: goto n_802C9374;
        case 0x802C9378u: goto n_802C9378;
        case 0x802C937Cu: goto n_802C937C;
        case 0x802C9380u: goto n_802C9380;
        case 0x802C9384u: goto n_802C9384;
        case 0x802C9388u: goto n_802C9388;
        case 0x802C938Cu: goto n_802C938C;
        case 0x802C9390u: goto n_802C9390;
        case 0x802C9394u: goto n_802C9394;
        case 0x802C9398u: goto n_802C9398;
        case 0x802C939Cu: goto n_802C939C;
        case 0x802C93A0u: goto n_802C93A0;
        case 0x802C93A4u: goto n_802C93A4;
        case 0x802C93A8u: goto n_802C93A8;
        case 0x802C93ACu: goto n_802C93AC;
        case 0x802C93B0u: goto n_802C93B0;
        case 0x802C93B4u: goto n_802C93B4;
        case 0x802C93B8u: goto n_802C93B8;
        case 0x802C93BCu: goto n_802C93BC;
        case 0x802C93C0u: goto n_802C93C0;
        case 0x802C93C4u: goto n_802C93C4;
        case 0x802C93C8u: goto n_802C93C8;
        case 0x802C93CCu: goto n_802C93CC;
        case 0x802C93D0u: goto n_802C93D0;
        case 0x802C93D4u: goto n_802C93D4;
        case 0x802C93D8u: goto n_802C93D8;
        case 0x802C93DCu: goto n_802C93DC;
        case 0x802C93E0u: goto n_802C93E0;
        case 0x802C93E4u: goto n_802C93E4;
        case 0x802C93E8u: goto n_802C93E8;
        case 0x802C93ECu: goto n_802C93EC;
        case 0x802C93F0u: goto n_802C93F0;
        case 0x802C93F4u: goto n_802C93F4;
        case 0x802C93F8u: goto n_802C93F8;
        case 0x802C93FCu: goto n_802C93FC;
        case 0x802C9400u: goto n_802C9400;
        case 0x802C9404u: goto n_802C9404;
        case 0x802C9408u: goto n_802C9408;
        case 0x802C940Cu: goto n_802C940C;
        case 0x802C9410u: goto n_802C9410;
        case 0x802C9414u: goto n_802C9414;
        case 0x802C9418u: goto n_802C9418;
        case 0x802C941Cu: goto n_802C941C;
        case 0x802C9420u: goto n_802C9420;
        case 0x802C9424u: goto n_802C9424;
        case 0x802C9428u: goto n_802C9428;
        case 0x802C942Cu: goto n_802C942C;
        case 0x802C9430u: goto n_802C9430;
        case 0x802C9434u: goto n_802C9434;
        case 0x802C9438u: goto n_802C9438;
        case 0x802C943Cu: goto n_802C943C;
        case 0x802C9440u: goto n_802C9440;
        case 0x802C9444u: goto n_802C9444;
        case 0x802C9448u: goto n_802C9448;
        case 0x802C944Cu: goto n_802C944C;
        case 0x802C9450u: goto n_802C9450;
        case 0x802C9454u: goto n_802C9454;
        case 0x802C9458u: goto n_802C9458;
        case 0x802C945Cu: goto n_802C945C;
        case 0x802C9460u: goto n_802C9460;
        case 0x802C9464u: goto n_802C9464;
        case 0x802C9468u: goto n_802C9468;
        case 0x802C946Cu: goto n_802C946C;
        case 0x802C9470u: goto n_802C9470;
        case 0x802C9474u: goto n_802C9474;
        case 0x802C9478u: goto n_802C9478;
        case 0x802C947Cu: goto n_802C947C;
        case 0x802C9480u: goto n_802C9480;
        case 0x802C9484u: goto n_802C9484;
        case 0x802C9488u: goto n_802C9488;
        case 0x802C948Cu: goto n_802C948C;
        case 0x802C9490u: goto n_802C9490;
        case 0x802C9494u: goto n_802C9494;
        case 0x802C9498u: goto n_802C9498;
        case 0x802C949Cu: goto n_802C949C;
        case 0x802C94A0u: goto n_802C94A0;
        case 0x802C94A4u: goto n_802C94A4;
        case 0x802C94A8u: goto n_802C94A8;
        case 0x802C94ACu: goto n_802C94AC;
        case 0x802C94B0u: goto n_802C94B0;
        case 0x802C94B4u: goto n_802C94B4;
        case 0x802C94B8u: goto n_802C94B8;
        case 0x802C94BCu: goto n_802C94BC;
        case 0x802C94C0u: goto n_802C94C0;
        case 0x802C94C4u: goto n_802C94C4;
        case 0x802C94C8u: goto n_802C94C8;
        case 0x802C94CCu: goto n_802C94CC;
        case 0x802C94D0u: goto n_802C94D0;
        case 0x802C94D4u: goto n_802C94D4;
        case 0x802C94D8u: goto n_802C94D8;
        case 0x802C94DCu: goto n_802C94DC;
        case 0x802C94E0u: goto n_802C94E0;
        case 0x802C94E4u: goto n_802C94E4;
        case 0x802C94E8u: goto n_802C94E8;
        case 0x802C94ECu: goto n_802C94EC;
        case 0x802C94F0u: goto n_802C94F0;
        case 0x802C94F4u: goto n_802C94F4;
        case 0x802C94F8u: goto n_802C94F8;
        case 0x802C94FCu: goto n_802C94FC;
        case 0x802C9500u: goto n_802C9500;
        case 0x802C9504u: goto n_802C9504;
        case 0x802C9508u: goto n_802C9508;
        case 0x802C950Cu: goto n_802C950C;
        case 0x802C9510u: goto n_802C9510;
        case 0x802C9514u: goto n_802C9514;
        case 0x802C9518u: goto n_802C9518;
        case 0x802C951Cu: goto n_802C951C;
        case 0x802C9520u: goto n_802C9520;
        case 0x802C9524u: goto n_802C9524;
        case 0x802C9528u: goto n_802C9528;
        case 0x802C952Cu: goto n_802C952C;
        case 0x802C9530u: goto n_802C9530;
        case 0x802C9534u: goto n_802C9534;
        case 0x802C9538u: goto n_802C9538;
        case 0x802C953Cu: goto n_802C953C;
        case 0x802C9540u: goto n_802C9540;
        case 0x802C9544u: goto n_802C9544;
        case 0x802C9548u: goto n_802C9548;
        case 0x802C954Cu: goto n_802C954C;
        case 0x802C9550u: goto n_802C9550;
        case 0x802C9554u: goto n_802C9554;
        case 0x802C9558u: goto n_802C9558;
        case 0x802C955Cu: goto n_802C955C;
        case 0x802C9560u: goto n_802C9560;
        case 0x802C9564u: goto n_802C9564;
        case 0x802C9568u: goto n_802C9568;
        case 0x802C956Cu: goto n_802C956C;
        case 0x802C9570u: goto n_802C9570;
        case 0x802C9574u: goto n_802C9574;
        case 0x802C9578u: goto n_802C9578;
        case 0x802C957Cu: goto n_802C957C;
        case 0x802C9580u: goto n_802C9580;
        case 0x802C9584u: goto n_802C9584;
        case 0x802C9588u: goto n_802C9588;
        case 0x802C958Cu: goto n_802C958C;
        case 0x802C9590u: goto n_802C9590;
        case 0x802C9594u: goto n_802C9594;
        case 0x802C9598u: goto n_802C9598;
        case 0x802C959Cu: goto n_802C959C;
        case 0x802C95A0u: goto n_802C95A0;
        case 0x802C95A4u: goto n_802C95A4;
        case 0x802C95A8u: goto n_802C95A8;
        case 0x802C95ACu: goto n_802C95AC;
        case 0x802C95B0u: goto n_802C95B0;
        case 0x802C95B4u: goto n_802C95B4;
        case 0x802C95B8u: goto n_802C95B8;
        case 0x802C95BCu: goto n_802C95BC;
        case 0x802C95C0u: goto n_802C95C0;
        case 0x802C95C4u: goto n_802C95C4;
        case 0x802C95C8u: goto n_802C95C8;
        case 0x802C95CCu: goto n_802C95CC;
        case 0x802C95D0u: goto n_802C95D0;
        case 0x802C95D4u: goto n_802C95D4;
        case 0x802C95D8u: goto n_802C95D8;
        case 0x802C95DCu: goto n_802C95DC;
        case 0x802C95E0u: goto n_802C95E0;
        case 0x802C95E4u: goto n_802C95E4;
        case 0x802C95E8u: goto n_802C95E8;
        case 0x802C95ECu: goto n_802C95EC;
        case 0x802C95F0u: goto n_802C95F0;
        case 0x802C95F4u: goto n_802C95F4;
        case 0x802C95F8u: goto n_802C95F8;
        case 0x802C95FCu: goto n_802C95FC;
        case 0x802C9600u: goto n_802C9600;
        case 0x802C9604u: goto n_802C9604;
        case 0x802C9608u: goto n_802C9608;
        case 0x802C960Cu: goto n_802C960C;
        case 0x802C9610u: goto n_802C9610;
        case 0x802C9614u: goto n_802C9614;
        case 0x802C9618u: goto n_802C9618;
        case 0x802C961Cu: goto n_802C961C;
        case 0x802C9620u: goto n_802C9620;
        case 0x802C9624u: goto n_802C9624;
        case 0x802C9628u: goto n_802C9628;
        case 0x802C962Cu: goto n_802C962C;
        case 0x802C9630u: goto n_802C9630;
        case 0x802C9634u: goto n_802C9634;
        case 0x802C9638u: goto n_802C9638;
        case 0x802C963Cu: goto n_802C963C;
        case 0x802C9640u: goto n_802C9640;
        case 0x802C9644u: goto n_802C9644;
        case 0x802C9648u: goto n_802C9648;
        case 0x802C964Cu: goto n_802C964C;
        case 0x802C9650u: goto n_802C9650;
        case 0x802C9654u: goto n_802C9654;
        case 0x802C9658u: goto n_802C9658;
        case 0x802C965Cu: goto n_802C965C;
        case 0x802C9660u: goto n_802C9660;
        case 0x802C9664u: goto n_802C9664;
        case 0x802C9668u: goto n_802C9668;
        case 0x802C966Cu: goto n_802C966C;
        case 0x802C9670u: goto n_802C9670;
        case 0x802C9674u: goto n_802C9674;
        case 0x802C9678u: goto n_802C9678;
        case 0x802C967Cu: goto n_802C967C;
        case 0x802C9680u: goto n_802C9680;
        case 0x802C9684u: goto n_802C9684;
        case 0x802C9688u: goto n_802C9688;
        case 0x802C968Cu: goto n_802C968C;
        case 0x802C9690u: goto n_802C9690;
        case 0x802C9694u: goto n_802C9694;
        case 0x802C9698u: goto n_802C9698;
        case 0x802C969Cu: goto n_802C969C;
        case 0x802C96A0u: goto n_802C96A0;
        case 0x802C96A4u: goto n_802C96A4;
        case 0x802C96A8u: goto n_802C96A8;
        case 0x802C96ACu: goto n_802C96AC;
        case 0x802C96B0u: goto n_802C96B0;
        case 0x802C96B4u: goto n_802C96B4;
        case 0x802C96B8u: goto n_802C96B8;
        case 0x802C96BCu: goto n_802C96BC;
        case 0x802C96C0u: goto n_802C96C0;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_802C9310: {
        /* @nimbus pc=802C9310 word=9421FF40 op=stwu */
        cpu->pc = 0x802C9310u;
        n_downcount -= 14;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFF40u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_802C9314: {
        /* @nimbus pc=802C9314 word=7C0802A6 op=mfspr */
        cpu->pc = 0x802C9314u;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_802C9318: {
        /* @nimbus pc=802C9318 word=DB410090 op=stfd */
        cpu->pc = 0x802C9318u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x90u);
        const f64 v3 = n_fpr_26;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_802C931C: {
        /* @nimbus pc=802C931C word=DB610098 op=stfd */
        cpu->pc = 0x802C931Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x98u);
        const f64 v3 = n_fpr_27;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_802C9320: {
        /* @nimbus pc=802C9320 word=DB8100A0 op=stfd */
        cpu->pc = 0x802C9320u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xA0u);
        const f64 v3 = n_fpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_802C9324: {
        /* @nimbus pc=802C9324 word=DBA100A8 op=stfd */
        cpu->pc = 0x802C9324u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xA8u);
        const f64 v3 = n_fpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_802C9328: {
        /* @nimbus pc=802C9328 word=DBC100B0 op=stfd */
        cpu->pc = 0x802C9328u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xB0u);
        const f64 v3 = n_fpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_802C932C: {
        /* @nimbus pc=802C932C word=DBE100B8 op=stfd */
        cpu->pc = 0x802C932Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xB8u);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_802C9330: {
        /* @nimbus pc=802C9330 word=93E1008C op=stw */
        cpu->pc = 0x802C9330u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8Cu);
        const u32 v2 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C9334: {
        /* @nimbus pc=802C9334 word=900100C4 op=stw */
        cpu->pc = 0x802C9334u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xC4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C9338: {
        /* @nimbus pc=802C9338 word=7C7F1B78 op=or */
        cpu->pc = 0x802C9338u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_31 = v2;
    }
    n_802C933C: {
        /* @nimbus pc=802C933C word=801F0224 op=lwz */
        cpu->pc = 0x802C933Cu;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x224u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_802C9340: {
        /* @nimbus pc=802C9340 word=2C000000 op=cmpi */
        cpu->pc = 0x802C9340u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_802C9344: {
        /* @nimbus pc=802C9344 word=418201B4 op=bc */
        cpu->pc = 0x802C9344u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_802C94F8;
        }
    }
    n_802C9348: {
        /* @nimbus pc=802C9348 word=391F02CC op=addi */
        cpu->pc = 0x802C9348u;
        n_downcount -= 108;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x2CCu);
        n_gpr_8 = v1;
    }
    n_802C934C: {
        /* @nimbus pc=802C934C word=3D208035 op=addis */
        cpu->pc = 0x802C934Cu;
        const u32 v0 = (0x0u + 0x80350000u);
        n_gpr_9 = v0;
    }
    n_802C9350: {
        /* @nimbus pc=802C9350 word=3D608035 op=addis */
        cpu->pc = 0x802C9350u;
        const u32 v0 = (0x0u + 0x80350000u);
        n_gpr_11 = v0;
    }
    n_802C9354: {
        /* @nimbus pc=802C9354 word=C19F02CC op=lfs */
        cpu->pc = 0x802C9354u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x2CCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802C9358: {
        /* @nimbus pc=802C9358 word=C1A80008 op=lfs */
        cpu->pc = 0x802C9358u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802C935C: {
        /* @nimbus pc=802C935C word=39410008 op=addi */
        cpu->pc = 0x802C935Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_10 = v1;
    }
    n_802C9360: {
        /* @nimbus pc=802C9360 word=C0080004 op=lfs */
        cpu->pc = 0x802C9360u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802C9364: {
        /* @nimbus pc=802C9364 word=38810048 op=addi */
        cpu->pc = 0x802C9364u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_802C9368: {
        /* @nimbus pc=802C9368 word=C16932DC op=lfs */
        cpu->pc = 0x802C9368u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x32DCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_802C936C: {
        /* @nimbus pc=802C936C word=C3AB32E0 op=lfs */
        cpu->pc = 0x802C936Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v2 = (v1 + 0x32E0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_29 = v4;
        n_ps1_29 = v4;
        cpu->ps1[29] = n_ps1_29;
    }
    n_802C9370: {
        /* @nimbus pc=802C9370 word=817F0084 op=lwz */
        cpu->pc = 0x802C9370u;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 + 0x84u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_802C9374: {
        /* @nimbus pc=802C9374 word=D001001C op=stfs */
        cpu->pc = 0x802C9374u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9378: {
        /* @nimbus pc=802C9378 word=D1A10030 op=stfs */
        cpu->pc = 0x802C9378u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C937C: {
        /* @nimbus pc=802C937C word=392B0010 op=addi */
        cpu->pc = 0x802C937Cu;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x10u);
        n_gpr_9 = v1;
    }
    n_802C9380: {
        /* @nimbus pc=802C9380 word=D1810008 op=stfs */
        cpu->pc = 0x802C9380u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9384: {
        /* @nimbus pc=802C9384 word=7D234B78 op=or */
        cpu->pc = 0x802C9384u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_802C9388: {
        /* @nimbus pc=802C9388 word=D161000C op=stfs */
        cpu->pc = 0x802C9388u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C938C: {
        /* @nimbus pc=802C938C word=D1610010 op=stfs */
        cpu->pc = 0x802C938Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9390: {
        /* @nimbus pc=802C9390 word=D1610014 op=stfs */
        cpu->pc = 0x802C9390u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x14u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9394: {
        /* @nimbus pc=802C9394 word=D1610018 op=stfs */
        cpu->pc = 0x802C9394u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9398: {
        /* @nimbus pc=802C9398 word=D1610020 op=stfs */
        cpu->pc = 0x802C9398u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C939C: {
        /* @nimbus pc=802C939C word=D1610024 op=stfs */
        cpu->pc = 0x802C939Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x24u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C93A0: {
        /* @nimbus pc=802C93A0 word=D1610028 op=stfs */
        cpu->pc = 0x802C93A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x28u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C93A4: {
        /* @nimbus pc=802C93A4 word=D161002C op=stfs */
        cpu->pc = 0x802C93A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x2Cu);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C93A8: {
        /* @nimbus pc=802C93A8 word=D1610034 op=stfs */
        cpu->pc = 0x802C93A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x34u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C93AC: {
        /* @nimbus pc=802C93AC word=D1610038 op=stfs */
        cpu->pc = 0x802C93ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C93B0: {
        /* @nimbus pc=802C93B0 word=D161003C op=stfs */
        cpu->pc = 0x802C93B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C93B4: {
        /* @nimbus pc=802C93B4 word=D1610040 op=stfs */
        cpu->pc = 0x802C93B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x40u);
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C93B8: {
        /* @nimbus pc=802C93B8 word=D3A10044 op=stfs */
        cpu->pc = 0x802C93B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x44u);
        const f64 v3 = n_fpr_29;
        cpu->fpr[29] = n_fpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C93BC: {
        /* @nimbus pc=802C93BC word=C0490010 op=lfs */
        cpu->pc = 0x802C93BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_2 = v4;
        cpu->fpr[2] = n_fpr_2;
        n_ps1_2 = v4;
        cpu->ps1[2] = n_ps1_2;
    }
    n_802C93C0: {
        /* @nimbus pc=802C93C0 word=C38A0004 op=lfs */
        cpu->pc = 0x802C93C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_28 = v4;
        cpu->fpr[28] = n_fpr_28;
        n_ps1_28 = v4;
        cpu->ps1[28] = n_ps1_28;
    }
    n_802C93C4: {
        /* @nimbus pc=802C93C4 word=C0690014 op=lfs */
        cpu->pc = 0x802C93C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_3 = v4;
        cpu->fpr[3] = n_fpr_3;
        n_ps1_3 = v4;
        cpu->ps1[3] = n_ps1_3;
    }
    n_802C93C8: {
        /* @nimbus pc=802C93C8 word=C02B0010 op=lfs */
        cpu->pc = 0x802C93C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_802C93CC: {
        /* @nimbus pc=802C93CC word=EDBC00B2 op=fmuls */
        cpu->pc = 0x802C93CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0x1Cu, 0x2u);
    }
    n_802C93D0: {
        /* @nimbus pc=802C93D0 word=C0A90018 op=lfs */
        cpu->pc = 0x802C93D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        cpu->fpr[5] = n_fpr_5;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_802C93D4: {
        /* @nimbus pc=802C93D4 word=EC1C00F2 op=fmuls */
        cpu->pc = 0x802C93D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x1Cu, 0x3u);
        n_fpr_1 = cpu->fpr[1];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_802C93D8: {
        /* @nimbus pc=802C93D8 word=C0890004 op=lfs */
        cpu->pc = 0x802C93D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_4 = v4;
        cpu->fpr[4] = n_fpr_4;
        n_ps1_4 = v4;
        cpu->ps1[4] = n_ps1_4;
    }
    n_802C93DC: {
        /* @nimbus pc=802C93DC word=EDAC687A op=fmadds */
        cpu->pc = 0x802C93DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_1;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_802C93E0: {
        /* @nimbus pc=802C93E0 word=C0C90008 op=lfs */
        cpu->pc = 0x802C93E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        cpu->fpr[6] = n_fpr_6;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_802C93E4: {
        /* @nimbus pc=802C93E4 word=ECFC0172 op=fmuls */
        cpu->pc = 0x802C93E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x7u, 0x1Cu, 0x5u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_4 = cpu->fpr[4];
        n_fpr_12 = cpu->fpr[12];
    }
    n_802C93E8: {
        /* @nimbus pc=802C93E8 word=C1090020 op=lfs */
        cpu->pc = 0x802C93E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_802C93EC: {
        /* @nimbus pc=802C93EC word=EC0C013A op=fmadds */
        cpu->pc = 0x802C93ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_4;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_12 = cpu->fpr[12];
        if (v5) {
            n_fpr_0 = v4;
            cpu->fpr[0] = n_fpr_0;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_802C93F0: {
        /* @nimbus pc=802C93F0 word=C36A0008 op=lfs */
        cpu->pc = 0x802C93F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_27 = v4;
        cpu->fpr[27] = n_fpr_27;
        n_ps1_27 = v4;
        cpu->ps1[27] = n_ps1_27;
    }
    n_802C93F4: {
        /* @nimbus pc=802C93F4 word=ED8C39BA op=fmadds */
        cpu->pc = 0x802C93F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_6;
        const f64 v3 = n_fpr_7;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_27 = cpu->fpr[27];
        if (v5) {
            n_fpr_12 = v4;
            cpu->fpr[12] = n_fpr_12;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_802C93F8: {
        /* @nimbus pc=802C93F8 word=C1290024 op=lfs */
        cpu->pc = 0x802C93F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_802C93FC: {
        /* @nimbus pc=802C93FC word=C1490028 op=lfs */
        cpu->pc = 0x802C93FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_802C9400: {
        /* @nimbus pc=802C9400 word=EDBB6A3A op=fmadds */
        cpu->pc = 0x802C9400u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_8;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_27 = cpu->fpr[27];
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_802C9404: {
        /* @nimbus pc=802C9404 word=C3C90030 op=lfs */
        cpu->pc = 0x802C9404u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_30 = v4;
        cpu->fpr[30] = n_fpr_30;
        n_ps1_30 = v4;
        cpu->ps1[30] = n_ps1_30;
    }
    n_802C9408: {
        /* @nimbus pc=802C9408 word=EC1B027A op=fmadds */
        cpu->pc = 0x802C9408u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_9;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_27 = cpu->fpr[27];
        if (v5) {
            n_fpr_0 = v4;
            cpu->fpr[0] = n_fpr_0;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_802C940C: {
        /* @nimbus pc=802C940C word=C0E90034 op=lfs */
        cpu->pc = 0x802C940Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_802C9410: {
        /* @nimbus pc=802C9410 word=ED9B62BA op=fmadds */
        cpu->pc = 0x802C9410u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_10;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_802C9414: {
        /* @nimbus pc=802C9414 word=C3E90038 op=lfs */
        cpu->pc = 0x802C9414u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_31 = v4;
        cpu->fpr[31] = n_fpr_31;
        n_ps1_31 = v4;
        cpu->ps1[31] = n_ps1_31;
    }
    n_802C9418: {
        /* @nimbus pc=802C9418 word=D1A10048 op=stfs */
        cpu->pc = 0x802C9418u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x48u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C941C: {
        /* @nimbus pc=802C941C word=D001004C op=stfs */
        cpu->pc = 0x802C941Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x4Cu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9420: {
        /* @nimbus pc=802C9420 word=D1810050 op=stfs */
        cpu->pc = 0x802C9420u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x50u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9424: {
        /* @nimbus pc=802C9424 word=D1610054 op=stfs */
        cpu->pc = 0x802C9424u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x54u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9428: {
        /* @nimbus pc=802C9428 word=C38A0014 op=lfs */
        cpu->pc = 0x802C9428u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_28 = v4;
        cpu->fpr[28] = n_fpr_28;
        n_ps1_28 = v4;
        cpu->ps1[28] = n_ps1_28;
    }
    n_802C942C: {
        /* @nimbus pc=802C942C word=C34A0010 op=lfs */
        cpu->pc = 0x802C942Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_26 = v4;
        cpu->fpr[26] = n_fpr_26;
        n_ps1_26 = v4;
        cpu->ps1[26] = n_ps1_26;
    }
    n_802C9430: {
        /* @nimbus pc=802C9430 word=C36A0018 op=lfs */
        cpu->pc = 0x802C9430u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_27 = v4;
        cpu->fpr[27] = n_fpr_27;
        n_ps1_27 = v4;
        cpu->ps1[27] = n_ps1_27;
    }
    n_802C9434: {
        /* @nimbus pc=802C9434 word=EDBC0172 op=fmuls */
        cpu->pc = 0x802C9434u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0x1Cu, 0x5u);
    }
    n_802C9438: {
        /* @nimbus pc=802C9438 word=ED9C00B2 op=fmuls */
        cpu->pc = 0x802C9438u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0x1Cu, 0x2u);
        n_fpr_11 = cpu->fpr[11];
    }
    n_802C943C: {
        /* @nimbus pc=802C943C word=D1610064 op=stfs */
        cpu->pc = 0x802C943Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x64u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9440: {
        /* @nimbus pc=802C9440 word=EC1C00F2 op=fmuls */
        cpu->pc = 0x802C9440u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x1Cu, 0x3u);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_26 = cpu->fpr[26];
    }
    n_802C9444: {
        /* @nimbus pc=802C9444 word=EDBA69BA op=fmadds */
        cpu->pc = 0x802C9444u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_26;
        const f64 v2 = n_fpr_6;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_1 = cpu->fpr[1];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_26 = cpu->fpr[26];
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_802C9448: {
        /* @nimbus pc=802C9448 word=ED9A607A op=fmadds */
        cpu->pc = 0x802C9448u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_26;
        const f64 v2 = n_fpr_1;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_4 = cpu->fpr[4];
        n_fpr_26 = cpu->fpr[26];
        if (v5) {
            n_fpr_12 = v4;
            cpu->fpr[12] = n_fpr_12;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_802C944C: {
        /* @nimbus pc=802C944C word=EC1A013A op=fmadds */
        cpu->pc = 0x802C944Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_26;
        const f64 v2 = n_fpr_4;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_27 = cpu->fpr[27];
        if (v5) {
            n_fpr_0 = v4;
            cpu->fpr[0] = n_fpr_0;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_802C9450: {
        /* @nimbus pc=802C9450 word=EDBB6ABA op=fmadds */
        cpu->pc = 0x802C9450u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_10;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_27 = cpu->fpr[27];
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_802C9454: {
        /* @nimbus pc=802C9454 word=ED9B623A op=fmadds */
        cpu->pc = 0x802C9454u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_8;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_27 = cpu->fpr[27];
        if (v5) {
            n_fpr_12 = v4;
            cpu->fpr[12] = n_fpr_12;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_802C9458: {
        /* @nimbus pc=802C9458 word=D1A10060 op=stfs */
        cpu->pc = 0x802C9458u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x60u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C945C: {
        /* @nimbus pc=802C945C word=EC1B027A op=fmadds */
        cpu->pc = 0x802C945Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_9;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
        if (v5) {
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_802C9460: {
        /* @nimbus pc=802C9460 word=D1810058 op=stfs */
        cpu->pc = 0x802C9460u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x58u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9464: {
        /* @nimbus pc=802C9464 word=D001005C op=stfs */
        cpu->pc = 0x802C9464u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x5Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9468: {
        /* @nimbus pc=802C9468 word=C38A0024 op=lfs */
        cpu->pc = 0x802C9468u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_28 = v4;
        cpu->fpr[28] = n_fpr_28;
        n_ps1_28 = v4;
        cpu->ps1[28] = n_ps1_28;
    }
    n_802C946C: {
        /* @nimbus pc=802C946C word=C34A0020 op=lfs */
        cpu->pc = 0x802C946Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_26 = v4;
        cpu->fpr[26] = n_fpr_26;
        n_ps1_26 = v4;
        cpu->ps1[26] = n_ps1_26;
    }
    n_802C9470: {
        /* @nimbus pc=802C9470 word=C36A0028 op=lfs */
        cpu->pc = 0x802C9470u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_27 = v4;
        cpu->fpr[27] = n_fpr_27;
        n_ps1_27 = v4;
        cpu->ps1[27] = n_ps1_27;
    }
    n_802C9474: {
        /* @nimbus pc=802C9474 word=EDBC0172 op=fmuls */
        cpu->pc = 0x802C9474u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0x1Cu, 0x5u);
    }
    n_802C9478: {
        /* @nimbus pc=802C9478 word=ED9C00B2 op=fmuls */
        cpu->pc = 0x802C9478u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0x1Cu, 0x2u);
        n_fpr_11 = cpu->fpr[11];
    }
    n_802C947C: {
        /* @nimbus pc=802C947C word=D1610074 op=stfs */
        cpu->pc = 0x802C947Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x74u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9480: {
        /* @nimbus pc=802C9480 word=EC1C00F2 op=fmuls */
        cpu->pc = 0x802C9480u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x1Cu, 0x3u);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_26 = cpu->fpr[26];
    }
    n_802C9484: {
        /* @nimbus pc=802C9484 word=EDBA69BA op=fmadds */
        cpu->pc = 0x802C9484u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_26;
        const f64 v2 = n_fpr_6;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_1 = cpu->fpr[1];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_26 = cpu->fpr[26];
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_802C9488: {
        /* @nimbus pc=802C9488 word=ED9A607A op=fmadds */
        cpu->pc = 0x802C9488u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_26;
        const f64 v2 = n_fpr_1;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_4 = cpu->fpr[4];
        n_fpr_26 = cpu->fpr[26];
        if (v5) {
            n_fpr_12 = v4;
            cpu->fpr[12] = n_fpr_12;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_802C948C: {
        /* @nimbus pc=802C948C word=EC1A013A op=fmadds */
        cpu->pc = 0x802C948Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_26;
        const f64 v2 = n_fpr_4;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_27 = cpu->fpr[27];
        if (v5) {
            n_fpr_0 = v4;
            cpu->fpr[0] = n_fpr_0;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_802C9490: {
        /* @nimbus pc=802C9490 word=EDBB6ABA op=fmadds */
        cpu->pc = 0x802C9490u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_10;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_27 = cpu->fpr[27];
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_802C9494: {
        /* @nimbus pc=802C9494 word=ED9B623A op=fmadds */
        cpu->pc = 0x802C9494u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_8;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_27 = cpu->fpr[27];
        if (v5) {
            n_fpr_12 = v4;
            cpu->fpr[12] = n_fpr_12;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_802C9498: {
        /* @nimbus pc=802C9498 word=D1A10070 op=stfs */
        cpu->pc = 0x802C9498u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x70u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C949C: {
        /* @nimbus pc=802C949C word=EC1B027A op=fmadds */
        cpu->pc = 0x802C949Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_9;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
        if (v5) {
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_802C94A0: {
        /* @nimbus pc=802C94A0 word=D1810068 op=stfs */
        cpu->pc = 0x802C94A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x68u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C94A4: {
        /* @nimbus pc=802C94A4 word=D001006C op=stfs */
        cpu->pc = 0x802C94A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x6Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C94A8: {
        /* @nimbus pc=802C94A8 word=C38A0034 op=lfs */
        cpu->pc = 0x802C94A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_28 = v4;
        cpu->fpr[28] = n_fpr_28;
        n_ps1_28 = v4;
        cpu->ps1[28] = n_ps1_28;
    }
    n_802C94AC: {
        /* @nimbus pc=802C94AC word=C34A0030 op=lfs */
        cpu->pc = 0x802C94ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_26 = v4;
        cpu->fpr[26] = n_fpr_26;
        n_ps1_26 = v4;
        cpu->ps1[26] = n_ps1_26;
    }
    n_802C94B0: {
        /* @nimbus pc=802C94B0 word=C36A0038 op=lfs */
        cpu->pc = 0x802C94B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_27 = v4;
        cpu->fpr[27] = n_fpr_27;
        n_ps1_27 = v4;
        cpu->ps1[27] = n_ps1_27;
    }
    n_802C94B4: {
        /* @nimbus pc=802C94B4 word=ECBC0172 op=fmuls */
        cpu->pc = 0x802C94B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x5u, 0x1Cu, 0x5u);
    }
    n_802C94B8: {
        /* @nimbus pc=802C94B8 word=EC5C00B2 op=fmuls */
        cpu->pc = 0x802C94B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x2u, 0x1Cu, 0x2u);
        n_fpr_29 = cpu->fpr[29];
    }
    n_802C94BC: {
        /* @nimbus pc=802C94BC word=D3A10084 op=stfs */
        cpu->pc = 0x802C94BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x84u);
        const f64 v3 = n_fpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C94C0: {
        /* @nimbus pc=802C94C0 word=EC7C00F2 op=fmuls */
        cpu->pc = 0x802C94C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x3u, 0x1Cu, 0x3u);
        n_fpr_5 = cpu->fpr[5];
        n_fpr_6 = cpu->fpr[6];
        n_fpr_26 = cpu->fpr[26];
    }
    n_802C94C4: {
        /* @nimbus pc=802C94C4 word=ECDA29BA op=fmadds */
        cpu->pc = 0x802C94C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_26;
        const f64 v2 = n_fpr_6;
        const f64 v3 = n_fpr_5;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_1 = cpu->fpr[1];
        n_fpr_2 = cpu->fpr[2];
        n_fpr_26 = cpu->fpr[26];
        if (v5) {
            n_fpr_6 = v4;
            cpu->fpr[6] = n_fpr_6;
            n_ps1_6 = v4;
            cpu->ps1[6] = n_ps1_6;
        }
    }
    n_802C94C8: {
        /* @nimbus pc=802C94C8 word=EC3A107A op=fmadds */
        cpu->pc = 0x802C94C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_26;
        const f64 v2 = n_fpr_1;
        const f64 v3 = n_fpr_2;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_3 = cpu->fpr[3];
        n_fpr_4 = cpu->fpr[4];
        n_fpr_26 = cpu->fpr[26];
        if (v5) {
            n_fpr_1 = v4;
            cpu->fpr[1] = n_fpr_1;
            n_ps1_1 = v4;
            cpu->ps1[1] = n_ps1_1;
        }
    }
    n_802C94CC: {
        /* @nimbus pc=802C94CC word=EC9A193A op=fmadds */
        cpu->pc = 0x802C94CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_26;
        const f64 v2 = n_fpr_4;
        const f64 v3 = n_fpr_3;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_27 = cpu->fpr[27];
        if (v5) {
            n_fpr_4 = v4;
            cpu->fpr[4] = n_fpr_4;
            n_ps1_4 = v4;
            cpu->ps1[4] = n_ps1_4;
        }
    }
    n_802C94D0: {
        /* @nimbus pc=802C94D0 word=ED5B32BA op=fmadds */
        cpu->pc = 0x802C94D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_10;
        const f64 v3 = n_fpr_6;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_1 = cpu->fpr[1];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_27 = cpu->fpr[27];
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_802C94D4: {
        /* @nimbus pc=802C94D4 word=ED1B0A3A op=fmadds */
        cpu->pc = 0x802C94D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_8;
        const f64 v3 = n_fpr_1;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_4 = cpu->fpr[4];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_27 = cpu->fpr[27];
        if (v5) {
            n_fpr_8 = v4;
            cpu->fpr[8] = n_fpr_8;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_802C94D8: {
        /* @nimbus pc=802C94D8 word=ED3B227A op=fmadds */
        cpu->pc = 0x802C94D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_9;
        const f64 v3 = n_fpr_4;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_9 = v4;
            cpu->fpr[9] = n_fpr_9;
            n_ps1_9 = v4;
            cpu->ps1[9] = n_ps1_9;
        }
    }
    n_802C94DC: {
        /* @nimbus pc=802C94DC word=ED08F02A op=fadds */
        cpu->pc = 0x802C94DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x8u, 0x8u, 0x1Eu);
    }
    n_802C94E0: {
        /* @nimbus pc=802C94E0 word=ED29382A op=fadds */
        cpu->pc = 0x802C94E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x9u, 0x9u, 0x7u);
        n_fpr_8 = cpu->fpr[8];
    }
    n_802C94E4: {
        /* @nimbus pc=802C94E4 word=D1010078 op=stfs */
        cpu->pc = 0x802C94E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x78u);
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C94E8: {
        /* @nimbus pc=802C94E8 word=ED4AF82A op=fadds */
        cpu->pc = 0x802C94E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xAu, 0xAu, 0x1Fu);
        n_fpr_9 = cpu->fpr[9];
        n_fpr_10 = cpu->fpr[10];
    }
    n_802C94EC: {
        /* @nimbus pc=802C94EC word=D121007C op=stfs */
        cpu->pc = 0x802C94ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x7Cu);
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C94F0: {
        /* @nimbus pc=802C94F0 word=D1410080 op=stfs */
        cpu->pc = 0x802C94F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x80u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C94F4: {
        /* @nimbus pc=802C94F4 word=4BE8F151 op=b */
        cpu->pc = 0x802C94F4u;
        n_lr = 0x802C94F8u;
        cpu->lr = n_lr;
        cpu->pc = 0x80158644u;
        cpu->downcount = n_downcount;
        return;
    }
    n_802C94F8: {
        /* @nimbus pc=802C94F8 word=801F0244 op=lwz */
        cpu->pc = 0x802C94F8u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x244u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_802C94FC: {
        /* @nimbus pc=802C94FC word=2C000000 op=cmpi */
        cpu->pc = 0x802C94FCu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_802C9500: {
        /* @nimbus pc=802C9500 word=41820198 op=bc */
        cpu->pc = 0x802C9500u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[31] = n_gpr_31;
            goto n_802C9698;
        }
    }
    n_802C9504: {
        /* @nimbus pc=802C9504 word=813F0084 op=lwz */
        cpu->pc = 0x802C9504u;
        n_downcount -= 20;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x84u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_802C9508: {
        /* @nimbus pc=802C9508 word=39010018 op=addi */
        cpu->pc = 0x802C9508u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_8 = v1;
    }
    n_802C950C: {
        /* @nimbus pc=802C950C word=801F0248 op=lwz */
        cpu->pc = 0x802C950Cu;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x248u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_802C9510: {
        /* @nimbus pc=802C9510 word=39610008 op=addi */
        cpu->pc = 0x802C9510u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_11 = v1;
    }
    n_802C9514: {
        /* @nimbus pc=802C9514 word=39290010 op=addi */
        cpu->pc = 0x802C9514u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x10u);
        n_gpr_9 = v1;
    }
    n_802C9518: {
        /* @nimbus pc=802C9518 word=7D665B78 op=or */
        cpu->pc = 0x802C9518u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v0 | v1);
        n_gpr_6 = v2;
    }
    n_802C951C: {
        /* @nimbus pc=802C951C word=C1A90030 op=lfs */
        cpu->pc = 0x802C951Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802C9520: {
        /* @nimbus pc=802C9520 word=2C000000 op=cmpi */
        cpu->pc = 0x802C9520u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_802C9524: {
        /* @nimbus pc=802C9524 word=C1890038 op=lfs */
        cpu->pc = 0x802C9524u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[13] = n_fpr_13;
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802C9528: {
        /* @nimbus pc=802C9528 word=C0090034 op=lfs */
        cpu->pc = 0x802C9528u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802C952C: {
        /* @nimbus pc=802C952C word=D1A10018 op=stfs */
        cpu->pc = 0x802C952Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9530: {
        /* @nimbus pc=802C9530 word=D001001C op=stfs */
        cpu->pc = 0x802C9530u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9534: {
        /* @nimbus pc=802C9534 word=D1810020 op=stfs */
        cpu->pc = 0x802C9534u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9538: {
        /* @nimbus pc=802C9538 word=81210018 op=lwz */
        cpu->pc = 0x802C9538u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_802C953C: {
        /* @nimbus pc=802C953C word=81480008 op=lwz */
        cpu->pc = 0x802C953Cu;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_802C9540: {
        /* @nimbus pc=802C9540 word=80080004 op=lwz */
        cpu->pc = 0x802C9540u;
        const u32 v0 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_802C9544: {
        /* @nimbus pc=802C9544 word=91210008 op=stw */
        cpu->pc = 0x802C9544u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C9548: {
        /* @nimbus pc=802C9548 word=900B0004 op=stw */
        cpu->pc = 0x802C9548u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C954C: {
        /* @nimbus pc=802C954C word=914B0008 op=stw */
        cpu->pc = 0x802C954Cu;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C9550: {
        /* @nimbus pc=802C9550 word=418200C4 op=bc */
        cpu->pc = 0x802C9550u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_802C9614;
        }
    }
    n_802C9554: {
        /* @nimbus pc=802C9554 word=393F0044 op=addi */
        cpu->pc = 0x802C9554u;
        n_downcount -= 48;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x44u);
        n_gpr_9 = v1;
    }
    n_802C9558: {
        /* @nimbus pc=802C9558 word=397F0310 op=addi */
        cpu->pc = 0x802C9558u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x310u);
        n_gpr_11 = v1;
    }
    n_802C955C: {
        /* @nimbus pc=802C955C word=C1AB0004 op=lfs */
        cpu->pc = 0x802C955Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802C9560: {
        /* @nimbus pc=802C9560 word=C189000C op=lfs */
        cpu->pc = 0x802C9560u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802C9564: {
        /* @nimbus pc=802C9564 word=C1690010 op=lfs */
        cpu->pc = 0x802C9564u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_802C9568: {
        /* @nimbus pc=802C9568 word=C1090014 op=lfs */
        cpu->pc = 0x802C9568u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_802C956C: {
        /* @nimbus pc=802C956C word=ED8D0332 op=fmuls */
        cpu->pc = 0x802C956Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[6] = n_gpr_6;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[11] = n_gpr_11;
        cpu->gpr[31] = n_gpr_31;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0xDu, 0xCu);
    }
    n_802C9570: {
        /* @nimbus pc=802C9570 word=C01F0310 op=lfs */
        cpu->pc = 0x802C9570u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x310u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802C9574: {
        /* @nimbus pc=802C9574 word=ED6D02F2 op=fmuls */
        cpu->pc = 0x802C9574u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xBu, 0xDu, 0xBu);
    }
    n_802C9578: {
        /* @nimbus pc=802C9578 word=C1290004 op=lfs */
        cpu->pc = 0x802C9578u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_802C957C: {
        /* @nimbus pc=802C957C word=EDAD0232 op=fmuls */
        cpu->pc = 0x802C957Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x8u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_11 = cpu->fpr[11];
    }
    n_802C9580: {
        /* @nimbus pc=802C9580 word=C15F0044 op=lfs */
        cpu->pc = 0x802C9580u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x44u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_802C9584: {
        /* @nimbus pc=802C9584 word=C0E90008 op=lfs */
        cpu->pc = 0x802C9584u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_802C9588: {
        /* @nimbus pc=802C9588 word=ED205A7A op=fmadds */
        cpu->pc = 0x802C9588u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_9;
        const f64 v3 = n_fpr_11;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_12 = cpu->fpr[12];
        if (v5) {
            n_fpr_9 = v4;
            cpu->fpr[9] = n_fpr_9;
            n_ps1_9 = v4;
            cpu->ps1[9] = n_ps1_9;
        }
    }
    n_802C958C: {
        /* @nimbus pc=802C958C word=C10B0008 op=lfs */
        cpu->pc = 0x802C958Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_802C9590: {
        /* @nimbus pc=802C9590 word=ED4062BA op=fmadds */
        cpu->pc = 0x802C9590u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_10;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_802C9594: {
        /* @nimbus pc=802C9594 word=C0A90020 op=lfs */
        cpu->pc = 0x802C9594u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        cpu->fpr[5] = n_fpr_5;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_802C9598: {
        /* @nimbus pc=802C9598 word=EC0069FA op=fmadds */
        cpu->pc = 0x802C9598u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_5 = cpu->fpr[5];
        n_fpr_8 = cpu->fpr[8];
        if (v5) {
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_802C959C: {
        /* @nimbus pc=802C959C word=C0C90018 op=lfs */
        cpu->pc = 0x802C959Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        cpu->fpr[6] = n_fpr_6;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_802C95A0: {
        /* @nimbus pc=802C95A0 word=C169001C op=lfs */
        cpu->pc = 0x802C95A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_802C95A4: {
        /* @nimbus pc=802C95A4 word=ECA8017A op=fmadds */
        cpu->pc = 0x802C95A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_5;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_10 = cpu->fpr[10];
        if (v5) {
            n_fpr_5 = v4;
            cpu->fpr[5] = n_fpr_5;
            n_ps1_5 = v4;
            cpu->ps1[5] = n_ps1_5;
        }
    }
    n_802C95A8: {
        /* @nimbus pc=802C95A8 word=C1A10008 op=lfs */
        cpu->pc = 0x802C95A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802C95AC: {
        /* @nimbus pc=802C95AC word=ECC851BA op=fmadds */
        cpu->pc = 0x802C95ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        const f64 v3 = n_fpr_10;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_11 = cpu->fpr[11];
        if (v5) {
            n_fpr_6 = v4;
            cpu->fpr[6] = n_fpr_6;
            n_ps1_6 = v4;
            cpu->ps1[6] = n_ps1_6;
        }
    }
    n_802C95B0: {
        /* @nimbus pc=802C95B0 word=C1860004 op=lfs */
        cpu->pc = 0x802C95B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802C95B4: {
        /* @nimbus pc=802C95B4 word=ED084AFA op=fmadds */
        cpu->pc = 0x802C95B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_11;
        const f64 v3 = n_fpr_9;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_8 = v4;
            cpu->fpr[8] = n_fpr_8;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_802C95B8: {
        /* @nimbus pc=802C95B8 word=C0060008 op=lfs */
        cpu->pc = 0x802C95B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802C95BC: {
        /* @nimbus pc=802C95BC word=EDAD302A op=fadds */
        cpu->pc = 0x802C95BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0x6u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_802C95C0: {
        /* @nimbus pc=802C95C0 word=D1A10038 op=stfs */
        cpu->pc = 0x802C95C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C95C4: {
        /* @nimbus pc=802C95C4 word=ED8C402A op=fadds */
        cpu->pc = 0x802C95C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0x8u);
    }
    n_802C95C8: {
        /* @nimbus pc=802C95C8 word=EC00282A op=fadds */
        cpu->pc = 0x802C95C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x5u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_5 = cpu->fpr[5];
        n_fpr_6 = cpu->fpr[6];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_12 = cpu->fpr[12];
    }
    n_802C95CC: {
        /* @nimbus pc=802C95CC word=D181003C op=stfs */
        cpu->pc = 0x802C95CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C95D0: {
        /* @nimbus pc=802C95D0 word=D0010040 op=stfs */
        cpu->pc = 0x802C95D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x40u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C95D4: {
        /* @nimbus pc=802C95D4 word=80010038 op=lwz */
        cpu->pc = 0x802C95D4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_802C95D8: {
        /* @nimbus pc=802C95D8 word=8121003C op=lwz */
        cpu->pc = 0x802C95D8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_802C95DC: {
        /* @nimbus pc=802C95DC word=81610040 op=lwz */
        cpu->pc = 0x802C95DCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x40u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_802C95E0: {
        /* @nimbus pc=802C95E0 word=7C0A0378 op=or */
        cpu->pc = 0x802C95E0u;
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_gpr_0;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_802C95E4: {
        /* @nimbus pc=802C95E4 word=90010008 op=stw */
        cpu->pc = 0x802C95E4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C95E8: {
        /* @nimbus pc=802C95E8 word=7D284B78 op=or */
        cpu->pc = 0x802C95E8u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v0 | v1);
        n_gpr_8 = v2;
    }
    n_802C95EC: {
        /* @nimbus pc=802C95EC word=91260004 op=stw */
        cpu->pc = 0x802C95ECu;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C95F0: {
        /* @nimbus pc=802C95F0 word=7D675B78 op=or */
        cpu->pc = 0x802C95F0u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v0 | v1);
        n_gpr_7 = v2;
    }
    n_802C95F4: {
        /* @nimbus pc=802C95F4 word=91660008 op=stw */
        cpu->pc = 0x802C95F4u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C95F8: {
        /* @nimbus pc=802C95F8 word=91410018 op=stw */
        cpu->pc = 0x802C95F8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C95FC: {
        /* @nimbus pc=802C95FC word=9101001C op=stw */
        cpu->pc = 0x802C95FCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        const u32 v2 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C9600: {
        /* @nimbus pc=802C9600 word=90E10020 op=stw */
        cpu->pc = 0x802C9600u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x20u);
        const u32 v2 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C9604: {
        /* @nimbus pc=802C9604 word=D0C10028 op=stfs */
        cpu->pc = 0x802C9604u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x28u);
        const f64 v3 = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9608: {
        /* @nimbus pc=802C9608 word=D101002C op=stfs */
        cpu->pc = 0x802C9608u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x2Cu);
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C960C: {
        /* @nimbus pc=802C960C word=D0A10030 op=stfs */
        cpu->pc = 0x802C960Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_5;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9610: {
        /* @nimbus pc=802C9610 word=48000068 op=b */
        cpu->pc = 0x802C9610u;
        goto n_802C9678;
    }
    n_802C9614: {
        /* @nimbus pc=802C9614 word=C15F0310 op=lfs */
        cpu->pc = 0x802C9614u;
        n_downcount -= 25;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x310u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_802C9618: {
        /* @nimbus pc=802C9618 word=393F0310 op=addi */
        cpu->pc = 0x802C9618u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x310u);
        n_gpr_9 = v1;
    }
    n_802C961C: {
        /* @nimbus pc=802C961C word=C1810008 op=lfs */
        cpu->pc = 0x802C961Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802C9620: {
        /* @nimbus pc=802C9620 word=C1290008 op=lfs */
        cpu->pc = 0x802C9620u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_802C9624: {
        /* @nimbus pc=802C9624 word=C1690004 op=lfs */
        cpu->pc = 0x802C9624u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_802C9628: {
        /* @nimbus pc=802C9628 word=ED8C502A op=fadds */
        cpu->pc = 0x802C9628u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[6] = n_gpr_6;
        cpu->gpr[31] = n_gpr_31;
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0xAu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_802C962C: {
        /* @nimbus pc=802C962C word=C0060004 op=lfs */
        cpu->pc = 0x802C962Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802C9630: {
        /* @nimbus pc=802C9630 word=C1A60008 op=lfs */
        cpu->pc = 0x802C9630u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802C9634: {
        /* @nimbus pc=802C9634 word=D1810028 op=stfs */
        cpu->pc = 0x802C9634u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x28u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9638: {
        /* @nimbus pc=802C9638 word=EC00582A op=fadds */
        cpu->pc = 0x802C9638u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xBu);
    }
    n_802C963C: {
        /* @nimbus pc=802C963C word=EDAD482A op=fadds */
        cpu->pc = 0x802C963Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_802C9640: {
        /* @nimbus pc=802C9640 word=D001002C op=stfs */
        cpu->pc = 0x802C9640u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x2Cu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9644: {
        /* @nimbus pc=802C9644 word=D1A10030 op=stfs */
        cpu->pc = 0x802C9644u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9648: {
        /* @nimbus pc=802C9648 word=80010028 op=lwz */
        cpu->pc = 0x802C9648u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_802C964C: {
        /* @nimbus pc=802C964C word=80E1002C op=lwz */
        cpu->pc = 0x802C964Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x2Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_7 = v2;
    }
    n_802C9650: {
        /* @nimbus pc=802C9650 word=81210030 op=lwz */
        cpu->pc = 0x802C9650u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x30u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_802C9654: {
        /* @nimbus pc=802C9654 word=7C0B0378 op=or */
        cpu->pc = 0x802C9654u;
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_gpr_0;
        const u32 v2 = (v0 | v1);
        n_gpr_11 = v2;
    }
    n_802C9658: {
        /* @nimbus pc=802C9658 word=90010008 op=stw */
        cpu->pc = 0x802C9658u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C965C: {
        /* @nimbus pc=802C965C word=7CEA3B78 op=or */
        cpu->pc = 0x802C965Cu;
        const u32 v0 = n_gpr_7;
        const u32 v1 = n_gpr_7;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_802C9660: {
        /* @nimbus pc=802C9660 word=90E60004 op=stw */
        cpu->pc = 0x802C9660u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C9664: {
        /* @nimbus pc=802C9664 word=7D284B78 op=or */
        cpu->pc = 0x802C9664u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v0 | v1);
        n_gpr_8 = v2;
    }
    n_802C9668: {
        /* @nimbus pc=802C9668 word=91260008 op=stw */
        cpu->pc = 0x802C9668u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C966C: {
        /* @nimbus pc=802C966C word=91610018 op=stw */
        cpu->pc = 0x802C966Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C9670: {
        /* @nimbus pc=802C9670 word=9141001C op=stw */
        cpu->pc = 0x802C9670u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C9674: {
        /* @nimbus pc=802C9674 word=91010020 op=stw */
        cpu->pc = 0x802C9674u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x20u);
        const u32 v2 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802C9678: {
        /* @nimbus pc=802C9678 word=813F0084 op=lwz */
        cpu->pc = 0x802C9678u;
        n_downcount -= 8;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x84u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_802C967C: {
        /* @nimbus pc=802C967C word=C1A10008 op=lfs */
        cpu->pc = 0x802C967Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802C9680: {
        /* @nimbus pc=802C9680 word=39290010 op=addi */
        cpu->pc = 0x802C9680u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x10u);
        n_gpr_9 = v1;
    }
    n_802C9684: {
        /* @nimbus pc=802C9684 word=D1A90030 op=stfs */
        cpu->pc = 0x802C9684u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9688: {
        /* @nimbus pc=802C9688 word=C0060004 op=lfs */
        cpu->pc = 0x802C9688u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802C968C: {
        /* @nimbus pc=802C968C word=D0090034 op=stfs */
        cpu->pc = 0x802C968Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x34u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9690: {
        /* @nimbus pc=802C9690 word=C1A60008 op=lfs */
        cpu->pc = 0x802C9690u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802C9694: {
        /* @nimbus pc=802C9694 word=D1A90038 op=stfs */
        cpu->pc = 0x802C9694u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802C9698: {
        /* @nimbus pc=802C9698 word=800100C4 op=lwz */
        cpu->pc = 0x802C9698u;
        n_downcount -= 12;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xC4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_802C969C: {
        /* @nimbus pc=802C969C word=7C0803A6 op=mtspr */
        cpu->pc = 0x802C969Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_802C96A0: {
        /* @nimbus pc=802C96A0 word=83E1008C op=lwz */
        cpu->pc = 0x802C96A0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_31 = v2;
        cpu->gpr[31] = n_gpr_31;
    }
    n_802C96A4: {
        /* @nimbus pc=802C96A4 word=CB410090 op=lfd */
        cpu->pc = 0x802C96A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x90u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_26 = nimbus_f64_from_bits(v3);
        cpu->fpr[26] = n_fpr_26;
    }
    n_802C96A8: {
        /* @nimbus pc=802C96A8 word=CB610098 op=lfd */
        cpu->pc = 0x802C96A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x98u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_27 = nimbus_f64_from_bits(v3);
        cpu->fpr[27] = n_fpr_27;
    }
    n_802C96AC: {
        /* @nimbus pc=802C96AC word=CB8100A0 op=lfd */
        cpu->pc = 0x802C96ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xA0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_28 = nimbus_f64_from_bits(v3);
        cpu->fpr[28] = n_fpr_28;
    }
    n_802C96B0: {
        /* @nimbus pc=802C96B0 word=CBA100A8 op=lfd */
        cpu->pc = 0x802C96B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xA8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_29 = nimbus_f64_from_bits(v3);
        cpu->fpr[29] = n_fpr_29;
    }
    n_802C96B4: {
        /* @nimbus pc=802C96B4 word=CBC100B0 op=lfd */
        cpu->pc = 0x802C96B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xB0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_30 = nimbus_f64_from_bits(v3);
        cpu->fpr[30] = n_fpr_30;
    }
    n_802C96B8: {
        /* @nimbus pc=802C96B8 word=CBE100B8 op=lfd */
        cpu->pc = 0x802C96B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xB8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_31 = nimbus_f64_from_bits(v3);
        cpu->fpr[31] = n_fpr_31;
    }
    n_802C96BC: {
        /* @nimbus pc=802C96BC word=382100C0 op=addi */
        cpu->pc = 0x802C96BCu;
        const u32 v0 = n_gpr_1;
        cpu->gpr[1] = n_gpr_1;
        const u32 v1 = (v0 + 0xC0u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_802C96C0: {
        /* @nimbus pc=802C96C0 word=4E800020 op=bclr */
        cpu->pc = 0x802C96C0u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x802C96C4u;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x802C94F8u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_31 = cpu->gpr[31];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_802C94F8;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_802C9310(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x802C9310u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_802C9310_base(cpu);
        return;
    }
    nimbus_hand_br_func_802C9310(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_802C9310_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

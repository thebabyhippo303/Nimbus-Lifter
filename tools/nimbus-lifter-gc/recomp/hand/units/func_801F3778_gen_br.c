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

/* Nimbus 0.1.0; options b7d54360f22e470d0cbd555a4a7a5c1e3fc1554d1aa211734381b3e23666c977. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_801F3778(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_5 = cpu->gpr[5];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_10 = cpu->gpr[10];
    u32 n_gpr_11 = cpu->gpr[11];
    u32 n_gpr_24 = cpu->gpr[24];
    u32 n_gpr_25 = cpu->gpr[25];
    u32 n_gpr_26 = cpu->gpr[26];
    u32 n_gpr_27 = cpu->gpr[27];
    u32 n_gpr_28 = cpu->gpr[28];
    u32 n_gpr_29 = cpu->gpr[29];
    u32 n_gpr_30 = cpu->gpr[30];
    u32 n_gpr_31 = cpu->gpr[31];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_1 = cpu->fpr[1];
    f64 n_fpr_22 = cpu->fpr[22];
    f64 n_fpr_23 = cpu->fpr[23];
    f64 n_fpr_24 = cpu->fpr[24];
    f64 n_fpr_25 = cpu->fpr[25];
    f64 n_fpr_26 = cpu->fpr[26];
    f64 n_fpr_27 = cpu->fpr[27];
    f64 n_fpr_28 = cpu->fpr[28];
    f64 n_fpr_29 = cpu->fpr[29];
    f64 n_fpr_30 = cpu->fpr[30];
    f64 n_fpr_31 = cpu->fpr[31];
    f64 n_ps1_22 = cpu->ps1[22];
    f64 n_ps1_23 = cpu->ps1[23];
    f64 n_ps1_24 = cpu->ps1[24];
    f64 n_ps1_25 = cpu->ps1[25];
    f64 n_ps1_26 = cpu->ps1[26];
    f64 n_ps1_29 = cpu->ps1[29];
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
        case 0x801F3778u: goto n_801F3778;
        case 0x801F377Cu: goto n_801F377C;
        case 0x801F3780u: goto n_801F3780;
        case 0x801F3784u: goto n_801F3784;
        case 0x801F3788u: goto n_801F3788;
        case 0x801F378Cu: goto n_801F378C;
        case 0x801F3790u: goto n_801F3790;
        case 0x801F3794u: goto n_801F3794;
        case 0x801F3798u: goto n_801F3798;
        case 0x801F379Cu: goto n_801F379C;
        case 0x801F37A0u: goto n_801F37A0;
        case 0x801F37A4u: goto n_801F37A4;
        case 0x801F37A8u: goto n_801F37A8;
        case 0x801F37ACu: goto n_801F37AC;
        case 0x801F37B0u: goto n_801F37B0;
        case 0x801F37B4u: goto n_801F37B4;
        case 0x801F37B8u: goto n_801F37B8;
        case 0x801F37BCu: goto n_801F37BC;
        case 0x801F37C0u: goto n_801F37C0;
        case 0x801F37C4u: goto n_801F37C4;
        case 0x801F37C8u: goto n_801F37C8;
        case 0x801F37CCu: goto n_801F37CC;
        case 0x801F37D0u: goto n_801F37D0;
        case 0x801F37D4u: goto n_801F37D4;
        case 0x801F37D8u: goto n_801F37D8;
        case 0x801F37DCu: goto n_801F37DC;
        case 0x801F37E0u: goto n_801F37E0;
        case 0x801F37E4u: goto n_801F37E4;
        case 0x801F37E8u: goto n_801F37E8;
        case 0x801F37ECu: goto n_801F37EC;
        case 0x801F37F0u: goto n_801F37F0;
        case 0x801F37F4u: goto n_801F37F4;
        case 0x801F37F8u: goto n_801F37F8;
        case 0x801F37FCu: goto n_801F37FC;
        case 0x801F3800u: goto n_801F3800;
        case 0x801F3804u: goto n_801F3804;
        case 0x801F3808u: goto n_801F3808;
        case 0x801F380Cu: goto n_801F380C;
        case 0x801F3810u: goto n_801F3810;
        case 0x801F3814u: goto n_801F3814;
        case 0x801F3818u: goto n_801F3818;
        case 0x801F381Cu: goto n_801F381C;
        case 0x801F3820u: goto n_801F3820;
        case 0x801F3824u: goto n_801F3824;
        case 0x801F3828u: goto n_801F3828;
        case 0x801F382Cu: goto n_801F382C;
        case 0x801F3830u: goto n_801F3830;
        case 0x801F3834u: goto n_801F3834;
        case 0x801F3838u: goto n_801F3838;
        case 0x801F383Cu: goto n_801F383C;
        case 0x801F3840u: goto n_801F3840;
        case 0x801F3844u: goto n_801F3844;
        case 0x801F3848u: goto n_801F3848;
        case 0x801F384Cu: goto n_801F384C;
        case 0x801F3850u: goto n_801F3850;
        case 0x801F3854u: goto n_801F3854;
        case 0x801F3858u: goto n_801F3858;
        case 0x801F385Cu: goto n_801F385C;
        case 0x801F3860u: goto n_801F3860;
        case 0x801F3864u: goto n_801F3864;
        case 0x801F3868u: goto n_801F3868;
        case 0x801F386Cu: goto n_801F386C;
        case 0x801F3870u: goto n_801F3870;
        case 0x801F3874u: goto n_801F3874;
        case 0x801F3878u: goto n_801F3878;
        case 0x801F387Cu: goto n_801F387C;
        case 0x801F3880u: goto n_801F3880;
        case 0x801F3884u: goto n_801F3884;
        case 0x801F3888u: goto n_801F3888;
        case 0x801F388Cu: goto n_801F388C;
        case 0x801F3890u: goto n_801F3890;
        case 0x801F3894u: goto n_801F3894;
        case 0x801F3898u: goto n_801F3898;
        case 0x801F389Cu: goto n_801F389C;
        case 0x801F38A0u: goto n_801F38A0;
        case 0x801F38A4u: goto n_801F38A4;
        case 0x801F38A8u: goto n_801F38A8;
        case 0x801F38ACu: goto n_801F38AC;
        case 0x801F38B0u: goto n_801F38B0;
        case 0x801F38B4u: goto n_801F38B4;
        case 0x801F38B8u: goto n_801F38B8;
        case 0x801F38BCu: goto n_801F38BC;
        case 0x801F38C0u: goto n_801F38C0;
        case 0x801F38C4u: goto n_801F38C4;
        case 0x801F38C8u: goto n_801F38C8;
        case 0x801F38CCu: goto n_801F38CC;
        case 0x801F38D0u: goto n_801F38D0;
        case 0x801F38D4u: goto n_801F38D4;
        case 0x801F38D8u: goto n_801F38D8;
        case 0x801F38DCu: goto n_801F38DC;
        case 0x801F38E0u: goto n_801F38E0;
        case 0x801F38E4u: goto n_801F38E4;
        case 0x801F38E8u: goto n_801F38E8;
        case 0x801F38ECu: goto n_801F38EC;
        case 0x801F38F0u: goto n_801F38F0;
        case 0x801F38F4u: goto n_801F38F4;
        case 0x801F38F8u: goto n_801F38F8;
        case 0x801F38FCu: goto n_801F38FC;
        case 0x801F3900u: goto n_801F3900;
        case 0x801F3904u: goto n_801F3904;
        case 0x801F3908u: goto n_801F3908;
        case 0x801F390Cu: goto n_801F390C;
        case 0x801F3910u: goto n_801F3910;
        case 0x801F3914u: goto n_801F3914;
        case 0x801F3918u: goto n_801F3918;
        case 0x801F391Cu: goto n_801F391C;
        case 0x801F3920u: goto n_801F3920;
        case 0x801F3924u: goto n_801F3924;
        case 0x801F3928u: goto n_801F3928;
        case 0x801F392Cu: goto n_801F392C;
        case 0x801F3930u: goto n_801F3930;
        case 0x801F3934u: goto n_801F3934;
        case 0x801F3938u: goto n_801F3938;
        case 0x801F393Cu: goto n_801F393C;
        case 0x801F3940u: goto n_801F3940;
        case 0x801F3944u: goto n_801F3944;
        case 0x801F3948u: goto n_801F3948;
        case 0x801F394Cu: goto n_801F394C;
        case 0x801F3950u: goto n_801F3950;
        case 0x801F3954u: goto n_801F3954;
        case 0x801F3958u: goto n_801F3958;
        case 0x801F395Cu: goto n_801F395C;
        case 0x801F3960u: goto n_801F3960;
        case 0x801F3964u: goto n_801F3964;
        case 0x801F3968u: goto n_801F3968;
        case 0x801F396Cu: goto n_801F396C;
        case 0x801F3970u: goto n_801F3970;
        case 0x801F3974u: goto n_801F3974;
        case 0x801F3978u: goto n_801F3978;
        case 0x801F397Cu: goto n_801F397C;
        case 0x801F3980u: goto n_801F3980;
        case 0x801F3984u: goto n_801F3984;
        case 0x801F3988u: goto n_801F3988;
        case 0x801F398Cu: goto n_801F398C;
        case 0x801F3990u: goto n_801F3990;
        case 0x801F3994u: goto n_801F3994;
        case 0x801F3998u: goto n_801F3998;
        case 0x801F399Cu: goto n_801F399C;
        case 0x801F39A0u: goto n_801F39A0;
        case 0x801F39A4u: goto n_801F39A4;
        case 0x801F39A8u: goto n_801F39A8;
        case 0x801F39ACu: goto n_801F39AC;
        case 0x801F39B0u: goto n_801F39B0;
        case 0x801F39B4u: goto n_801F39B4;
        case 0x801F39B8u: goto n_801F39B8;
        case 0x801F39BCu: goto n_801F39BC;
        case 0x801F39C0u: goto n_801F39C0;
        case 0x801F39C4u: goto n_801F39C4;
        case 0x801F39C8u: goto n_801F39C8;
        case 0x801F39CCu: goto n_801F39CC;
        case 0x801F39D0u: goto n_801F39D0;
        case 0x801F39D4u: goto n_801F39D4;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_801F3778: {
        /* @nimbus pc=801F3778 word=9421FF80 op=stwu */
        cpu->pc = 0x801F3778u;
        n_downcount -= 28;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFF80u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_801F377C: {
        /* @nimbus pc=801F377C word=7C0802A6 op=mfspr */
        cpu->pc = 0x801F377Cu;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_801F3780: {
        /* @nimbus pc=801F3780 word=DAC10030 op=stfd */
        cpu->pc = 0x801F3780u;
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
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_22;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801F3784: {
        /* @nimbus pc=801F3784 word=DAE10038 op=stfd */
        cpu->pc = 0x801F3784u;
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
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_23;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801F3788: {
        /* @nimbus pc=801F3788 word=DB010040 op=stfd */
        cpu->pc = 0x801F3788u;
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
        const u32 v2 = (v1 + 0x40u);
        const f64 v3 = n_fpr_24;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801F378C: {
        /* @nimbus pc=801F378C word=DB210048 op=stfd */
        cpu->pc = 0x801F378Cu;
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
        const u32 v2 = (v1 + 0x48u);
        const f64 v3 = n_fpr_25;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801F3790: {
        /* @nimbus pc=801F3790 word=DB410050 op=stfd */
        cpu->pc = 0x801F3790u;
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
        const u32 v2 = (v1 + 0x50u);
        const f64 v3 = n_fpr_26;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801F3794: {
        /* @nimbus pc=801F3794 word=DB610058 op=stfd */
        cpu->pc = 0x801F3794u;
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
        const u32 v2 = (v1 + 0x58u);
        const f64 v3 = n_fpr_27;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801F3798: {
        /* @nimbus pc=801F3798 word=DB810060 op=stfd */
        cpu->pc = 0x801F3798u;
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
        const u32 v2 = (v1 + 0x60u);
        const f64 v3 = n_fpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801F379C: {
        /* @nimbus pc=801F379C word=DBA10068 op=stfd */
        cpu->pc = 0x801F379Cu;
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
        const u32 v2 = (v1 + 0x68u);
        const f64 v3 = n_fpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801F37A0: {
        /* @nimbus pc=801F37A0 word=DBC10070 op=stfd */
        cpu->pc = 0x801F37A0u;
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
        const u32 v2 = (v1 + 0x70u);
        const f64 v3 = n_fpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801F37A4: {
        /* @nimbus pc=801F37A4 word=DBE10078 op=stfd */
        cpu->pc = 0x801F37A4u;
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
        const u32 v2 = (v1 + 0x78u);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801F37A8: {
        /* @nimbus pc=801F37A8 word=BF010010 op=stmw */
        cpu->pc = 0x801F37A8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x10u);
        const u32 v2 = n_gpr_24;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_25;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_26;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
        const u32 v5 = n_gpr_27;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, (u64)(v5))) return;
        const u32 v6 = n_gpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x10u), 4u, (u64)(v6))) return;
        const u32 v7 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x14u), 4u, (u64)(v7))) return;
        const u32 v8 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x18u), 4u, (u64)(v8))) return;
        const u32 v9 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x1Cu), 4u, (u64)(v9))) return;
    }
    n_801F37AC: {
        /* @nimbus pc=801F37AC word=90010084 op=stw */
        cpu->pc = 0x801F37ACu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x84u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801F37B0: {
        /* @nimbus pc=801F37B0 word=7C7C1B78 op=or */
        cpu->pc = 0x801F37B0u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_28 = v2;
    }
    n_801F37B4: {
        /* @nimbus pc=801F37B4 word=83DC0000 op=lwz */
        cpu->pc = 0x801F37B4u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_30 = v2;
    }
    n_801F37B8: {
        /* @nimbus pc=801F37B8 word=2C1E0000 op=cmpi */
        cpu->pc = 0x801F37B8u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801F37BC: {
        /* @nimbus pc=801F37BC word=418201E0 op=bc */
        cpu->pc = 0x801F37BCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[30] = n_gpr_30;
            goto n_801F399C;
        }
    }
    n_801F37C0: {
        /* @nimbus pc=801F37C0 word=3F408039 op=addis */
        cpu->pc = 0x801F37C0u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x80390000u);
        n_gpr_26 = v0;
    }
    n_801F37C4: {
        /* @nimbus pc=801F37C4 word=3D20803A op=addis */
        cpu->pc = 0x801F37C4u;
        const u32 v0 = (0x0u + 0x803A0000u);
        n_gpr_9 = v0;
    }
    n_801F37C8: {
        /* @nimbus pc=801F37C8 word=3B0935A0 op=addi */
        cpu->pc = 0x801F37C8u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x35A0u);
        n_gpr_24 = v1;
    }
    n_801F37CC: {
        /* @nimbus pc=801F37CC word=3B3A45A4 op=addi */
        cpu->pc = 0x801F37CCu;
        const u32 v0 = n_gpr_26;
        const u32 v1 = (v0 + 0x45A4u);
        n_gpr_25 = v1;
    }
    n_801F37D0: {
        /* @nimbus pc=801F37D0 word=83FE0000 op=lwz */
        cpu->pc = 0x801F37D0u;
        n_downcount -= 7;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_31 = v2;
    }
    n_801F37D4: {
        /* @nimbus pc=801F37D4 word=80190004 op=lwz */
        cpu->pc = 0x801F37D4u;
        const u32 v0 = n_gpr_25;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801F37D8: {
        /* @nimbus pc=801F37D8 word=813F0000 op=lwz */
        cpu->pc = 0x801F37D8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801F37DC: {
        /* @nimbus pc=801F37DC word=817A45A4 op=lwz */
        cpu->pc = 0x801F37DCu;
        const u32 v0 = n_gpr_26;
        const u32 v1 = (v0 + 0x45A4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801F37E0: {
        /* @nimbus pc=801F37E0 word=7D290038 op=and */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = (v0 & v1);
        n_gpr_9 = v2;
    }
    n_801F37E4: {
        /* @nimbus pc=801F37E4 word=7C095800 op=cmp */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_801F37E8: {
        /* @nimbus pc=801F37E8 word=4082002C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_801F3814;
        }
    }
    n_801F37EC: {
        /* @nimbus pc=801F37EC word=801F0270 op=lwz */
        cpu->pc = 0x801F37ECu;
        n_downcount -= 4;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x270u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801F37F0: {
        /* @nimbus pc=801F37F0 word=39200000 op=addi */
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_9 = v0;
    }
    n_801F37F4: {
        /* @nimbus pc=801F37F4 word=2C000000 op=cmpi */
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801F37F8: {
        /* @nimbus pc=801F37F8 word=40820010 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            cpu->gpr[9] = n_gpr_9;
            goto n_801F3808;
        }
    }
    n_801F37FC: {
        /* @nimbus pc=801F37FC word=801F0258 op=lwz */
        cpu->pc = 0x801F37FCu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x258u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801F3800: {
        /* @nimbus pc=801F3800 word=2C000000 op=cmpi */
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801F3804: {
        /* @nimbus pc=801F3804 word=40820008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_801F380C;
        } else {
            cpu->gpr[9] = n_gpr_9;
        }
    }
    n_801F3808: {
        /* @nimbus pc=801F3808 word=39200001 op=addi */
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_9 = v0;
    }
    n_801F380C: {
        /* @nimbus pc=801F380C word=2C090000 op=cmpi */
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801F3810: {
        /* @nimbus pc=801F3810 word=40820180 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            cpu->gpr[31] = n_gpr_31;
            goto n_801F3990;
        }
    }
    n_801F3814: {
        /* @nimbus pc=801F3814 word=3D208034 op=addis */
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801F3818: {
        /* @nimbus pc=801F3818 word=C358001C op=lfs */
        cpu->pc = 0x801F3818u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[24] = n_gpr_24;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_24;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_26 = v4;
        cpu->fpr[26] = n_fpr_26;
        n_ps1_26 = v4;
        cpu->ps1[26] = n_ps1_26;
    }
    n_801F381C: {
        /* @nimbus pc=801F381C word=C3A94240 op=lfs */
        cpu->pc = 0x801F381Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[24] = n_gpr_24;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4240u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_29 = v4;
        n_ps1_29 = v4;
        cpu->ps1[29] = n_ps1_29;
    }
    n_801F3820: {
        /* @nimbus pc=801F3820 word=3B600001 op=addi */
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_27 = v0;
    }
    n_801F3824: {
        /* @nimbus pc=801F3824 word=C2DF0080 op=lfs */
        cpu->pc = 0x801F3824u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[24] = n_gpr_24;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x80u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_22 = v4;
        cpu->fpr[22] = n_fpr_22;
        n_ps1_22 = v4;
        cpu->ps1[22] = n_ps1_22;
    }
    n_801F3828: {
        /* @nimbus pc=801F3828 word=FF60E890 op=fmr */
        cpu->pc = 0x801F3828u;
        n_downcount -= 5;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[24] = n_gpr_24;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_29;
        cpu->fpr[29] = n_fpr_29;
        n_fpr_27 = v1;
        cpu->fpr[27] = n_fpr_27;
    }
    n_801F382C: {
        /* @nimbus pc=801F382C word=EFBDB02A op=fadds */
        cpu->pc = 0x801F382Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[24] = n_gpr_24;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[24] = n_gpr_24;
        cpu->gpr[25] = n_gpr_25;
        cpu->gpr[26] = n_gpr_26;
        cpu->gpr[27] = n_gpr_27;
        cpu->gpr[28] = n_gpr_28;
        cpu->gpr[30] = n_gpr_30;
        cpu->gpr[31] = n_gpr_31;
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x1Du, 0x1Du, 0x16u);
        n_fpr_26 = cpu->fpr[26];
        n_fpr_29 = cpu->fpr[29];
    }
    n_801F3830: {
        /* @nimbus pc=801F3830 word=FC1DD000 op=fcmpu */
        cpu->pc = 0x801F3830u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_29;
        const f64 v2 = n_fpr_26;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_26 = cpu->fpr[26];
        n_fpr_27 = cpu->fpr[27];
        n_fpr_29 = cpu->fpr[29];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801F3834: {
        /* @nimbus pc=801F3834 word=4C620382 op=cror */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = ((v0 & 0xEFFFFFFFu) | ((((v0 >> 0x1Du) & 0x1u) | ((v0 >> 0x1Fu) & 0x1u)) << 0x1Cu));
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801F3838: {
        /* @nimbus pc=801F3838 word=41830008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801F3840;
        }
    }
    n_801F383C: {
        /* @nimbus pc=801F383C word=FFA0D090 op=fmr */
        cpu->pc = 0x801F383Cu;
        n_downcount -= 1;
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
        n_fpr_29 = v1;
    }
    n_801F3840: {
        /* @nimbus pc=801F3840 word=813F0034 op=lwz */
        cpu->pc = 0x801F3840u;
        n_downcount -= 10;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x34u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801F3844: {
        /* @nimbus pc=801F3844 word=FF80D890 op=fmr */
        cpu->pc = 0x801F3844u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        n_fpr_28 = v1;
        cpu->fpr[28] = n_fpr_28;
    }
    n_801F3848: {
        /* @nimbus pc=801F3848 word=FFC0E890 op=fmr */
        cpu->pc = 0x801F3848u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_29;
        cpu->fpr[29] = n_fpr_29;
        n_fpr_30 = v1;
        cpu->fpr[30] = n_fpr_30;
    }
    n_801F384C: {
        /* @nimbus pc=801F384C word=3BA00000 op=addi */
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_29 = v0;
    }
    n_801F3850: {
        /* @nimbus pc=801F3850 word=A86900D0 op=lha */
        cpu->pc = 0x801F3850u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xD0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_801F3854: {
        /* @nimbus pc=801F3854 word=800900D4 op=lwz */
        cpu->pc = 0x801F3854u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xD4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801F3858: {
        /* @nimbus pc=801F3858 word=7C7F1A14 op=add */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801F385C: {
        /* @nimbus pc=801F385C word=7C0803A6 op=mtspr */
        cpu->pc = 0x801F385Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801F3860: {
        /* @nimbus pc=801F3860 word=4E800021 op=bclr */
        cpu->pc = 0x801F3860u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->gpr[29] = n_gpr_29;
            n_lr = 0x801F3864u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_801F3864: {
        /* @nimbus pc=801F3864 word=3D208034 op=addis */
        n_downcount -= 7;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801F3868: {
        /* @nimbus pc=801F3868 word=3D408034 op=addis */
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_10 = v0;
    }
    n_801F386C: {
        /* @nimbus pc=801F386C word=3D608034 op=addis */
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_11 = v0;
    }
    n_801F3870: {
        /* @nimbus pc=801F3870 word=C2E94244 op=lfs */
        cpu->pc = 0x801F3870u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4244u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_23 = v4;
        cpu->fpr[23] = n_fpr_23;
        n_ps1_23 = v4;
        cpu->ps1[23] = n_ps1_23;
    }
    n_801F3874: {
        /* @nimbus pc=801F3874 word=C30A4248 op=lfs */
        cpu->pc = 0x801F3874u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v2 = (v1 + 0x4248u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_24 = v4;
        cpu->fpr[24] = n_fpr_24;
        n_ps1_24 = v4;
        cpu->ps1[24] = n_ps1_24;
    }
    n_801F3878: {
        /* @nimbus pc=801F3878 word=C32B4240 op=lfs */
        cpu->pc = 0x801F3878u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v2 = (v1 + 0x4240u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_25 = v4;
        cpu->fpr[25] = n_fpr_25;
        n_ps1_25 = v4;
        cpu->ps1[25] = n_ps1_25;
    }
    n_801F387C: {
        /* @nimbus pc=801F387C word=937F018C op=stw */
        cpu->pc = 0x801F387Cu;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x18Cu);
        const u32 v2 = n_gpr_27;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801F3880: {
        /* @nimbus pc=801F3880 word=813F0034 op=lwz */
        cpu->pc = 0x801F3880u;
        n_downcount -= 9;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x34u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801F3884: {
        /* @nimbus pc=801F3884 word=EFFDD828 op=fsubs */
        cpu->pc = 0x801F3884u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[29] = n_gpr_29;
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x1Fu, 0x1Du, 0x1Bu);
        n_fpr_25 = cpu->fpr[25];
        n_fpr_31 = cpu->fpr[31];
    }
    n_801F3888: {
        /* @nimbus pc=801F3888 word=FC20F890 op=fmr */
        cpu->pc = 0x801F3888u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_31;
        n_fpr_1 = v1;
        cpu->fpr[1] = n_fpr_1;
    }
    n_801F388C: {
        /* @nimbus pc=801F388C word=A86900D8 op=lha */
        cpu->pc = 0x801F388Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xD8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_801F3890: {
        /* @nimbus pc=801F3890 word=800900DC op=lwz */
        cpu->pc = 0x801F3890u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xDCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801F3894: {
        /* @nimbus pc=801F3894 word=7C7F1A14 op=add */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801F3898: {
        /* @nimbus pc=801F3898 word=7C0803A6 op=mtspr */
        cpu->pc = 0x801F3898u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801F389C: {
        /* @nimbus pc=801F389C word=4E800021 op=bclr */
        cpu->pc = 0x801F389Cu;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x801F38A0u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_801F38A0: {
        /* @nimbus pc=801F38A0 word=93A10008 op=stw */
        cpu->pc = 0x801F38A0u;
        n_downcount -= 5;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801F38A4: {
        /* @nimbus pc=801F38A4 word=38600000 op=addi */
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_3 = v0;
    }
    n_801F38A8: {
        /* @nimbus pc=801F38A8 word=FC1FC800 op=fcmpu */
        cpu->pc = 0x801F38A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_31;
        const f64 v2 = n_fpr_25;
        cpu->gpr[3] = n_gpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_29 = cpu->fpr[29];
        n_fpr_30 = cpu->fpr[30];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801F38AC: {
        /* @nimbus pc=801F38AC word=4C620382 op=cror */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = ((v0 & 0xEFFFFFFFu) | ((((v0 >> 0x1Du) & 0x1u) | ((v0 >> 0x1Fu) & 0x1u)) << 0x1Cu));
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801F38B0: {
        /* @nimbus pc=801F38B0 word=41830014 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801F38C4;
        }
    }
    n_801F38B4: {
        /* @nimbus pc=801F38B4 word=7F83E378 op=or */
        n_downcount -= 4;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801F38B8: {
        /* @nimbus pc=801F38B8 word=7FE4FB78 op=or */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_801F38BC: {
        /* @nimbus pc=801F38BC word=38A10008 op=addi */
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_5 = v1;
        cpu->gpr[5] = n_gpr_5;
    }
    n_801F38C0: {
        /* @nimbus pc=801F38C0 word=48000119 op=b */
        n_lr = 0x801F38C4u;
        cpu->lr = n_lr;
        cpu->pc = 0x801F39D8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801F38C4: {
        /* @nimbus pc=801F38C4 word=70600004 op=andi. */
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 & 0x4u);
        n_gpr_0 = v1;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_801F38C8: {
        /* @nimbus pc=801F38C8 word=40820038 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            cpu->gpr[0] = n_gpr_0;
            goto n_801F3900;
        }
    }
    n_801F38CC: {
        /* @nimbus pc=801F38CC word=FC1DF000 op=fcmpu */
        cpu->pc = 0x801F38CCu;
        n_downcount -= 3;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_29;
        const f64 v2 = n_fpr_30;
        cpu->gpr[0] = n_gpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_26 = cpu->fpr[26];
        n_fpr_29 = cpu->fpr[29];
        n_fpr_31 = cpu->fpr[31];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801F38D0: {
        /* @nimbus pc=801F38D0 word=4C620B82 op=cror */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = ((v0 & 0xEFFFFFFFu) | ((((v0 >> 0x1Du) & 0x1u) | ((v0 >> 0x1Eu) & 0x1u)) << 0x1Cu));
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801F38D4: {
        /* @nimbus pc=801F38D4 word=4183000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801F38E0;
        }
    }
    n_801F38D8: {
        /* @nimbus pc=801F38D8 word=70690002 op=andi. */
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 & 0x2u);
        n_gpr_9 = v1;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_801F38DC: {
        /* @nimbus pc=801F38DC word=41820024 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801F3900;
        }
    }
    n_801F38E0: {
        /* @nimbus pc=801F38E0 word=901F018C op=stw */
        cpu->pc = 0x801F38E0u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x18Cu);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801F38E4: {
        /* @nimbus pc=801F38E4 word=80A10008 op=lwz */
        cpu->pc = 0x801F38E4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_5 = v2;
    }
    n_801F38E8: {
        /* @nimbus pc=801F38E8 word=2C050000 op=cmpi */
        const u32 v0 = n_gpr_5;
        cpu->gpr[5] = n_gpr_5;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801F38EC: {
        /* @nimbus pc=801F38EC word=41820080 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801F396C;
        }
    }
    n_801F38F0: {
        /* @nimbus pc=801F38F0 word=7F83E378 op=or */
        n_downcount -= 3;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801F38F4: {
        /* @nimbus pc=801F38F4 word=7FE4FB78 op=or */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_801F38F8: {
        /* @nimbus pc=801F38F8 word=4800152D op=b */
        n_lr = 0x801F38FCu;
        cpu->lr = n_lr;
        cpu->pc = 0x801F4E24u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801F38FC: {
        /* @nimbus pc=801F38FC word=48000070 op=b */
        n_downcount -= 1;
        goto n_801F396C;
    }
    n_801F3900: {
        /* @nimbus pc=801F3900 word=EC1EE028 op=fsubs */
        cpu->pc = 0x801F3900u;
        n_downcount -= 3;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x1Eu, 0x1Cu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_23 = cpu->fpr[23];
    }
    n_801F3904: {
        /* @nimbus pc=801F3904 word=FC00B800 op=fcmpu */
        cpu->pc = 0x801F3904u;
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
        const f64 v2 = n_fpr_23;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_29 = cpu->fpr[29];
        n_fpr_31 = cpu->fpr[31];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801F3908: {
        /* @nimbus pc=801F3908 word=41810044 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_801F394C;
        }
    }
    n_801F390C: {
        /* @nimbus pc=801F390C word=813F0034 op=lwz */
        cpu->pc = 0x801F390Cu;
        n_downcount -= 9;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x34u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801F3910: {
        /* @nimbus pc=801F3910 word=FC20F890 op=fmr */
        cpu->pc = 0x801F3910u;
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
        const f64 v1 = n_fpr_31;
        n_fpr_1 = v1;
        cpu->fpr[1] = n_fpr_1;
    }
    n_801F3914: {
        /* @nimbus pc=801F3914 word=93BF018C op=stw */
        cpu->pc = 0x801F3914u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x18Cu);
        const u32 v2 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801F3918: {
        /* @nimbus pc=801F3918 word=800900E4 op=lwz */
        cpu->pc = 0x801F3918u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xE4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801F391C: {
        /* @nimbus pc=801F391C word=A86900E0 op=lha */
        cpu->pc = 0x801F391Cu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xE0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_801F3920: {
        /* @nimbus pc=801F3920 word=7C0803A6 op=mtspr */
        cpu->pc = 0x801F3920u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801F3924: {
        /* @nimbus pc=801F3924 word=7C7F1A14 op=add */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801F3928: {
        /* @nimbus pc=801F3928 word=4E800021 op=bclr */
        cpu->pc = 0x801F3928u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x801F392Cu;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_801F392C: {
        /* @nimbus pc=801F392C word=813F0034 op=lwz */
        cpu->pc = 0x801F392Cu;
        n_downcount -= 8;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x34u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801F3930: {
        /* @nimbus pc=801F3930 word=EC3AE828 op=fsubs */
        cpu->pc = 0x801F3930u;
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
        cpu->gpr[9] = n_gpr_9;
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x1u, 0x1Au, 0x1Du);
    }
    n_801F3934: {
        /* @nimbus pc=801F3934 word=A86900E8 op=lha */
        cpu->pc = 0x801F3934u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xE8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_801F3938: {
        /* @nimbus pc=801F3938 word=800900EC op=lwz */
        cpu->pc = 0x801F3938u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xECu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801F393C: {
        /* @nimbus pc=801F393C word=7C7F1A14 op=add */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801F3940: {
        /* @nimbus pc=801F3940 word=7C0803A6 op=mtspr */
        cpu->pc = 0x801F3940u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801F3944: {
        /* @nimbus pc=801F3944 word=4E800021 op=bclr */
        cpu->pc = 0x801F3944u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x801F3948u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_801F3948: {
        /* @nimbus pc=801F3948 word=48000054 op=b */
        n_downcount -= 1;
        goto n_801F399C;
    }
    n_801F394C: {
        /* @nimbus pc=801F394C word=70600004 op=andi. */
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 & 0x4u);
        n_gpr_0 = v1;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_801F3950: {
        /* @nimbus pc=801F3950 word=4182000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801F395C;
        }
    }
    n_801F3954: {
        /* @nimbus pc=801F3954 word=FFC0E890 op=fmr */
        cpu->pc = 0x801F3954u;
        n_downcount -= 2;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_29;
        n_fpr_30 = v1;
        cpu->fpr[30] = n_fpr_30;
    }
    n_801F3958: {
        /* @nimbus pc=801F3958 word=48000008 op=b */
        goto n_801F3960;
    }
    n_801F395C: {
        /* @nimbus pc=801F395C word=FF80E890 op=fmr */
        cpu->pc = 0x801F395Cu;
        n_downcount -= 1;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_29;
        n_fpr_28 = v1;
        cpu->fpr[28] = n_fpr_28;
    }
    n_801F3960: {
        /* @nimbus pc=801F3960 word=EC1CF02A op=fadds */
        cpu->pc = 0x801F3960u;
        n_downcount -= 3;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x1Cu, 0x1Eu);
    }
    n_801F3964: {
        /* @nimbus pc=801F3964 word=EFA00632 op=fmuls */
        cpu->pc = 0x801F3964u;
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
        nimbus_ppc_fmuls(cpu, 0x1Du, 0x0u, 0x18u);
    }
    n_801F3968: {
        /* @nimbus pc=801F3968 word=4BFFFF18 op=b */
        const s64 v0 = n_downcount;
        if ((v0 <= (-256ll))) {
            cpu->pc = 0x801F3880u;
            cpu->downcount = n_downcount;
            return;
        }
        goto n_801F3880;
    }
    n_801F396C: {
        /* @nimbus pc=801F396C word=813F0034 op=lwz */
        cpu->pc = 0x801F396Cu;
        n_downcount -= 8;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x34u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801F3970: {
        /* @nimbus pc=801F3970 word=FC20F890 op=fmr */
        cpu->pc = 0x801F3970u;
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
        const f64 v1 = n_fpr_31;
        n_fpr_1 = v1;
        cpu->fpr[1] = n_fpr_1;
    }
    n_801F3974: {
        /* @nimbus pc=801F3974 word=A86900E0 op=lha */
        cpu->pc = 0x801F3974u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xE0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_801F3978: {
        /* @nimbus pc=801F3978 word=800900E4 op=lwz */
        cpu->pc = 0x801F3978u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xE4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801F397C: {
        /* @nimbus pc=801F397C word=7C7F1A14 op=add */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801F3980: {
        /* @nimbus pc=801F3980 word=7C0803A6 op=mtspr */
        cpu->pc = 0x801F3980u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801F3984: {
        /* @nimbus pc=801F3984 word=4E800021 op=bclr */
        cpu->pc = 0x801F3984u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x801F3988u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_801F3988: {
        /* @nimbus pc=801F3988 word=FC1DD000 op=fcmpu */
        cpu->pc = 0x801F3988u;
        n_downcount -= 2;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_29;
        const f64 v2 = n_fpr_26;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_29 = cpu->fpr[29];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801F398C: {
        /* @nimbus pc=801F398C word=4180FE9C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->pc = 0x801F3828u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_801F3828;
        }
    }
    n_801F3990: {
        /* @nimbus pc=801F3990 word=83DE0014 op=lwz */
        cpu->pc = 0x801F3990u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = (v0 + 0x14u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_30 = v2;
    }
    n_801F3994: {
        /* @nimbus pc=801F3994 word=2C1E0000 op=cmpi */
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801F3998: {
        /* @nimbus pc=801F3998 word=4082FE38 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[24] = n_gpr_24;
                cpu->gpr[25] = n_gpr_25;
                cpu->gpr[26] = n_gpr_26;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[30] = n_gpr_30;
                cpu->pc = 0x801F37D0u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_801F37D0;
        } else {
            cpu->gpr[24] = n_gpr_24;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[30] = n_gpr_30;
        }
    }
    n_801F399C: {
        /* @nimbus pc=801F399C word=80010084 op=lwz */
        cpu->pc = 0x801F399Cu;
        n_downcount -= 26;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x84u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801F39A0: {
        /* @nimbus pc=801F39A0 word=7C0803A6 op=mtspr */
        cpu->pc = 0x801F39A0u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801F39A4: {
        /* @nimbus pc=801F39A4 word=BB010010 op=lmw */
        cpu->pc = 0x801F39A4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x10u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_24 = v2;
        cpu->gpr[24] = n_gpr_24;
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_25 = v3;
        cpu->gpr[25] = n_gpr_25;
        u64 n_tx_v4;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        n_gpr_26 = v4;
        cpu->gpr[26] = n_gpr_26;
        u64 n_tx_v5;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, &n_tx_v5)) return;
        const u32 v5 = (u32)n_tx_v5;
        n_gpr_27 = v5;
        cpu->gpr[27] = n_gpr_27;
        u64 n_tx_v6;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x10u), 4u, &n_tx_v6)) return;
        const u32 v6 = (u32)n_tx_v6;
        n_gpr_28 = v6;
        cpu->gpr[28] = n_gpr_28;
        u64 n_tx_v7;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x14u), 4u, &n_tx_v7)) return;
        const u32 v7 = (u32)n_tx_v7;
        n_gpr_29 = v7;
        cpu->gpr[29] = n_gpr_29;
        u64 n_tx_v8;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x18u), 4u, &n_tx_v8)) return;
        const u32 v8 = (u32)n_tx_v8;
        n_gpr_30 = v8;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v9;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x1Cu), 4u, &n_tx_v9)) return;
        const u32 v9 = (u32)n_tx_v9;
        n_gpr_31 = v9;
        cpu->gpr[31] = n_gpr_31;
    }
    n_801F39A8: {
        /* @nimbus pc=801F39A8 word=CAC10030 op=lfd */
        cpu->pc = 0x801F39A8u;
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
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_22 = nimbus_f64_from_bits(v3);
        cpu->fpr[22] = n_fpr_22;
    }
    n_801F39AC: {
        /* @nimbus pc=801F39AC word=CAE10038 op=lfd */
        cpu->pc = 0x801F39ACu;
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
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_23 = nimbus_f64_from_bits(v3);
        cpu->fpr[23] = n_fpr_23;
    }
    n_801F39B0: {
        /* @nimbus pc=801F39B0 word=CB010040 op=lfd */
        cpu->pc = 0x801F39B0u;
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
        const u32 v2 = (v1 + 0x40u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_24 = nimbus_f64_from_bits(v3);
        cpu->fpr[24] = n_fpr_24;
    }
    n_801F39B4: {
        /* @nimbus pc=801F39B4 word=CB210048 op=lfd */
        cpu->pc = 0x801F39B4u;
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
        const u32 v2 = (v1 + 0x48u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_25 = nimbus_f64_from_bits(v3);
        cpu->fpr[25] = n_fpr_25;
    }
    n_801F39B8: {
        /* @nimbus pc=801F39B8 word=CB410050 op=lfd */
        cpu->pc = 0x801F39B8u;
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
        const u32 v2 = (v1 + 0x50u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_26 = nimbus_f64_from_bits(v3);
        cpu->fpr[26] = n_fpr_26;
    }
    n_801F39BC: {
        /* @nimbus pc=801F39BC word=CB610058 op=lfd */
        cpu->pc = 0x801F39BCu;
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
        const u32 v2 = (v1 + 0x58u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_27 = nimbus_f64_from_bits(v3);
        cpu->fpr[27] = n_fpr_27;
    }
    n_801F39C0: {
        /* @nimbus pc=801F39C0 word=CB810060 op=lfd */
        cpu->pc = 0x801F39C0u;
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
        const u32 v2 = (v1 + 0x60u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_28 = nimbus_f64_from_bits(v3);
        cpu->fpr[28] = n_fpr_28;
    }
    n_801F39C4: {
        /* @nimbus pc=801F39C4 word=CBA10068 op=lfd */
        cpu->pc = 0x801F39C4u;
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
        const u32 v2 = (v1 + 0x68u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_29 = nimbus_f64_from_bits(v3);
        cpu->fpr[29] = n_fpr_29;
    }
    n_801F39C8: {
        /* @nimbus pc=801F39C8 word=CBC10070 op=lfd */
        cpu->pc = 0x801F39C8u;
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
        const u32 v2 = (v1 + 0x70u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_30 = nimbus_f64_from_bits(v3);
        cpu->fpr[30] = n_fpr_30;
    }
    n_801F39CC: {
        /* @nimbus pc=801F39CC word=CBE10078 op=lfd */
        cpu->pc = 0x801F39CCu;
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
        const u32 v2 = (v1 + 0x78u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_31 = nimbus_f64_from_bits(v3);
        cpu->fpr[31] = n_fpr_31;
    }
    n_801F39D0: {
        /* @nimbus pc=801F39D0 word=38210080 op=addi */
        cpu->pc = 0x801F39D0u;
        const u32 v0 = n_gpr_1;
        cpu->gpr[1] = n_gpr_1;
        const u32 v1 = (v0 + 0x80u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_801F39D4: {
        /* @nimbus pc=801F39D4 word=4E800020 op=bclr */
        cpu->pc = 0x801F39D4u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x801F39D8u;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x801F3864u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_24 = cpu->gpr[24];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_801F3864;
        case 0x801F38A0u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_24 = cpu->gpr[24];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_31 = cpu->fpr[31];
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_801F38A0;
        case 0x801F38C4u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
            n_gpr_24 = cpu->gpr[24];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_30 = cpu->fpr[30];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_801F38C4;
        case 0x801F38FCu:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_24 = cpu->gpr[24];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_31 = cpu->fpr[31];
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_801F38FC;
        case 0x801F392Cu:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_31 = cpu->gpr[31];
            goto n_801F392C;
        case 0x801F3948u:
            n_gpr_1 = cpu->gpr[1];
            goto n_801F3948;
        case 0x801F3988u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_24 = cpu->gpr[24];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_29 = cpu->fpr[29];
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_801F3988;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_801F3778(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x801F3778u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801F3778_base(cpu);
        return;
    }
    nimbus_hand_br_func_801F3778(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801F3778_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

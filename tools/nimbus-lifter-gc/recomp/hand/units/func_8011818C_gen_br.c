#include "nimbus_hand.h"
/* Copyright (c) 2026 The Nimbus Project. All rights reserved.
 * Source fragment embedded by the own-IR hand generator, not an extra unit include.
 * Guest stores remain pending until every speculative path guard has succeeded.
 * Main-RAM accesses retain the published runtime's accessor/fault contract.
 */
#ifndef NIMBUS_HAND_TX_V2
#define NIMBUS_HAND_TX_V2
#define NIMBUS_HAND_TX2_STORES 256u
#ifndef NIMBUS_HAND_TX_AUDIT
#define NIMBUS_HAND_TX_AUDIT(cpu, accepted) ((void)0)
#endif
typedef struct {
    NimbusCPU cpu; /* First member: a CPU pointer can recover its enclosing frame. */
    unsigned count;
    bool failed;
    bool indirect;
    u32 indirect_target, indirect_return;
    fenv_t environment;
    struct { u32 address, size; u64 value; } stores[NIMBUS_HAND_TX2_STORES];
} NimbusHandTx2;

static inline __attribute__((unused)) bool nimbus_hand_tx2_begin(NimbusHandTx2 *tx, const NimbusCPU *cpu) {
    if (NIMBUS_HAND_FORCE_FALLBACK || !cpu->ram || cpu->exception ||
            !(cpu->msr & NIMBUS_MSR_FP) || nimbus_ppc_mem_write_journal || cpu->ram_write_counter)
        return false;
    if (fegetenv(&tx->environment)) return false;
    memcpy(&tx->cpu, cpu, sizeof(tx->cpu));
    tx->count = 0; tx->failed = false; tx->indirect = false;
    return true;
}

static inline __attribute__((unused)) bool nimbus_hand_tx2_span(const NimbusHandTx2 *tx, u32 address, u32 size) {
    const u32 offset = nimbus_ppc_ram_offset(address);
    return (size == 1u || size == 2u || size == 4u || size == 8u) &&
           !(address & (size - 1u)) && size <= tx->cpu.ram_size &&
           offset <= tx->cpu.ram_size - size && offset <= NIMBUS_FIXED_RAM_SIZE - size;
}

static inline __attribute__((unused)) bool nimbus_hand_tx2_read(NimbusHandTx2 *tx, u32 address, u32 size, u64 *result) {
    if (!nimbus_hand_tx2_span(tx, address, size)) { tx->failed = true; return false; }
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

static inline __attribute__((unused)) bool nimbus_hand_tx2_write(NimbusHandTx2 *tx, u32 address, u32 size, u64 value) {
    if (!nimbus_hand_tx2_span(tx, address, size) || tx->count == NIMBUS_HAND_TX2_STORES) {
        tx->failed = true; return false;
    }
    tx->stores[tx->count].address = address;
    tx->stores[tx->count].size = size;
    tx->stores[tx->count].value = value;
    ++tx->count;
    return true;
}

static inline __attribute__((unused)) void nimbus_hand_tx2_commit(NimbusCPU *cpu, NimbusHandTx2 *tx) {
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

static inline __attribute__((unused)) void nimbus_hand_tx2_abort(NimbusHandTx2 *tx) {
    /* No guest CPU/RAM/GP writes have happened. Restore floating environment
     * before the base sees the entry state, including a late refusal. */
    (void)fesetenv(&tx->environment);
}
#endif

/* Nimbus 0.1.0; options c8fa508af5509e8248efbe2150e972a02566e189948317b5b86e3f5dc1f03723. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_8011818C(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_5 = cpu->gpr[5];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_10 = cpu->gpr[10];
    u32 n_gpr_11 = cpu->gpr[11];
    u32 n_gpr_13 = cpu->gpr[13];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_1 = cpu->fpr[1];
    f64 n_fpr_2 = cpu->fpr[2];
    f64 n_fpr_3 = cpu->fpr[3];
    f64 n_fpr_4 = cpu->fpr[4];
    f64 n_fpr_10 = cpu->fpr[10];
    f64 n_fpr_11 = cpu->fpr[11];
    f64 n_fpr_12 = cpu->fpr[12];
    f64 n_fpr_13 = cpu->fpr[13];
    f64 n_fpr_28 = cpu->fpr[28];
    f64 n_fpr_29 = cpu->fpr[29];
    f64 n_fpr_30 = cpu->fpr[30];
    f64 n_fpr_31 = cpu->fpr[31];
    f64 n_ps1_0 = cpu->ps1[0];
    f64 n_ps1_1 = cpu->ps1[1];
    f64 n_ps1_10 = cpu->ps1[10];
    f64 n_ps1_11 = cpu->ps1[11];
    f64 n_ps1_12 = cpu->ps1[12];
    f64 n_ps1_13 = cpu->ps1[13];
    u32 n_cr_0 = ((cpu->cr >> 28) & 15u);
    u32 n_cr_1 = ((cpu->cr >> 24) & 15u);
    u32 n_cr_2 = ((cpu->cr >> 20) & 15u);
    u32 n_cr_3 = ((cpu->cr >> 16) & 15u);
    u32 n_cr_4 = ((cpu->cr >> 12) & 15u);
    u32 n_cr_5 = ((cpu->cr >> 8) & 15u);
    u32 n_cr_6 = ((cpu->cr >> 4) & 15u);
    u32 n_cr_7 = ((cpu->cr >> 0) & 15u);
    u32 n_lr = cpu->lr;
    s64 n_downcount = cpu->downcount;
    switch (cpu->pc) {
        case 0x8011818Cu: goto n_8011818C;
        case 0x80118190u: goto n_80118190;
        case 0x80118194u: goto n_80118194;
        case 0x80118198u: goto n_80118198;
        case 0x8011819Cu: goto n_8011819C;
        case 0x801181A0u: goto n_801181A0;
        case 0x801181A4u: goto n_801181A4;
        case 0x801181A8u: goto n_801181A8;
        case 0x801181ACu: goto n_801181AC;
        case 0x801181B0u: goto n_801181B0;
        case 0x801181B4u: goto n_801181B4;
        case 0x801181B8u: goto n_801181B8;
        case 0x801181BCu: goto n_801181BC;
        case 0x801181C0u: goto n_801181C0;
        case 0x801181C4u: goto n_801181C4;
        case 0x801181C8u: goto n_801181C8;
        case 0x801181CCu: goto n_801181CC;
        case 0x801181D0u: goto n_801181D0;
        case 0x801181D4u: goto n_801181D4;
        case 0x801181D8u: goto n_801181D8;
        case 0x801181DCu: goto n_801181DC;
        case 0x801181E0u: goto n_801181E0;
        case 0x801181E4u: goto n_801181E4;
        case 0x801181E8u: goto n_801181E8;
        case 0x801181ECu: goto n_801181EC;
        case 0x801181F0u: goto n_801181F0;
        case 0x801181F4u: goto n_801181F4;
        case 0x801181F8u: goto n_801181F8;
        case 0x801181FCu: goto n_801181FC;
        case 0x80118200u: goto n_80118200;
        case 0x80118204u: goto n_80118204;
        case 0x80118208u: goto n_80118208;
        case 0x8011820Cu: goto n_8011820C;
        case 0x80118210u: goto n_80118210;
        case 0x80118214u: goto n_80118214;
        case 0x80118218u: goto n_80118218;
        case 0x8011821Cu: goto n_8011821C;
        case 0x80118220u: goto n_80118220;
        case 0x80118224u: goto n_80118224;
        case 0x80118228u: goto n_80118228;
        case 0x8011822Cu: goto n_8011822C;
        case 0x80118230u: goto n_80118230;
        case 0x80118234u: goto n_80118234;
        case 0x80118238u: goto n_80118238;
        case 0x8011823Cu: goto n_8011823C;
        case 0x80118240u: goto n_80118240;
        case 0x80118244u: goto n_80118244;
        case 0x80118248u: goto n_80118248;
        case 0x8011824Cu: goto n_8011824C;
        case 0x80118250u: goto n_80118250;
        case 0x80118254u: goto n_80118254;
        case 0x80118258u: goto n_80118258;
        case 0x8011825Cu: goto n_8011825C;
        case 0x80118260u: goto n_80118260;
        case 0x80118264u: goto n_80118264;
        case 0x80118268u: goto n_80118268;
        case 0x8011826Cu: goto n_8011826C;
        case 0x80118270u: goto n_80118270;
        case 0x80118274u: goto n_80118274;
        case 0x80118278u: goto n_80118278;
        case 0x8011827Cu: goto n_8011827C;
        case 0x80118280u: goto n_80118280;
        case 0x80118284u: goto n_80118284;
        case 0x80118288u: goto n_80118288;
        case 0x8011828Cu: goto n_8011828C;
        case 0x80118290u: goto n_80118290;
        case 0x80118294u: goto n_80118294;
        case 0x80118298u: goto n_80118298;
        case 0x8011829Cu: goto n_8011829C;
        case 0x801182A0u: goto n_801182A0;
        case 0x801182A4u: goto n_801182A4;
        case 0x801182A8u: goto n_801182A8;
        case 0x801182ACu: goto n_801182AC;
        case 0x801182B0u: goto n_801182B0;
        case 0x801182B4u: goto n_801182B4;
        case 0x801182B8u: goto n_801182B8;
        case 0x801182BCu: goto n_801182BC;
        case 0x801182C0u: goto n_801182C0;
        case 0x801182C4u: goto n_801182C4;
        case 0x801182C8u: goto n_801182C8;
        case 0x801182CCu: goto n_801182CC;
        case 0x801182D0u: goto n_801182D0;
        case 0x801182D4u: goto n_801182D4;
        case 0x801182D8u: goto n_801182D8;
        case 0x801182DCu: goto n_801182DC;
        case 0x801182E0u: goto n_801182E0;
        case 0x801182E4u: goto n_801182E4;
        case 0x801182E8u: goto n_801182E8;
        case 0x801182ECu: goto n_801182EC;
        case 0x801182F0u: goto n_801182F0;
        case 0x801182F4u: goto n_801182F4;
        case 0x801182F8u: goto n_801182F8;
        case 0x801182FCu: goto n_801182FC;
        case 0x80118300u: goto n_80118300;
        case 0x80118304u: goto n_80118304;
        case 0x80118308u: goto n_80118308;
        case 0x8011830Cu: goto n_8011830C;
        case 0x80118310u: goto n_80118310;
        case 0x80118314u: goto n_80118314;
        case 0x80118318u: goto n_80118318;
        case 0x8011831Cu: goto n_8011831C;
        case 0x80118320u: goto n_80118320;
        case 0x80118324u: goto n_80118324;
        case 0x80118328u: goto n_80118328;
        case 0x8011832Cu: goto n_8011832C;
        case 0x80118330u: goto n_80118330;
        case 0x80118334u: goto n_80118334;
        case 0x80118338u: goto n_80118338;
        case 0x8011833Cu: goto n_8011833C;
        case 0x80118340u: goto n_80118340;
        case 0x80118344u: goto n_80118344;
        case 0x80118348u: goto n_80118348;
        case 0x8011834Cu: goto n_8011834C;
        case 0x80118350u: goto n_80118350;
        case 0x80118354u: goto n_80118354;
        case 0x80118358u: goto n_80118358;
        case 0x8011835Cu: goto n_8011835C;
        case 0x80118360u: goto n_80118360;
        case 0x80118364u: goto n_80118364;
        case 0x80118368u: goto n_80118368;
        case 0x8011836Cu: goto n_8011836C;
        case 0x80118370u: goto n_80118370;
        case 0x80118374u: goto n_80118374;
        case 0x80118378u: goto n_80118378;
        case 0x8011837Cu: goto n_8011837C;
        case 0x80118380u: goto n_80118380;
        case 0x80118384u: goto n_80118384;
        case 0x80118388u: goto n_80118388;
        case 0x8011838Cu: goto n_8011838C;
        case 0x80118390u: goto n_80118390;
        case 0x80118394u: goto n_80118394;
        case 0x80118398u: goto n_80118398;
        case 0x8011839Cu: goto n_8011839C;
        case 0x801183A0u: goto n_801183A0;
        case 0x801183A4u: goto n_801183A4;
        case 0x801183A8u: goto n_801183A8;
        case 0x801183ACu: goto n_801183AC;
        case 0x801183B0u: goto n_801183B0;
        case 0x801183B4u: goto n_801183B4;
        case 0x801183B8u: goto n_801183B8;
        case 0x801183BCu: goto n_801183BC;
        case 0x801183C0u: goto n_801183C0;
        case 0x801183C4u: goto n_801183C4;
        case 0x801183C8u: goto n_801183C8;
        case 0x801183CCu: goto n_801183CC;
        case 0x801183D0u: goto n_801183D0;
        case 0x801183D4u: goto n_801183D4;
        case 0x801183D8u: goto n_801183D8;
        case 0x801183DCu: goto n_801183DC;
        case 0x801183E0u: goto n_801183E0;
        case 0x801183E4u: goto n_801183E4;
        case 0x801183E8u: goto n_801183E8;
        case 0x801183ECu: goto n_801183EC;
        case 0x801183F0u: goto n_801183F0;
        case 0x801183F4u: goto n_801183F4;
        case 0x801183F8u: goto n_801183F8;
        case 0x801183FCu: goto n_801183FC;
        case 0x80118400u: goto n_80118400;
        case 0x80118404u: goto n_80118404;
        case 0x80118408u: goto n_80118408;
        case 0x8011840Cu: goto n_8011840C;
        case 0x80118410u: goto n_80118410;
        case 0x80118414u: goto n_80118414;
        case 0x80118418u: goto n_80118418;
        case 0x8011841Cu: goto n_8011841C;
        case 0x80118420u: goto n_80118420;
        case 0x80118424u: goto n_80118424;
        case 0x80118428u: goto n_80118428;
        case 0x8011842Cu: goto n_8011842C;
        case 0x80118430u: goto n_80118430;
        case 0x80118434u: goto n_80118434;
        case 0x80118438u: goto n_80118438;
        case 0x8011843Cu: goto n_8011843C;
        case 0x80118440u: goto n_80118440;
        case 0x80118444u: goto n_80118444;
        case 0x80118448u: goto n_80118448;
        case 0x8011844Cu: goto n_8011844C;
        case 0x80118450u: goto n_80118450;
        case 0x80118454u: goto n_80118454;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_8011818C: {
        /* @nimbus pc=8011818C word=9421FFC8 op=stwu */
        cpu->pc = 0x8011818Cu;
        n_downcount -= 17;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFFC8u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_80118190: {
        /* @nimbus pc=80118190 word=7C0802A6 op=mfspr */
        cpu->pc = 0x80118190u;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_80118194: {
        /* @nimbus pc=80118194 word=DB810018 op=stfd */
        cpu->pc = 0x80118194u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_28;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_80118198: {
        /* @nimbus pc=80118198 word=DBA10020 op=stfd */
        cpu->pc = 0x80118198u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_29;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_8011819C: {
        /* @nimbus pc=8011819C word=DBC10028 op=stfd */
        cpu->pc = 0x8011819Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0x28u);
        const f64 v3 = n_fpr_30;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801181A0: {
        /* @nimbus pc=801181A0 word=DBE10030 op=stfd */
        cpu->pc = 0x801181A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801181A4: {
        /* @nimbus pc=801181A4 word=9001003C op=stw */
        cpu->pc = 0x801181A4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801181A8: {
        /* @nimbus pc=801181A8 word=816D8300 op=lwz */
        cpu->pc = 0x801181A8u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8300u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801181AC: {
        /* @nimbus pc=801181AC word=38810008 op=addi */
        cpu->pc = 0x801181ACu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_801181B0: {
        /* @nimbus pc=801181B0 word=38A1000C op=addi */
        cpu->pc = 0x801181B0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_5 = v1;
        cpu->gpr[5] = n_gpr_5;
    }
    n_801181B4: {
        /* @nimbus pc=801181B4 word=812B019C op=lwz */
        cpu->pc = 0x801181B4u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x19Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801181B8: {
        /* @nimbus pc=801181B8 word=800900B4 op=lwz */
        cpu->pc = 0x801181B8u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xB4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801181BC: {
        /* @nimbus pc=801181BC word=A86900B0 op=lha */
        cpu->pc = 0x801181BCu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xB0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_801181C0: {
        /* @nimbus pc=801181C0 word=7C0803A6 op=mtspr */
        cpu->pc = 0x801181C0u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801181C4: {
        /* @nimbus pc=801181C4 word=7C6B1A14 op=add */
        cpu->pc = 0x801181C4u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801181C8: {
        /* @nimbus pc=801181C8 word=4E800021 op=bclr */
        cpu->pc = 0x801181C8u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->gpr[1] = n_gpr_1;
            n_lr = 0x801181CCu;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            if ((u32)(v1 - 0x801181CCu) > 0x26Cu) {
                ((NimbusHandTx2 *)cpu)->indirect = true;
                ((NimbusHandTx2 *)cpu)->indirect_target = v1;
                ((NimbusHandTx2 *)cpu)->indirect_return = 0x801181CCu;
            }
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_801181CC: {
        /* @nimbus pc=801181CC word=816D8300 op=lwz */
        cpu->pc = 0x801181CCu;
        n_downcount -= 8;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8300u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801181D0: {
        /* @nimbus pc=801181D0 word=812B019C op=lwz */
        cpu->pc = 0x801181D0u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x19Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801181D4: {
        /* @nimbus pc=801181D4 word=80090234 op=lwz */
        cpu->pc = 0x801181D4u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x234u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801181D8: {
        /* @nimbus pc=801181D8 word=A8690230 op=lha */
        cpu->pc = 0x801181D8u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x230u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_801181DC: {
        /* @nimbus pc=801181DC word=7C0803A6 op=mtspr */
        cpu->pc = 0x801181DCu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801181E0: {
        /* @nimbus pc=801181E0 word=7C6B1A14 op=add */
        cpu->pc = 0x801181E0u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801181E4: {
        /* @nimbus pc=801181E4 word=4E800021 op=bclr */
        cpu->pc = 0x801181E4u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->gpr[1] = n_gpr_1;
            n_lr = 0x801181E8u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            if ((u32)(v1 - 0x801181CCu) > 0x26Cu) {
                ((NimbusHandTx2 *)cpu)->indirect = true;
                ((NimbusHandTx2 *)cpu)->indirect_target = v1;
                ((NimbusHandTx2 *)cpu)->indirect_return = 0x801181E8u;
            }
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_801181E8: {
        /* @nimbus pc=801181E8 word=816D8300 op=lwz */
        cpu->pc = 0x801181E8u;
        n_downcount -= 15;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8300u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801181EC: {
        /* @nimbus pc=801181EC word=C0010008 op=lfs */
        cpu->pc = 0x801181ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801181F0: {
        /* @nimbus pc=801181F0 word=C1AB0034 op=lfs */
        cpu->pc = 0x801181F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801181F4: {
        /* @nimbus pc=801181F4 word=C18B003C op=lfs */
        cpu->pc = 0x801181F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801181F8: {
        /* @nimbus pc=801181F8 word=EC210372 op=fmuls */
        cpu->pc = 0x801181F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0xDu);
    }
    n_801181FC: {
        /* @nimbus pc=801181FC word=EC210332 op=fmuls */
        cpu->pc = 0x801181FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0xCu);
    }
    n_80118200: {
        /* @nimbus pc=80118200 word=EC000828 op=fsubs */
        cpu->pc = 0x80118200u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x1u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_80118204: {
        /* @nimbus pc=80118204 word=D0010008 op=stfs */
        cpu->pc = 0x80118204u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80118208: {
        /* @nimbus pc=80118208 word=812B019C op=lwz */
        cpu->pc = 0x80118208u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x19Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8011820C: {
        /* @nimbus pc=8011820C word=8009023C op=lwz */
        cpu->pc = 0x8011820Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x23Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80118210: {
        /* @nimbus pc=80118210 word=A8690238 op=lha */
        cpu->pc = 0x80118210u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x238u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_80118214: {
        /* @nimbus pc=80118214 word=7C0803A6 op=mtspr */
        cpu->pc = 0x80118214u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_80118218: {
        /* @nimbus pc=80118218 word=7C6B1A14 op=add */
        cpu->pc = 0x80118218u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8011821C: {
        /* @nimbus pc=8011821C word=4E800021 op=bclr */
        cpu->pc = 0x8011821Cu;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x80118220u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            if ((u32)(v1 - 0x801181CCu) > 0x26Cu) {
                ((NimbusHandTx2 *)cpu)->indirect = true;
                ((NimbusHandTx2 *)cpu)->indirect_target = v1;
                ((NimbusHandTx2 *)cpu)->indirect_return = 0x80118220u;
            }
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_80118220: {
        /* @nimbus pc=80118220 word=812D8300 op=lwz */
        cpu->pc = 0x80118220u;
        n_downcount -= 18;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8300u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80118224: {
        /* @nimbus pc=80118224 word=38810010 op=addi */
        cpu->pc = 0x80118224u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x10u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80118228: {
        /* @nimbus pc=80118228 word=C001000C op=lfs */
        cpu->pc = 0x80118228u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_8011822C: {
        /* @nimbus pc=8011822C word=38A10014 op=addi */
        cpu->pc = 0x8011822Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x14u);
        n_gpr_5 = v1;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80118230: {
        /* @nimbus pc=80118230 word=C1A90038 op=lfs */
        cpu->pc = 0x80118230u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80118234: {
        /* @nimbus pc=80118234 word=C1890040 op=lfs */
        cpu->pc = 0x80118234u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x40u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80118238: {
        /* @nimbus pc=80118238 word=EC210372 op=fmuls */
        cpu->pc = 0x80118238u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0xDu);
    }
    n_8011823C: {
        /* @nimbus pc=8011823C word=816D8308 op=lwz */
        cpu->pc = 0x8011823Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8308u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_80118240: {
        /* @nimbus pc=80118240 word=EC210332 op=fmuls */
        cpu->pc = 0x80118240u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0xCu);
    }
    n_80118244: {
        /* @nimbus pc=80118244 word=EC000828 op=fsubs */
        cpu->pc = 0x80118244u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x1u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_80118248: {
        /* @nimbus pc=80118248 word=D001000C op=stfs */
        cpu->pc = 0x80118248u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8011824C: {
        /* @nimbus pc=8011824C word=812B019C op=lwz */
        cpu->pc = 0x8011824Cu;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x19Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80118250: {
        /* @nimbus pc=80118250 word=800900B4 op=lwz */
        cpu->pc = 0x80118250u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xB4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80118254: {
        /* @nimbus pc=80118254 word=A86900B0 op=lha */
        cpu->pc = 0x80118254u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xB0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_80118258: {
        /* @nimbus pc=80118258 word=7C0803A6 op=mtspr */
        cpu->pc = 0x80118258u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_8011825C: {
        /* @nimbus pc=8011825C word=7C6B1A14 op=add */
        cpu->pc = 0x8011825Cu;
        const u32 v0 = n_gpr_11;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80118260: {
        /* @nimbus pc=80118260 word=4E800021 op=bclr */
        cpu->pc = 0x80118260u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x80118264u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            if ((u32)(v1 - 0x801181CCu) > 0x26Cu) {
                ((NimbusHandTx2 *)cpu)->indirect = true;
                ((NimbusHandTx2 *)cpu)->indirect_target = v1;
                ((NimbusHandTx2 *)cpu)->indirect_return = 0x80118264u;
            }
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_80118264: {
        /* @nimbus pc=80118264 word=816D8308 op=lwz */
        cpu->pc = 0x80118264u;
        n_downcount -= 8;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8308u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_80118268: {
        /* @nimbus pc=80118268 word=812B019C op=lwz */
        cpu->pc = 0x80118268u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x19Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8011826C: {
        /* @nimbus pc=8011826C word=80090234 op=lwz */
        cpu->pc = 0x8011826Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x234u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80118270: {
        /* @nimbus pc=80118270 word=A8690230 op=lha */
        cpu->pc = 0x80118270u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x230u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_80118274: {
        /* @nimbus pc=80118274 word=7C0803A6 op=mtspr */
        cpu->pc = 0x80118274u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_80118278: {
        /* @nimbus pc=80118278 word=7C6B1A14 op=add */
        cpu->pc = 0x80118278u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8011827C: {
        /* @nimbus pc=8011827C word=4E800021 op=bclr */
        cpu->pc = 0x8011827Cu;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x80118280u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            if ((u32)(v1 - 0x801181CCu) > 0x26Cu) {
                ((NimbusHandTx2 *)cpu)->indirect = true;
                ((NimbusHandTx2 *)cpu)->indirect_target = v1;
                ((NimbusHandTx2 *)cpu)->indirect_return = 0x80118280u;
            }
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_80118280: {
        /* @nimbus pc=80118280 word=816D8308 op=lwz */
        cpu->pc = 0x80118280u;
        n_downcount -= 15;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8308u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_80118284: {
        /* @nimbus pc=80118284 word=C0010010 op=lfs */
        cpu->pc = 0x80118284u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80118288: {
        /* @nimbus pc=80118288 word=C1AB0034 op=lfs */
        cpu->pc = 0x80118288u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8011828C: {
        /* @nimbus pc=8011828C word=C18B003C op=lfs */
        cpu->pc = 0x8011828Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80118290: {
        /* @nimbus pc=80118290 word=EC210372 op=fmuls */
        cpu->pc = 0x80118290u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0xDu);
    }
    n_80118294: {
        /* @nimbus pc=80118294 word=EC210332 op=fmuls */
        cpu->pc = 0x80118294u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0xCu);
    }
    n_80118298: {
        /* @nimbus pc=80118298 word=EC000828 op=fsubs */
        cpu->pc = 0x80118298u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x1u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_8011829C: {
        /* @nimbus pc=8011829C word=D0010010 op=stfs */
        cpu->pc = 0x8011829Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801182A0: {
        /* @nimbus pc=801182A0 word=812B019C op=lwz */
        cpu->pc = 0x801182A0u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x19Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801182A4: {
        /* @nimbus pc=801182A4 word=8009023C op=lwz */
        cpu->pc = 0x801182A4u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x23Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801182A8: {
        /* @nimbus pc=801182A8 word=A8690238 op=lha */
        cpu->pc = 0x801182A8u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x238u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_801182AC: {
        /* @nimbus pc=801182AC word=7C0803A6 op=mtspr */
        cpu->pc = 0x801182ACu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801182B0: {
        /* @nimbus pc=801182B0 word=7C6B1A14 op=add */
        cpu->pc = 0x801182B0u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801182B4: {
        /* @nimbus pc=801182B4 word=4E800021 op=bclr */
        cpu->pc = 0x801182B4u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x801182B8u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            if ((u32)(v1 - 0x801181CCu) > 0x26Cu) {
                ((NimbusHandTx2 *)cpu)->indirect = true;
                ((NimbusHandTx2 *)cpu)->indirect_target = v1;
                ((NimbusHandTx2 *)cpu)->indirect_return = 0x801182B8u;
            }
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_801182B8: {
        /* @nimbus pc=801182B8 word=816D8308 op=lwz */
        cpu->pc = 0x801182B8u;
        n_downcount -= 15;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8308u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801182BC: {
        /* @nimbus pc=801182BC word=C0010014 op=lfs */
        cpu->pc = 0x801182BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801182C0: {
        /* @nimbus pc=801182C0 word=C1AB0038 op=lfs */
        cpu->pc = 0x801182C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801182C4: {
        /* @nimbus pc=801182C4 word=C18B0040 op=lfs */
        cpu->pc = 0x801182C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x40u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801182C8: {
        /* @nimbus pc=801182C8 word=EC210372 op=fmuls */
        cpu->pc = 0x801182C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0xDu);
    }
    n_801182CC: {
        /* @nimbus pc=801182CC word=EC210332 op=fmuls */
        cpu->pc = 0x801182CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0xCu);
    }
    n_801182D0: {
        /* @nimbus pc=801182D0 word=EC000828 op=fsubs */
        cpu->pc = 0x801182D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x1u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801182D4: {
        /* @nimbus pc=801182D4 word=D0010014 op=stfs */
        cpu->pc = 0x801182D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x14u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801182D8: {
        /* @nimbus pc=801182D8 word=812B019C op=lwz */
        cpu->pc = 0x801182D8u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x19Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801182DC: {
        /* @nimbus pc=801182DC word=80090234 op=lwz */
        cpu->pc = 0x801182DCu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x234u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801182E0: {
        /* @nimbus pc=801182E0 word=A8690230 op=lha */
        cpu->pc = 0x801182E0u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x230u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_801182E4: {
        /* @nimbus pc=801182E4 word=7C0803A6 op=mtspr */
        cpu->pc = 0x801182E4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801182E8: {
        /* @nimbus pc=801182E8 word=7C6B1A14 op=add */
        cpu->pc = 0x801182E8u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801182EC: {
        /* @nimbus pc=801182EC word=4E800021 op=bclr */
        cpu->pc = 0x801182ECu;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x801182F0u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            if ((u32)(v1 - 0x801181CCu) > 0x26Cu) {
                ((NimbusHandTx2 *)cpu)->indirect = true;
                ((NimbusHandTx2 *)cpu)->indirect_target = v1;
                ((NimbusHandTx2 *)cpu)->indirect_return = 0x801182F0u;
            }
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_801182F0: {
        /* @nimbus pc=801182F0 word=806D8308 op=lwz */
        cpu->pc = 0x801182F0u;
        n_downcount -= 10;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8308u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_801182F4: {
        /* @nimbus pc=801182F4 word=8123019C op=lwz */
        cpu->pc = 0x801182F4u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x19Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801182F8: {
        /* @nimbus pc=801182F8 word=C0030034 op=lfs */
        cpu->pc = 0x801182F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801182FC: {
        /* @nimbus pc=801182FC word=A8090238 op=lha */
        cpu->pc = 0x801182FCu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x238u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_80118300: {
        /* @nimbus pc=80118300 word=8129023C op=lwz */
        cpu->pc = 0x80118300u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x23Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80118304: {
        /* @nimbus pc=80118304 word=EFC10032 op=fmuls */
        cpu->pc = 0x80118304u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[0] = n_gpr_0;
        cpu->gpr[3] = n_gpr_3;
        cpu->gpr[9] = n_gpr_9;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1Eu, 0x1u, 0x0u);
    }
    n_80118308: {
        /* @nimbus pc=80118308 word=7C630214 op=add */
        cpu->pc = 0x80118308u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8011830C: {
        /* @nimbus pc=8011830C word=7D2803A6 op=mtspr */
        cpu->pc = 0x8011830Cu;
        const u32 v0 = n_gpr_9;
        n_lr = v0;
    }
    n_80118310: {
        /* @nimbus pc=80118310 word=4E800021 op=bclr */
        cpu->pc = 0x80118310u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x80118314u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            if ((u32)(v1 - 0x801181CCu) > 0x26Cu) {
                ((NimbusHandTx2 *)cpu)->indirect = true;
                ((NimbusHandTx2 *)cpu)->indirect_target = v1;
                ((NimbusHandTx2 *)cpu)->indirect_return = 0x80118314u;
            }
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_80118314: {
        /* @nimbus pc=80118314 word=816D8300 op=lwz */
        cpu->pc = 0x80118314u;
        n_downcount -= 31;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8300u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_80118318: {
        /* @nimbus pc=80118318 word=814D8308 op=lwz */
        cpu->pc = 0x80118318u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8308u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_8011831C: {
        /* @nimbus pc=8011831C word=812B019C op=lwz */
        cpu->pc = 0x8011831Cu;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x19Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80118320: {
        /* @nimbus pc=80118320 word=C1A10010 op=lfs */
        cpu->pc = 0x80118320u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80118324: {
        /* @nimbus pc=80118324 word=80090234 op=lwz */
        cpu->pc = 0x80118324u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x234u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80118328: {
        /* @nimbus pc=80118328 word=A8690230 op=lha */
        cpu->pc = 0x80118328u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x230u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_8011832C: {
        /* @nimbus pc=8011832C word=C0010008 op=lfs */
        cpu->pc = 0x8011832Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80118330: {
        /* @nimbus pc=80118330 word=7C0803A6 op=mtspr */
        cpu->pc = 0x80118330u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_80118334: {
        /* @nimbus pc=80118334 word=7C6B1A14 op=add */
        cpu->pc = 0x80118334u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80118338: {
        /* @nimbus pc=80118338 word=C18A0038 op=lfs */
        cpu->pc = 0x80118338u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_8011833C: {
        /* @nimbus pc=8011833C word=EC006828 op=fsubs */
        cpu->pc = 0x8011833Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->lr = n_lr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0xDu);
    }
    n_80118340: {
        /* @nimbus pc=80118340 word=EFE10332 op=fmuls */
        cpu->pc = 0x80118340u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1Fu, 0x1u, 0xCu);
    }
    n_80118344: {
        /* @nimbus pc=80118344 word=EF80F024 op=fdivs */
        cpu->pc = 0x80118344u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fdivs(cpu, 0x1Cu, 0x0u, 0x1Eu);
        n_fpr_1 = cpu->fpr[1];
    }
    n_80118348: {
        /* @nimbus pc=80118348 word=4E800021 op=bclr */
        cpu->pc = 0x80118348u;
        const u32 v0 = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x8011834Cu;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            if ((u32)(v1 - 0x801181CCu) > 0x26Cu) {
                ((NimbusHandTx2 *)cpu)->indirect = true;
                ((NimbusHandTx2 *)cpu)->indirect_target = v1;
                ((NimbusHandTx2 *)cpu)->indirect_return = 0x8011834Cu;
            }
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_8011834C: {
        /* @nimbus pc=8011834C word=806D8300 op=lwz */
        cpu->pc = 0x8011834Cu;
        n_downcount -= 50;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8300u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_80118350: {
        /* @nimbus pc=80118350 word=C1410008 op=lfs */
        cpu->pc = 0x80118350u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80118354: {
        /* @nimbus pc=80118354 word=8123019C op=lwz */
        cpu->pc = 0x80118354u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x19Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80118358: {
        /* @nimbus pc=80118358 word=C1630034 op=lfs */
        cpu->pc = 0x80118358u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_8011835C: {
        /* @nimbus pc=8011835C word=A8090238 op=lha */
        cpu->pc = 0x8011835Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x238u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_80118360: {
        /* @nimbus pc=80118360 word=8129023C op=lwz */
        cpu->pc = 0x80118360u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x23Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80118364: {
        /* @nimbus pc=80118364 word=C1810010 op=lfs */
        cpu->pc = 0x80118364u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80118368: {
        /* @nimbus pc=80118368 word=7C630214 op=add */
        cpu->pc = 0x80118368u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8011836C: {
        /* @nimbus pc=8011836C word=C1A10014 op=lfs */
        cpu->pc = 0x8011836Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80118370: {
        /* @nimbus pc=80118370 word=7D2803A6 op=mtspr */
        cpu->pc = 0x80118370u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        n_lr = v0;
    }
    n_80118374: {
        /* @nimbus pc=80118374 word=C001000C op=lfs */
        cpu->pc = 0x80118374u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80118378: {
        /* @nimbus pc=80118378 word=EC2152FA op=fmadds */
        cpu->pc = 0x80118378u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_1;
        const f64 v2 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        cpu->lr = n_lr;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_1 = v4;
            cpu->fpr[1] = n_fpr_1;
            n_ps1_1 = v4;
            cpu->ps1[1] = n_ps1_1;
        }
    }
    n_8011837C: {
        /* @nimbus pc=8011837C word=EC216028 op=fsubs */
        cpu->pc = 0x8011837Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x1u, 0x1u, 0xCu);
    }
    n_80118380: {
        /* @nimbus pc=80118380 word=EC006828 op=fsubs */
        cpu->pc = 0x80118380u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0xDu);
    }
    n_80118384: {
        /* @nimbus pc=80118384 word=EFA1F024 op=fdivs */
        cpu->pc = 0x80118384u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fdivs(cpu, 0x1Du, 0x1u, 0x1Eu);
    }
    n_80118388: {
        /* @nimbus pc=80118388 word=EFC0F824 op=fdivs */
        cpu->pc = 0x80118388u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fdivs(cpu, 0x1Eu, 0x0u, 0x1Fu);
        n_fpr_1 = cpu->fpr[1];
    }
    n_8011838C: {
        /* @nimbus pc=8011838C word=4E800021 op=bclr */
        cpu->pc = 0x8011838Cu;
        const u32 v0 = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x80118390u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            if ((u32)(v1 - 0x801181CCu) > 0x26Cu) {
                ((NimbusHandTx2 *)cpu)->indirect = true;
                ((NimbusHandTx2 *)cpu)->indirect_target = v1;
                ((NimbusHandTx2 *)cpu)->indirect_return = 0x80118390u;
            }
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_80118390: {
        /* @nimbus pc=80118390 word=812D8300 op=lwz */
        cpu->pc = 0x80118390u;
        n_downcount -= 28;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8300u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80118394: {
        /* @nimbus pc=80118394 word=3D608032 op=addis */
        cpu->pc = 0x80118394u;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_11 = v0;
    }
    n_80118398: {
        /* @nimbus pc=80118398 word=C1A1000C op=lfs */
        cpu->pc = 0x80118398u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8011839C: {
        /* @nimbus pc=8011839C word=C0090038 op=lfs */
        cpu->pc = 0x8011839Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801183A0: {
        /* @nimbus pc=801183A0 word=C1410014 op=lfs */
        cpu->pc = 0x801183A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801183A4: {
        /* @nimbus pc=801183A4 word=C16B68F0 op=lfs */
        cpu->pc = 0x801183A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v2 = (v1 + 0x68F0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801183A8: {
        /* @nimbus pc=801183A8 word=C1810010 op=lfs */
        cpu->pc = 0x801183A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801183AC: {
        /* @nimbus pc=801183AC word=EC21683A op=fmadds */
        cpu->pc = 0x801183ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_1;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_1 = v4;
            cpu->fpr[1] = n_fpr_1;
            n_ps1_1 = v4;
            cpu->ps1[1] = n_ps1_1;
        }
    }
    n_801183B0: {
        /* @nimbus pc=801183B0 word=EC215028 op=fsubs */
        cpu->pc = 0x801183B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x1u, 0x1u, 0xAu);
    }
    n_801183B4: {
        /* @nimbus pc=801183B4 word=EC81F824 op=fdivs */
        cpu->pc = 0x801183B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fdivs(cpu, 0x4u, 0x1u, 0x1Fu);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
    }
    n_801183B8: {
        /* @nimbus pc=801183B8 word=FC0C5800 op=fcmpu */
        cpu->pc = 0x801183B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801183BC: {
        /* @nimbus pc=801183BC word=4182007C op=bc */
        cpu->pc = 0x801183BCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80118438;
        }
    }
    n_801183C0: {
        /* @nimbus pc=801183C0 word=FC0A5800 op=fcmpu */
        cpu->pc = 0x801183C0u;
        n_downcount -= 2;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_28 = cpu->fpr[28];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801183C4: {
        /* @nimbus pc=801183C4 word=41820074 op=bc */
        cpu->pc = 0x801183C4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80118438;
        }
    }
    n_801183C8: {
        /* @nimbus pc=801183C8 word=FC1C5800 op=fcmpu */
        cpu->pc = 0x801183C8u;
        n_downcount -= 3;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_28;
        const f64 v2 = n_fpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_11 = cpu->fpr[11];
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
    n_801183CC: {
        /* @nimbus pc=801183CC word=4C620B82 op=cror */
        cpu->pc = 0x801183CCu;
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
    n_801183D0: {
        /* @nimbus pc=801183D0 word=41830008 op=bc */
        cpu->pc = 0x801183D0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801183D8;
        }
    }
    n_801183D4: {
        /* @nimbus pc=801183D4 word=FF805890 op=fmr */
        cpu->pc = 0x801183D4u;
        n_downcount -= 1;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_11;
        n_fpr_28 = v1;
        cpu->fpr[28] = n_fpr_28;
    }
    n_801183D8: {
        /* @nimbus pc=801183D8 word=3D208032 op=addis */
        cpu->pc = 0x801183D8u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_801183DC: {
        /* @nimbus pc=801183DC word=C00968F4 op=lfs */
        cpu->pc = 0x801183DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x68F4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801183E0: {
        /* @nimbus pc=801183E0 word=FC1D0000 op=fcmpu */
        cpu->pc = 0x801183E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_29;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_11 = cpu->fpr[11];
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
    n_801183E4: {
        /* @nimbus pc=801183E4 word=4C620382 op=cror */
        cpu->pc = 0x801183E4u;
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
    n_801183E8: {
        /* @nimbus pc=801183E8 word=41830008 op=bc */
        cpu->pc = 0x801183E8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801183F0;
        }
    }
    n_801183EC: {
        /* @nimbus pc=801183EC word=FFA00090 op=fmr */
        cpu->pc = 0x801183ECu;
        n_downcount -= 1;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_29 = v1;
        cpu->fpr[29] = n_fpr_29;
    }
    n_801183F0: {
        /* @nimbus pc=801183F0 word=FC1E5800 op=fcmpu */
        cpu->pc = 0x801183F0u;
        n_downcount -= 3;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_30;
        const f64 v2 = n_fpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_4 = cpu->fpr[4];
        n_fpr_11 = cpu->fpr[11];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801183F4: {
        /* @nimbus pc=801183F4 word=4C620B82 op=cror */
        cpu->pc = 0x801183F4u;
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
    n_801183F8: {
        /* @nimbus pc=801183F8 word=41830008 op=bc */
        cpu->pc = 0x801183F8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80118400;
        }
    }
    n_801183FC: {
        /* @nimbus pc=801183FC word=FFC05890 op=fmr */
        cpu->pc = 0x801183FCu;
        n_downcount -= 1;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_11;
        n_fpr_30 = v1;
        cpu->fpr[30] = n_fpr_30;
    }
    n_80118400: {
        /* @nimbus pc=80118400 word=FC040000 op=fcmpu */
        cpu->pc = 0x80118400u;
        n_downcount -= 3;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_4;
        const f64 v2 = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_28 = cpu->fpr[28];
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
    n_80118404: {
        /* @nimbus pc=80118404 word=4C620382 op=cror */
        cpu->pc = 0x80118404u;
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
    n_80118408: {
        /* @nimbus pc=80118408 word=41830008 op=bc */
        cpu->pc = 0x80118408u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80118410;
        }
    }
    n_8011840C: {
        /* @nimbus pc=8011840C word=FC800090 op=fmr */
        cpu->pc = 0x8011840Cu;
        n_downcount -= 1;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_4 = v1;
        cpu->fpr[4] = n_fpr_4;
    }
    n_80118410: {
        /* @nimbus pc=80118410 word=806D8308 op=lwz */
        cpu->pc = 0x80118410u;
        n_downcount -= 11;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8308u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_80118414: {
        /* @nimbus pc=80118414 word=FC20E090 op=fmr */
        cpu->pc = 0x80118414u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_28;
        n_fpr_1 = v1;
        cpu->fpr[1] = n_fpr_1;
    }
    n_80118418: {
        /* @nimbus pc=80118418 word=FC40F090 op=fmr */
        cpu->pc = 0x80118418u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_30;
        n_fpr_2 = v1;
        cpu->fpr[2] = n_fpr_2;
    }
    n_8011841C: {
        /* @nimbus pc=8011841C word=8123019C op=lwz */
        cpu->pc = 0x8011841Cu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x19Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80118420: {
        /* @nimbus pc=80118420 word=FC60E890 op=fmr */
        cpu->pc = 0x80118420u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_29;
        n_fpr_3 = v1;
        cpu->fpr[3] = n_fpr_3;
    }
    n_80118424: {
        /* @nimbus pc=80118424 word=A80902D0 op=lha */
        cpu->pc = 0x80118424u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x2D0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_80118428: {
        /* @nimbus pc=80118428 word=812902D4 op=lwz */
        cpu->pc = 0x80118428u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x2D4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8011842C: {
        /* @nimbus pc=8011842C word=7C630214 op=add */
        cpu->pc = 0x8011842Cu;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80118430: {
        /* @nimbus pc=80118430 word=7D2803A6 op=mtspr */
        cpu->pc = 0x80118430u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        n_lr = v0;
    }
    n_80118434: {
        /* @nimbus pc=80118434 word=4E800021 op=bclr */
        cpu->pc = 0x80118434u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x80118438u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            if ((u32)(v1 - 0x801181CCu) > 0x26Cu) {
                ((NimbusHandTx2 *)cpu)->indirect = true;
                ((NimbusHandTx2 *)cpu)->indirect_target = v1;
                ((NimbusHandTx2 *)cpu)->indirect_return = 0x80118438u;
            }
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_80118438: {
        /* @nimbus pc=80118438 word=8001003C op=lwz */
        cpu->pc = 0x80118438u;
        n_downcount -= 9;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8011843C: {
        /* @nimbus pc=8011843C word=7C0803A6 op=mtspr */
        cpu->pc = 0x8011843Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_80118440: {
        /* @nimbus pc=80118440 word=CB810018 op=lfd */
        cpu->pc = 0x80118440u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_28 = nimbus_f64_from_bits(v3);
        cpu->fpr[28] = n_fpr_28;
    }
    n_80118444: {
        /* @nimbus pc=80118444 word=CBA10020 op=lfd */
        cpu->pc = 0x80118444u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_29 = nimbus_f64_from_bits(v3);
        cpu->fpr[29] = n_fpr_29;
    }
    n_80118448: {
        /* @nimbus pc=80118448 word=CBC10028 op=lfd */
        cpu->pc = 0x80118448u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_30 = nimbus_f64_from_bits(v3);
        cpu->fpr[30] = n_fpr_30;
    }
    n_8011844C: {
        /* @nimbus pc=8011844C word=CBE10030 op=lfd */
        cpu->pc = 0x8011844Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_31 = nimbus_f64_from_bits(v3);
        cpu->fpr[31] = n_fpr_31;
    }
    n_80118450: {
        /* @nimbus pc=80118450 word=38210038 op=addi */
        cpu->pc = 0x80118450u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_80118454: {
        /* @nimbus pc=80118454 word=4E800020 op=bclr */
        cpu->pc = 0x80118454u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x80118458u;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x801181CCu:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_13 = cpu->gpr[13];
            goto n_801181CC;
        case 0x801181E8u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_13 = cpu->gpr[13];
            goto n_801181E8;
        case 0x80118220u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_13 = cpu->gpr[13];
            goto n_80118220;
        case 0x80118264u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_13 = cpu->gpr[13];
            goto n_80118264;
        case 0x80118280u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_13 = cpu->gpr[13];
            goto n_80118280;
        case 0x801182B8u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_13 = cpu->gpr[13];
            goto n_801182B8;
        case 0x801182F0u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_13 = cpu->gpr[13];
            goto n_801182F0;
        case 0x80118314u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_13 = cpu->gpr[13];
            goto n_80118314;
        case 0x8011834Cu:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_13 = cpu->gpr[13];
            n_fpr_1 = cpu->fpr[1];
            goto n_8011834C;
        case 0x80118390u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_13 = cpu->gpr[13];
            n_fpr_1 = cpu->fpr[1];
            goto n_80118390;
        case 0x80118438u:
            n_gpr_1 = cpu->gpr[1];
            goto n_80118438;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_8011818C(NimbusCPU *cpu) {
    NimbusHandTx2 frame;
    if (cpu->pc != 0x8011818Cu || !nimbus_hand_tx2_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_8011818C_base(cpu);
        return;
    }
    nimbus_hand_br_func_8011818C(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx2_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_8011818C_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx2_commit(cpu, &frame);
    if (frame.indirect) NIMBUS_TEST_INDIRECT(frame.indirect_target, frame.indirect_return);
}

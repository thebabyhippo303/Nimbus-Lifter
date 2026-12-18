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

/* Nimbus 0.1.0; options 4037f497f090c6925af17aa86a4237c8e6e414d1f63b1624a14fddaa0d0fabb9. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_801DB778(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_5 = cpu->gpr[5];
    u32 n_gpr_6 = cpu->gpr[6];
    u32 n_gpr_8 = cpu->gpr[8];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_10 = cpu->gpr[10];
    u32 n_gpr_11 = cpu->gpr[11];
    u32 n_gpr_12 = cpu->gpr[12];
    u32 n_gpr_28 = cpu->gpr[28];
    u32 n_gpr_29 = cpu->gpr[29];
    u32 n_gpr_30 = cpu->gpr[30];
    u32 n_gpr_31 = cpu->gpr[31];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_10 = cpu->fpr[10];
    f64 n_fpr_11 = cpu->fpr[11];
    f64 n_fpr_12 = cpu->fpr[12];
    f64 n_fpr_13 = cpu->fpr[13];
    f64 n_ps1_0 = cpu->ps1[0];
    f64 n_ps1_13 = cpu->ps1[13];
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
        case 0x801DB778u: goto n_801DB778;
        case 0x801DB77Cu: goto n_801DB77C;
        case 0x801DB780u: goto n_801DB780;
        case 0x801DB784u: goto n_801DB784;
        case 0x801DB788u: goto n_801DB788;
        case 0x801DB78Cu: goto n_801DB78C;
        case 0x801DB790u: goto n_801DB790;
        case 0x801DB794u: goto n_801DB794;
        case 0x801DB798u: goto n_801DB798;
        case 0x801DB79Cu: goto n_801DB79C;
        case 0x801DB7A0u: goto n_801DB7A0;
        case 0x801DB7A4u: goto n_801DB7A4;
        case 0x801DB7A8u: goto n_801DB7A8;
        case 0x801DB7ACu: goto n_801DB7AC;
        case 0x801DB7B0u: goto n_801DB7B0;
        case 0x801DB7B4u: goto n_801DB7B4;
        case 0x801DB7B8u: goto n_801DB7B8;
        case 0x801DB7BCu: goto n_801DB7BC;
        case 0x801DB7C0u: goto n_801DB7C0;
        case 0x801DB7C4u: goto n_801DB7C4;
        case 0x801DB7C8u: goto n_801DB7C8;
        case 0x801DB7CCu: goto n_801DB7CC;
        case 0x801DB7D0u: goto n_801DB7D0;
        case 0x801DB7D4u: goto n_801DB7D4;
        case 0x801DB7D8u: goto n_801DB7D8;
        case 0x801DB7DCu: goto n_801DB7DC;
        case 0x801DB7E0u: goto n_801DB7E0;
        case 0x801DB7E4u: goto n_801DB7E4;
        case 0x801DB7E8u: goto n_801DB7E8;
        case 0x801DB7ECu: goto n_801DB7EC;
        case 0x801DB7F0u: goto n_801DB7F0;
        case 0x801DB7F4u: goto n_801DB7F4;
        case 0x801DB7F8u: goto n_801DB7F8;
        case 0x801DB7FCu: goto n_801DB7FC;
        case 0x801DB800u: goto n_801DB800;
        case 0x801DB804u: goto n_801DB804;
        case 0x801DB808u: goto n_801DB808;
        case 0x801DB80Cu: goto n_801DB80C;
        case 0x801DB810u: goto n_801DB810;
        case 0x801DB814u: goto n_801DB814;
        case 0x801DB818u: goto n_801DB818;
        case 0x801DB81Cu: goto n_801DB81C;
        case 0x801DB820u: goto n_801DB820;
        case 0x801DB824u: goto n_801DB824;
        case 0x801DB828u: goto n_801DB828;
        case 0x801DB82Cu: goto n_801DB82C;
        case 0x801DB830u: goto n_801DB830;
        case 0x801DB834u: goto n_801DB834;
        case 0x801DB838u: goto n_801DB838;
        case 0x801DB83Cu: goto n_801DB83C;
        case 0x801DB840u: goto n_801DB840;
        case 0x801DB844u: goto n_801DB844;
        case 0x801DB848u: goto n_801DB848;
        case 0x801DB84Cu: goto n_801DB84C;
        case 0x801DB850u: goto n_801DB850;
        case 0x801DB854u: goto n_801DB854;
        case 0x801DB858u: goto n_801DB858;
        case 0x801DB85Cu: goto n_801DB85C;
        case 0x801DB860u: goto n_801DB860;
        case 0x801DB864u: goto n_801DB864;
        case 0x801DB868u: goto n_801DB868;
        case 0x801DB86Cu: goto n_801DB86C;
        case 0x801DB870u: goto n_801DB870;
        case 0x801DB874u: goto n_801DB874;
        case 0x801DB878u: goto n_801DB878;
        case 0x801DB87Cu: goto n_801DB87C;
        case 0x801DB880u: goto n_801DB880;
        case 0x801DB884u: goto n_801DB884;
        case 0x801DB888u: goto n_801DB888;
        case 0x801DB88Cu: goto n_801DB88C;
        case 0x801DB890u: goto n_801DB890;
        case 0x801DB894u: goto n_801DB894;
        case 0x801DB898u: goto n_801DB898;
        case 0x801DB89Cu: goto n_801DB89C;
        case 0x801DB8A0u: goto n_801DB8A0;
        case 0x801DB8A4u: goto n_801DB8A4;
        case 0x801DB8A8u: goto n_801DB8A8;
        case 0x801DB8ACu: goto n_801DB8AC;
        case 0x801DB8B0u: goto n_801DB8B0;
        case 0x801DB8B4u: goto n_801DB8B4;
        case 0x801DB8B8u: goto n_801DB8B8;
        case 0x801DB8BCu: goto n_801DB8BC;
        case 0x801DB8C0u: goto n_801DB8C0;
        case 0x801DB8C4u: goto n_801DB8C4;
        case 0x801DB8C8u: goto n_801DB8C8;
        case 0x801DB8CCu: goto n_801DB8CC;
        case 0x801DB8D0u: goto n_801DB8D0;
        case 0x801DB8D4u: goto n_801DB8D4;
        case 0x801DB8D8u: goto n_801DB8D8;
        case 0x801DB8DCu: goto n_801DB8DC;
        case 0x801DB8E0u: goto n_801DB8E0;
        case 0x801DB8E4u: goto n_801DB8E4;
        case 0x801DB8E8u: goto n_801DB8E8;
        case 0x801DB8ECu: goto n_801DB8EC;
        case 0x801DB8F0u: goto n_801DB8F0;
        case 0x801DB8F4u: goto n_801DB8F4;
        case 0x801DB8F8u: goto n_801DB8F8;
        case 0x801DB8FCu: goto n_801DB8FC;
        case 0x801DB900u: goto n_801DB900;
        case 0x801DB904u: goto n_801DB904;
        case 0x801DB908u: goto n_801DB908;
        case 0x801DB90Cu: goto n_801DB90C;
        case 0x801DB910u: goto n_801DB910;
        case 0x801DB914u: goto n_801DB914;
        case 0x801DB918u: goto n_801DB918;
        case 0x801DB91Cu: goto n_801DB91C;
        case 0x801DB920u: goto n_801DB920;
        case 0x801DB924u: goto n_801DB924;
        case 0x801DB928u: goto n_801DB928;
        case 0x801DB92Cu: goto n_801DB92C;
        case 0x801DB930u: goto n_801DB930;
        case 0x801DB934u: goto n_801DB934;
        case 0x801DB938u: goto n_801DB938;
        case 0x801DB93Cu: goto n_801DB93C;
        case 0x801DB940u: goto n_801DB940;
        case 0x801DB944u: goto n_801DB944;
        case 0x801DB948u: goto n_801DB948;
        case 0x801DB94Cu: goto n_801DB94C;
        case 0x801DB950u: goto n_801DB950;
        case 0x801DB954u: goto n_801DB954;
        case 0x801DB958u: goto n_801DB958;
        case 0x801DB95Cu: goto n_801DB95C;
        case 0x801DB960u: goto n_801DB960;
        case 0x801DB964u: goto n_801DB964;
        case 0x801DB968u: goto n_801DB968;
        case 0x801DB96Cu: goto n_801DB96C;
        case 0x801DB970u: goto n_801DB970;
        case 0x801DB974u: goto n_801DB974;
        case 0x801DB978u: goto n_801DB978;
        case 0x801DB97Cu: goto n_801DB97C;
        case 0x801DB980u: goto n_801DB980;
        case 0x801DB984u: goto n_801DB984;
        case 0x801DB988u: goto n_801DB988;
        case 0x801DB98Cu: goto n_801DB98C;
        case 0x801DB990u: goto n_801DB990;
        case 0x801DB994u: goto n_801DB994;
        case 0x801DB998u: goto n_801DB998;
        case 0x801DB99Cu: goto n_801DB99C;
        case 0x801DB9A0u: goto n_801DB9A0;
        case 0x801DB9A4u: goto n_801DB9A4;
        case 0x801DB9A8u: goto n_801DB9A8;
        case 0x801DB9ACu: goto n_801DB9AC;
        case 0x801DB9B0u: goto n_801DB9B0;
        case 0x801DB9B4u: goto n_801DB9B4;
        case 0x801DB9B8u: goto n_801DB9B8;
        case 0x801DB9BCu: goto n_801DB9BC;
        case 0x801DB9C0u: goto n_801DB9C0;
        case 0x801DB9C4u: goto n_801DB9C4;
        case 0x801DB9C8u: goto n_801DB9C8;
        case 0x801DB9CCu: goto n_801DB9CC;
        case 0x801DB9D0u: goto n_801DB9D0;
        case 0x801DB9D4u: goto n_801DB9D4;
        case 0x801DB9D8u: goto n_801DB9D8;
        case 0x801DB9DCu: goto n_801DB9DC;
        case 0x801DB9E0u: goto n_801DB9E0;
        case 0x801DB9E4u: goto n_801DB9E4;
        case 0x801DB9E8u: goto n_801DB9E8;
        case 0x801DB9ECu: goto n_801DB9EC;
        case 0x801DB9F0u: goto n_801DB9F0;
        case 0x801DB9F4u: goto n_801DB9F4;
        case 0x801DB9F8u: goto n_801DB9F8;
        case 0x801DB9FCu: goto n_801DB9FC;
        case 0x801DBA00u: goto n_801DBA00;
        case 0x801DBA04u: goto n_801DBA04;
        case 0x801DBA08u: goto n_801DBA08;
        case 0x801DBA0Cu: goto n_801DBA0C;
        case 0x801DBA10u: goto n_801DBA10;
        case 0x801DBA14u: goto n_801DBA14;
        case 0x801DBA18u: goto n_801DBA18;
        case 0x801DBA1Cu: goto n_801DBA1C;
        case 0x801DBA20u: goto n_801DBA20;
        case 0x801DBA24u: goto n_801DBA24;
        case 0x801DBA28u: goto n_801DBA28;
        case 0x801DBA2Cu: goto n_801DBA2C;
        case 0x801DBA30u: goto n_801DBA30;
        case 0x801DBA34u: goto n_801DBA34;
        case 0x801DBA38u: goto n_801DBA38;
        case 0x801DBA3Cu: goto n_801DBA3C;
        case 0x801DBA40u: goto n_801DBA40;
        case 0x801DBA44u: goto n_801DBA44;
        case 0x801DBA48u: goto n_801DBA48;
        case 0x801DBA4Cu: goto n_801DBA4C;
        case 0x801DBA50u: goto n_801DBA50;
        case 0x801DBA54u: goto n_801DBA54;
        case 0x801DBA58u: goto n_801DBA58;
        case 0x801DBA5Cu: goto n_801DBA5C;
        case 0x801DBA60u: goto n_801DBA60;
        case 0x801DBA64u: goto n_801DBA64;
        case 0x801DBA68u: goto n_801DBA68;
        case 0x801DBA6Cu: goto n_801DBA6C;
        case 0x801DBA70u: goto n_801DBA70;
        case 0x801DBA74u: goto n_801DBA74;
        case 0x801DBA78u: goto n_801DBA78;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_801DB778: {
        /* @nimbus pc=801DB778 word=9421FFD0 op=stwu */
        cpu->pc = 0x801DB778u;
        n_downcount -= 22;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFFD0u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_801DB77C: {
        /* @nimbus pc=801DB77C word=7C0802A6 op=mfspr */
        cpu->pc = 0x801DB77Cu;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_801DB780: {
        /* @nimbus pc=801DB780 word=7D800026 op=mfcr */
        cpu->pc = 0x801DB780u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        n_gpr_12 = v0;
    }
    n_801DB784: {
        /* @nimbus pc=801DB784 word=BF810020 op=stmw */
        cpu->pc = 0x801DB784u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x20u);
        const u32 v2 = n_gpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
        const u32 v5 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, (u64)(v5))) return;
    }
    n_801DB788: {
        /* @nimbus pc=801DB788 word=90010034 op=stw */
        cpu->pc = 0x801DB788u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x34u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB78C: {
        /* @nimbus pc=801DB78C word=9181001C op=stw */
        cpu->pc = 0x801DB78Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        const u32 v2 = n_gpr_12;
        cpu->gpr[12] = n_gpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB790: {
        /* @nimbus pc=801DB790 word=7C7C1B78 op=or */
        cpu->pc = 0x801DB790u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_28 = v2;
    }
    n_801DB794: {
        /* @nimbus pc=801DB794 word=7C9D2378 op=or */
        cpu->pc = 0x801DB794u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v0 | v1);
        n_gpr_29 = v2;
    }
    n_801DB798: {
        /* @nimbus pc=801DB798 word=83FC0000 op=lwz */
        cpu->pc = 0x801DB798u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_31 = v2;
    }
    n_801DB79C: {
        /* @nimbus pc=801DB79C word=7CBE2B78 op=or */
        cpu->pc = 0x801DB79Cu;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
    }
    n_801DB7A0: {
        /* @nimbus pc=801DB7A0 word=2C1F0000 op=cmpi */
        cpu->pc = 0x801DB7A0u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801DB7A4: {
        /* @nimbus pc=801DB7A4 word=418202BC op=bc */
        cpu->pc = 0x801DB7A4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            goto n_801DBA60;
        }
    }
    n_801DB7A8: {
        /* @nimbus pc=801DB7A8 word=807F0000 op=lwz */
        cpu->pc = 0x801DB7A8u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_801DB7AC: {
        /* @nimbus pc=801DB7AC word=2C030000 op=cmpi */
        cpu->pc = 0x801DB7ACu;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801DB7B0: {
        /* @nimbus pc=801DB7B0 word=4182000C op=bc */
        cpu->pc = 0x801DB7B0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801DB7BC;
        } else {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
        }
    }
    n_801DB7B4: {
        /* @nimbus pc=801DB7B4 word=4801FC35 op=b */
        cpu->pc = 0x801DB7B4u;
        n_downcount -= 1;
        n_lr = 0x801DB7B8u;
        cpu->lr = n_lr;
        cpu->pc = 0x801FB3E8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801DB7B8: {
        /* @nimbus pc=801DB7B8 word=38C00001 op=addi */
        cpu->pc = 0x801DB7B8u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_6 = v0;
    }
    n_801DB7BC: {
        /* @nimbus pc=801DB7BC word=2C060000 op=cmpi */
        cpu->pc = 0x801DB7BCu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801DB7C0: {
        /* @nimbus pc=801DB7C0 word=418200FC op=bc */
        cpu->pc = 0x801DB7C0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801DB8BC;
        }
    }
    n_801DB7C4: {
        /* @nimbus pc=801DB7C4 word=C01F001C op=lfs */
        cpu->pc = 0x801DB7C4u;
        n_downcount -= 7;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801DB7C8: {
        /* @nimbus pc=801DB7C8 word=393F001C op=addi */
        cpu->pc = 0x801DB7C8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x1Cu);
        n_gpr_9 = v1;
    }
    n_801DB7CC: {
        /* @nimbus pc=801DB7CC word=C1BD0000 op=lfs */
        cpu->pc = 0x801DB7CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801DB7D0: {
        /* @nimbus pc=801DB7D0 word=FD400090 op=fmr */
        cpu->pc = 0x801DB7D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_10 = v1;
        cpu->fpr[10] = n_fpr_10;
    }
    n_801DB7D4: {
        /* @nimbus pc=801DB7D4 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x801DB7D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[28] = n_gpr_28;
        cpu->gpr[29] = n_gpr_29;
        cpu->gpr[30] = n_gpr_30;
        cpu->gpr[31] = n_gpr_31;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_13 = cpu->fpr[13];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801DB7D8: {
        /* @nimbus pc=801DB7D8 word=4C620B82 op=cror */
        cpu->pc = 0x801DB7D8u;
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
    n_801DB7DC: {
        /* @nimbus pc=801DB7DC word=41830008 op=bc */
        cpu->pc = 0x801DB7DCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801DB7E4;
        }
    }
    n_801DB7E0: {
        /* @nimbus pc=801DB7E0 word=FD406890 op=fmr */
        cpu->pc = 0x801DB7E0u;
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
        const f64 v1 = n_fpr_13;
        n_fpr_10 = v1;
        cpu->fpr[10] = n_fpr_10;
    }
    n_801DB7E4: {
        /* @nimbus pc=801DB7E4 word=C0090004 op=lfs */
        cpu->pc = 0x801DB7E4u;
        n_downcount -= 6;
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
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801DB7E8: {
        /* @nimbus pc=801DB7E8 word=C1BD0004 op=lfs */
        cpu->pc = 0x801DB7E8u;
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
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801DB7EC: {
        /* @nimbus pc=801DB7EC word=FD600090 op=fmr */
        cpu->pc = 0x801DB7ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_11 = v1;
        cpu->fpr[11] = n_fpr_11;
    }
    n_801DB7F0: {
        /* @nimbus pc=801DB7F0 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x801DB7F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_13 = cpu->fpr[13];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801DB7F4: {
        /* @nimbus pc=801DB7F4 word=4C620B82 op=cror */
        cpu->pc = 0x801DB7F4u;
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
    n_801DB7F8: {
        /* @nimbus pc=801DB7F8 word=41830008 op=bc */
        cpu->pc = 0x801DB7F8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801DB800;
        }
    }
    n_801DB7FC: {
        /* @nimbus pc=801DB7FC word=FD606890 op=fmr */
        cpu->pc = 0x801DB7FCu;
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
        const f64 v1 = n_fpr_13;
        n_fpr_11 = v1;
        cpu->fpr[11] = n_fpr_11;
    }
    n_801DB800: {
        /* @nimbus pc=801DB800 word=C0090008 op=lfs */
        cpu->pc = 0x801DB800u;
        n_downcount -= 6;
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
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801DB804: {
        /* @nimbus pc=801DB804 word=C1BD0008 op=lfs */
        cpu->pc = 0x801DB804u;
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
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801DB808: {
        /* @nimbus pc=801DB808 word=FD800090 op=fmr */
        cpu->pc = 0x801DB808u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_12 = v1;
        cpu->fpr[12] = n_fpr_12;
    }
    n_801DB80C: {
        /* @nimbus pc=801DB80C word=FC0D0000 op=fcmpu */
        cpu->pc = 0x801DB80Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801DB810: {
        /* @nimbus pc=801DB810 word=4C620B82 op=cror */
        cpu->pc = 0x801DB810u;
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
    n_801DB814: {
        /* @nimbus pc=801DB814 word=41830008 op=bc */
        cpu->pc = 0x801DB814u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801DB81C;
        }
    }
    n_801DB818: {
        /* @nimbus pc=801DB818 word=FD806890 op=fmr */
        cpu->pc = 0x801DB818u;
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
        const f64 v1 = n_fpr_13;
        n_fpr_12 = v1;
    }
    n_801DB81C: {
        /* @nimbus pc=801DB81C word=D1410008 op=stfs */
        cpu->pc = 0x801DB81Cu;
        n_downcount -= 16;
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
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801DB820: {
        /* @nimbus pc=801DB820 word=395F0028 op=addi */
        cpu->pc = 0x801DB820u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_10 = v1;
    }
    n_801DB824: {
        /* @nimbus pc=801DB824 word=D161000C op=stfs */
        cpu->pc = 0x801DB824u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801DB828: {
        /* @nimbus pc=801DB828 word=D1810010 op=stfs */
        cpu->pc = 0x801DB828u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801DB82C: {
        /* @nimbus pc=801DB82C word=80010008 op=lwz */
        cpu->pc = 0x801DB82Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801DB830: {
        /* @nimbus pc=801DB830 word=8121000C op=lwz */
        cpu->pc = 0x801DB830u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801DB834: {
        /* @nimbus pc=801DB834 word=81610010 op=lwz */
        cpu->pc = 0x801DB834u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x10u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801DB838: {
        /* @nimbus pc=801DB838 word=901D0000 op=stw */
        cpu->pc = 0x801DB838u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB83C: {
        /* @nimbus pc=801DB83C word=913D0004 op=stw */
        cpu->pc = 0x801DB83Cu;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB840: {
        /* @nimbus pc=801DB840 word=917D0008 op=stw */
        cpu->pc = 0x801DB840u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB844: {
        /* @nimbus pc=801DB844 word=C01F0028 op=lfs */
        cpu->pc = 0x801DB844u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801DB848: {
        /* @nimbus pc=801DB848 word=C1BE0000 op=lfs */
        cpu->pc = 0x801DB848u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801DB84C: {
        /* @nimbus pc=801DB84C word=FD400090 op=fmr */
        cpu->pc = 0x801DB84Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_10 = v1;
        cpu->fpr[10] = n_fpr_10;
    }
    n_801DB850: {
        /* @nimbus pc=801DB850 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x801DB850u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->gpr[10] = n_gpr_10;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_13 = cpu->fpr[13];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801DB854: {
        /* @nimbus pc=801DB854 word=4C620382 op=cror */
        cpu->pc = 0x801DB854u;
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
    n_801DB858: {
        /* @nimbus pc=801DB858 word=41830008 op=bc */
        cpu->pc = 0x801DB858u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801DB860;
        }
    }
    n_801DB85C: {
        /* @nimbus pc=801DB85C word=FD406890 op=fmr */
        cpu->pc = 0x801DB85Cu;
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
        const f64 v1 = n_fpr_13;
        n_fpr_10 = v1;
        cpu->fpr[10] = n_fpr_10;
    }
    n_801DB860: {
        /* @nimbus pc=801DB860 word=C00A0004 op=lfs */
        cpu->pc = 0x801DB860u;
        n_downcount -= 6;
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
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801DB864: {
        /* @nimbus pc=801DB864 word=C1BE0004 op=lfs */
        cpu->pc = 0x801DB864u;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801DB868: {
        /* @nimbus pc=801DB868 word=FD600090 op=fmr */
        cpu->pc = 0x801DB868u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_11 = v1;
        cpu->fpr[11] = n_fpr_11;
    }
    n_801DB86C: {
        /* @nimbus pc=801DB86C word=FC0D0000 op=fcmpu */
        cpu->pc = 0x801DB86Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_13 = cpu->fpr[13];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801DB870: {
        /* @nimbus pc=801DB870 word=4C620382 op=cror */
        cpu->pc = 0x801DB870u;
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
    n_801DB874: {
        /* @nimbus pc=801DB874 word=41830008 op=bc */
        cpu->pc = 0x801DB874u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801DB87C;
        }
    }
    n_801DB878: {
        /* @nimbus pc=801DB878 word=FD606890 op=fmr */
        cpu->pc = 0x801DB878u;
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
        const f64 v1 = n_fpr_13;
        n_fpr_11 = v1;
        cpu->fpr[11] = n_fpr_11;
    }
    n_801DB87C: {
        /* @nimbus pc=801DB87C word=C00A0008 op=lfs */
        cpu->pc = 0x801DB87Cu;
        n_downcount -= 6;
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
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801DB880: {
        /* @nimbus pc=801DB880 word=C1BE0008 op=lfs */
        cpu->pc = 0x801DB880u;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801DB884: {
        /* @nimbus pc=801DB884 word=FD800090 op=fmr */
        cpu->pc = 0x801DB884u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_12 = v1;
        cpu->fpr[12] = n_fpr_12;
    }
    n_801DB888: {
        /* @nimbus pc=801DB888 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x801DB888u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801DB88C: {
        /* @nimbus pc=801DB88C word=4C620382 op=cror */
        cpu->pc = 0x801DB88Cu;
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
    n_801DB890: {
        /* @nimbus pc=801DB890 word=41830008 op=bc */
        cpu->pc = 0x801DB890u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801DB898;
        }
    }
    n_801DB894: {
        /* @nimbus pc=801DB894 word=FD806890 op=fmr */
        cpu->pc = 0x801DB894u;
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
        const f64 v1 = n_fpr_13;
        n_fpr_12 = v1;
    }
    n_801DB898: {
        /* @nimbus pc=801DB898 word=D1410008 op=stfs */
        cpu->pc = 0x801DB898u;
        n_downcount -= 9;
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
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801DB89C: {
        /* @nimbus pc=801DB89C word=D161000C op=stfs */
        cpu->pc = 0x801DB89Cu;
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
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801DB8A0: {
        /* @nimbus pc=801DB8A0 word=D1810010 op=stfs */
        cpu->pc = 0x801DB8A0u;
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
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801DB8A4: {
        /* @nimbus pc=801DB8A4 word=80010008 op=lwz */
        cpu->pc = 0x801DB8A4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801DB8A8: {
        /* @nimbus pc=801DB8A8 word=8121000C op=lwz */
        cpu->pc = 0x801DB8A8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801DB8AC: {
        /* @nimbus pc=801DB8AC word=81610010 op=lwz */
        cpu->pc = 0x801DB8ACu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x10u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801DB8B0: {
        /* @nimbus pc=801DB8B0 word=901E0000 op=stw */
        cpu->pc = 0x801DB8B0u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB8B4: {
        /* @nimbus pc=801DB8B4 word=913E0004 op=stw */
        cpu->pc = 0x801DB8B4u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB8B8: {
        /* @nimbus pc=801DB8B8 word=48000038 op=b */
        cpu->pc = 0x801DB8B8u;
        goto n_801DB8F0;
    }
    n_801DB8BC: {
        /* @nimbus pc=801DB8BC word=393F001C op=addi */
        cpu->pc = 0x801DB8BCu;
        n_downcount -= 13;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x1Cu);
        n_gpr_9 = v1;
    }
    n_801DB8C0: {
        /* @nimbus pc=801DB8C0 word=817F001C op=lwz */
        cpu->pc = 0x801DB8C0u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x1Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801DB8C4: {
        /* @nimbus pc=801DB8C4 word=80090004 op=lwz */
        cpu->pc = 0x801DB8C4u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801DB8C8: {
        /* @nimbus pc=801DB8C8 word=395F0028 op=addi */
        cpu->pc = 0x801DB8C8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_10 = v1;
    }
    n_801DB8CC: {
        /* @nimbus pc=801DB8CC word=81090008 op=lwz */
        cpu->pc = 0x801DB8CCu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_8 = v2;
    }
    n_801DB8D0: {
        /* @nimbus pc=801DB8D0 word=917D0000 op=stw */
        cpu->pc = 0x801DB8D0u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB8D4: {
        /* @nimbus pc=801DB8D4 word=901D0004 op=stw */
        cpu->pc = 0x801DB8D4u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB8D8: {
        /* @nimbus pc=801DB8D8 word=911D0008 op=stw */
        cpu->pc = 0x801DB8D8u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB8DC: {
        /* @nimbus pc=801DB8DC word=813F0028 op=lwz */
        cpu->pc = 0x801DB8DCu;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 + 0x28u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801DB8E0: {
        /* @nimbus pc=801DB8E0 word=816A0008 op=lwz */
        cpu->pc = 0x801DB8E0u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801DB8E4: {
        /* @nimbus pc=801DB8E4 word=800A0004 op=lwz */
        cpu->pc = 0x801DB8E4u;
        const u32 v0 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801DB8E8: {
        /* @nimbus pc=801DB8E8 word=913E0000 op=stw */
        cpu->pc = 0x801DB8E8u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB8EC: {
        /* @nimbus pc=801DB8EC word=901E0004 op=stw */
        cpu->pc = 0x801DB8ECu;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB8F0: {
        /* @nimbus pc=801DB8F0 word=917E0008 op=stw */
        cpu->pc = 0x801DB8F0u;
        n_downcount -= 5;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB8F4: {
        /* @nimbus pc=801DB8F4 word=813C0000 op=lwz */
        cpu->pc = 0x801DB8F4u;
        const u32 v0 = n_gpr_28;
        cpu->gpr[28] = n_gpr_28;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801DB8F8: {
        /* @nimbus pc=801DB8F8 word=83E9017C op=lwz */
        cpu->pc = 0x801DB8F8u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x17Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_31 = v2;
    }
    n_801DB8FC: {
        /* @nimbus pc=801DB8FC word=2C1F0000 op=cmpi */
        cpu->pc = 0x801DB8FCu;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801DB900: {
        /* @nimbus pc=801DB900 word=41820160 op=bc */
        cpu->pc = 0x801DB900u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            goto n_801DBA60;
        }
    }
    n_801DB904: {
        /* @nimbus pc=801DB904 word=38000001 op=addi */
        cpu->pc = 0x801DB904u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_801DB908: {
        /* @nimbus pc=801DB908 word=2E000000 op=cmpi */
        cpu->pc = 0x801DB908u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_4 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801DB90C: {
        /* @nimbus pc=801DB90C word=807F0000 op=lwz */
        cpu->pc = 0x801DB90Cu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_801DB910: {
        /* @nimbus pc=801DB910 word=2C030000 op=cmpi */
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801DB914: {
        /* @nimbus pc=801DB914 word=41820014 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801DB928;
        } else {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[31] = n_gpr_31;
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            cpu->cr = (cpu->cr & 0xFFFF0FFFu) | (((u32)(n_cr_4) & 15u) << 12);
        }
    }
    n_801DB918: {
        /* @nimbus pc=801DB918 word=7FA4EB78 op=or */
        n_downcount -= 4;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        cpu->gpr[29] = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_801DB91C: {
        /* @nimbus pc=801DB91C word=7FC5F378 op=or */
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v2 = (v0 | v1);
        n_gpr_5 = v2;
        cpu->gpr[5] = n_gpr_5;
    }
    n_801DB920: {
        /* @nimbus pc=801DB920 word=38C00001 op=addi */
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_6 = v0;
        cpu->gpr[6] = n_gpr_6;
    }
    n_801DB924: {
        /* @nimbus pc=801DB924 word=4801FAC5 op=b */
        n_lr = 0x801DB928u;
        cpu->lr = n_lr;
        cpu->pc = 0x801FB3E8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801DB928: {
        /* @nimbus pc=801DB928 word=419200F4 op=bc */
        n_downcount -= 1;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0xDu) & 0x1u) == 0x1u))) {
            goto n_801DBA1C;
        } else {
            cpu->cr = (cpu->cr & 0xFFFF0FFFu) | (((u32)(n_cr_4) & 15u) << 12);
        }
    }
    n_801DB92C: {
        /* @nimbus pc=801DB92C word=C01F001C op=lfs */
        cpu->pc = 0x801DB92Cu;
        n_downcount -= 7;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801DB930: {
        /* @nimbus pc=801DB930 word=393F001C op=addi */
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x1Cu);
        n_gpr_9 = v1;
    }
    n_801DB934: {
        /* @nimbus pc=801DB934 word=C1BD0000 op=lfs */
        cpu->pc = 0x801DB934u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801DB938: {
        /* @nimbus pc=801DB938 word=FD400090 op=fmr */
        cpu->pc = 0x801DB938u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_10 = v1;
        cpu->fpr[10] = n_fpr_10;
    }
    n_801DB93C: {
        /* @nimbus pc=801DB93C word=FC0D0000 op=fcmpu */
        cpu->pc = 0x801DB93Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[29] = n_gpr_29;
        cpu->gpr[30] = n_gpr_30;
        cpu->gpr[31] = n_gpr_31;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_13 = cpu->fpr[13];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801DB940: {
        /* @nimbus pc=801DB940 word=4C620B82 op=cror */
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
    n_801DB944: {
        /* @nimbus pc=801DB944 word=41830008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801DB94C;
        }
    }
    n_801DB948: {
        /* @nimbus pc=801DB948 word=FD406890 op=fmr */
        cpu->pc = 0x801DB948u;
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
        const f64 v1 = n_fpr_13;
        n_fpr_10 = v1;
        cpu->fpr[10] = n_fpr_10;
    }
    n_801DB94C: {
        /* @nimbus pc=801DB94C word=C0090004 op=lfs */
        cpu->pc = 0x801DB94Cu;
        n_downcount -= 6;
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
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801DB950: {
        /* @nimbus pc=801DB950 word=C1BD0004 op=lfs */
        cpu->pc = 0x801DB950u;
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
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801DB954: {
        /* @nimbus pc=801DB954 word=FD600090 op=fmr */
        cpu->pc = 0x801DB954u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_11 = v1;
        cpu->fpr[11] = n_fpr_11;
    }
    n_801DB958: {
        /* @nimbus pc=801DB958 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x801DB958u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_13 = cpu->fpr[13];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801DB95C: {
        /* @nimbus pc=801DB95C word=4C620B82 op=cror */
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
    n_801DB960: {
        /* @nimbus pc=801DB960 word=41830008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801DB968;
        }
    }
    n_801DB964: {
        /* @nimbus pc=801DB964 word=FD606890 op=fmr */
        cpu->pc = 0x801DB964u;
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
        const f64 v1 = n_fpr_13;
        n_fpr_11 = v1;
        cpu->fpr[11] = n_fpr_11;
    }
    n_801DB968: {
        /* @nimbus pc=801DB968 word=C0090008 op=lfs */
        cpu->pc = 0x801DB968u;
        n_downcount -= 6;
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
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801DB96C: {
        /* @nimbus pc=801DB96C word=C1BD0008 op=lfs */
        cpu->pc = 0x801DB96Cu;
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
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801DB970: {
        /* @nimbus pc=801DB970 word=FD800090 op=fmr */
        cpu->pc = 0x801DB970u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_12 = v1;
        cpu->fpr[12] = n_fpr_12;
    }
    n_801DB974: {
        /* @nimbus pc=801DB974 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x801DB974u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801DB978: {
        /* @nimbus pc=801DB978 word=4C620B82 op=cror */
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
    n_801DB97C: {
        /* @nimbus pc=801DB97C word=41830008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801DB984;
        }
    }
    n_801DB980: {
        /* @nimbus pc=801DB980 word=FD806890 op=fmr */
        cpu->pc = 0x801DB980u;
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
        const f64 v1 = n_fpr_13;
        n_fpr_12 = v1;
    }
    n_801DB984: {
        /* @nimbus pc=801DB984 word=D1410008 op=stfs */
        cpu->pc = 0x801DB984u;
        n_downcount -= 16;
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
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801DB988: {
        /* @nimbus pc=801DB988 word=395F0028 op=addi */
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_10 = v1;
    }
    n_801DB98C: {
        /* @nimbus pc=801DB98C word=D161000C op=stfs */
        cpu->pc = 0x801DB98Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801DB990: {
        /* @nimbus pc=801DB990 word=D1810010 op=stfs */
        cpu->pc = 0x801DB990u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801DB994: {
        /* @nimbus pc=801DB994 word=80010008 op=lwz */
        cpu->pc = 0x801DB994u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801DB998: {
        /* @nimbus pc=801DB998 word=8121000C op=lwz */
        cpu->pc = 0x801DB998u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801DB99C: {
        /* @nimbus pc=801DB99C word=81610010 op=lwz */
        cpu->pc = 0x801DB99Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x10u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801DB9A0: {
        /* @nimbus pc=801DB9A0 word=901D0000 op=stw */
        cpu->pc = 0x801DB9A0u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB9A4: {
        /* @nimbus pc=801DB9A4 word=913D0004 op=stw */
        cpu->pc = 0x801DB9A4u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB9A8: {
        /* @nimbus pc=801DB9A8 word=917D0008 op=stw */
        cpu->pc = 0x801DB9A8u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DB9AC: {
        /* @nimbus pc=801DB9AC word=C01F0028 op=lfs */
        cpu->pc = 0x801DB9ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801DB9B0: {
        /* @nimbus pc=801DB9B0 word=C1BE0000 op=lfs */
        cpu->pc = 0x801DB9B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801DB9B4: {
        /* @nimbus pc=801DB9B4 word=FD400090 op=fmr */
        cpu->pc = 0x801DB9B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_10 = v1;
        cpu->fpr[10] = n_fpr_10;
    }
    n_801DB9B8: {
        /* @nimbus pc=801DB9B8 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x801DB9B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->gpr[10] = n_gpr_10;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_13 = cpu->fpr[13];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801DB9BC: {
        /* @nimbus pc=801DB9BC word=4C620382 op=cror */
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
    n_801DB9C0: {
        /* @nimbus pc=801DB9C0 word=41830008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801DB9C8;
        }
    }
    n_801DB9C4: {
        /* @nimbus pc=801DB9C4 word=FD406890 op=fmr */
        cpu->pc = 0x801DB9C4u;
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
        const f64 v1 = n_fpr_13;
        n_fpr_10 = v1;
        cpu->fpr[10] = n_fpr_10;
    }
    n_801DB9C8: {
        /* @nimbus pc=801DB9C8 word=C00A0004 op=lfs */
        cpu->pc = 0x801DB9C8u;
        n_downcount -= 6;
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
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801DB9CC: {
        /* @nimbus pc=801DB9CC word=C1BE0004 op=lfs */
        cpu->pc = 0x801DB9CCu;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801DB9D0: {
        /* @nimbus pc=801DB9D0 word=FD600090 op=fmr */
        cpu->pc = 0x801DB9D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_11 = v1;
        cpu->fpr[11] = n_fpr_11;
    }
    n_801DB9D4: {
        /* @nimbus pc=801DB9D4 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x801DB9D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_13 = cpu->fpr[13];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801DB9D8: {
        /* @nimbus pc=801DB9D8 word=4C620382 op=cror */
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
    n_801DB9DC: {
        /* @nimbus pc=801DB9DC word=41830008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801DB9E4;
        }
    }
    n_801DB9E0: {
        /* @nimbus pc=801DB9E0 word=FD606890 op=fmr */
        cpu->pc = 0x801DB9E0u;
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
        const f64 v1 = n_fpr_13;
        n_fpr_11 = v1;
        cpu->fpr[11] = n_fpr_11;
    }
    n_801DB9E4: {
        /* @nimbus pc=801DB9E4 word=C00A0008 op=lfs */
        cpu->pc = 0x801DB9E4u;
        n_downcount -= 6;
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
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801DB9E8: {
        /* @nimbus pc=801DB9E8 word=C1BE0008 op=lfs */
        cpu->pc = 0x801DB9E8u;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801DB9EC: {
        /* @nimbus pc=801DB9EC word=FD800090 op=fmr */
        cpu->pc = 0x801DB9ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_12 = v1;
        cpu->fpr[12] = n_fpr_12;
    }
    n_801DB9F0: {
        /* @nimbus pc=801DB9F0 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x801DB9F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801DB9F4: {
        /* @nimbus pc=801DB9F4 word=4C620382 op=cror */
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
    n_801DB9F8: {
        /* @nimbus pc=801DB9F8 word=41830008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801DBA00;
        }
    }
    n_801DB9FC: {
        /* @nimbus pc=801DB9FC word=FD806890 op=fmr */
        cpu->pc = 0x801DB9FCu;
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
        const f64 v1 = n_fpr_13;
        n_fpr_12 = v1;
    }
    n_801DBA00: {
        /* @nimbus pc=801DBA00 word=D1410008 op=stfs */
        cpu->pc = 0x801DBA00u;
        n_downcount -= 7;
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
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801DBA04: {
        /* @nimbus pc=801DBA04 word=D161000C op=stfs */
        cpu->pc = 0x801DBA04u;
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
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801DBA08: {
        /* @nimbus pc=801DBA08 word=D1810010 op=stfs */
        cpu->pc = 0x801DBA08u;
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
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801DBA0C: {
        /* @nimbus pc=801DBA0C word=80010008 op=lwz */
        cpu->pc = 0x801DBA0Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801DBA10: {
        /* @nimbus pc=801DBA10 word=8121000C op=lwz */
        cpu->pc = 0x801DBA10u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801DBA14: {
        /* @nimbus pc=801DBA14 word=81610010 op=lwz */
        cpu->pc = 0x801DBA14u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x10u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801DBA18: {
        /* @nimbus pc=801DBA18 word=48000030 op=b */
        goto n_801DBA48;
    }
    n_801DBA1C: {
        /* @nimbus pc=801DBA1C word=393F001C op=addi */
        n_downcount -= 11;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x1Cu);
        n_gpr_9 = v1;
    }
    n_801DBA20: {
        /* @nimbus pc=801DBA20 word=817F001C op=lwz */
        cpu->pc = 0x801DBA20u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x1Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801DBA24: {
        /* @nimbus pc=801DBA24 word=80090004 op=lwz */
        cpu->pc = 0x801DBA24u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801DBA28: {
        /* @nimbus pc=801DBA28 word=395F0028 op=addi */
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_10 = v1;
    }
    n_801DBA2C: {
        /* @nimbus pc=801DBA2C word=81090008 op=lwz */
        cpu->pc = 0x801DBA2Cu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_8 = v2;
    }
    n_801DBA30: {
        /* @nimbus pc=801DBA30 word=917D0000 op=stw */
        cpu->pc = 0x801DBA30u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DBA34: {
        /* @nimbus pc=801DBA34 word=901D0004 op=stw */
        cpu->pc = 0x801DBA34u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DBA38: {
        /* @nimbus pc=801DBA38 word=911D0008 op=stw */
        cpu->pc = 0x801DBA38u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DBA3C: {
        /* @nimbus pc=801DBA3C word=816A0008 op=lwz */
        cpu->pc = 0x801DBA3Cu;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801DBA40: {
        /* @nimbus pc=801DBA40 word=801F0028 op=lwz */
        cpu->pc = 0x801DBA40u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x28u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801DBA44: {
        /* @nimbus pc=801DBA44 word=812A0004 op=lwz */
        cpu->pc = 0x801DBA44u;
        const u32 v0 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801DBA48: {
        /* @nimbus pc=801DBA48 word=901E0000 op=stw */
        cpu->pc = 0x801DBA48u;
        n_downcount -= 6;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DBA4C: {
        /* @nimbus pc=801DBA4C word=913E0004 op=stw */
        cpu->pc = 0x801DBA4Cu;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DBA50: {
        /* @nimbus pc=801DBA50 word=917E0008 op=stw */
        cpu->pc = 0x801DBA50u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801DBA54: {
        /* @nimbus pc=801DBA54 word=83FF017C op=lwz */
        cpu->pc = 0x801DBA54u;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 + 0x17Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_31 = v2;
    }
    n_801DBA58: {
        /* @nimbus pc=801DBA58 word=2C1F0000 op=cmpi */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801DBA5C: {
        /* @nimbus pc=801DBA5C word=4082FEB0 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[29] = n_gpr_29;
                cpu->gpr[30] = n_gpr_30;
                cpu->gpr[31] = n_gpr_31;
                cpu->cr = (cpu->cr & 0xFFFF0FFFu) | (((u32)(n_cr_4) & 15u) << 12);
                cpu->pc = 0x801DB90Cu;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_801DB90C;
        } else {
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->cr = (cpu->cr & 0xFFFF0FFFu) | (((u32)(n_cr_4) & 15u) << 12);
        }
    }
    n_801DBA60: {
        /* @nimbus pc=801DBA60 word=80010034 op=lwz */
        cpu->pc = 0x801DBA60u;
        n_downcount -= 18;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x34u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801DBA64: {
        /* @nimbus pc=801DBA64 word=8181001C op=lwz */
        cpu->pc = 0x801DBA64u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_12 = v2;
    }
    n_801DBA68: {
        /* @nimbus pc=801DBA68 word=7C0803A6 op=mtspr */
        cpu->pc = 0x801DBA68u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801DBA6C: {
        /* @nimbus pc=801DBA6C word=BB810020 op=lmw */
        cpu->pc = 0x801DBA6Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x20u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_28 = v2;
        cpu->gpr[28] = n_gpr_28;
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_29 = v3;
        cpu->gpr[29] = n_gpr_29;
        u64 n_tx_v4;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        n_gpr_30 = v4;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v5;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, &n_tx_v5)) return;
        const u32 v5 = (u32)n_tx_v5;
        n_gpr_31 = v5;
        cpu->gpr[31] = n_gpr_31;
    }
    n_801DBA70: {
        /* @nimbus pc=801DBA70 word=7D808120 op=mtcrf */
        cpu->pc = 0x801DBA70u;
        const u32 v0 = n_gpr_12;
        cpu->gpr[12] = n_gpr_12;
        n_cr_4 = ((u32)(((v0 >> 0xCu) & 0xFu)) & 15u);
        cpu->cr = (cpu->cr & 0xFFFF0FFFu) | (((u32)(n_cr_4) & 15u) << 12);
    }
    n_801DBA74: {
        /* @nimbus pc=801DBA74 word=38210030 op=addi */
        cpu->pc = 0x801DBA74u;
        const u32 v0 = n_gpr_1;
        cpu->gpr[1] = n_gpr_1;
        const u32 v1 = (v0 + 0x30u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_801DBA78: {
        /* @nimbus pc=801DBA78 word=4E800020 op=bclr */
        cpu->pc = 0x801DBA78u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x801DBA7Cu;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x801DB7B8u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_801DB7B8;
        case 0x801DB928u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            n_cr_0 = ((cpu->cr >> 28) & 15u);
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_801DB928;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_801DB778(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x801DB778u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801DB778_base(cpu);
        return;
    }
    nimbus_hand_br_func_801DB778(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801DB778_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

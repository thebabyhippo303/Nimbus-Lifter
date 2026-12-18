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

/* Nimbus 0.1.0; options 346d5c562ce0aea6e9b227a339ad6c3749fd119db6ff853df55a9978201f63ca. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_801923D0(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_5 = cpu->gpr[5];
    u32 n_gpr_6 = cpu->gpr[6];
    u32 n_gpr_7 = cpu->gpr[7];
    u32 n_gpr_8 = cpu->gpr[8];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_10 = cpu->gpr[10];
    u32 n_gpr_11 = cpu->gpr[11];
    u32 n_gpr_12 = cpu->gpr[12];
    u32 n_gpr_29 = cpu->gpr[29];
    u32 n_gpr_30 = cpu->gpr[30];
    u32 n_gpr_31 = cpu->gpr[31];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_1 = cpu->fpr[1];
    f64 n_fpr_5 = cpu->fpr[5];
    f64 n_fpr_6 = cpu->fpr[6];
    f64 n_fpr_7 = cpu->fpr[7];
    f64 n_fpr_8 = cpu->fpr[8];
    f64 n_fpr_9 = cpu->fpr[9];
    f64 n_fpr_10 = cpu->fpr[10];
    f64 n_fpr_11 = cpu->fpr[11];
    f64 n_fpr_12 = cpu->fpr[12];
    f64 n_fpr_13 = cpu->fpr[13];
    f64 n_fpr_31 = cpu->fpr[31];
    f64 n_ps1_0 = cpu->ps1[0];
    f64 n_ps1_1 = cpu->ps1[1];
    f64 n_ps1_5 = cpu->ps1[5];
    f64 n_ps1_6 = cpu->ps1[6];
    f64 n_ps1_7 = cpu->ps1[7];
    f64 n_ps1_8 = cpu->ps1[8];
    f64 n_ps1_9 = cpu->ps1[9];
    f64 n_ps1_10 = cpu->ps1[10];
    f64 n_ps1_11 = cpu->ps1[11];
    f64 n_ps1_12 = cpu->ps1[12];
    f64 n_ps1_13 = cpu->ps1[13];
    f64 n_ps1_31 = cpu->ps1[31];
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
        case 0x801923D0u: goto n_801923D0;
        case 0x801923D4u: goto n_801923D4;
        case 0x801923D8u: goto n_801923D8;
        case 0x801923DCu: goto n_801923DC;
        case 0x801923E0u: goto n_801923E0;
        case 0x801923E4u: goto n_801923E4;
        case 0x801923E8u: goto n_801923E8;
        case 0x801923ECu: goto n_801923EC;
        case 0x801923F0u: goto n_801923F0;
        case 0x801923F4u: goto n_801923F4;
        case 0x801923F8u: goto n_801923F8;
        case 0x801923FCu: goto n_801923FC;
        case 0x80192400u: goto n_80192400;
        case 0x80192404u: goto n_80192404;
        case 0x80192408u: goto n_80192408;
        case 0x8019240Cu: goto n_8019240C;
        case 0x80192410u: goto n_80192410;
        case 0x80192414u: goto n_80192414;
        case 0x80192418u: goto n_80192418;
        case 0x8019241Cu: goto n_8019241C;
        case 0x80192420u: goto n_80192420;
        case 0x80192424u: goto n_80192424;
        case 0x80192428u: goto n_80192428;
        case 0x8019242Cu: goto n_8019242C;
        case 0x80192430u: goto n_80192430;
        case 0x80192434u: goto n_80192434;
        case 0x80192438u: goto n_80192438;
        case 0x8019243Cu: goto n_8019243C;
        case 0x80192440u: goto n_80192440;
        case 0x80192444u: goto n_80192444;
        case 0x80192448u: goto n_80192448;
        case 0x8019244Cu: goto n_8019244C;
        case 0x80192450u: goto n_80192450;
        case 0x80192454u: goto n_80192454;
        case 0x80192458u: goto n_80192458;
        case 0x8019245Cu: goto n_8019245C;
        case 0x80192460u: goto n_80192460;
        case 0x80192464u: goto n_80192464;
        case 0x80192468u: goto n_80192468;
        case 0x8019246Cu: goto n_8019246C;
        case 0x80192470u: goto n_80192470;
        case 0x80192474u: goto n_80192474;
        case 0x80192478u: goto n_80192478;
        case 0x8019247Cu: goto n_8019247C;
        case 0x80192480u: goto n_80192480;
        case 0x80192484u: goto n_80192484;
        case 0x80192488u: goto n_80192488;
        case 0x8019248Cu: goto n_8019248C;
        case 0x80192490u: goto n_80192490;
        case 0x80192494u: goto n_80192494;
        case 0x80192498u: goto n_80192498;
        case 0x8019249Cu: goto n_8019249C;
        case 0x801924A0u: goto n_801924A0;
        case 0x801924A4u: goto n_801924A4;
        case 0x801924A8u: goto n_801924A8;
        case 0x801924ACu: goto n_801924AC;
        case 0x801924B0u: goto n_801924B0;
        case 0x801924B4u: goto n_801924B4;
        case 0x801924B8u: goto n_801924B8;
        case 0x801924BCu: goto n_801924BC;
        case 0x801924C0u: goto n_801924C0;
        case 0x801924C4u: goto n_801924C4;
        case 0x801924C8u: goto n_801924C8;
        case 0x801924CCu: goto n_801924CC;
        case 0x801924D0u: goto n_801924D0;
        case 0x801924D4u: goto n_801924D4;
        case 0x801924D8u: goto n_801924D8;
        case 0x801924DCu: goto n_801924DC;
        case 0x801924E0u: goto n_801924E0;
        case 0x801924E4u: goto n_801924E4;
        case 0x801924E8u: goto n_801924E8;
        case 0x801924ECu: goto n_801924EC;
        case 0x801924F0u: goto n_801924F0;
        case 0x801924F4u: goto n_801924F4;
        case 0x801924F8u: goto n_801924F8;
        case 0x801924FCu: goto n_801924FC;
        case 0x80192500u: goto n_80192500;
        case 0x80192504u: goto n_80192504;
        case 0x80192508u: goto n_80192508;
        case 0x8019250Cu: goto n_8019250C;
        case 0x80192510u: goto n_80192510;
        case 0x80192514u: goto n_80192514;
        case 0x80192518u: goto n_80192518;
        case 0x8019251Cu: goto n_8019251C;
        case 0x80192520u: goto n_80192520;
        case 0x80192524u: goto n_80192524;
        case 0x80192528u: goto n_80192528;
        case 0x8019252Cu: goto n_8019252C;
        case 0x80192530u: goto n_80192530;
        case 0x80192534u: goto n_80192534;
        case 0x80192538u: goto n_80192538;
        case 0x8019253Cu: goto n_8019253C;
        case 0x80192540u: goto n_80192540;
        case 0x80192544u: goto n_80192544;
        case 0x80192548u: goto n_80192548;
        case 0x8019254Cu: goto n_8019254C;
        case 0x80192550u: goto n_80192550;
        case 0x80192554u: goto n_80192554;
        case 0x80192558u: goto n_80192558;
        case 0x8019255Cu: goto n_8019255C;
        case 0x80192560u: goto n_80192560;
        case 0x80192564u: goto n_80192564;
        case 0x80192568u: goto n_80192568;
        case 0x8019256Cu: goto n_8019256C;
        case 0x80192570u: goto n_80192570;
        case 0x80192574u: goto n_80192574;
        case 0x80192578u: goto n_80192578;
        case 0x8019257Cu: goto n_8019257C;
        case 0x80192580u: goto n_80192580;
        case 0x80192584u: goto n_80192584;
        case 0x80192588u: goto n_80192588;
        case 0x8019258Cu: goto n_8019258C;
        case 0x80192590u: goto n_80192590;
        case 0x80192594u: goto n_80192594;
        case 0x80192598u: goto n_80192598;
        case 0x8019259Cu: goto n_8019259C;
        case 0x801925A0u: goto n_801925A0;
        case 0x801925A4u: goto n_801925A4;
        case 0x801925A8u: goto n_801925A8;
        case 0x801925ACu: goto n_801925AC;
        case 0x801925B0u: goto n_801925B0;
        case 0x801925B4u: goto n_801925B4;
        case 0x801925B8u: goto n_801925B8;
        case 0x801925BCu: goto n_801925BC;
        case 0x801925C0u: goto n_801925C0;
        case 0x801925C4u: goto n_801925C4;
        case 0x801925C8u: goto n_801925C8;
        case 0x801925CCu: goto n_801925CC;
        case 0x801925D0u: goto n_801925D0;
        case 0x801925D4u: goto n_801925D4;
        case 0x801925D8u: goto n_801925D8;
        case 0x801925DCu: goto n_801925DC;
        case 0x801925E0u: goto n_801925E0;
        case 0x801925E4u: goto n_801925E4;
        case 0x801925E8u: goto n_801925E8;
        case 0x801925ECu: goto n_801925EC;
        case 0x801925F0u: goto n_801925F0;
        case 0x801925F4u: goto n_801925F4;
        case 0x801925F8u: goto n_801925F8;
        case 0x801925FCu: goto n_801925FC;
        case 0x80192600u: goto n_80192600;
        case 0x80192604u: goto n_80192604;
        case 0x80192608u: goto n_80192608;
        case 0x8019260Cu: goto n_8019260C;
        case 0x80192610u: goto n_80192610;
        case 0x80192614u: goto n_80192614;
        case 0x80192618u: goto n_80192618;
        case 0x8019261Cu: goto n_8019261C;
        case 0x80192620u: goto n_80192620;
        case 0x80192624u: goto n_80192624;
        case 0x80192628u: goto n_80192628;
        case 0x8019262Cu: goto n_8019262C;
        case 0x80192630u: goto n_80192630;
        case 0x80192634u: goto n_80192634;
        case 0x80192638u: goto n_80192638;
        case 0x8019263Cu: goto n_8019263C;
        case 0x80192640u: goto n_80192640;
        case 0x80192644u: goto n_80192644;
        case 0x80192648u: goto n_80192648;
        case 0x8019264Cu: goto n_8019264C;
        case 0x80192650u: goto n_80192650;
        case 0x80192654u: goto n_80192654;
        case 0x80192658u: goto n_80192658;
        case 0x8019265Cu: goto n_8019265C;
        case 0x80192660u: goto n_80192660;
        case 0x80192664u: goto n_80192664;
        case 0x80192668u: goto n_80192668;
        case 0x8019266Cu: goto n_8019266C;
        case 0x80192670u: goto n_80192670;
        case 0x80192674u: goto n_80192674;
        case 0x80192678u: goto n_80192678;
        case 0x8019267Cu: goto n_8019267C;
        case 0x80192680u: goto n_80192680;
        case 0x80192684u: goto n_80192684;
        case 0x80192688u: goto n_80192688;
        case 0x8019268Cu: goto n_8019268C;
        case 0x80192690u: goto n_80192690;
        case 0x80192694u: goto n_80192694;
        case 0x80192698u: goto n_80192698;
        case 0x8019269Cu: goto n_8019269C;
        case 0x801926A0u: goto n_801926A0;
        case 0x801926A4u: goto n_801926A4;
        case 0x801926A8u: goto n_801926A8;
        case 0x801926ACu: goto n_801926AC;
        case 0x801926B0u: goto n_801926B0;
        case 0x801926B4u: goto n_801926B4;
        case 0x801926B8u: goto n_801926B8;
        case 0x801926BCu: goto n_801926BC;
        case 0x801926C0u: goto n_801926C0;
        case 0x801926C4u: goto n_801926C4;
        case 0x801926C8u: goto n_801926C8;
        case 0x801926CCu: goto n_801926CC;
        case 0x801926D0u: goto n_801926D0;
        case 0x801926D4u: goto n_801926D4;
        case 0x801926D8u: goto n_801926D8;
        case 0x801926DCu: goto n_801926DC;
        case 0x801926E0u: goto n_801926E0;
        case 0x801926E4u: goto n_801926E4;
        case 0x801926E8u: goto n_801926E8;
        case 0x801926ECu: goto n_801926EC;
        case 0x801926F0u: goto n_801926F0;
        case 0x801926F4u: goto n_801926F4;
        case 0x801926F8u: goto n_801926F8;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_801923D0: {
        /* @nimbus pc=801923D0 word=9421FF70 op=stwu */
        cpu->pc = 0x801923D0u;
        n_downcount -= 119;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFF70u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_801923D4: {
        /* @nimbus pc=801923D4 word=7C0802A6 op=mfspr */
        cpu->pc = 0x801923D4u;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_801923D8: {
        /* @nimbus pc=801923D8 word=DBE10088 op=stfd */
        cpu->pc = 0x801923D8u;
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
        const u32 v2 = (v1 + 0x88u);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801923DC: {
        /* @nimbus pc=801923DC word=BFA1007C op=stmw */
        cpu->pc = 0x801923DCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x7Cu);
        const u32 v2 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
    }
    n_801923E0: {
        /* @nimbus pc=801923E0 word=90010094 op=stw */
        cpu->pc = 0x801923E0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x94u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801923E4: {
        /* @nimbus pc=801923E4 word=7C7F1B78 op=or */
        cpu->pc = 0x801923E4u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_31 = v2;
    }
    n_801923E8: {
        /* @nimbus pc=801923E8 word=38E10018 op=addi */
        cpu->pc = 0x801923E8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_7 = v1;
    }
    n_801923EC: {
        /* @nimbus pc=801923EC word=813F0000 op=lwz */
        cpu->pc = 0x801923ECu;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801923F0: {
        /* @nimbus pc=801923F0 word=39010008 op=addi */
        cpu->pc = 0x801923F0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_8 = v1;
    }
    n_801923F4: {
        /* @nimbus pc=801923F4 word=38C10028 op=addi */
        cpu->pc = 0x801923F4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_6 = v1;
    }
    n_801923F8: {
        /* @nimbus pc=801923F8 word=389F0004 op=addi */
        cpu->pc = 0x801923F8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_4 = v1;
    }
    n_801923FC: {
        /* @nimbus pc=801923FC word=C0090030 op=lfs */
        cpu->pc = 0x801923FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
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
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80192400: {
        /* @nimbus pc=80192400 word=3BC10038 op=addi */
        cpu->pc = 0x80192400u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        n_gpr_30 = v1;
    }
    n_80192404: {
        /* @nimbus pc=80192404 word=C1A90034 op=lfs */
        cpu->pc = 0x80192404u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80192408: {
        /* @nimbus pc=80192408 word=3CA0803A op=addis */
        cpu->pc = 0x80192408u;
        const u32 v0 = (0x0u + 0x803A0000u);
        n_gpr_5 = v0;
    }
    n_8019240C: {
        /* @nimbus pc=8019240C word=C1890038 op=lfs */
        cpu->pc = 0x8019240Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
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
    n_80192410: {
        /* @nimbus pc=80192410 word=39810048 op=addi */
        cpu->pc = 0x80192410u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        n_gpr_12 = v1;
    }
    n_80192414: {
        /* @nimbus pc=80192414 word=D0010018 op=stfs */
        cpu->pc = 0x80192414u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192418: {
        /* @nimbus pc=80192418 word=3C608034 op=addis */
        cpu->pc = 0x80192418u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_8019241C: {
        /* @nimbus pc=8019241C word=D1A1001C op=stfs */
        cpu->pc = 0x8019241Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192420: {
        /* @nimbus pc=80192420 word=7CFD3B78 op=or */
        cpu->pc = 0x80192420u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = n_gpr_7;
        const u32 v2 = (v0 | v1);
        n_gpr_29 = v2;
    }
    n_80192424: {
        /* @nimbus pc=80192424 word=D1810020 op=stfs */
        cpu->pc = 0x80192424u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192428: {
        /* @nimbus pc=80192428 word=80010018 op=lwz */
        cpu->pc = 0x80192428u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8019242C: {
        /* @nimbus pc=8019242C word=81670004 op=lwz */
        cpu->pc = 0x8019242Cu;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_80192430: {
        /* @nimbus pc=80192430 word=81470008 op=lwz */
        cpu->pc = 0x80192430u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_80192434: {
        /* @nimbus pc=80192434 word=90010008 op=stw */
        cpu->pc = 0x80192434u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80192438: {
        /* @nimbus pc=80192438 word=91680004 op=stw */
        cpu->pc = 0x80192438u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8019243C: {
        /* @nimbus pc=8019243C word=91480008 op=stw */
        cpu->pc = 0x8019243Cu;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80192440: {
        /* @nimbus pc=80192440 word=C1280004 op=lfs */
        cpu->pc = 0x80192440u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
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
    n_80192444: {
        /* @nimbus pc=80192444 word=C0090004 op=lfs */
        cpu->pc = 0x80192444u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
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
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80192448: {
        /* @nimbus pc=80192448 word=C0E90014 op=lfs */
        cpu->pc = 0x80192448u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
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
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_8019244C: {
        /* @nimbus pc=8019244C word=C1890024 op=lfs */
        cpu->pc = 0x8019244Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80192450: {
        /* @nimbus pc=80192450 word=EC090032 op=fmuls */
        cpu->pc = 0x80192450u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[3] = n_gpr_3;
        cpu->gpr[4] = n_gpr_4;
        cpu->gpr[5] = n_gpr_5;
        cpu->gpr[6] = n_gpr_6;
        cpu->gpr[7] = n_gpr_7;
        cpu->gpr[8] = n_gpr_8;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[12] = n_gpr_12;
        cpu->gpr[29] = n_gpr_29;
        cpu->gpr[30] = n_gpr_30;
        cpu->gpr[31] = n_gpr_31;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x9u, 0x0u);
    }
    n_80192454: {
        /* @nimbus pc=80192454 word=ECE901F2 op=fmuls */
        cpu->pc = 0x80192454u;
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
        nimbus_ppc_fmuls(cpu, 0x7u, 0x9u, 0x7u);
    }
    n_80192458: {
        /* @nimbus pc=80192458 word=C1090000 op=lfs */
        cpu->pc = 0x80192458u;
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
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_8019245C: {
        /* @nimbus pc=8019245C word=C1A10008 op=lfs */
        cpu->pc = 0x8019245Cu;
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
    n_80192460: {
        /* @nimbus pc=80192460 word=ED290332 op=fmuls */
        cpu->pc = 0x80192460u;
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
        nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_13 = cpu->fpr[13];
    }
    n_80192464: {
        /* @nimbus pc=80192464 word=C1680008 op=lfs */
        cpu->pc = 0x80192464u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80192468: {
        /* @nimbus pc=80192468 word=C1490008 op=lfs */
        cpu->pc = 0x80192468u;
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_8019246C: {
        /* @nimbus pc=8019246C word=ED0D023A op=fmadds */
        cpu->pc = 0x8019246Cu;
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
        const f64 v2 = n_fpr_8;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        if (v5) {
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_80192470: {
        /* @nimbus pc=80192470 word=C1890010 op=lfs */
        cpu->pc = 0x80192470u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80192474: {
        /* @nimbus pc=80192474 word=C0C90020 op=lfs */
        cpu->pc = 0x80192474u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        cpu->fpr[6] = n_fpr_6;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_80192478: {
        /* @nimbus pc=80192478 word=ED4B42BA op=fmadds */
        cpu->pc = 0x80192478u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_11;
        const f64 v2 = n_fpr_10;
        const f64 v3 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_8019247C: {
        /* @nimbus pc=8019247C word=C0090028 op=lfs */
        cpu->pc = 0x8019247Cu;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80192480: {
        /* @nimbus pc=80192480 word=ED8D3B3A op=fmadds */
        cpu->pc = 0x80192480u;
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
        const f64 v2 = n_fpr_12;
        const f64 v3 = n_fpr_7;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_12 = v4;
            cpu->fpr[12] = n_fpr_12;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_80192484: {
        /* @nimbus pc=80192484 word=C1090018 op=lfs */
        cpu->pc = 0x80192484u;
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
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_80192488: {
        /* @nimbus pc=80192488 word=EDAD49BA op=fmadds */
        cpu->pc = 0x80192488u;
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
        const f64 v2 = n_fpr_6;
        const f64 v3 = n_fpr_9;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_8019248C: {
        /* @nimbus pc=8019248C word=EC0B683A op=fmadds */
        cpu->pc = 0x8019248Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_11;
        const f64 v2 = n_fpr_0;
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        if (v5) {
            n_fpr_0 = v4;
            cpu->fpr[0] = n_fpr_0;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_80192490: {
        /* @nimbus pc=80192490 word=D1410028 op=stfs */
        cpu->pc = 0x80192490u;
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192494: {
        /* @nimbus pc=80192494 word=ED6B623A op=fmadds */
        cpu->pc = 0x80192494u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_11;
        const f64 v2 = n_fpr_8;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_11 = cpu->fpr[11];
        if (v5) {
            n_fpr_11 = v4;
            n_ps1_11 = v4;
            cpu->ps1[11] = n_ps1_11;
        }
    }
    n_80192498: {
        /* @nimbus pc=80192498 word=D0010030 op=stfs */
        cpu->pc = 0x80192498u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8019249C: {
        /* @nimbus pc=8019249C word=D161002C op=stfs */
        cpu->pc = 0x8019249Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x2Cu);
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801924A0: {
        /* @nimbus pc=801924A0 word=80010028 op=lwz */
        cpu->pc = 0x801924A0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801924A4: {
        /* @nimbus pc=801924A4 word=81260004 op=lwz */
        cpu->pc = 0x801924A4u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801924A8: {
        /* @nimbus pc=801924A8 word=81660008 op=lwz */
        cpu->pc = 0x801924A8u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801924AC: {
        /* @nimbus pc=801924AC word=90010018 op=stw */
        cpu->pc = 0x801924ACu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801924B0: {
        /* @nimbus pc=801924B0 word=91270004 op=stw */
        cpu->pc = 0x801924B0u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801924B4: {
        /* @nimbus pc=801924B4 word=91670008 op=stw */
        cpu->pc = 0x801924B4u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801924B8: {
        /* @nimbus pc=801924B8 word=C0010018 op=lfs */
        cpu->pc = 0x801924B8u;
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
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801924BC: {
        /* @nimbus pc=801924BC word=C1A1001C op=lfs */
        cpu->pc = 0x801924BCu;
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
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801924C0: {
        /* @nimbus pc=801924C0 word=C1810020 op=lfs */
        cpu->pc = 0x801924C0u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801924C4: {
        /* @nimbus pc=801924C4 word=FC000050 op=fneg */
        cpu->pc = 0x801924C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        n_fpr_0 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801924C8: {
        /* @nimbus pc=801924C8 word=FDA06850 op=fneg */
        cpu->pc = 0x801924C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        n_fpr_13 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801924CC: {
        /* @nimbus pc=801924CC word=D0010038 op=stfs */
        cpu->pc = 0x801924CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801924D0: {
        /* @nimbus pc=801924D0 word=FD806050 op=fneg */
        cpu->pc = 0x801924D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        n_fpr_12 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801924D4: {
        /* @nimbus pc=801924D4 word=D1A1003C op=stfs */
        cpu->pc = 0x801924D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801924D8: {
        /* @nimbus pc=801924D8 word=D1810040 op=stfs */
        cpu->pc = 0x801924D8u;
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
        const u32 v2 = (v1 + 0x40u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801924DC: {
        /* @nimbus pc=801924DC word=80010038 op=lwz */
        cpu->pc = 0x801924DCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801924E0: {
        /* @nimbus pc=801924E0 word=8121003C op=lwz */
        cpu->pc = 0x801924E0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801924E4: {
        /* @nimbus pc=801924E4 word=81610040 op=lwz */
        cpu->pc = 0x801924E4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x40u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801924E8: {
        /* @nimbus pc=801924E8 word=9121001C op=stw */
        cpu->pc = 0x801924E8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801924EC: {
        /* @nimbus pc=801924EC word=90010018 op=stw */
        cpu->pc = 0x801924ECu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801924F0: {
        /* @nimbus pc=801924F0 word=91610020 op=stw */
        cpu->pc = 0x801924F0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x20u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801924F4: {
        /* @nimbus pc=801924F4 word=C1810018 op=lfs */
        cpu->pc = 0x801924F4u;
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
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801924F8: {
        /* @nimbus pc=801924F8 word=C1BF0004 op=lfs */
        cpu->pc = 0x801924F8u;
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
    n_801924FC: {
        /* @nimbus pc=801924FC word=C1440008 op=lfs */
        cpu->pc = 0x801924FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80192500: {
        /* @nimbus pc=80192500 word=ED8C6828 op=fsubs */
        cpu->pc = 0x80192500u;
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
        nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0xDu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_80192504: {
        /* @nimbus pc=80192504 word=C1640004 op=lfs */
        cpu->pc = 0x80192504u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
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
    n_80192508: {
        /* @nimbus pc=80192508 word=C001001C op=lfs */
        cpu->pc = 0x80192508u;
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
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_8019250C: {
        /* @nimbus pc=8019250C word=C1A10020 op=lfs */
        cpu->pc = 0x8019250Cu;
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
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80192510: {
        /* @nimbus pc=80192510 word=D1810038 op=stfs */
        cpu->pc = 0x80192510u;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192514: {
        /* @nimbus pc=80192514 word=EC005828 op=fsubs */
        cpu->pc = 0x80192514u;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0xBu);
    }
    n_80192518: {
        /* @nimbus pc=80192518 word=EDAD5028 op=fsubs */
        cpu->pc = 0x80192518u;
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
        nimbus_ppc_fsubs(cpu, 0xDu, 0xDu, 0xAu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_8019251C: {
        /* @nimbus pc=8019251C word=D001003C op=stfs */
        cpu->pc = 0x8019251Cu;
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192520: {
        /* @nimbus pc=80192520 word=D1A10040 op=stfs */
        cpu->pc = 0x80192520u;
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192524: {
        /* @nimbus pc=80192524 word=81210038 op=lwz */
        cpu->pc = 0x80192524u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80192528: {
        /* @nimbus pc=80192528 word=817E0004 op=lwz */
        cpu->pc = 0x80192528u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_8019252C: {
        /* @nimbus pc=8019252C word=801E0008 op=lwz */
        cpu->pc = 0x8019252Cu;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80192530: {
        /* @nimbus pc=80192530 word=91210028 op=stw */
        cpu->pc = 0x80192530u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80192534: {
        /* @nimbus pc=80192534 word=C3E535C4 op=lfs */
        cpu->pc = 0x80192534u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v1 + 0x35C4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_31 = v4;
        cpu->fpr[31] = n_fpr_31;
        n_ps1_31 = v4;
        cpu->ps1[31] = n_ps1_31;
    }
    n_80192538: {
        /* @nimbus pc=80192538 word=90060008 op=stw */
        cpu->pc = 0x80192538u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8019253C: {
        /* @nimbus pc=8019253C word=91660004 op=stw */
        cpu->pc = 0x8019253Cu;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80192540: {
        /* @nimbus pc=80192540 word=C0C10028 op=lfs */
        cpu->pc = 0x80192540u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        cpu->fpr[6] = n_fpr_6;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_80192544: {
        /* @nimbus pc=80192544 word=C0A1002C op=lfs */
        cpu->pc = 0x80192544u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        cpu->fpr[5] = n_fpr_5;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_80192548: {
        /* @nimbus pc=80192548 word=C1410030 op=lfs */
        cpu->pc = 0x80192548u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_8019254C: {
        /* @nimbus pc=8019254C word=EDA601B2 op=fmuls */
        cpu->pc = 0x8019254Cu;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0x6u, 0x6u);
    }
    n_80192550: {
        /* @nimbus pc=80192550 word=ED850172 op=fmuls */
        cpu->pc = 0x80192550u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x5u, 0x5u);
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_80192554: {
        /* @nimbus pc=80192554 word=D1A10048 op=stfs */
        cpu->pc = 0x80192554u;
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
        const u32 v2 = (v1 + 0x48u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192558: {
        /* @nimbus pc=80192558 word=D181004C op=stfs */
        cpu->pc = 0x80192558u;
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
        const u32 v2 = (v1 + 0x4Cu);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8019255C: {
        /* @nimbus pc=8019255C word=EC0A02B2 op=fmuls */
        cpu->pc = 0x8019255Cu;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0xAu, 0xAu);
        n_fpr_0 = cpu->fpr[0];
    }
    n_80192560: {
        /* @nimbus pc=80192560 word=D0010050 op=stfs */
        cpu->pc = 0x80192560u;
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
        const u32 v2 = (v1 + 0x50u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192564: {
        /* @nimbus pc=80192564 word=C18C0004 op=lfs */
        cpu->pc = 0x80192564u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_12;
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
    n_80192568: {
        /* @nimbus pc=80192568 word=C16C0008 op=lfs */
        cpu->pc = 0x80192568u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_12;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_8019256C: {
        /* @nimbus pc=8019256C word=EDAD602A op=fadds */
        cpu->pc = 0x8019256Cu;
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
        nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0xCu);
    }
    n_80192570: {
        /* @nimbus pc=80192570 word=C003F3D0 op=lfs */
        cpu->pc = 0x80192570u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xFFFFF3D0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80192574: {
        /* @nimbus pc=80192574 word=EDAD582A op=fadds */
        cpu->pc = 0x80192574u;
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
        nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0xBu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_80192578: {
        /* @nimbus pc=80192578 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x80192578u;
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
        const f64 v2 = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_8019257C: {
        /* @nimbus pc=8019257C word=4C620382 op=cror */
        cpu->pc = 0x8019257Cu;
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
    n_80192580: {
        /* @nimbus pc=80192580 word=41830024 op=bc */
        cpu->pc = 0x80192580u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801925A4;
        }
    }
    n_80192584: {
        /* @nimbus pc=80192584 word=3D208034 op=addis */
        cpu->pc = 0x80192584u;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80192588: {
        /* @nimbus pc=80192588 word=397F0014 op=addi */
        cpu->pc = 0x80192588u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x14u);
        n_gpr_11 = v1;
    }
    n_8019258C: {
        /* @nimbus pc=8019258C word=C009F3D4 op=lfs */
        cpu->pc = 0x8019258Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0xFFFFF3D4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80192590: {
        /* @nimbus pc=80192590 word=D01F0014 op=stfs */
        cpu->pc = 0x80192590u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x14u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192594: {
        /* @nimbus pc=80192594 word=D00B0008 op=stfs */
        cpu->pc = 0x80192594u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192598: {
        /* @nimbus pc=80192598 word=D00B0004 op=stfs */
        cpu->pc = 0x80192598u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8019259C: {
        /* @nimbus pc=8019259C word=D01F0020 op=stfs */
        cpu->pc = 0x8019259Cu;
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
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801925A0: {
        /* @nimbus pc=801925A0 word=48000124 op=b */
        cpu->pc = 0x801925A0u;
        goto n_801926C4;
    }
    n_801925A4: {
        /* @nimbus pc=801925A4 word=C1BF0010 op=lfs */
        cpu->pc = 0x801925A4u;
        n_downcount -= 7;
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
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801925A8: {
        /* @nimbus pc=801925A8 word=3D208034 op=addis */
        cpu->pc = 0x801925A8u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801925AC: {
        /* @nimbus pc=801925AC word=C189F3D8 op=lfs */
        cpu->pc = 0x801925ACu;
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
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0xFFFFF3D8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801925B0: {
        /* @nimbus pc=801925B0 word=EDBF6828 op=fsubs */
        cpu->pc = 0x801925B0u;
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
        nimbus_ppc_fsubs(cpu, 0xDu, 0x1Fu, 0xDu);
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801925B4: {
        /* @nimbus pc=801925B4 word=FC006A10 op=fabs */
        cpu->pc = 0x801925B4u;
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
        n_fpr_0 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
    }
    n_801925B8: {
        /* @nimbus pc=801925B8 word=FC006000 op=fcmpu */
        cpu->pc = 0x801925B8u;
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
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_801925BC: {
        /* @nimbus pc=801925BC word=41800108 op=bc */
        cpu->pc = 0x801925BCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801926C4;
        }
    }
    n_801925C0: {
        /* @nimbus pc=801925C0 word=3D208034 op=addis */
        cpu->pc = 0x801925C0u;
        n_downcount -= 80;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801925C4: {
        /* @nimbus pc=801925C4 word=C13F0014 op=lfs */
        cpu->pc = 0x801925C4u;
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
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801925C8: {
        /* @nimbus pc=801925C8 word=C009F3DC op=lfs */
        cpu->pc = 0x801925C8u;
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
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0xFFFFF3DCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801925CC: {
        /* @nimbus pc=801925CC word=3D608034 op=addis */
        cpu->pc = 0x801925CCu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_11 = v0;
    }
    n_801925D0: {
        /* @nimbus pc=801925D0 word=C10BF3E0 op=lfs */
        cpu->pc = 0x801925D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v2 = (v1 + 0xFFFFF3E0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801925D4: {
        /* @nimbus pc=801925D4 word=3D408034 op=addis */
        cpu->pc = 0x801925D4u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_10 = v0;
    }
    n_801925D8: {
        /* @nimbus pc=801925D8 word=EC006824 op=fdivs */
        cpu->pc = 0x801925D8u;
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
        cpu->gpr[10] = n_gpr_10;
        cpu->downcount = n_downcount;
        nimbus_ppc_fdivs(cpu, 0x0u, 0x0u, 0xDu);
    }
    n_801925DC: {
        /* @nimbus pc=801925DC word=391F0014 op=addi */
        cpu->pc = 0x801925DCu;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x14u);
        n_gpr_8 = v1;
    }
    n_801925E0: {
        /* @nimbus pc=801925E0 word=C0EAF3E4 op=lfs */
        cpu->pc = 0x801925E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0xFFFFF3E4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801925E4: {
        /* @nimbus pc=801925E4 word=ED8A0032 op=fmuls */
        cpu->pc = 0x801925E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[8] = n_gpr_8;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0xAu, 0x0u);
    }
    n_801925E8: {
        /* @nimbus pc=801925E8 word=EDA60032 op=fmuls */
        cpu->pc = 0x801925E8u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0x6u, 0x0u);
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801925EC: {
        /* @nimbus pc=801925EC word=D1810050 op=stfs */
        cpu->pc = 0x801925ECu;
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
        const u32 v2 = (v1 + 0x50u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801925F0: {
        /* @nimbus pc=801925F0 word=D1A10048 op=stfs */
        cpu->pc = 0x801925F0u;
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
        const u32 v2 = (v1 + 0x48u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801925F4: {
        /* @nimbus pc=801925F4 word=EC050032 op=fmuls */
        cpu->pc = 0x801925F4u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x5u, 0x0u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801925F8: {
        /* @nimbus pc=801925F8 word=D001004C op=stfs */
        cpu->pc = 0x801925F8u;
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
        const u32 v2 = (v1 + 0x4Cu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801925FC: {
        /* @nimbus pc=801925FC word=ED2901F2 op=fmuls */
        cpu->pc = 0x801925FCu;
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
        nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0x7u);
    }
    n_80192600: {
        /* @nimbus pc=80192600 word=81210048 op=lwz */
        cpu->pc = 0x80192600u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80192604: {
        /* @nimbus pc=80192604 word=816C0004 op=lwz */
        cpu->pc = 0x80192604u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_80192608: {
        /* @nimbus pc=80192608 word=800C0008 op=lwz */
        cpu->pc = 0x80192608u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8019260C: {
        /* @nimbus pc=8019260C word=91210038 op=stw */
        cpu->pc = 0x8019260Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80192610: {
        /* @nimbus pc=80192610 word=901E0008 op=stw */
        cpu->pc = 0x80192610u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80192614: {
        /* @nimbus pc=80192614 word=917E0004 op=stw */
        cpu->pc = 0x80192614u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80192618: {
        /* @nimbus pc=80192618 word=C1A10038 op=lfs */
        cpu->pc = 0x80192618u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8019261C: {
        /* @nimbus pc=8019261C word=C161003C op=lfs */
        cpu->pc = 0x8019261Cu;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80192620: {
        /* @nimbus pc=80192620 word=C1410040 op=lfs */
        cpu->pc = 0x80192620u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80192624: {
        /* @nimbus pc=80192624 word=EDAD0232 op=fmuls */
        cpu->pc = 0x80192624u;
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
    }
    n_80192628: {
        /* @nimbus pc=80192628 word=ED6B0232 op=fmuls */
        cpu->pc = 0x80192628u;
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
        nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0x8u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_8019262C: {
        /* @nimbus pc=8019262C word=D1A10058 op=stfs */
        cpu->pc = 0x8019262Cu;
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
        const u32 v2 = (v1 + 0x58u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192630: {
        /* @nimbus pc=80192630 word=ED4A0232 op=fmuls */
        cpu->pc = 0x80192630u;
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
        nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x8u);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
    }
    n_80192634: {
        /* @nimbus pc=80192634 word=D161005C op=stfs */
        cpu->pc = 0x80192634u;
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
        const u32 v2 = (v1 + 0x5Cu);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192638: {
        /* @nimbus pc=80192638 word=D1410060 op=stfs */
        cpu->pc = 0x80192638u;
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8019263C: {
        /* @nimbus pc=8019263C word=EDAD482A op=fadds */
        cpu->pc = 0x8019263Cu;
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
    }
    n_80192640: {
        /* @nimbus pc=80192640 word=C0080004 op=lfs */
        cpu->pc = 0x80192640u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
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
    n_80192644: {
        /* @nimbus pc=80192644 word=C1880008 op=lfs */
        cpu->pc = 0x80192644u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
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
    n_80192648: {
        /* @nimbus pc=80192648 word=EC0001F2 op=fmuls */
        cpu->pc = 0x80192648u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x7u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_8019264C: {
        /* @nimbus pc=8019264C word=D1A10048 op=stfs */
        cpu->pc = 0x8019264Cu;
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
        const u32 v2 = (v1 + 0x48u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192650: {
        /* @nimbus pc=80192650 word=ED8C01F2 op=fmuls */
        cpu->pc = 0x80192650u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x7u);
        n_fpr_9 = cpu->fpr[9];
    }
    n_80192654: {
        /* @nimbus pc=80192654 word=D1210068 op=stfs */
        cpu->pc = 0x80192654u;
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
        const u32 v2 = (v1 + 0x68u);
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192658: {
        /* @nimbus pc=80192658 word=ED6B002A op=fadds */
        cpu->pc = 0x80192658u;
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
        nimbus_ppc_fadds(cpu, 0xBu, 0xBu, 0x0u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_8019265C: {
        /* @nimbus pc=8019265C word=D001006C op=stfs */
        cpu->pc = 0x8019265Cu;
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
        const u32 v2 = (v1 + 0x6Cu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192660: {
        /* @nimbus pc=80192660 word=ED4A602A op=fadds */
        cpu->pc = 0x80192660u;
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
        nimbus_ppc_fadds(cpu, 0xAu, 0xAu, 0xCu);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
    }
    n_80192664: {
        /* @nimbus pc=80192664 word=D161004C op=stfs */
        cpu->pc = 0x80192664u;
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
        const u32 v2 = (v1 + 0x4Cu);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192668: {
        /* @nimbus pc=80192668 word=D1410050 op=stfs */
        cpu->pc = 0x80192668u;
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
        const u32 v2 = (v1 + 0x50u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8019266C: {
        /* @nimbus pc=8019266C word=D1810070 op=stfs */
        cpu->pc = 0x8019266Cu;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80192670: {
        /* @nimbus pc=80192670 word=80010048 op=lwz */
        cpu->pc = 0x80192670u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80192674: {
        /* @nimbus pc=80192674 word=812C0004 op=lwz */
        cpu->pc = 0x80192674u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80192678: {
        /* @nimbus pc=80192678 word=816C0008 op=lwz */
        cpu->pc = 0x80192678u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_8019267C: {
        /* @nimbus pc=8019267C word=901F0014 op=stw */
        cpu->pc = 0x8019267Cu;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x14u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80192680: {
        /* @nimbus pc=80192680 word=91280004 op=stw */
        cpu->pc = 0x80192680u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80192684: {
        /* @nimbus pc=80192684 word=91680008 op=stw */
        cpu->pc = 0x80192684u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80192688: {
        /* @nimbus pc=80192688 word=C1A80004 op=lfs */
        cpu->pc = 0x80192688u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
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
    n_8019268C: {
        /* @nimbus pc=8019268C word=C03F0014 op=lfs */
        cpu->pc = 0x8019268Cu;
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
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_80192690: {
        /* @nimbus pc=80192690 word=C0080008 op=lfs */
        cpu->pc = 0x80192690u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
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
    n_80192694: {
        /* @nimbus pc=80192694 word=EDAD0372 op=fmuls */
        cpu->pc = 0x80192694u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xDu);
    }
    n_80192698: {
        /* @nimbus pc=80192698 word=EC210072 op=fmuls */
        cpu->pc = 0x80192698u;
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
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0x1u);
        n_fpr_1 = cpu->fpr[1];
    }
    n_8019269C: {
        /* @nimbus pc=8019269C word=D0210048 op=stfs */
        cpu->pc = 0x8019269Cu;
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
        const u32 v2 = (v1 + 0x48u);
        const f64 v3 = n_fpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801926A0: {
        /* @nimbus pc=801926A0 word=EC000032 op=fmuls */
        cpu->pc = 0x801926A0u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801926A4: {
        /* @nimbus pc=801926A4 word=D1A1004C op=stfs */
        cpu->pc = 0x801926A4u;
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
        const u32 v2 = (v1 + 0x4Cu);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801926A8: {
        /* @nimbus pc=801926A8 word=D0010050 op=stfs */
        cpu->pc = 0x801926A8u;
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
        const u32 v2 = (v1 + 0x50u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801926AC: {
        /* @nimbus pc=801926AC word=C1AC0004 op=lfs */
        cpu->pc = 0x801926ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_12;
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
    n_801926B0: {
        /* @nimbus pc=801926B0 word=C00C0008 op=lfs */
        cpu->pc = 0x801926B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_12;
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
    n_801926B4: {
        /* @nimbus pc=801926B4 word=EC21682A op=fadds */
        cpu->pc = 0x801926B4u;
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
        nimbus_ppc_fadds(cpu, 0x1u, 0x1u, 0xDu);
    }
    n_801926B8: {
        /* @nimbus pc=801926B8 word=EC21002A op=fadds */
        cpu->pc = 0x801926B8u;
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
        nimbus_ppc_fadds(cpu, 0x1u, 0x1u, 0x0u);
    }
    n_801926BC: {
        /* @nimbus pc=801926BC word=4BFCD3BD op=b */
        cpu->pc = 0x801926BCu;
        n_lr = 0x801926C0u;
        cpu->lr = n_lr;
        cpu->pc = 0x8015FA78u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801926C0: {
        /* @nimbus pc=801926C0 word=D03F0020 op=stfs */
        cpu->pc = 0x801926C0u;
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
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801926C4: {
        /* @nimbus pc=801926C4 word=81410018 op=lwz */
        cpu->pc = 0x801926C4u;
        n_downcount -= 25;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_801926C8: {
        /* @nimbus pc=801926C8 word=397F0004 op=addi */
        cpu->pc = 0x801926C8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_11 = v1;
    }
    n_801926CC: {
        /* @nimbus pc=801926CC word=801D0008 op=lwz */
        cpu->pc = 0x801926CCu;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801926D0: {
        /* @nimbus pc=801926D0 word=813D0004 op=lwz */
        cpu->pc = 0x801926D0u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801926D4: {
        /* @nimbus pc=801926D4 word=915F0004 op=stw */
        cpu->pc = 0x801926D4u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801926D8: {
        /* @nimbus pc=801926D8 word=900B0008 op=stw */
        cpu->pc = 0x801926D8u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801926DC: {
        /* @nimbus pc=801926DC word=912B0004 op=stw */
        cpu->pc = 0x801926DCu;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801926E0: {
        /* @nimbus pc=801926E0 word=D3FF0010 op=stfs */
        cpu->pc = 0x801926E0u;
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
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801926E4: {
        /* @nimbus pc=801926E4 word=80010094 op=lwz */
        cpu->pc = 0x801926E4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x94u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801926E8: {
        /* @nimbus pc=801926E8 word=7C0803A6 op=mtspr */
        cpu->pc = 0x801926E8u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801926EC: {
        /* @nimbus pc=801926EC word=BBA1007C op=lmw */
        cpu->pc = 0x801926ECu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x7Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_29 = v2;
        cpu->gpr[29] = n_gpr_29;
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_30 = v3;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v4;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        n_gpr_31 = v4;
        cpu->gpr[31] = n_gpr_31;
    }
    n_801926F0: {
        /* @nimbus pc=801926F0 word=CBE10088 op=lfd */
        cpu->pc = 0x801926F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x88u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_31 = nimbus_f64_from_bits(v3);
        cpu->fpr[31] = n_fpr_31;
    }
    n_801926F4: {
        /* @nimbus pc=801926F4 word=38210090 op=addi */
        cpu->pc = 0x801926F4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x90u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_801926F8: {
        /* @nimbus pc=801926F8 word=4E800020 op=bclr */
        cpu->pc = 0x801926F8u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x801926FCu;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x801926C0u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_31 = cpu->gpr[31];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_31 = cpu->fpr[31];
            goto n_801926C0;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_801923D0(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x801923D0u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801923D0_base(cpu);
        return;
    }
    nimbus_hand_br_func_801923D0(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801923D0_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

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

/* Nimbus 0.1.0; options b3efdec12c6b79f3392f75871615785ce9f2c26d9e30ca63368992ae12a3ec67. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_8008E380(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_5 = cpu->gpr[5];
    u32 n_gpr_6 = cpu->gpr[6];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_10 = cpu->gpr[10];
    u32 n_gpr_11 = cpu->gpr[11];
    u32 n_gpr_13 = cpu->gpr[13];
    u32 n_gpr_25 = cpu->gpr[25];
    u32 n_gpr_26 = cpu->gpr[26];
    u32 n_gpr_27 = cpu->gpr[27];
    u32 n_gpr_28 = cpu->gpr[28];
    u32 n_gpr_29 = cpu->gpr[29];
    u32 n_gpr_30 = cpu->gpr[30];
    u32 n_gpr_31 = cpu->gpr[31];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_1 = cpu->fpr[1];
    f64 n_fpr_12 = cpu->fpr[12];
    f64 n_fpr_13 = cpu->fpr[13];
    f64 n_ps1_0 = cpu->ps1[0];
    f64 n_ps1_1 = cpu->ps1[1];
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
    u32 n_xer_so = ((cpu->xer >> 31) & 1u);
    u32 n_lr = cpu->lr;
    u32 n_ctr = cpu->ctr;
    s64 n_downcount = cpu->downcount;
    switch (cpu->pc) {
        case 0x8008E380u: goto n_8008E380;
        case 0x8008E384u: goto n_8008E384;
        case 0x8008E388u: goto n_8008E388;
        case 0x8008E38Cu: goto n_8008E38C;
        case 0x8008E390u: goto n_8008E390;
        case 0x8008E394u: goto n_8008E394;
        case 0x8008E398u: goto n_8008E398;
        case 0x8008E39Cu: goto n_8008E39C;
        case 0x8008E3A0u: goto n_8008E3A0;
        case 0x8008E3A4u: goto n_8008E3A4;
        case 0x8008E3A8u: goto n_8008E3A8;
        case 0x8008E3ACu: goto n_8008E3AC;
        case 0x8008E3B0u: goto n_8008E3B0;
        case 0x8008E3B4u: goto n_8008E3B4;
        case 0x8008E3B8u: goto n_8008E3B8;
        case 0x8008E3BCu: goto n_8008E3BC;
        case 0x8008E3C0u: goto n_8008E3C0;
        case 0x8008E3C4u: goto n_8008E3C4;
        case 0x8008E3C8u: goto n_8008E3C8;
        case 0x8008E3CCu: goto n_8008E3CC;
        case 0x8008E3D0u: goto n_8008E3D0;
        case 0x8008E3D4u: goto n_8008E3D4;
        case 0x8008E3D8u: goto n_8008E3D8;
        case 0x8008E3DCu: goto n_8008E3DC;
        case 0x8008E3E0u: goto n_8008E3E0;
        case 0x8008E3E4u: goto n_8008E3E4;
        case 0x8008E3E8u: goto n_8008E3E8;
        case 0x8008E3ECu: goto n_8008E3EC;
        case 0x8008E3F0u: goto n_8008E3F0;
        case 0x8008E3F4u: goto n_8008E3F4;
        case 0x8008E3F8u: goto n_8008E3F8;
        case 0x8008E3FCu: goto n_8008E3FC;
        case 0x8008E400u: goto n_8008E400;
        case 0x8008E404u: goto n_8008E404;
        case 0x8008E408u: goto n_8008E408;
        case 0x8008E40Cu: goto n_8008E40C;
        case 0x8008E410u: goto n_8008E410;
        case 0x8008E414u: goto n_8008E414;
        case 0x8008E418u: goto n_8008E418;
        case 0x8008E41Cu: goto n_8008E41C;
        case 0x8008E420u: goto n_8008E420;
        case 0x8008E424u: goto n_8008E424;
        case 0x8008E428u: goto n_8008E428;
        case 0x8008E42Cu: goto n_8008E42C;
        case 0x8008E430u: goto n_8008E430;
        case 0x8008E434u: goto n_8008E434;
        case 0x8008E438u: goto n_8008E438;
        case 0x8008E43Cu: goto n_8008E43C;
        case 0x8008E440u: goto n_8008E440;
        case 0x8008E444u: goto n_8008E444;
        case 0x8008E448u: goto n_8008E448;
        case 0x8008E44Cu: goto n_8008E44C;
        case 0x8008E450u: goto n_8008E450;
        case 0x8008E454u: goto n_8008E454;
        case 0x8008E458u: goto n_8008E458;
        case 0x8008E45Cu: goto n_8008E45C;
        case 0x8008E460u: goto n_8008E460;
        case 0x8008E464u: goto n_8008E464;
        case 0x8008E468u: goto n_8008E468;
        case 0x8008E46Cu: goto n_8008E46C;
        case 0x8008E470u: goto n_8008E470;
        case 0x8008E474u: goto n_8008E474;
        case 0x8008E478u: goto n_8008E478;
        case 0x8008E47Cu: goto n_8008E47C;
        case 0x8008E480u: goto n_8008E480;
        case 0x8008E484u: goto n_8008E484;
        case 0x8008E488u: goto n_8008E488;
        case 0x8008E48Cu: goto n_8008E48C;
        case 0x8008E490u: goto n_8008E490;
        case 0x8008E494u: goto n_8008E494;
        case 0x8008E498u: goto n_8008E498;
        case 0x8008E49Cu: goto n_8008E49C;
        case 0x8008E4A0u: goto n_8008E4A0;
        case 0x8008E4A4u: goto n_8008E4A4;
        case 0x8008E4A8u: goto n_8008E4A8;
        case 0x8008E4ACu: goto n_8008E4AC;
        case 0x8008E4B0u: goto n_8008E4B0;
        case 0x8008E4B4u: goto n_8008E4B4;
        case 0x8008E4B8u: goto n_8008E4B8;
        case 0x8008E4BCu: goto n_8008E4BC;
        case 0x8008E4C0u: goto n_8008E4C0;
        case 0x8008E4C4u: goto n_8008E4C4;
        case 0x8008E4C8u: goto n_8008E4C8;
        case 0x8008E4CCu: goto n_8008E4CC;
        case 0x8008E4D0u: goto n_8008E4D0;
        case 0x8008E4D4u: goto n_8008E4D4;
        case 0x8008E4D8u: goto n_8008E4D8;
        case 0x8008E4DCu: goto n_8008E4DC;
        case 0x8008E4E0u: goto n_8008E4E0;
        case 0x8008E4E4u: goto n_8008E4E4;
        case 0x8008E4E8u: goto n_8008E4E8;
        case 0x8008E4ECu: goto n_8008E4EC;
        case 0x8008E4F0u: goto n_8008E4F0;
        case 0x8008E4F4u: goto n_8008E4F4;
        case 0x8008E4F8u: goto n_8008E4F8;
        case 0x8008E4FCu: goto n_8008E4FC;
        case 0x8008E500u: goto n_8008E500;
        case 0x8008E504u: goto n_8008E504;
        case 0x8008E508u: goto n_8008E508;
        case 0x8008E50Cu: goto n_8008E50C;
        case 0x8008E510u: goto n_8008E510;
        case 0x8008E514u: goto n_8008E514;
        case 0x8008E518u: goto n_8008E518;
        case 0x8008E51Cu: goto n_8008E51C;
        case 0x8008E520u: goto n_8008E520;
        case 0x8008E524u: goto n_8008E524;
        case 0x8008E528u: goto n_8008E528;
        case 0x8008E52Cu: goto n_8008E52C;
        case 0x8008E530u: goto n_8008E530;
        case 0x8008E534u: goto n_8008E534;
        case 0x8008E538u: goto n_8008E538;
        case 0x8008E53Cu: goto n_8008E53C;
        case 0x8008E540u: goto n_8008E540;
        case 0x8008E544u: goto n_8008E544;
        case 0x8008E548u: goto n_8008E548;
        case 0x8008E54Cu: goto n_8008E54C;
        case 0x8008E550u: goto n_8008E550;
        case 0x8008E554u: goto n_8008E554;
        case 0x8008E558u: goto n_8008E558;
        case 0x8008E55Cu: goto n_8008E55C;
        case 0x8008E560u: goto n_8008E560;
        case 0x8008E564u: goto n_8008E564;
        case 0x8008E568u: goto n_8008E568;
        case 0x8008E56Cu: goto n_8008E56C;
        case 0x8008E570u: goto n_8008E570;
        case 0x8008E574u: goto n_8008E574;
        case 0x8008E578u: goto n_8008E578;
        case 0x8008E57Cu: goto n_8008E57C;
        case 0x8008E580u: goto n_8008E580;
        case 0x8008E584u: goto n_8008E584;
        case 0x8008E588u: goto n_8008E588;
        case 0x8008E58Cu: goto n_8008E58C;
        case 0x8008E590u: goto n_8008E590;
        case 0x8008E594u: goto n_8008E594;
        case 0x8008E598u: goto n_8008E598;
        case 0x8008E59Cu: goto n_8008E59C;
        case 0x8008E5A0u: goto n_8008E5A0;
        case 0x8008E5A4u: goto n_8008E5A4;
        case 0x8008E5A8u: goto n_8008E5A8;
        case 0x8008E5ACu: goto n_8008E5AC;
        case 0x8008E5B0u: goto n_8008E5B0;
        case 0x8008E5B4u: goto n_8008E5B4;
        case 0x8008E5B8u: goto n_8008E5B8;
        case 0x8008E5BCu: goto n_8008E5BC;
        case 0x8008E5C0u: goto n_8008E5C0;
        case 0x8008E5C4u: goto n_8008E5C4;
        case 0x8008E5C8u: goto n_8008E5C8;
        case 0x8008E5CCu: goto n_8008E5CC;
        case 0x8008E5D0u: goto n_8008E5D0;
        case 0x8008E5D4u: goto n_8008E5D4;
        case 0x8008E5D8u: goto n_8008E5D8;
        case 0x8008E5DCu: goto n_8008E5DC;
        case 0x8008E5E0u: goto n_8008E5E0;
        case 0x8008E5E4u: goto n_8008E5E4;
        case 0x8008E5E8u: goto n_8008E5E8;
        case 0x8008E5ECu: goto n_8008E5EC;
        case 0x8008E5F0u: goto n_8008E5F0;
        case 0x8008E5F4u: goto n_8008E5F4;
        case 0x8008E5F8u: goto n_8008E5F8;
        case 0x8008E5FCu: goto n_8008E5FC;
        case 0x8008E600u: goto n_8008E600;
        case 0x8008E604u: goto n_8008E604;
        case 0x8008E608u: goto n_8008E608;
        case 0x8008E60Cu: goto n_8008E60C;
        case 0x8008E610u: goto n_8008E610;
        case 0x8008E614u: goto n_8008E614;
        case 0x8008E618u: goto n_8008E618;
        case 0x8008E61Cu: goto n_8008E61C;
        case 0x8008E620u: goto n_8008E620;
        case 0x8008E624u: goto n_8008E624;
        case 0x8008E628u: goto n_8008E628;
        case 0x8008E62Cu: goto n_8008E62C;
        case 0x8008E630u: goto n_8008E630;
        case 0x8008E634u: goto n_8008E634;
        case 0x8008E638u: goto n_8008E638;
        case 0x8008E63Cu: goto n_8008E63C;
        case 0x8008E640u: goto n_8008E640;
        case 0x8008E644u: goto n_8008E644;
        case 0x8008E648u: goto n_8008E648;
        case 0x8008E64Cu: goto n_8008E64C;
        case 0x8008E650u: goto n_8008E650;
        case 0x8008E654u: goto n_8008E654;
        case 0x8008E658u: goto n_8008E658;
        case 0x8008E65Cu: goto n_8008E65C;
        case 0x8008E660u: goto n_8008E660;
        case 0x8008E664u: goto n_8008E664;
        case 0x8008E668u: goto n_8008E668;
        case 0x8008E66Cu: goto n_8008E66C;
        case 0x8008E670u: goto n_8008E670;
        case 0x8008E674u: goto n_8008E674;
        case 0x8008E678u: goto n_8008E678;
        case 0x8008E67Cu: goto n_8008E67C;
        case 0x8008E680u: goto n_8008E680;
        case 0x8008E684u: goto n_8008E684;
        case 0x8008E688u: goto n_8008E688;
        case 0x8008E68Cu: goto n_8008E68C;
        case 0x8008E690u: goto n_8008E690;
        case 0x8008E694u: goto n_8008E694;
        case 0x8008E698u: goto n_8008E698;
        case 0x8008E69Cu: goto n_8008E69C;
        case 0x8008E6A0u: goto n_8008E6A0;
        case 0x8008E6A4u: goto n_8008E6A4;
        case 0x8008E6A8u: goto n_8008E6A8;
        case 0x8008E6ACu: goto n_8008E6AC;
        case 0x8008E6B0u: goto n_8008E6B0;
        case 0x8008E6B4u: goto n_8008E6B4;
        case 0x8008E6B8u: goto n_8008E6B8;
        case 0x8008E6BCu: goto n_8008E6BC;
        case 0x8008E6C0u: goto n_8008E6C0;
        case 0x8008E6C4u: goto n_8008E6C4;
        case 0x8008E6C8u: goto n_8008E6C8;
        case 0x8008E6CCu: goto n_8008E6CC;
        case 0x8008E6D0u: goto n_8008E6D0;
        case 0x8008E6D4u: goto n_8008E6D4;
        case 0x8008E6D8u: goto n_8008E6D8;
        case 0x8008E6DCu: goto n_8008E6DC;
        case 0x8008E6E0u: goto n_8008E6E0;
        case 0x8008E6E4u: goto n_8008E6E4;
        case 0x8008E6E8u: goto n_8008E6E8;
        case 0x8008E6ECu: goto n_8008E6EC;
        case 0x8008E6F0u: goto n_8008E6F0;
        case 0x8008E6F4u: goto n_8008E6F4;
        case 0x8008E6F8u: goto n_8008E6F8;
        case 0x8008E6FCu: goto n_8008E6FC;
        case 0x8008E700u: goto n_8008E700;
        case 0x8008E704u: goto n_8008E704;
        case 0x8008E708u: goto n_8008E708;
        case 0x8008E70Cu: goto n_8008E70C;
        case 0x8008E710u: goto n_8008E710;
        case 0x8008E714u: goto n_8008E714;
        case 0x8008E718u: goto n_8008E718;
        case 0x8008E71Cu: goto n_8008E71C;
        case 0x8008E720u: goto n_8008E720;
        case 0x8008E724u: goto n_8008E724;
        case 0x8008E728u: goto n_8008E728;
        case 0x8008E72Cu: goto n_8008E72C;
        case 0x8008E730u: goto n_8008E730;
        case 0x8008E734u: goto n_8008E734;
        case 0x8008E738u: goto n_8008E738;
        case 0x8008E73Cu: goto n_8008E73C;
        case 0x8008E740u: goto n_8008E740;
        case 0x8008E744u: goto n_8008E744;
        case 0x8008E748u: goto n_8008E748;
        case 0x8008E74Cu: goto n_8008E74C;
        case 0x8008E750u: goto n_8008E750;
        case 0x8008E754u: goto n_8008E754;
        case 0x8008E758u: goto n_8008E758;
        case 0x8008E75Cu: goto n_8008E75C;
        case 0x8008E760u: goto n_8008E760;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_8008E380: {
        /* @nimbus pc=8008E380 word=9421FFD8 op=stwu */
        cpu->pc = 0x8008E380u;
        n_downcount -= 18;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFFD8u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_8008E384: {
        /* @nimbus pc=8008E384 word=7C0802A6 op=mfspr */
        cpu->pc = 0x8008E384u;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_8008E388: {
        /* @nimbus pc=8008E388 word=BF21000C op=stmw */
        cpu->pc = 0x8008E388u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xCu);
        const u32 v2 = n_gpr_25;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_26;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_27;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
        const u32 v5 = n_gpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, (u64)(v5))) return;
        const u32 v6 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x10u), 4u, (u64)(v6))) return;
        const u32 v7 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x14u), 4u, (u64)(v7))) return;
        const u32 v8 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x18u), 4u, (u64)(v8))) return;
    }
    n_8008E38C: {
        /* @nimbus pc=8008E38C word=9001002C op=stw */
        cpu->pc = 0x8008E38Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x2Cu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8008E390: {
        /* @nimbus pc=8008E390 word=7C7E1B78 op=or */
        cpu->pc = 0x8008E390u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
    }
    n_8008E394: {
        /* @nimbus pc=8008E394 word=801E02D0 op=lwz */
        cpu->pc = 0x8008E394u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x2D0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8008E398: {
        /* @nimbus pc=8008E398 word=2C000000 op=cmpi */
        cpu->pc = 0x8008E398u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E39C: {
        /* @nimbus pc=8008E39C word=40810050 op=bc */
        cpu->pc = 0x8008E39Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x0u))) {
            cpu->gpr[30] = n_gpr_30;
            goto n_8008E3EC;
        }
    }
    n_8008E3A0: {
        /* @nimbus pc=8008E3A0 word=807E00AC op=lwz */
        cpu->pc = 0x8008E3A0u;
        n_downcount -= 10;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0xACu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_8008E3A4: {
        /* @nimbus pc=8008E3A4 word=3FE08032 op=addis */
        cpu->pc = 0x8008E3A4u;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_31 = v0;
    }
    n_8008E3A8: {
        /* @nimbus pc=8008E3A8 word=389FF7C0 op=addi */
        cpu->pc = 0x8008E3A8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0xFFFFF7C0u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_8008E3AC: {
        /* @nimbus pc=8008E3AC word=8123000C op=lwz */
        cpu->pc = 0x8008E3ACu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E3B0: {
        /* @nimbus pc=8008E3B0 word=A8090040 op=lha */
        cpu->pc = 0x8008E3B0u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x40u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_8008E3B4: {
        /* @nimbus pc=8008E3B4 word=81290044 op=lwz */
        cpu->pc = 0x8008E3B4u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x44u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E3B8: {
        /* @nimbus pc=8008E3B8 word=7C630214 op=add */
        cpu->pc = 0x8008E3B8u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
    }
    n_8008E3BC: {
        /* @nimbus pc=8008E3BC word=7D2803A6 op=mtspr */
        cpu->pc = 0x8008E3BCu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        n_lr = v0;
    }
    n_8008E3C0: {
        /* @nimbus pc=8008E3C0 word=4E800021 op=bclr */
        cpu->pc = 0x8008E3C0u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            n_lr = 0x8008E3C4u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_8008E3C4: {
        /* @nimbus pc=8008E3C4 word=2C030000 op=cmpi */
        cpu->pc = 0x8008E3C4u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E3C8: {
        /* @nimbus pc=8008E3C8 word=40820024 op=bc */
        cpu->pc = 0x8008E3C8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            goto n_8008E3EC;
        }
    }
    n_8008E3CC: {
        /* @nimbus pc=8008E3CC word=807E00AC op=lwz */
        cpu->pc = 0x8008E3CCu;
        n_downcount -= 9;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = (v0 + 0xACu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_8008E3D0: {
        /* @nimbus pc=8008E3D0 word=389FF7C0 op=addi */
        cpu->pc = 0x8008E3D0u;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 + 0xFFFFF7C0u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_8008E3D4: {
        /* @nimbus pc=8008E3D4 word=8123000C op=lwz */
        cpu->pc = 0x8008E3D4u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E3D8: {
        /* @nimbus pc=8008E3D8 word=A8090010 op=lha */
        cpu->pc = 0x8008E3D8u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x10u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_8008E3DC: {
        /* @nimbus pc=8008E3DC word=81290014 op=lwz */
        cpu->pc = 0x8008E3DCu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x14u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E3E0: {
        /* @nimbus pc=8008E3E0 word=7C630214 op=add */
        cpu->pc = 0x8008E3E0u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8008E3E4: {
        /* @nimbus pc=8008E3E4 word=7D2803A6 op=mtspr */
        cpu->pc = 0x8008E3E4u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        n_lr = v0;
    }
    n_8008E3E8: {
        /* @nimbus pc=8008E3E8 word=4E800021 op=bclr */
        cpu->pc = 0x8008E3E8u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->gpr[1] = n_gpr_1;
            n_lr = 0x8008E3ECu;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_8008E3EC: {
        /* @nimbus pc=8008E3EC word=812D8060 op=lwz */
        cpu->pc = 0x8008E3ECu;
        n_downcount -= 5;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8060u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E3F0: {
        /* @nimbus pc=8008E3F0 word=81690238 op=lwz */
        cpu->pc = 0x8008E3F0u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x238u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_8008E3F4: {
        /* @nimbus pc=8008E3F4 word=800B0004 op=lwz */
        cpu->pc = 0x8008E3F4u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8008E3F8: {
        /* @nimbus pc=8008E3F8 word=2C000000 op=cmpi */
        cpu->pc = 0x8008E3F8u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E3FC: {
        /* @nimbus pc=8008E3FC word=41820354 op=bc */
        cpu->pc = 0x8008E3FCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8008E750;
        } else {
            cpu->gpr[1] = n_gpr_1;
        }
    }
    n_8008E400: {
        /* @nimbus pc=8008E400 word=806D8040 op=lwz */
        cpu->pc = 0x8008E400u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8040u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8008E404: {
        /* @nimbus pc=8008E404 word=4BF7D325 op=b */
        cpu->pc = 0x8008E404u;
        n_lr = 0x8008E408u;
        cpu->lr = n_lr;
        cpu->pc = 0x8000B728u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8008E408: {
        /* @nimbus pc=8008E408 word=2C030000 op=cmpi */
        cpu->pc = 0x8008E408u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E40C: {
        /* @nimbus pc=8008E40C word=41820020 op=bc */
        cpu->pc = 0x8008E40Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8008E42C;
        }
    }
    n_8008E410: {
        /* @nimbus pc=8008E410 word=3D208032 op=addis */
        cpu->pc = 0x8008E410u;
        n_downcount -= 7;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_8008E414: {
        /* @nimbus pc=8008E414 word=806D8040 op=lwz */
        cpu->pc = 0x8008E414u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8040u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8008E418: {
        /* @nimbus pc=8008E418 word=C029F7D4 op=lfs */
        cpu->pc = 0x8008E418u;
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
        const u32 v2 = (v1 + 0xFFFFF7D4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_8008E41C: {
        /* @nimbus pc=8008E41C word=38800004 op=addi */
        cpu->pc = 0x8008E41Cu;
        const u32 v0 = (0x0u + 0x4u);
        n_gpr_4 = v0;
        cpu->gpr[4] = n_gpr_4;
    }
    n_8008E420: {
        /* @nimbus pc=8008E420 word=38A0005B op=addi */
        cpu->pc = 0x8008E420u;
        const u32 v0 = (0x0u + 0x5Bu);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_8008E424: {
        /* @nimbus pc=8008E424 word=38C00000 op=addi */
        cpu->pc = 0x8008E424u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_6 = v0;
        cpu->gpr[6] = n_gpr_6;
    }
    n_8008E428: {
        /* @nimbus pc=8008E428 word=4BF7B661 op=b */
        cpu->pc = 0x8008E428u;
        n_lr = 0x8008E42Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x80009A88u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8008E42C: {
        /* @nimbus pc=8008E42C word=7FC3F378 op=or */
        cpu->pc = 0x8008E42Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8008E430: {
        /* @nimbus pc=8008E430 word=480044E5 op=b */
        cpu->pc = 0x8008E430u;
        n_lr = 0x8008E434u;
        cpu->lr = n_lr;
        cpu->pc = 0x80092914u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8008E434: {
        /* @nimbus pc=8008E434 word=807E159C op=lwz */
        cpu->pc = 0x8008E434u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x159Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8008E438: {
        /* @nimbus pc=8008E438 word=4800CF75 op=b */
        cpu->pc = 0x8008E438u;
        n_lr = 0x8008E43Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x8009B3ACu;
        cpu->downcount = n_downcount;
        return;
    }
    n_8008E43C: {
        /* @nimbus pc=8008E43C word=807E0720 op=lwz */
        cpu->pc = 0x8008E43Cu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x720u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_8008E440: {
        /* @nimbus pc=8008E440 word=2C030000 op=cmpi */
        cpu->pc = 0x8008E440u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E444: {
        /* @nimbus pc=8008E444 word=41820008 op=bc */
        cpu->pc = 0x8008E444u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8008E44C;
        }
    }
    n_8008E448: {
        /* @nimbus pc=8008E448 word=4800B8D1 op=b */
        cpu->pc = 0x8008E448u;
        n_downcount -= 1;
        n_lr = 0x8008E44Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x80099D18u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8008E44C: {
        /* @nimbus pc=8008E44C word=3BBE07E8 op=addi */
        cpu->pc = 0x8008E44Cu;
        n_downcount -= 7;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x7E8u);
        n_gpr_29 = v1;
    }
    n_8008E450: {
        /* @nimbus pc=8008E450 word=3D20803A op=addis */
        cpu->pc = 0x8008E450u;
        const u32 v0 = (0x0u + 0x803A0000u);
        n_gpr_9 = v0;
    }
    n_8008E454: {
        /* @nimbus pc=8008E454 word=3B6935A0 op=addi */
        cpu->pc = 0x8008E454u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x35A0u);
        n_gpr_27 = v1;
    }
    n_8008E458: {
        /* @nimbus pc=8008E458 word=3B5E07B8 op=addi */
        cpu->pc = 0x8008E458u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x7B8u);
        n_gpr_26 = v1;
    }
    n_8008E45C: {
        /* @nimbus pc=8008E45C word=3B3E15A0 op=addi */
        cpu->pc = 0x8008E45Cu;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x15A0u);
        n_gpr_25 = v1;
    }
    n_8008E460: {
        /* @nimbus pc=8008E460 word=7FBFEB78 op=or */
        cpu->pc = 0x8008E460u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_31 = v2;
    }
    n_8008E464: {
        /* @nimbus pc=8008E464 word=3B9E07FC op=addi */
        cpu->pc = 0x8008E464u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x7FCu);
        n_gpr_28 = v1;
    }
    n_8008E468: {
        /* @nimbus pc=8008E468 word=807F0000 op=lwz */
        cpu->pc = 0x8008E468u;
        n_downcount -= 10;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_8008E46C: {
        /* @nimbus pc=8008E46C word=C03B001C op=lfs */
        cpu->pc = 0x8008E46Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_27;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_8008E470: {
        /* @nimbus pc=8008E470 word=3BFF0004 op=addi */
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_31 = v1;
    }
    n_8008E474: {
        /* @nimbus pc=8008E474 word=81230004 op=lwz */
        cpu->pc = 0x8008E474u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E478: {
        /* @nimbus pc=8008E478 word=A8090058 op=lha */
        cpu->pc = 0x8008E478u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x58u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_8008E47C: {
        /* @nimbus pc=8008E47C word=8129005C op=lwz */
        cpu->pc = 0x8008E47Cu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x5Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E480: {
        /* @nimbus pc=8008E480 word=7C630214 op=add */
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8008E484: {
        /* @nimbus pc=8008E484 word=7D2803A6 op=mtspr */
        cpu->pc = 0x8008E484u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        n_lr = v0;
    }
    n_8008E488: {
        /* @nimbus pc=8008E488 word=4E800021 op=bclr */
        cpu->pc = 0x8008E488u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[31] = n_gpr_31;
            n_lr = 0x8008E48Cu;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_8008E48C: {
        /* @nimbus pc=8008E48C word=7C1FE000 op=cmp */
        n_downcount -= 2;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_28;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_8008E490: {
        /* @nimbus pc=8008E490 word=4081FFD8 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x0u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->gpr[25] = n_gpr_25;
                cpu->gpr[26] = n_gpr_26;
                cpu->gpr[27] = n_gpr_27;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[29] = n_gpr_29;
                cpu->gpr[31] = n_gpr_31;
                cpu->pc = 0x8008E468u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_8008E468;
        } else {
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[31] = n_gpr_31;
        }
    }
    n_8008E494: {
        /* @nimbus pc=8008E494 word=3B800000 op=addi */
        cpu->pc = 0x8008E494u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_28 = v0;
    }
    n_8008E498: {
        /* @nimbus pc=8008E498 word=3BE00000 op=addi */
        cpu->pc = 0x8008E498u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_31 = v0;
    }
    n_8008E49C: {
        /* @nimbus pc=8008E49C word=7C7FE82E op=lwzx */
        cpu->pc = 0x8008E49Cu;
        n_downcount -= 8;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 + v1);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_3 = v3;
    }
    n_8008E4A0: {
        /* @nimbus pc=8008E4A0 word=81230004 op=lwz */
        cpu->pc = 0x8008E4A0u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E4A4: {
        /* @nimbus pc=8008E4A4 word=A8090038 op=lha */
        cpu->pc = 0x8008E4A4u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_8008E4A8: {
        /* @nimbus pc=8008E4A8 word=8129003C op=lwz */
        cpu->pc = 0x8008E4A8u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x3Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E4AC: {
        /* @nimbus pc=8008E4AC word=7C630214 op=add */
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
    }
    n_8008E4B0: {
        /* @nimbus pc=8008E4B0 word=7D2803A6 op=mtspr */
        cpu->pc = 0x8008E4B0u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        n_lr = v0;
    }
    n_8008E4B4: {
        /* @nimbus pc=8008E4B4 word=4E800021 op=bclr */
        cpu->pc = 0x8008E4B4u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[31] = n_gpr_31;
            n_lr = 0x8008E4B8u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_8008E4B8: {
        /* @nimbus pc=8008E4B8 word=2C030000 op=cmpi */
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E4BC: {
        /* @nimbus pc=8008E4BC word=41820098 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8008E554;
        }
    }
    n_8008E4C0: {
        /* @nimbus pc=8008E4C0 word=801E071C op=lwz */
        cpu->pc = 0x8008E4C0u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x71Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8008E4C4: {
        /* @nimbus pc=8008E4C4 word=7C1C0000 op=cmp */
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_0;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_8008E4C8: {
        /* @nimbus pc=8008E4C8 word=41820068 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[28] = n_gpr_28;
            goto n_8008E530;
        }
    }
    n_8008E4CC: {
        /* @nimbus pc=8008E4CC word=2C000005 op=cmpi */
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x5u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x5u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E4D0: {
        /* @nimbus pc=8008E4D0 word=41810024 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            cpu->gpr[0] = n_gpr_0;
            goto n_8008E4F4;
        }
    }
    n_8008E4D4: {
        /* @nimbus pc=8008E4D4 word=5400103A op=rlwinm */
        n_downcount -= 9;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x2u) & 0xFFFFFFFCu);
        n_gpr_0 = v1;
    }
    n_8008E4D8: {
        /* @nimbus pc=8008E4D8 word=7D7D002E op=lwzx */
        cpu->pc = 0x8008E4D8u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = (v0 + v1);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_11 = v3;
    }
    n_8008E4DC: {
        /* @nimbus pc=8008E4DC word=812B0004 op=lwz */
        cpu->pc = 0x8008E4DCu;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E4E0: {
        /* @nimbus pc=8008E4E0 word=A8690048 op=lha */
        cpu->pc = 0x8008E4E0u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x48u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_8008E4E4: {
        /* @nimbus pc=8008E4E4 word=8009004C op=lwz */
        cpu->pc = 0x8008E4E4u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x4Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8008E4E8: {
        /* @nimbus pc=8008E4E8 word=7C6B1A14 op=add */
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8008E4EC: {
        /* @nimbus pc=8008E4EC word=7C0803A6 op=mtspr */
        cpu->pc = 0x8008E4ECu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_8008E4F0: {
        /* @nimbus pc=8008E4F0 word=4E800021 op=bclr */
        cpu->pc = 0x8008E4F0u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[31] = n_gpr_31;
            n_lr = 0x8008E4F4u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_8008E4F4: {
        /* @nimbus pc=8008E4F4 word=7C7FE82E op=lwzx */
        cpu->pc = 0x8008E4F4u;
        n_downcount -= 8;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = n_gpr_29;
        cpu->gpr[29] = n_gpr_29;
        const u32 v2 = (v0 + v1);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_3 = v3;
    }
    n_8008E4F8: {
        /* @nimbus pc=8008E4F8 word=81230004 op=lwz */
        cpu->pc = 0x8008E4F8u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E4FC: {
        /* @nimbus pc=8008E4FC word=A8090040 op=lha */
        cpu->pc = 0x8008E4FCu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x40u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_8008E500: {
        /* @nimbus pc=8008E500 word=81290044 op=lwz */
        cpu->pc = 0x8008E500u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x44u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E504: {
        /* @nimbus pc=8008E504 word=7C630214 op=add */
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
    }
    n_8008E508: {
        /* @nimbus pc=8008E508 word=7D2803A6 op=mtspr */
        cpu->pc = 0x8008E508u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        n_lr = v0;
    }
    n_8008E50C: {
        /* @nimbus pc=8008E50C word=4E800021 op=bclr */
        cpu->pc = 0x8008E50Cu;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[28] = n_gpr_28;
            n_lr = 0x8008E510u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_8008E510: {
        /* @nimbus pc=8008E510 word=801E0720 op=lwz */
        cpu->pc = 0x8008E510u;
        n_downcount -= 5;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x720u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8008E514: {
        /* @nimbus pc=8008E514 word=907E07E0 op=stw */
        cpu->pc = 0x8008E514u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x7E0u);
        const u32 v2 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8008E518: {
        /* @nimbus pc=8008E518 word=939E071C op=stw */
        cpu->pc = 0x8008E518u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x71Cu);
        const u32 v2 = n_gpr_28;
        cpu->gpr[28] = n_gpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8008E51C: {
        /* @nimbus pc=8008E51C word=2C000000 op=cmpi */
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E520: {
        /* @nimbus pc=8008E520 word=41820044 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[0] = n_gpr_0;
            goto n_8008E564;
        } else {
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
        }
    }
    n_8008E524: {
        /* @nimbus pc=8008E524 word=7C030378 op=or */
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8008E528: {
        /* @nimbus pc=8008E528 word=4800B7F1 op=b */
        n_lr = 0x8008E52Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x80099D18u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8008E52C: {
        /* @nimbus pc=8008E52C word=48000038 op=b */
        n_downcount -= 1;
        goto n_8008E564;
    }
    n_8008E530: {
        /* @nimbus pc=8008E530 word=7C7FE82E op=lwzx */
        cpu->pc = 0x8008E530u;
        n_downcount -= 8;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = n_gpr_29;
        cpu->gpr[29] = n_gpr_29;
        const u32 v2 = (v0 + v1);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_3 = v3;
    }
    n_8008E534: {
        /* @nimbus pc=8008E534 word=81230004 op=lwz */
        cpu->pc = 0x8008E534u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E538: {
        /* @nimbus pc=8008E538 word=A8090050 op=lha */
        cpu->pc = 0x8008E538u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x50u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_8008E53C: {
        /* @nimbus pc=8008E53C word=81290054 op=lwz */
        cpu->pc = 0x8008E53Cu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x54u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E540: {
        /* @nimbus pc=8008E540 word=7C630214 op=add */
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
    }
    n_8008E544: {
        /* @nimbus pc=8008E544 word=7D2803A6 op=mtspr */
        cpu->pc = 0x8008E544u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        n_lr = v0;
    }
    n_8008E548: {
        /* @nimbus pc=8008E548 word=4E800021 op=bclr */
        cpu->pc = 0x8008E548u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            n_lr = 0x8008E54Cu;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_8008E54C: {
        /* @nimbus pc=8008E54C word=907E07E0 op=stw */
        cpu->pc = 0x8008E54Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x7E0u);
        const u32 v2 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8008E550: {
        /* @nimbus pc=8008E550 word=48000014 op=b */
        goto n_8008E564;
    }
    n_8008E554: {
        /* @nimbus pc=8008E554 word=3B9C0001 op=addi */
        n_downcount -= 4;
        const u32 v0 = n_gpr_28;
        cpu->gpr[28] = n_gpr_28;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_28 = v1;
    }
    n_8008E558: {
        /* @nimbus pc=8008E558 word=3BFF0004 op=addi */
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_31 = v1;
    }
    n_8008E55C: {
        /* @nimbus pc=8008E55C word=2C1C0005 op=cmpi */
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x5u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x5u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E560: {
        /* @nimbus pc=8008E560 word=4081FF3C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x0u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->gpr[25] = n_gpr_25;
                cpu->gpr[26] = n_gpr_26;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[29] = n_gpr_29;
                cpu->gpr[31] = n_gpr_31;
                cpu->pc = 0x8008E49Cu;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_8008E49C;
        } else {
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[31] = n_gpr_31;
        }
    }
    n_8008E564: {
        /* @nimbus pc=8008E564 word=3920000A op=addi */
        cpu->pc = 0x8008E564u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0xAu);
        n_gpr_9 = v0;
    }
    n_8008E568: {
        /* @nimbus pc=8008E568 word=7F4BD378 op=or */
        cpu->pc = 0x8008E568u;
        const u32 v0 = n_gpr_26;
        const u32 v1 = n_gpr_26;
        cpu->gpr[26] = n_gpr_26;
        const u32 v2 = (v0 | v1);
        n_gpr_11 = v2;
    }
    n_8008E56C: {
        /* @nimbus pc=8008E56C word=7D2903A6 op=mtspr */
        cpu->pc = 0x8008E56Cu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        n_ctr = v0;
    }
    n_8008E570: {
        /* @nimbus pc=8008E570 word=38000000 op=addi */
        cpu->pc = 0x8008E570u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_8008E574: {
        /* @nimbus pc=8008E574 word=812B0000 op=lwz */
        cpu->pc = 0x8008E574u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E578: {
        /* @nimbus pc=8008E578 word=396B0004 op=addi */
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_11 = v1;
    }
    n_8008E57C: {
        /* @nimbus pc=8008E57C word=2C090000 op=cmpi */
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E580: {
        /* @nimbus pc=8008E580 word=41820008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[9] = n_gpr_9;
            goto n_8008E588;
        }
    }
    n_8008E584: {
        /* @nimbus pc=8008E584 word=90090000 op=stw */
        cpu->pc = 0x8008E584u;
        n_downcount -= 1;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8008E588: {
        /* @nimbus pc=8008E588 word=4200FFEC op=bc */
        n_downcount -= 1;
        const u32 v0 = n_ctr;
        cpu->ctr = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[25] = n_gpr_25;
                cpu->ctr = n_ctr;
                cpu->pc = 0x8008E574u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_8008E574;
        } else {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_8008E58C: {
        /* @nimbus pc=8008E58C word=812D8060 op=lwz */
        cpu->pc = 0x8008E58Cu;
        n_downcount -= 7;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8060u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E590: {
        /* @nimbus pc=8008E590 word=39400000 op=addi */
        cpu->pc = 0x8008E590u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_8008E594: {
        /* @nimbus pc=8008E594 word=81690238 op=lwz */
        cpu->pc = 0x8008E594u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x238u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_8008E598: {
        /* @nimbus pc=8008E598 word=812B0004 op=lwz */
        cpu->pc = 0x8008E598u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E59C: {
        /* @nimbus pc=8008E59C word=3809FFE1 op=addi */
        cpu->pc = 0x8008E59Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xFFFFFFE1u);
        n_gpr_0 = v1;
    }
    n_8008E5A0: {
        /* @nimbus pc=8008E5A0 word=28000001 op=cmpli */
        cpu->pc = 0x8008E5A0u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((v0 < 0x1u) ? 0x8u : ((v0 > 0x1u) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E5A4: {
        /* @nimbus pc=8008E5A4 word=4081001C op=bc */
        cpu->pc = 0x8008E5A4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x0u))) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            goto n_8008E5C0;
        }
    }
    n_8008E5A8: {
        /* @nimbus pc=8008E5A8 word=2C09001C op=cmpi */
        cpu->pc = 0x8008E5A8u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x1Cu))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1Cu))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E5AC: {
        /* @nimbus pc=8008E5AC word=41820014 op=bc */
        cpu->pc = 0x8008E5ACu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            goto n_8008E5C0;
        }
    }
    n_8008E5B0: {
        /* @nimbus pc=8008E5B0 word=2C09001E op=cmpi */
        cpu->pc = 0x8008E5B0u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x1Eu))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1Eu))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E5B4: {
        /* @nimbus pc=8008E5B4 word=4182000C op=bc */
        cpu->pc = 0x8008E5B4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            goto n_8008E5C0;
        }
    }
    n_8008E5B8: {
        /* @nimbus pc=8008E5B8 word=2C09001D op=cmpi */
        cpu->pc = 0x8008E5B8u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x1Du))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1Du))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E5BC: {
        /* @nimbus pc=8008E5BC word=40820008 op=bc */
        cpu->pc = 0x8008E5BCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8008E5C4;
        } else {
            cpu->gpr[10] = n_gpr_10;
        }
    }
    n_8008E5C0: {
        /* @nimbus pc=8008E5C0 word=39400001 op=addi */
        cpu->pc = 0x8008E5C0u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_10 = v0;
    }
    n_8008E5C4: {
        /* @nimbus pc=8008E5C4 word=2C0A0000 op=cmpi */
        cpu->pc = 0x8008E5C4u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E5C8: {
        /* @nimbus pc=8008E5C8 word=4082000C op=bc */
        cpu->pc = 0x8008E5C8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8008E5D4;
        } else {
            cpu->gpr[25] = n_gpr_25;
        }
    }
    n_8008E5CC: {
        /* @nimbus pc=8008E5CC word=7FC3F378 op=or */
        cpu->pc = 0x8008E5CCu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8008E5D0: {
        /* @nimbus pc=8008E5D0 word=4BFFFD6D op=b */
        cpu->pc = 0x8008E5D0u;
        n_lr = 0x8008E5D4u;
        cpu->lr = n_lr;
        cpu->pc = 0x8008E33Cu;
        cpu->downcount = n_downcount;
        return;
    }
    n_8008E5D4: {
        /* @nimbus pc=8008E5D4 word=3D208032 op=addis */
        cpu->pc = 0x8008E5D4u;
        n_downcount -= 6;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_8008E5D8: {
        /* @nimbus pc=8008E5D8 word=C01E02B4 op=lfs */
        cpu->pc = 0x8008E5D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[25] = n_gpr_25;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2B4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_8008E5DC: {
        /* @nimbus pc=8008E5DC word=C189F7D8 op=lfs */
        cpu->pc = 0x8008E5DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[25] = n_gpr_25;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0xFFFFF7D8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_8008E5E0: {
        /* @nimbus pc=8008E5E0 word=FF806000 op=fcmpu */
        cpu->pc = 0x8008E5E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[25] = n_gpr_25;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        cpu->gpr[25] = n_gpr_25;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x7u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
    }
    n_8008E5E4: {
        /* @nimbus pc=8008E5E4 word=FC006000 op=fcmpu */
        cpu->pc = 0x8008E5E4u;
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
        const f64 v2 = n_fpr_12;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_8008E5E8: {
        /* @nimbus pc=8008E5E8 word=4182004C op=bc */
        cpu->pc = 0x8008E5E8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8008E634;
        }
    }
    n_8008E5EC: {
        /* @nimbus pc=8008E5EC word=3D20803A op=addis */
        cpu->pc = 0x8008E5ECu;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x803A0000u);
        n_gpr_9 = v0;
    }
    n_8008E5F0: {
        /* @nimbus pc=8008E5F0 word=C1A935BC op=lfs */
        cpu->pc = 0x8008E5F0u;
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
        const u32 v2 = (v1 + 0x35BCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8008E5F4: {
        /* @nimbus pc=8008E5F4 word=4FFEE382 op=cror */
        cpu->pc = 0x8008E5F4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = ((v0 & 0xFFFFFFFEu) | ((((v0 >> 0x1u) & 0x1u) | ((v0 >> 0x3u) & 0x1u)) << 0x0u));
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_8008E5F8: {
        /* @nimbus pc=8008E5F8 word=419F001C op=bc */
        cpu->pc = 0x8008E5F8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x0u) & 0x1u) == 0x1u))) {
            goto n_8008E614;
        }
    }
    n_8008E5FC: {
        /* @nimbus pc=8008E5FC word=EC006828 op=fsubs */
        cpu->pc = 0x8008E5FCu;
        n_downcount -= 5;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0xDu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
    }
    n_8008E600: {
        /* @nimbus pc=8008E600 word=FC006000 op=fcmpu */
        cpu->pc = 0x8008E600u;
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
        const f64 v2 = n_fpr_12;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_8008E604: {
        /* @nimbus pc=8008E604 word=D01E02B4 op=stfs */
        cpu->pc = 0x8008E604u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2B4u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8008E608: {
        /* @nimbus pc=8008E608 word=4C620B82 op=cror */
        cpu->pc = 0x8008E608u;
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
    n_8008E60C: {
        /* @nimbus pc=8008E60C word=41830028 op=bc */
        cpu->pc = 0x8008E60Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8008E634;
        }
    }
    n_8008E610: {
        /* @nimbus pc=8008E610 word=48000020 op=b */
        cpu->pc = 0x8008E610u;
        n_downcount -= 1;
        goto n_8008E630;
    }
    n_8008E614: {
        /* @nimbus pc=8008E614 word=4FFEEB82 op=cror */
        cpu->pc = 0x8008E614u;
        n_downcount -= 2;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = ((v0 & 0xFFFFFFFEu) | ((((v0 >> 0x1u) & 0x1u) | ((v0 >> 0x2u) & 0x1u)) << 0x0u));
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_8008E618: {
        /* @nimbus pc=8008E618 word=419F001C op=bc */
        cpu->pc = 0x8008E618u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x0u) & 0x1u) == 0x1u))) {
            goto n_8008E634;
        }
    }
    n_8008E61C: {
        /* @nimbus pc=8008E61C word=EC00682A op=fadds */
        cpu->pc = 0x8008E61Cu;
        n_downcount -= 5;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
    }
    n_8008E620: {
        /* @nimbus pc=8008E620 word=FC006000 op=fcmpu */
        cpu->pc = 0x8008E620u;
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
        const f64 v2 = n_fpr_12;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_8008E624: {
        /* @nimbus pc=8008E624 word=D01E02B4 op=stfs */
        cpu->pc = 0x8008E624u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2B4u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8008E628: {
        /* @nimbus pc=8008E628 word=4C620382 op=cror */
        cpu->pc = 0x8008E628u;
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
    n_8008E62C: {
        /* @nimbus pc=8008E62C word=41830008 op=bc */
        cpu->pc = 0x8008E62Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8008E634;
        }
    }
    n_8008E630: {
        /* @nimbus pc=8008E630 word=D19E02B4 op=stfs */
        cpu->pc = 0x8008E630u;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2B4u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8008E634: {
        /* @nimbus pc=8008E634 word=3D608032 op=addis */
        cpu->pc = 0x8008E634u;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_11 = v0;
    }
    n_8008E638: {
        /* @nimbus pc=8008E638 word=C01E02C4 op=lfs */
        cpu->pc = 0x8008E638u;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2C4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_8008E63C: {
        /* @nimbus pc=8008E63C word=C18BF7D8 op=lfs */
        cpu->pc = 0x8008E63Cu;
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
        const u32 v2 = (v1 + 0xFFFFF7D8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_8008E640: {
        /* @nimbus pc=8008E640 word=3D20803A op=addis */
        cpu->pc = 0x8008E640u;
        const u32 v0 = (0x0u + 0x803A0000u);
        n_gpr_9 = v0;
    }
    n_8008E644: {
        /* @nimbus pc=8008E644 word=C1A935BC op=lfs */
        cpu->pc = 0x8008E644u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x35BCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8008E648: {
        /* @nimbus pc=8008E648 word=FC006000 op=fcmpu */
        cpu->pc = 0x8008E648u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_8008E64C: {
        /* @nimbus pc=8008E64C word=4C620382 op=cror */
        cpu->pc = 0x8008E64Cu;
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
    n_8008E650: {
        /* @nimbus pc=8008E650 word=4183001C op=bc */
        cpu->pc = 0x8008E650u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8008E66C;
        }
    }
    n_8008E654: {
        /* @nimbus pc=8008E654 word=EC006828 op=fsubs */
        cpu->pc = 0x8008E654u;
        n_downcount -= 5;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0xDu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
    }
    n_8008E658: {
        /* @nimbus pc=8008E658 word=FC006000 op=fcmpu */
        cpu->pc = 0x8008E658u;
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
        const f64 v2 = n_fpr_12;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_8008E65C: {
        /* @nimbus pc=8008E65C word=D01E02C4 op=stfs */
        cpu->pc = 0x8008E65Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2C4u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8008E660: {
        /* @nimbus pc=8008E660 word=4C620B82 op=cror */
        cpu->pc = 0x8008E660u;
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
    n_8008E664: {
        /* @nimbus pc=8008E664 word=41830028 op=bc */
        cpu->pc = 0x8008E664u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8008E68C;
        }
    }
    n_8008E668: {
        /* @nimbus pc=8008E668 word=48000020 op=b */
        cpu->pc = 0x8008E668u;
        n_downcount -= 1;
        goto n_8008E688;
    }
    n_8008E66C: {
        /* @nimbus pc=8008E66C word=4C620B82 op=cror */
        cpu->pc = 0x8008E66Cu;
        n_downcount -= 2;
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
    n_8008E670: {
        /* @nimbus pc=8008E670 word=4183001C op=bc */
        cpu->pc = 0x8008E670u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8008E68C;
        }
    }
    n_8008E674: {
        /* @nimbus pc=8008E674 word=EC00682A op=fadds */
        cpu->pc = 0x8008E674u;
        n_downcount -= 5;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
    }
    n_8008E678: {
        /* @nimbus pc=8008E678 word=FC006000 op=fcmpu */
        cpu->pc = 0x8008E678u;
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
        const f64 v2 = n_fpr_12;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_8008E67C: {
        /* @nimbus pc=8008E67C word=D01E02C4 op=stfs */
        cpu->pc = 0x8008E67Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2C4u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8008E680: {
        /* @nimbus pc=8008E680 word=4C620382 op=cror */
        cpu->pc = 0x8008E680u;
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
    n_8008E684: {
        /* @nimbus pc=8008E684 word=41830008 op=bc */
        cpu->pc = 0x8008E684u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8008E68C;
        }
    }
    n_8008E688: {
        /* @nimbus pc=8008E688 word=D19E02C4 op=stfs */
        cpu->pc = 0x8008E688u;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2C4u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8008E68C: {
        /* @nimbus pc=8008E68C word=3D208032 op=addis */
        cpu->pc = 0x8008E68Cu;
        n_downcount -= 6;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_8008E690: {
        /* @nimbus pc=8008E690 word=C01E02DC op=lfs */
        cpu->pc = 0x8008E690u;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2DCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_8008E694: {
        /* @nimbus pc=8008E694 word=C189F7D8 op=lfs */
        cpu->pc = 0x8008E694u;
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
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0xFFFFF7D8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_8008E698: {
        /* @nimbus pc=8008E698 word=FC006000 op=fcmpu */
        cpu->pc = 0x8008E698u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_8008E69C: {
        /* @nimbus pc=8008E69C word=4C620382 op=cror */
        cpu->pc = 0x8008E69Cu;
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
    n_8008E6A0: {
        /* @nimbus pc=8008E6A0 word=4183008C op=bc */
        cpu->pc = 0x8008E6A0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8008E72C;
        }
    }
    n_8008E6A4: {
        /* @nimbus pc=8008E6A4 word=3D20803A op=addis */
        cpu->pc = 0x8008E6A4u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x803A0000u);
        n_gpr_9 = v0;
    }
    n_8008E6A8: {
        /* @nimbus pc=8008E6A8 word=C1A935BC op=lfs */
        cpu->pc = 0x8008E6A8u;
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
        const u32 v2 = (v1 + 0x35BCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8008E6AC: {
        /* @nimbus pc=8008E6AC word=4C620382 op=cror */
        cpu->pc = 0x8008E6ACu;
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
    n_8008E6B0: {
        /* @nimbus pc=8008E6B0 word=4183001C op=bc */
        cpu->pc = 0x8008E6B0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8008E6CC;
        }
    }
    n_8008E6B4: {
        /* @nimbus pc=8008E6B4 word=EC006828 op=fsubs */
        cpu->pc = 0x8008E6B4u;
        n_downcount -= 5;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0xDu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
    }
    n_8008E6B8: {
        /* @nimbus pc=8008E6B8 word=FC006000 op=fcmpu */
        cpu->pc = 0x8008E6B8u;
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
        const f64 v2 = n_fpr_12;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_8008E6BC: {
        /* @nimbus pc=8008E6BC word=D01E02DC op=stfs */
        cpu->pc = 0x8008E6BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2DCu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8008E6C0: {
        /* @nimbus pc=8008E6C0 word=4C620B82 op=cror */
        cpu->pc = 0x8008E6C0u;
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
    n_8008E6C4: {
        /* @nimbus pc=8008E6C4 word=41830028 op=bc */
        cpu->pc = 0x8008E6C4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8008E6EC;
        }
    }
    n_8008E6C8: {
        /* @nimbus pc=8008E6C8 word=48000020 op=b */
        cpu->pc = 0x8008E6C8u;
        n_downcount -= 1;
        goto n_8008E6E8;
    }
    n_8008E6CC: {
        /* @nimbus pc=8008E6CC word=4C620B82 op=cror */
        cpu->pc = 0x8008E6CCu;
        n_downcount -= 2;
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
    n_8008E6D0: {
        /* @nimbus pc=8008E6D0 word=4183001C op=bc */
        cpu->pc = 0x8008E6D0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8008E6EC;
        }
    }
    n_8008E6D4: {
        /* @nimbus pc=8008E6D4 word=EC00682A op=fadds */
        cpu->pc = 0x8008E6D4u;
        n_downcount -= 5;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
    }
    n_8008E6D8: {
        /* @nimbus pc=8008E6D8 word=FC006000 op=fcmpu */
        cpu->pc = 0x8008E6D8u;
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
        const f64 v2 = n_fpr_12;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_8008E6DC: {
        /* @nimbus pc=8008E6DC word=D01E02DC op=stfs */
        cpu->pc = 0x8008E6DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2DCu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8008E6E0: {
        /* @nimbus pc=8008E6E0 word=4C620382 op=cror */
        cpu->pc = 0x8008E6E0u;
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
    n_8008E6E4: {
        /* @nimbus pc=8008E6E4 word=41830008 op=bc */
        cpu->pc = 0x8008E6E4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8008E6EC;
        }
    }
    n_8008E6E8: {
        /* @nimbus pc=8008E6E8 word=D19E02DC op=stfs */
        cpu->pc = 0x8008E6E8u;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2DCu);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8008E6EC: {
        /* @nimbus pc=8008E6EC word=3D208032 op=addis */
        cpu->pc = 0x8008E6ECu;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_8008E6F0: {
        /* @nimbus pc=8008E6F0 word=C1BE02DC op=lfs */
        cpu->pc = 0x8008E6F0u;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x2DCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8008E6F4: {
        /* @nimbus pc=8008E6F4 word=C009F7D8 op=lfs */
        cpu->pc = 0x8008E6F4u;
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
        const u32 v2 = (v1 + 0xFFFFF7D8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_8008E6F8: {
        /* @nimbus pc=8008E6F8 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x8008E6F8u;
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
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_8008E6FC: {
        /* @nimbus pc=8008E6FC word=40820030 op=bc */
        cpu->pc = 0x8008E6FCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8008E72C;
        }
    }
    n_8008E700: {
        /* @nimbus pc=8008E700 word=813E0084 op=lwz */
        cpu->pc = 0x8008E700u;
        n_downcount -= 6;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x84u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E704: {
        /* @nimbus pc=8008E704 word=816900F4 op=lwz */
        cpu->pc = 0x8008E704u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xF4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_8008E708: {
        /* @nimbus pc=8008E708 word=A80B000A op=lha */
        cpu->pc = 0x8008E708u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xAu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_8008E70C: {
        /* @nimbus pc=8008E70C word=5400042E op=rlwinm */
        cpu->pc = 0x8008E70Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0xFF00u);
        n_gpr_0 = v1;
    }
    n_8008E710: {
        /* @nimbus pc=8008E710 word=2C000400 op=cmpi */
        cpu->pc = 0x8008E710u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x400u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x400u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8008E714: {
        /* @nimbus pc=8008E714 word=41820018 op=bc */
        cpu->pc = 0x8008E714u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8008E72C;
        }
    }
    n_8008E718: {
        /* @nimbus pc=8008E718 word=806D82F4 op=lwz */
        cpu->pc = 0x8008E718u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF82F4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8008E71C: {
        /* @nimbus pc=8008E71C word=7FC4F378 op=or */
        cpu->pc = 0x8008E71Cu;
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v0 | v1);
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_8008E720: {
        /* @nimbus pc=8008E720 word=480816F9 op=b */
        cpu->pc = 0x8008E720u;
        n_lr = 0x8008E724u;
        cpu->lr = n_lr;
        cpu->pc = 0x8010FE18u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8008E724: {
        /* @nimbus pc=8008E724 word=38000000 op=addi */
        cpu->pc = 0x8008E724u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_8008E728: {
        /* @nimbus pc=8008E728 word=901E0660 op=stw */
        cpu->pc = 0x8008E728u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x660u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8008E72C: {
        /* @nimbus pc=8008E72C word=7F23CB78 op=or */
        cpu->pc = 0x8008E72Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_25;
        const u32 v1 = n_gpr_25;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8008E730: {
        /* @nimbus pc=8008E730 word=4800EFAD op=b */
        cpu->pc = 0x8008E730u;
        n_lr = 0x8008E734u;
        cpu->lr = n_lr;
        cpu->pc = 0x8009D6DCu;
        cpu->downcount = n_downcount;
        return;
    }
    n_8008E734: {
        /* @nimbus pc=8008E734 word=807E07E0 op=lwz */
        cpu->pc = 0x8008E734u;
        n_downcount -= 8;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x7E0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_8008E738: {
        /* @nimbus pc=8008E738 word=81230004 op=lwz */
        cpu->pc = 0x8008E738u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E73C: {
        /* @nimbus pc=8008E73C word=A8090040 op=lha */
        cpu->pc = 0x8008E73Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x40u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_8008E740: {
        /* @nimbus pc=8008E740 word=81290044 op=lwz */
        cpu->pc = 0x8008E740u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x44u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8008E744: {
        /* @nimbus pc=8008E744 word=7C630214 op=add */
        cpu->pc = 0x8008E744u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8008E748: {
        /* @nimbus pc=8008E748 word=7D2803A6 op=mtspr */
        cpu->pc = 0x8008E748u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        n_lr = v0;
    }
    n_8008E74C: {
        /* @nimbus pc=8008E74C word=4E800021 op=bclr */
        cpu->pc = 0x8008E74Cu;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x8008E750u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_8008E750: {
        /* @nimbus pc=8008E750 word=8001002C op=lwz */
        cpu->pc = 0x8008E750u;
        n_downcount -= 16;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x2Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8008E754: {
        /* @nimbus pc=8008E754 word=7C0803A6 op=mtspr */
        cpu->pc = 0x8008E754u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_8008E758: {
        /* @nimbus pc=8008E758 word=BB21000C op=lmw */
        cpu->pc = 0x8008E758u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_25 = v2;
        cpu->gpr[25] = n_gpr_25;
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_26 = v3;
        cpu->gpr[26] = n_gpr_26;
        u64 n_tx_v4;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        n_gpr_27 = v4;
        cpu->gpr[27] = n_gpr_27;
        u64 n_tx_v5;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, &n_tx_v5)) return;
        const u32 v5 = (u32)n_tx_v5;
        n_gpr_28 = v5;
        cpu->gpr[28] = n_gpr_28;
        u64 n_tx_v6;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x10u), 4u, &n_tx_v6)) return;
        const u32 v6 = (u32)n_tx_v6;
        n_gpr_29 = v6;
        cpu->gpr[29] = n_gpr_29;
        u64 n_tx_v7;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x14u), 4u, &n_tx_v7)) return;
        const u32 v7 = (u32)n_tx_v7;
        n_gpr_30 = v7;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v8;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x18u), 4u, &n_tx_v8)) return;
        const u32 v8 = (u32)n_tx_v8;
        n_gpr_31 = v8;
        cpu->gpr[31] = n_gpr_31;
    }
    n_8008E75C: {
        /* @nimbus pc=8008E75C word=38210028 op=addi */
        cpu->pc = 0x8008E75Cu;
        const u32 v0 = n_gpr_1;
        cpu->gpr[1] = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_8008E760: {
        /* @nimbus pc=8008E760 word=4E800020 op=bclr */
        cpu->pc = 0x8008E760u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x8008E764u;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x8008E3C4u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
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
            goto n_8008E3C4;
        case 0x8008E3ECu:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_13 = cpu->gpr[13];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_8008E3EC;
        case 0x8008E408u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_30 = cpu->gpr[30];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_8008E408;
        case 0x8008E42Cu:
            n_gpr_30 = cpu->gpr[30];
            goto n_8008E42C;
        case 0x8008E434u:
            n_gpr_30 = cpu->gpr[30];
            goto n_8008E434;
        case 0x8008E43Cu:
            n_gpr_13 = cpu->gpr[13];
            n_gpr_30 = cpu->gpr[30];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_8008E43C;
        case 0x8008E44Cu:
            n_gpr_13 = cpu->gpr[13];
            n_gpr_30 = cpu->gpr[30];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_8008E44C;
        case 0x8008E48Cu:
            n_gpr_13 = cpu->gpr[13];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_27 = cpu->gpr[27];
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
            goto n_8008E48C;
        case 0x8008E4B8u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_26 = cpu->gpr[26];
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
            goto n_8008E4B8;
        case 0x8008E4F4u:
            n_gpr_13 = cpu->gpr[13];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_26 = cpu->gpr[26];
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
            goto n_8008E4F4;
        case 0x8008E510u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_30 = cpu->gpr[30];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_8008E510;
        case 0x8008E52Cu:
            n_gpr_13 = cpu->gpr[13];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_30 = cpu->gpr[30];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_8008E52C;
        case 0x8008E54Cu:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_30 = cpu->gpr[30];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_8008E54C;
        case 0x8008E5D4u:
            n_gpr_13 = cpu->gpr[13];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_30 = cpu->gpr[30];
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_8008E5D4;
        case 0x8008E724u:
            n_gpr_25 = cpu->gpr[25];
            n_gpr_30 = cpu->gpr[30];
            goto n_8008E724;
        case 0x8008E734u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_30 = cpu->gpr[30];
            goto n_8008E734;
        case 0x8008E750u:
            n_gpr_1 = cpu->gpr[1];
            goto n_8008E750;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_8008E380(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x8008E380u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_8008E380_base(cpu);
        return;
    }
    nimbus_hand_br_func_8008E380(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_8008E380_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

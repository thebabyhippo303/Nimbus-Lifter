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

/* Nimbus 0.1.0; options 718b93a9b976f856be6be2caa896b4e3f64df1a758e56f74bebd9eec4e077506. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_801CD474(NimbusCPU *cpu) {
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
    u32 n_gpr_25 = cpu->gpr[25];
    u32 n_gpr_26 = cpu->gpr[26];
    u32 n_gpr_27 = cpu->gpr[27];
    u32 n_gpr_28 = cpu->gpr[28];
    u32 n_gpr_29 = cpu->gpr[29];
    u32 n_gpr_30 = cpu->gpr[30];
    u32 n_gpr_31 = cpu->gpr[31];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_6 = cpu->fpr[6];
    f64 n_fpr_7 = cpu->fpr[7];
    f64 n_fpr_8 = cpu->fpr[8];
    f64 n_fpr_9 = cpu->fpr[9];
    f64 n_fpr_10 = cpu->fpr[10];
    f64 n_fpr_11 = cpu->fpr[11];
    f64 n_fpr_12 = cpu->fpr[12];
    f64 n_fpr_13 = cpu->fpr[13];
    f64 n_ps1_0 = cpu->ps1[0];
    f64 n_ps1_6 = cpu->ps1[6];
    f64 n_ps1_7 = cpu->ps1[7];
    f64 n_ps1_8 = cpu->ps1[8];
    f64 n_ps1_9 = cpu->ps1[9];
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
    u32 n_xer_so = ((cpu->xer >> 31) & 1u);
    u32 n_xer_ca = ((cpu->xer >> 29) & 1u);
    u32 n_lr = cpu->lr;
    u32 n_ctr = cpu->ctr;
    s64 n_downcount = cpu->downcount;
    bool n_cycle_801CD788 = false;
    bool n_cycle_801CD7C0 = false;
    bool n_cycle_801CD834 = false;
    switch (cpu->pc) {
        case 0x801CD474u: goto n_801CD474;
        case 0x801CD478u: goto n_801CD478;
        case 0x801CD47Cu: goto n_801CD47C;
        case 0x801CD480u: goto n_801CD480;
        case 0x801CD484u: goto n_801CD484;
        case 0x801CD488u: goto n_801CD488;
        case 0x801CD48Cu: goto n_801CD48C;
        case 0x801CD490u: goto n_801CD490;
        case 0x801CD494u: goto n_801CD494;
        case 0x801CD498u: goto n_801CD498;
        case 0x801CD49Cu: goto n_801CD49C;
        case 0x801CD4A0u: goto n_801CD4A0;
        case 0x801CD4A4u: goto n_801CD4A4;
        case 0x801CD4A8u: goto n_801CD4A8;
        case 0x801CD4ACu: goto n_801CD4AC;
        case 0x801CD4B0u: goto n_801CD4B0;
        case 0x801CD4B4u: goto n_801CD4B4;
        case 0x801CD4B8u: goto n_801CD4B8;
        case 0x801CD4BCu: goto n_801CD4BC;
        case 0x801CD4C0u: goto n_801CD4C0;
        case 0x801CD4C4u: goto n_801CD4C4;
        case 0x801CD4C8u: goto n_801CD4C8;
        case 0x801CD4CCu: goto n_801CD4CC;
        case 0x801CD4D0u: goto n_801CD4D0;
        case 0x801CD4D4u: goto n_801CD4D4;
        case 0x801CD4D8u: goto n_801CD4D8;
        case 0x801CD4DCu: goto n_801CD4DC;
        case 0x801CD4E0u: goto n_801CD4E0;
        case 0x801CD4E4u: goto n_801CD4E4;
        case 0x801CD4E8u: goto n_801CD4E8;
        case 0x801CD4ECu: goto n_801CD4EC;
        case 0x801CD4F0u: goto n_801CD4F0;
        case 0x801CD4F4u: goto n_801CD4F4;
        case 0x801CD4F8u: goto n_801CD4F8;
        case 0x801CD4FCu: goto n_801CD4FC;
        case 0x801CD500u: goto n_801CD500;
        case 0x801CD504u: goto n_801CD504;
        case 0x801CD508u: goto n_801CD508;
        case 0x801CD50Cu: goto n_801CD50C;
        case 0x801CD510u: goto n_801CD510;
        case 0x801CD514u: goto n_801CD514;
        case 0x801CD518u: goto n_801CD518;
        case 0x801CD51Cu: goto n_801CD51C;
        case 0x801CD520u: goto n_801CD520;
        case 0x801CD524u: goto n_801CD524;
        case 0x801CD528u: goto n_801CD528;
        case 0x801CD52Cu: goto n_801CD52C;
        case 0x801CD530u: goto n_801CD530;
        case 0x801CD534u: goto n_801CD534;
        case 0x801CD538u: goto n_801CD538;
        case 0x801CD53Cu: goto n_801CD53C;
        case 0x801CD540u: goto n_801CD540;
        case 0x801CD544u: goto n_801CD544;
        case 0x801CD548u: goto n_801CD548;
        case 0x801CD54Cu: goto n_801CD54C;
        case 0x801CD550u: goto n_801CD550;
        case 0x801CD554u: goto n_801CD554;
        case 0x801CD558u: goto n_801CD558;
        case 0x801CD55Cu: goto n_801CD55C;
        case 0x801CD560u: goto n_801CD560;
        case 0x801CD564u: goto n_801CD564;
        case 0x801CD568u: goto n_801CD568;
        case 0x801CD56Cu: goto n_801CD56C;
        case 0x801CD570u: goto n_801CD570;
        case 0x801CD574u: goto n_801CD574;
        case 0x801CD578u: goto n_801CD578;
        case 0x801CD57Cu: goto n_801CD57C;
        case 0x801CD580u: goto n_801CD580;
        case 0x801CD584u: goto n_801CD584;
        case 0x801CD588u: goto n_801CD588;
        case 0x801CD58Cu: goto n_801CD58C;
        case 0x801CD590u: goto n_801CD590;
        case 0x801CD594u: goto n_801CD594;
        case 0x801CD598u: goto n_801CD598;
        case 0x801CD59Cu: goto n_801CD59C;
        case 0x801CD5A0u: goto n_801CD5A0;
        case 0x801CD5A4u: goto n_801CD5A4;
        case 0x801CD5A8u: goto n_801CD5A8;
        case 0x801CD5ACu: goto n_801CD5AC;
        case 0x801CD5B0u: goto n_801CD5B0;
        case 0x801CD5B4u: goto n_801CD5B4;
        case 0x801CD5B8u: goto n_801CD5B8;
        case 0x801CD5BCu: goto n_801CD5BC;
        case 0x801CD5C0u: goto n_801CD5C0;
        case 0x801CD5C4u: goto n_801CD5C4;
        case 0x801CD5C8u: goto n_801CD5C8;
        case 0x801CD5CCu: goto n_801CD5CC;
        case 0x801CD5D0u: goto n_801CD5D0;
        case 0x801CD5D4u: goto n_801CD5D4;
        case 0x801CD5D8u: goto n_801CD5D8;
        case 0x801CD5DCu: goto n_801CD5DC;
        case 0x801CD5E0u: goto n_801CD5E0;
        case 0x801CD5E4u: goto n_801CD5E4;
        case 0x801CD5E8u: goto n_801CD5E8;
        case 0x801CD5ECu: goto n_801CD5EC;
        case 0x801CD5F0u: goto n_801CD5F0;
        case 0x801CD5F4u: goto n_801CD5F4;
        case 0x801CD5F8u: goto n_801CD5F8;
        case 0x801CD5FCu: goto n_801CD5FC;
        case 0x801CD600u: goto n_801CD600;
        case 0x801CD604u: goto n_801CD604;
        case 0x801CD608u: goto n_801CD608;
        case 0x801CD60Cu: goto n_801CD60C;
        case 0x801CD610u: goto n_801CD610;
        case 0x801CD614u: goto n_801CD614;
        case 0x801CD618u: goto n_801CD618;
        case 0x801CD61Cu: goto n_801CD61C;
        case 0x801CD620u: goto n_801CD620;
        case 0x801CD624u: goto n_801CD624;
        case 0x801CD628u: goto n_801CD628;
        case 0x801CD62Cu: goto n_801CD62C;
        case 0x801CD630u: goto n_801CD630;
        case 0x801CD634u: goto n_801CD634;
        case 0x801CD638u: goto n_801CD638;
        case 0x801CD63Cu: goto n_801CD63C;
        case 0x801CD640u: goto n_801CD640;
        case 0x801CD644u: goto n_801CD644;
        case 0x801CD648u: goto n_801CD648;
        case 0x801CD64Cu: goto n_801CD64C;
        case 0x801CD650u: goto n_801CD650;
        case 0x801CD654u: goto n_801CD654;
        case 0x801CD658u: goto n_801CD658;
        case 0x801CD65Cu: goto n_801CD65C;
        case 0x801CD660u: goto n_801CD660;
        case 0x801CD664u: goto n_801CD664;
        case 0x801CD668u: goto n_801CD668;
        case 0x801CD66Cu: goto n_801CD66C;
        case 0x801CD670u: goto n_801CD670;
        case 0x801CD674u: goto n_801CD674;
        case 0x801CD678u: goto n_801CD678;
        case 0x801CD67Cu: goto n_801CD67C;
        case 0x801CD680u: goto n_801CD680;
        case 0x801CD684u: goto n_801CD684;
        case 0x801CD688u: goto n_801CD688;
        case 0x801CD68Cu: goto n_801CD68C;
        case 0x801CD690u: goto n_801CD690;
        case 0x801CD694u: goto n_801CD694;
        case 0x801CD698u: goto n_801CD698;
        case 0x801CD69Cu: goto n_801CD69C;
        case 0x801CD6A0u: goto n_801CD6A0;
        case 0x801CD6A4u: goto n_801CD6A4;
        case 0x801CD6A8u: goto n_801CD6A8;
        case 0x801CD6ACu: goto n_801CD6AC;
        case 0x801CD6B0u: goto n_801CD6B0;
        case 0x801CD6B4u: goto n_801CD6B4;
        case 0x801CD6B8u: goto n_801CD6B8;
        case 0x801CD6BCu: goto n_801CD6BC;
        case 0x801CD6C0u: goto n_801CD6C0;
        case 0x801CD6C4u: goto n_801CD6C4;
        case 0x801CD6C8u: goto n_801CD6C8;
        case 0x801CD6CCu: goto n_801CD6CC;
        case 0x801CD6D0u: goto n_801CD6D0;
        case 0x801CD6D4u: goto n_801CD6D4;
        case 0x801CD6D8u: goto n_801CD6D8;
        case 0x801CD6DCu: goto n_801CD6DC;
        case 0x801CD6E0u: goto n_801CD6E0;
        case 0x801CD6E4u: goto n_801CD6E4;
        case 0x801CD6E8u: goto n_801CD6E8;
        case 0x801CD6ECu: goto n_801CD6EC;
        case 0x801CD6F0u: goto n_801CD6F0;
        case 0x801CD6F4u: goto n_801CD6F4;
        case 0x801CD6F8u: goto n_801CD6F8;
        case 0x801CD6FCu: goto n_801CD6FC;
        case 0x801CD700u: goto n_801CD700;
        case 0x801CD704u: goto n_801CD704;
        case 0x801CD708u: goto n_801CD708;
        case 0x801CD70Cu: goto n_801CD70C;
        case 0x801CD710u: goto n_801CD710;
        case 0x801CD714u: goto n_801CD714;
        case 0x801CD718u: goto n_801CD718;
        case 0x801CD71Cu: goto n_801CD71C;
        case 0x801CD720u: goto n_801CD720;
        case 0x801CD724u: goto n_801CD724;
        case 0x801CD728u: goto n_801CD728;
        case 0x801CD72Cu: goto n_801CD72C;
        case 0x801CD730u: goto n_801CD730;
        case 0x801CD734u: goto n_801CD734;
        case 0x801CD738u: goto n_801CD738;
        case 0x801CD73Cu: goto n_801CD73C;
        case 0x801CD740u: goto n_801CD740;
        case 0x801CD744u: goto n_801CD744;
        case 0x801CD748u: goto n_801CD748;
        case 0x801CD74Cu: goto n_801CD74C;
        case 0x801CD750u: goto n_801CD750;
        case 0x801CD754u: goto n_801CD754;
        case 0x801CD758u: goto n_801CD758;
        case 0x801CD75Cu: goto n_801CD75C;
        case 0x801CD760u: goto n_801CD760;
        case 0x801CD764u: goto n_801CD764;
        case 0x801CD768u: goto n_801CD768;
        case 0x801CD76Cu: goto n_801CD76C;
        case 0x801CD770u: goto n_801CD770;
        case 0x801CD774u: goto n_801CD774;
        case 0x801CD778u: goto n_801CD778;
        case 0x801CD77Cu: goto n_801CD77C;
        case 0x801CD780u: goto n_801CD780;
        case 0x801CD784u: goto n_801CD784;
        case 0x801CD788u: goto n_801CD788;
        case 0x801CD78Cu: goto n_801CD78C;
        case 0x801CD790u: goto n_801CD790;
        case 0x801CD794u: goto n_801CD794;
        case 0x801CD798u: goto n_801CD798;
        case 0x801CD79Cu: goto n_801CD79C;
        case 0x801CD7A0u: goto n_801CD7A0;
        case 0x801CD7A4u: goto n_801CD7A4;
        case 0x801CD7A8u: goto n_801CD7A8;
        case 0x801CD7ACu: goto n_801CD7AC;
        case 0x801CD7B0u: goto n_801CD7B0;
        case 0x801CD7B4u: goto n_801CD7B4;
        case 0x801CD7B8u: goto n_801CD7B8;
        case 0x801CD7BCu: goto n_801CD7BC;
        case 0x801CD7C0u: goto n_801CD7C0;
        case 0x801CD7C4u: goto n_801CD7C4;
        case 0x801CD7C8u: goto n_801CD7C8;
        case 0x801CD7CCu: goto n_801CD7CC;
        case 0x801CD7D0u: goto n_801CD7D0;
        case 0x801CD7D4u: goto n_801CD7D4;
        case 0x801CD7D8u: goto n_801CD7D8;
        case 0x801CD7DCu: goto n_801CD7DC;
        case 0x801CD7E0u: goto n_801CD7E0;
        case 0x801CD7E4u: goto n_801CD7E4;
        case 0x801CD7E8u: goto n_801CD7E8;
        case 0x801CD7ECu: goto n_801CD7EC;
        case 0x801CD7F0u: goto n_801CD7F0;
        case 0x801CD7F4u: goto n_801CD7F4;
        case 0x801CD7F8u: goto n_801CD7F8;
        case 0x801CD7FCu: goto n_801CD7FC;
        case 0x801CD800u: goto n_801CD800;
        case 0x801CD804u: goto n_801CD804;
        case 0x801CD808u: goto n_801CD808;
        case 0x801CD80Cu: goto n_801CD80C;
        case 0x801CD810u: goto n_801CD810;
        case 0x801CD814u: goto n_801CD814;
        case 0x801CD818u: goto n_801CD818;
        case 0x801CD81Cu: goto n_801CD81C;
        case 0x801CD820u: goto n_801CD820;
        case 0x801CD824u: goto n_801CD824;
        case 0x801CD828u: goto n_801CD828;
        case 0x801CD82Cu: goto n_801CD82C;
        case 0x801CD830u: goto n_801CD830;
        case 0x801CD834u: goto n_801CD834;
        case 0x801CD838u: goto n_801CD838;
        case 0x801CD83Cu: goto n_801CD83C;
        case 0x801CD840u: goto n_801CD840;
        case 0x801CD844u: goto n_801CD844;
        case 0x801CD848u: goto n_801CD848;
        case 0x801CD84Cu: goto n_801CD84C;
        case 0x801CD850u: goto n_801CD850;
        case 0x801CD854u: goto n_801CD854;
        case 0x801CD858u: goto n_801CD858;
        case 0x801CD85Cu: goto n_801CD85C;
        case 0x801CD860u: goto n_801CD860;
        case 0x801CD864u: goto n_801CD864;
        case 0x801CD868u: goto n_801CD868;
        case 0x801CD86Cu: goto n_801CD86C;
        case 0x801CD870u: goto n_801CD870;
        case 0x801CD874u: goto n_801CD874;
        case 0x801CD878u: goto n_801CD878;
        case 0x801CD87Cu: goto n_801CD87C;
        case 0x801CD880u: goto n_801CD880;
        case 0x801CD884u: goto n_801CD884;
        case 0x801CD888u: goto n_801CD888;
        case 0x801CD88Cu: goto n_801CD88C;
        case 0x801CD890u: goto n_801CD890;
        case 0x801CD894u: goto n_801CD894;
        case 0x801CD898u: goto n_801CD898;
        case 0x801CD89Cu: goto n_801CD89C;
        case 0x801CD8A0u: goto n_801CD8A0;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_801CD474: {
        /* @nimbus pc=801CD474 word=9421FF08 op=stwu */
        cpu->pc = 0x801CD474u;
        n_downcount -= 17;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFF08u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_801CD478: {
        /* @nimbus pc=801CD478 word=BF2100DC op=stmw */
        cpu->pc = 0x801CD478u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xDCu);
        const u32 v2 = n_gpr_25;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_26;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_27;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
        const u32 v5 = n_gpr_28;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0xCu), 4u, (u64)(v5))) return;
        const u32 v6 = n_gpr_29;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x10u), 4u, (u64)(v6))) return;
        const u32 v7 = n_gpr_30;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x14u), 4u, (u64)(v7))) return;
        const u32 v8 = n_gpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x18u), 4u, (u64)(v8))) return;
    }
    n_801CD47C: {
        /* @nimbus pc=801CD47C word=7C7B1B78 op=or */
        cpu->pc = 0x801CD47Cu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_27 = v2;
    }
    n_801CD480: {
        /* @nimbus pc=801CD480 word=7C832378 op=or */
        cpu->pc = 0x801CD480u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
    }
    n_801CD484: {
        /* @nimbus pc=801CD484 word=389B0070 op=addi */
        cpu->pc = 0x801CD484u;
        const u32 v0 = n_gpr_27;
        const u32 v1 = (v0 + 0x70u);
        n_gpr_4 = v1;
    }
    n_801CD488: {
        /* @nimbus pc=801CD488 word=7C8A2378 op=or */
        cpu->pc = 0x801CD488u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_801CD48C: {
        /* @nimbus pc=801CD48C word=48000018 op=b */
        cpu->pc = 0x801CD48Cu;
        goto n_801CD4A4;
    }
    n_801CD490: {
        /* @nimbus pc=801CD490 word=81240700 op=lwz */
        cpu->pc = 0x801CD490u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x700u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801CD494: {
        /* @nimbus pc=801CD494 word=2C090000 op=cmpi */
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801CD498: {
        /* @nimbus pc=801CD498 word=41820094 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[9] = n_gpr_9;
            goto n_801CD52C;
        }
    }
    n_801CD49C: {
        /* @nimbus pc=801CD49C word=3809FFFF op=addi */
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xFFFFFFFFu);
        n_gpr_0 = v1;
    }
    n_801CD4A0: {
        /* @nimbus pc=801CD4A0 word=90040700 op=stw */
        cpu->pc = 0x801CD4A0u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x700u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD4A4: {
        /* @nimbus pc=801CD4A4 word=812A0700 op=lwz */
        cpu->pc = 0x801CD4A4u;
        n_downcount -= 28;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x700u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801CD4A8: {
        /* @nimbus pc=801CD4A8 word=38000000 op=addi */
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_801CD4AC: {
        /* @nimbus pc=801CD4AC word=C1830004 op=lfs */
        cpu->pc = 0x801CD4ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801CD4B0: {
        /* @nimbus pc=801CD4B0 word=1D290038 op=mulli */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = ((u32)((((s64)(((s32)(v0)))) * (56ll))));
        n_gpr_9 = v1;
    }
    n_801CD4B4: {
        /* @nimbus pc=801CD4B4 word=C1630008 op=lfs */
        cpu->pc = 0x801CD4B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801CD4B8: {
        /* @nimbus pc=801CD4B8 word=C1A30000 op=lfs */
        cpu->pc = 0x801CD4B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801CD4BC: {
        /* @nimbus pc=801CD4BC word=7D2A4A14 op=add */
        const u32 v0 = n_gpr_10;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_9 = v3;
    }
    n_801CD4C0: {
        /* @nimbus pc=801CD4C0 word=39690028 op=addi */
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_11 = v1;
    }
    n_801CD4C4: {
        /* @nimbus pc=801CD4C4 word=C0090028 op=lfs */
        cpu->pc = 0x801CD4C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801CD4C8: {
        /* @nimbus pc=801CD4C8 word=C14B0004 op=lfs */
        cpu->pc = 0x801CD4C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801CD4CC: {
        /* @nimbus pc=801CD4CC word=C12B0008 op=lfs */
        cpu->pc = 0x801CD4CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801CD4D0: {
        /* @nimbus pc=801CD4D0 word=EDAD0028 op=fsubs */
        cpu->pc = 0x801CD4D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v3 = (v1 - v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[4] = n_gpr_4;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[27] = n_gpr_27;
                cpu->downcount = n_downcount;
                nimbus_ppc_fsubs(cpu, 0xDu, 0xDu, 0x0u);
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[27] = n_gpr_27;
            cpu->downcount = n_downcount;
            nimbus_ppc_fsubs(cpu, 0xDu, 0xDu, 0x0u);
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801CD4D4: {
        /* @nimbus pc=801CD4D4 word=C10B000C op=lfs */
        cpu->pc = 0x801CD4D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801CD4D8: {
        /* @nimbus pc=801CD4D8 word=ED8C5028 op=fsubs */
        cpu->pc = 0x801CD4D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const f64 v3 = (v1 - v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_12 = v4;
                n_ps1_12 = v4;
                cpu->ps1[12] = n_ps1_12;
            } else {
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[4] = n_gpr_4;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[27] = n_gpr_27;
                cpu->downcount = n_downcount;
                nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->downcount = n_downcount;
            nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801CD4DC: {
        /* @nimbus pc=801CD4DC word=ED6B4828 op=fsubs */
        cpu->pc = 0x801CD4DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 - v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_11 = v4;
                n_ps1_11 = v4;
                cpu->ps1[11] = n_ps1_11;
            } else {
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[4] = n_gpr_4;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[27] = n_gpr_27;
                cpu->downcount = n_downcount;
                nimbus_ppc_fsubs(cpu, 0xBu, 0xBu, 0x9u);
                n_fpr_8 = cpu->fpr[8];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->downcount = n_downcount;
            nimbus_ppc_fsubs(cpu, 0xBu, 0xBu, 0x9u);
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801CD4E0: {
        /* @nimbus pc=801CD4E0 word=D181001C op=stfs */
        cpu->pc = 0x801CD4E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD4E4: {
        /* @nimbus pc=801CD4E4 word=D1610020 op=stfs */
        cpu->pc = 0x801CD4E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD4E8: {
        /* @nimbus pc=801CD4E8 word=FC006A10 op=fabs */
        cpu->pc = 0x801CD4E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        n_fpr_0 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
    }
    n_801CD4EC: {
        /* @nimbus pc=801CD4EC word=FD806210 op=fabs */
        cpu->pc = 0x801CD4ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        n_fpr_12 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[12] = n_fpr_12;
    }
    n_801CD4F0: {
        /* @nimbus pc=801CD4F0 word=D1A10018 op=stfs */
        cpu->pc = 0x801CD4F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD4F4: {
        /* @nimbus pc=801CD4F4 word=FD605A10 op=fabs */
        cpu->pc = 0x801CD4F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        n_fpr_11 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[11] = n_fpr_11;
    }
    n_801CD4F8: {
        /* @nimbus pc=801CD4F8 word=D0010008 op=stfs */
        cpu->pc = 0x801CD4F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD4FC: {
        /* @nimbus pc=801CD4FC word=FC004000 op=fcmpu */
        cpu->pc = 0x801CD4FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        cpu->gpr[0] = n_gpr_0;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[3] = n_gpr_3;
        cpu->gpr[4] = n_gpr_4;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[27] = n_gpr_27;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_11 = cpu->fpr[11];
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
    n_801CD500: {
        /* @nimbus pc=801CD500 word=D181000C op=stfs */
        cpu->pc = 0x801CD500u;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD504: {
        /* @nimbus pc=801CD504 word=D1610010 op=stfs */
        cpu->pc = 0x801CD504u;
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD508: {
        /* @nimbus pc=801CD508 word=4181001C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_801CD524;
        }
    }
    n_801CD50C: {
        /* @nimbus pc=801CD50C word=FC0C4000 op=fcmpu */
        cpu->pc = 0x801CD50Cu;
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
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_8;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_8 = cpu->fpr[8];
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
    n_801CD510: {
        /* @nimbus pc=801CD510 word=41810014 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_801CD524;
        }
    }
    n_801CD514: {
        /* @nimbus pc=801CD514 word=FF8B4000 op=fcmpu */
        cpu->pc = 0x801CD514u;
        n_downcount -= 4;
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
        const f64 v2 = n_fpr_8;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x7u, v1, v2, 0x0u);
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801CD518: {
        /* @nimbus pc=801CD518 word=4FFEE382 op=cror */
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
    n_801CD51C: {
        /* @nimbus pc=801CD51C word=7C000026 op=mfcr */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        n_gpr_0 = v0;
    }
    n_801CD520: {
        /* @nimbus pc=801CD520 word=540007FE op=rlwinm */
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x1u);
        n_gpr_0 = v1;
    }
    n_801CD524: {
        /* @nimbus pc=801CD524 word=2C000000 op=cmpi */
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801CD528: {
        /* @nimbus pc=801CD528 word=4182FF68 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->pc = 0x801CD490u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_801CD490;
        }
    }
    n_801CD52C: {
        /* @nimbus pc=801CD52C word=81240700 op=lwz */
        cpu->pc = 0x801CD52Cu;
        n_downcount -= 28;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x700u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801CD530: {
        /* @nimbus pc=801CD530 word=38000000 op=addi */
        cpu->pc = 0x801CD530u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_801CD534: {
        /* @nimbus pc=801CD534 word=C1A30004 op=lfs */
        cpu->pc = 0x801CD534u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801CD538: {
        /* @nimbus pc=801CD538 word=1D290038 op=mulli */
        cpu->pc = 0x801CD538u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = ((u32)((((s64)(((s32)(v0)))) * (56ll))));
        n_gpr_9 = v1;
    }
    n_801CD53C: {
        /* @nimbus pc=801CD53C word=C1830008 op=lfs */
        cpu->pc = 0x801CD53Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801CD540: {
        /* @nimbus pc=801CD540 word=C0030000 op=lfs */
        cpu->pc = 0x801CD540u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801CD544: {
        /* @nimbus pc=801CD544 word=7D244A14 op=add */
        cpu->pc = 0x801CD544u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_9 = v3;
    }
    n_801CD548: {
        /* @nimbus pc=801CD548 word=39690028 op=addi */
        cpu->pc = 0x801CD548u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_11 = v1;
    }
    n_801CD54C: {
        /* @nimbus pc=801CD54C word=C1690028 op=lfs */
        cpu->pc = 0x801CD54Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801CD550: {
        /* @nimbus pc=801CD550 word=C14B0004 op=lfs */
        cpu->pc = 0x801CD550u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801CD554: {
        /* @nimbus pc=801CD554 word=C12B0008 op=lfs */
        cpu->pc = 0x801CD554u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801CD558: {
        /* @nimbus pc=801CD558 word=EC005828 op=fsubs */
        cpu->pc = 0x801CD558u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 - v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801CD55C: {
        /* @nimbus pc=801CD55C word=C10B000C op=lfs */
        cpu->pc = 0x801CD55Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801CD560: {
        /* @nimbus pc=801CD560 word=EDAD5028 op=fsubs */
        cpu->pc = 0x801CD560u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const f64 v3 = (v1 - v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->downcount = n_downcount;
                nimbus_ppc_fsubs(cpu, 0xDu, 0xDu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->downcount = n_downcount;
            nimbus_ppc_fsubs(cpu, 0xDu, 0xDu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801CD564: {
        /* @nimbus pc=801CD564 word=ED8C4828 op=fsubs */
        cpu->pc = 0x801CD564u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 - v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_12 = v4;
                n_ps1_12 = v4;
                cpu->ps1[12] = n_ps1_12;
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->downcount = n_downcount;
                nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->downcount = n_downcount;
            nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801CD568: {
        /* @nimbus pc=801CD568 word=D1A1001C op=stfs */
        cpu->pc = 0x801CD568u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD56C: {
        /* @nimbus pc=801CD56C word=D1810020 op=stfs */
        cpu->pc = 0x801CD56Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD570: {
        /* @nimbus pc=801CD570 word=FD600210 op=fabs */
        cpu->pc = 0x801CD570u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        n_fpr_11 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
    }
    n_801CD574: {
        /* @nimbus pc=801CD574 word=FDA06A10 op=fabs */
        cpu->pc = 0x801CD574u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        n_fpr_13 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[13] = n_fpr_13;
    }
    n_801CD578: {
        /* @nimbus pc=801CD578 word=D0010018 op=stfs */
        cpu->pc = 0x801CD578u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD57C: {
        /* @nimbus pc=801CD57C word=FD806210 op=fabs */
        cpu->pc = 0x801CD57Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        n_fpr_12 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[12] = n_fpr_12;
    }
    n_801CD580: {
        /* @nimbus pc=801CD580 word=D1610008 op=stfs */
        cpu->pc = 0x801CD580u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD584: {
        /* @nimbus pc=801CD584 word=FC0B4000 op=fcmpu */
        cpu->pc = 0x801CD584u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        cpu->gpr[0] = n_gpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_8 = cpu->fpr[8];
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
    n_801CD588: {
        /* @nimbus pc=801CD588 word=D1A1000C op=stfs */
        cpu->pc = 0x801CD588u;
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD58C: {
        /* @nimbus pc=801CD58C word=D1810010 op=stfs */
        cpu->pc = 0x801CD58Cu;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD590: {
        /* @nimbus pc=801CD590 word=4181001C op=bc */
        cpu->pc = 0x801CD590u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_801CD5AC;
        }
    }
    n_801CD594: {
        /* @nimbus pc=801CD594 word=FC0D4000 op=fcmpu */
        cpu->pc = 0x801CD594u;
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
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_8;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_8 = cpu->fpr[8];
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
    n_801CD598: {
        /* @nimbus pc=801CD598 word=41810014 op=bc */
        cpu->pc = 0x801CD598u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_801CD5AC;
        }
    }
    n_801CD59C: {
        /* @nimbus pc=801CD59C word=FF8C4000 op=fcmpu */
        cpu->pc = 0x801CD59Cu;
        n_downcount -= 4;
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
        const f64 v2 = n_fpr_8;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x7u, v1, v2, 0x0u);
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801CD5A0: {
        /* @nimbus pc=801CD5A0 word=4FFEE382 op=cror */
        cpu->pc = 0x801CD5A0u;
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
    n_801CD5A4: {
        /* @nimbus pc=801CD5A4 word=7C000026 op=mfcr */
        cpu->pc = 0x801CD5A4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        n_gpr_0 = v0;
    }
    n_801CD5A8: {
        /* @nimbus pc=801CD5A8 word=540007FE op=rlwinm */
        cpu->pc = 0x801CD5A8u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x1u);
        n_gpr_0 = v1;
    }
    n_801CD5AC: {
        /* @nimbus pc=801CD5AC word=2C000000 op=cmpi */
        cpu->pc = 0x801CD5ACu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801CD5B0: {
        /* @nimbus pc=801CD5B0 word=4082000C op=bc */
        cpu->pc = 0x801CD5B0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_801CD5BC;
        }
    }
    n_801CD5B4: {
        /* @nimbus pc=801CD5B4 word=38600000 op=addi */
        cpu->pc = 0x801CD5B4u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801CD5B8: {
        /* @nimbus pc=801CD5B8 word=480002E0 op=b */
        cpu->pc = 0x801CD5B8u;
        goto n_801CD898;
    }
    n_801CD5BC: {
        /* @nimbus pc=801CD5BC word=81240700 op=lwz */
        cpu->pc = 0x801CD5BCu;
        n_downcount -= 4;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x700u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801CD5C0: {
        /* @nimbus pc=801CD5C0 word=801B0054 op=lwz */
        cpu->pc = 0x801CD5C0u;
        const u32 v0 = n_gpr_27;
        const u32 v1 = (v0 + 0x54u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD5C4: {
        /* @nimbus pc=801CD5C4 word=7C090040 op=cmpl */
        cpu->pc = 0x801CD5C4u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((v0 < v1) ? 0x8u : ((v0 > v1) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_801CD5C8: {
        /* @nimbus pc=801CD5C8 word=408002C4 op=bc */
        cpu->pc = 0x801CD5C8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x0u))) {
            goto n_801CD88C;
        }
    }
    n_801CD5CC: {
        /* @nimbus pc=801CD5CC word=3D208034 op=addis */
        cpu->pc = 0x801CD5CCu;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801CD5D0: {
        /* @nimbus pc=801CD5D0 word=3D408034 op=addis */
        cpu->pc = 0x801CD5D0u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_10 = v0;
    }
    n_801CD5D4: {
        /* @nimbus pc=801CD5D4 word=3D60803A op=addis */
        cpu->pc = 0x801CD5D4u;
        const u32 v0 = (0x0u + 0x803A0000u);
        n_gpr_11 = v0;
    }
    n_801CD5D8: {
        /* @nimbus pc=801CD5D8 word=C0E919E4 op=lfs */
        cpu->pc = 0x801CD5D8u;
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
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x19E4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801CD5DC: {
        /* @nimbus pc=801CD5DC word=C0CA19E8 op=lfs */
        cpu->pc = 0x801CD5DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v2 = (v1 + 0x19E8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        cpu->fpr[6] = n_fpr_6;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801CD5E0: {
        /* @nimbus pc=801CD5E0 word=3B4B36B4 op=addi */
        cpu->pc = 0x801CD5E0u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x36B4u);
        n_gpr_26 = v1;
    }
    n_801CD5E4: {
        /* @nimbus pc=801CD5E4 word=7C9F2378 op=or */
        cpu->pc = 0x801CD5E4u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v0 | v1);
        n_gpr_31 = v2;
    }
    n_801CD5E8: {
        /* @nimbus pc=801CD5E8 word=3B210068 op=addi */
        cpu->pc = 0x801CD5E8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x68u);
        n_gpr_25 = v1;
    }
    n_801CD5EC: {
        /* @nimbus pc=801CD5EC word=813F0700 op=lwz */
        cpu->pc = 0x801CD5ECu;
        n_downcount -= 24;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x700u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801CD5F0: {
        /* @nimbus pc=801CD5F0 word=C1A30000 op=lfs */
        cpu->pc = 0x801CD5F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801CD5F4: {
        /* @nimbus pc=801CD5F4 word=1D290038 op=mulli */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = ((u32)((((s64)(((s32)(v0)))) * (56ll))));
        n_gpr_9 = v1;
    }
    n_801CD5F8: {
        /* @nimbus pc=801CD5F8 word=C1830004 op=lfs */
        cpu->pc = 0x801CD5F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801CD5FC: {
        /* @nimbus pc=801CD5FC word=C1230008 op=lfs */
        cpu->pc = 0x801CD5FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801CD600: {
        /* @nimbus pc=801CD600 word=7D3F4A14 op=add */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_9 = v3;
    }
    n_801CD604: {
        /* @nimbus pc=801CD604 word=C1690028 op=lfs */
        cpu->pc = 0x801CD604u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801CD608: {
        /* @nimbus pc=801CD608 word=39290028 op=addi */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_9 = v1;
    }
    n_801CD60C: {
        /* @nimbus pc=801CD60C word=C0090008 op=lfs */
        cpu->pc = 0x801CD60Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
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
    n_801CD610: {
        /* @nimbus pc=801CD610 word=EDAD5828 op=fsubs */
        cpu->pc = 0x801CD610u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 - v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[25] = n_gpr_25;
                cpu->gpr[26] = n_gpr_26;
                cpu->gpr[31] = n_gpr_31;
                cpu->downcount = n_downcount;
                nimbus_ppc_fsubs(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            nimbus_ppc_fsubs(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801CD614: {
        /* @nimbus pc=801CD614 word=C1490004 op=lfs */
        cpu->pc = 0x801CD614u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801CD618: {
        /* @nimbus pc=801CD618 word=FF8D3800 op=fcmpu */
        cpu->pc = 0x801CD618u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[25] = n_gpr_25;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[25] = n_gpr_25;
        cpu->gpr[26] = n_gpr_26;
        cpu->gpr[31] = n_gpr_31;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x7u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_10 = cpu->fpr[10];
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
    n_801CD61C: {
        /* @nimbus pc=801CD61C word=ED290028 op=fsubs */
        cpu->pc = 0x801CD61Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const f64 v3 = (v1 - v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_9 = v4;
                n_ps1_9 = v4;
                cpu->ps1[9] = n_ps1_9;
            } else {
                cpu->downcount = n_downcount;
                nimbus_ppc_fsubs(cpu, 0x9u, 0x9u, 0x0u);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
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
        } else {
            cpu->downcount = n_downcount;
            nimbus_ppc_fsubs(cpu, 0x9u, 0x9u, 0x0u);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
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
    }
    n_801CD620: {
        /* @nimbus pc=801CD620 word=D1A10008 op=stfs */
        cpu->pc = 0x801CD620u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD624: {
        /* @nimbus pc=801CD624 word=ED8C5028 op=fsubs */
        cpu->pc = 0x801CD624u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const f64 v3 = (v1 - v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_12 = v4;
                n_ps1_12 = v4;
                cpu->ps1[12] = n_ps1_12;
            } else {
                cpu->fpr[9] = n_fpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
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
        } else {
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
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
    }
    n_801CD628: {
        /* @nimbus pc=801CD628 word=D1210010 op=stfs */
        cpu->pc = 0x801CD628u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD62C: {
        /* @nimbus pc=801CD62C word=D181000C op=stfs */
        cpu->pc = 0x801CD62Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD630: {
        /* @nimbus pc=801CD630 word=7CE00026 op=mfcr */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        n_gpr_7 = v0;
    }
    n_801CD634: {
        /* @nimbus pc=801CD634 word=54E7EFFE op=rlwinm */
        const u32 v0 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        const u32 v1 = (nimbus_rotl32(v0, 0x1Du) & 0x1u);
        n_gpr_7 = v1;
    }
    n_801CD638: {
        /* @nimbus pc=801CD638 word=FC0C3800 op=fcmpu */
        cpu->pc = 0x801CD638u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->gpr[7] = n_gpr_7;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_9 = cpu->fpr[9];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801CD63C: {
        /* @nimbus pc=801CD63C word=4C620B82 op=cror */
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
    n_801CD640: {
        /* @nimbus pc=801CD640 word=41830008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801CD648;
        }
    }
    n_801CD644: {
        /* @nimbus pc=801CD644 word=60E70002 op=ori */
        n_downcount -= 1;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 | 0x2u);
        n_gpr_7 = v1;
    }
    n_801CD648: {
        /* @nimbus pc=801CD648 word=FC093800 op=fcmpu */
        cpu->pc = 0x801CD648u;
        n_downcount -= 3;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_9;
        const f64 v2 = n_fpr_7;
        cpu->gpr[7] = n_gpr_7;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_7 = cpu->fpr[7];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801CD64C: {
        /* @nimbus pc=801CD64C word=4C620B82 op=cror */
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
    n_801CD650: {
        /* @nimbus pc=801CD650 word=41830008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801CD658;
        }
    }
    n_801CD654: {
        /* @nimbus pc=801CD654 word=60E70004 op=ori */
        n_downcount -= 1;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 | 0x4u);
        n_gpr_7 = v1;
    }
    n_801CD658: {
        /* @nimbus pc=801CD658 word=80DF0700 op=lwz */
        cpu->pc = 0x801CD658u;
        n_downcount -= 48;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x700u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_6 = v2;
    }
    n_801CD65C: {
        /* @nimbus pc=801CD65C word=1D27000C op=mulli */
        const u32 v0 = n_gpr_7;
        const u32 v1 = ((u32)((((s64)(((s32)(v0)))) * (12ll))));
        n_gpr_9 = v1;
    }
    n_801CD660: {
        /* @nimbus pc=801CD660 word=54E7103A op=rlwinm */
        const u32 v0 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        const u32 v1 = (nimbus_rotl32(v0, 0x2u) & 0xFFFFFFFCu);
        n_gpr_7 = v1;
    }
    n_801CD664: {
        /* @nimbus pc=801CD664 word=1D660038 op=mulli */
        const u32 v0 = n_gpr_6;
        const u32 v1 = ((u32)((((s64)(((s32)(v0)))) * (56ll))));
        n_gpr_11 = v1;
    }
    n_801CD668: {
        /* @nimbus pc=801CD668 word=3BA10060 op=addi */
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x60u);
        n_gpr_29 = v1;
    }
    n_801CD66C: {
        /* @nimbus pc=801CD66C word=7FBCEB78 op=or */
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_28 = v2;
    }
    n_801CD670: {
        /* @nimbus pc=801CD670 word=7D09D46E op=lfsux */
        cpu->pc = 0x801CD670u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = n_gpr_26;
        const u32 v3 = (v1 + v2);
        u64 n_tx_v4;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v3, 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        const f64 v5 = nimbus_f64_from_f32_bits(v4);
        n_fpr_8 = v5;
        n_ps1_8 = v5;
        cpu->ps1[8] = n_ps1_8;
        n_gpr_9 = v3;
    }
    n_801CD674: {
        /* @nimbus pc=801CD674 word=7D6BFA14 op=add */
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = n_gpr_31;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_11 = v3;
    }
    n_801CD678: {
        /* @nimbus pc=801CD678 word=C1490008 op=lfs */
        cpu->pc = 0x801CD678u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801CD67C: {
        /* @nimbus pc=801CD67C word=394B0028 op=addi */
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_10 = v1;
    }
    n_801CD680: {
        /* @nimbus pc=801CD680 word=C1290004 op=lfs */
        cpu->pc = 0x801CD680u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801CD684: {
        /* @nimbus pc=801CD684 word=C16A000C op=lfs */
        cpu->pc = 0x801CD684u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801CD688: {
        /* @nimbus pc=801CD688 word=390B0008 op=addi */
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_8 = v1;
    }
    n_801CD68C: {
        /* @nimbus pc=801CD68C word=ED6B01B2 op=fmuls */
        cpu->pc = 0x801CD68Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_6);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[6] = n_gpr_6;
                    cpu->gpr[7] = n_gpr_7;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[28] = n_gpr_28;
                    cpu->gpr[29] = n_gpr_29;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0x6u);
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_cr_1 = ((cpu->cr >> 24) & 15u);
                    n_cr_2 = ((cpu->cr >> 20) & 15u);
                    n_cr_3 = ((cpu->cr >> 16) & 15u);
                    n_cr_4 = ((cpu->cr >> 12) & 15u);
                    n_cr_5 = ((cpu->cr >> 8) & 15u);
                    n_cr_6 = ((cpu->cr >> 4) & 15u);
                    n_cr_7 = ((cpu->cr >> 0) & 15u);
                }
            } else {
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[7] = n_gpr_7;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[29] = n_gpr_29;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0x6u);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_cr_1 = ((cpu->cr >> 24) & 15u);
                n_cr_2 = ((cpu->cr >> 20) & 15u);
                n_cr_3 = ((cpu->cr >> 16) & 15u);
                n_cr_4 = ((cpu->cr >> 12) & 15u);
                n_cr_5 = ((cpu->cr >> 8) & 15u);
                n_cr_6 = ((cpu->cr >> 4) & 15u);
                n_cr_7 = ((cpu->cr >> 0) & 15u);
            }
        } else {
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0x6u);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
        }
    }
    n_801CD690: {
        /* @nimbus pc=801CD690 word=ED0802F2 op=fmuls */
        cpu->pc = 0x801CD690u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_8 = v5;
                    n_ps1_8 = v5;
                    cpu->ps1[8] = n_ps1_8;
                } else {
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->gpr[6] = n_gpr_6;
                    cpu->gpr[7] = n_gpr_7;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[28] = n_gpr_28;
                    cpu->gpr[29] = n_gpr_29;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x8u, 0x8u, 0xBu);
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_cr_1 = ((cpu->cr >> 24) & 15u);
                    n_cr_2 = ((cpu->cr >> 20) & 15u);
                    n_cr_3 = ((cpu->cr >> 16) & 15u);
                    n_cr_4 = ((cpu->cr >> 12) & 15u);
                    n_cr_5 = ((cpu->cr >> 8) & 15u);
                    n_cr_6 = ((cpu->cr >> 4) & 15u);
                    n_cr_7 = ((cpu->cr >> 0) & 15u);
                }
            } else {
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[7] = n_gpr_7;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[29] = n_gpr_29;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x8u, 0x8u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_cr_1 = ((cpu->cr >> 24) & 15u);
                n_cr_2 = ((cpu->cr >> 20) & 15u);
                n_cr_3 = ((cpu->cr >> 16) & 15u);
                n_cr_4 = ((cpu->cr >> 12) & 15u);
                n_cr_5 = ((cpu->cr >> 8) & 15u);
                n_cr_6 = ((cpu->cr >> 4) & 15u);
                n_cr_7 = ((cpu->cr >> 0) & 15u);
            }
        } else {
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x8u, 0x8u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
        }
    }
    n_801CD694: {
        /* @nimbus pc=801CD694 word=ED2902F2 op=fmuls */
        cpu->pc = 0x801CD694u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->gpr[6] = n_gpr_6;
                    cpu->gpr[7] = n_gpr_7;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[28] = n_gpr_28;
                    cpu->gpr[29] = n_gpr_29;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xBu);
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_cr_1 = ((cpu->cr >> 24) & 15u);
                    n_cr_2 = ((cpu->cr >> 20) & 15u);
                    n_cr_3 = ((cpu->cr >> 16) & 15u);
                    n_cr_4 = ((cpu->cr >> 12) & 15u);
                    n_cr_5 = ((cpu->cr >> 8) & 15u);
                    n_cr_6 = ((cpu->cr >> 4) & 15u);
                    n_cr_7 = ((cpu->cr >> 0) & 15u);
                }
            } else {
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[7] = n_gpr_7;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[29] = n_gpr_29;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_cr_1 = ((cpu->cr >> 24) & 15u);
                n_cr_2 = ((cpu->cr >> 20) & 15u);
                n_cr_3 = ((cpu->cr >> 16) & 15u);
                n_cr_4 = ((cpu->cr >> 12) & 15u);
                n_cr_5 = ((cpu->cr >> 8) & 15u);
                n_cr_6 = ((cpu->cr >> 4) & 15u);
                n_cr_7 = ((cpu->cr >> 0) & 15u);
            }
        } else {
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
        }
    }
    n_801CD698: {
        /* @nimbus pc=801CD698 word=D10100B8 op=stfs */
        cpu->pc = 0x801CD698u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xB8u);
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD69C: {
        /* @nimbus pc=801CD69C word=ED4A02F2 op=fmuls */
        cpu->pc = 0x801CD69Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->gpr[6] = n_gpr_6;
                    cpu->gpr[7] = n_gpr_7;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[28] = n_gpr_28;
                    cpu->gpr[29] = n_gpr_29;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0xBu);
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_cr_1 = ((cpu->cr >> 24) & 15u);
                    n_cr_2 = ((cpu->cr >> 20) & 15u);
                    n_cr_3 = ((cpu->cr >> 16) & 15u);
                    n_cr_4 = ((cpu->cr >> 12) & 15u);
                    n_cr_5 = ((cpu->cr >> 8) & 15u);
                    n_cr_6 = ((cpu->cr >> 4) & 15u);
                    n_cr_7 = ((cpu->cr >> 0) & 15u);
                }
            } else {
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[7] = n_gpr_7;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[29] = n_gpr_29;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_cr_1 = ((cpu->cr >> 24) & 15u);
                n_cr_2 = ((cpu->cr >> 20) & 15u);
                n_cr_3 = ((cpu->cr >> 16) & 15u);
                n_cr_4 = ((cpu->cr >> 12) & 15u);
                n_cr_5 = ((cpu->cr >> 8) & 15u);
                n_cr_6 = ((cpu->cr >> 4) & 15u);
                n_cr_7 = ((cpu->cr >> 0) & 15u);
            }
        } else {
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
        }
    }
    n_801CD6A0: {
        /* @nimbus pc=801CD6A0 word=D12100BC op=stfs */
        cpu->pc = 0x801CD6A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xBCu);
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD6A4: {
        /* @nimbus pc=801CD6A4 word=D14100C0 op=stfs */
        cpu->pc = 0x801CD6A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xC0u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD6A8: {
        /* @nimbus pc=801CD6A8 word=C00A0008 op=lfs */
        cpu->pc = 0x801CD6A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801CD6AC: {
        /* @nimbus pc=801CD6AC word=C1AB0028 op=lfs */
        cpu->pc = 0x801CD6ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801CD6B0: {
        /* @nimbus pc=801CD6B0 word=C18A0004 op=lfs */
        cpu->pc = 0x801CD6B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801CD6B4: {
        /* @nimbus pc=801CD6B4 word=EC00502A op=fadds */
        cpu->pc = 0x801CD6B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[7] = n_gpr_7;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[29] = n_gpr_29;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
                n_cr_1 = ((cpu->cr >> 24) & 15u);
                n_cr_2 = ((cpu->cr >> 20) & 15u);
                n_cr_3 = ((cpu->cr >> 16) & 15u);
                n_cr_4 = ((cpu->cr >> 12) & 15u);
                n_cr_5 = ((cpu->cr >> 8) & 15u);
                n_cr_6 = ((cpu->cr >> 4) & 15u);
                n_cr_7 = ((cpu->cr >> 0) & 15u);
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
        }
    }
    n_801CD6B8: {
        /* @nimbus pc=801CD6B8 word=EDAD402A op=fadds */
        cpu->pc = 0x801CD6B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[7] = n_gpr_7;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[29] = n_gpr_29;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
                n_cr_1 = ((cpu->cr >> 24) & 15u);
                n_cr_2 = ((cpu->cr >> 20) & 15u);
                n_cr_3 = ((cpu->cr >> 16) & 15u);
                n_cr_4 = ((cpu->cr >> 12) & 15u);
                n_cr_5 = ((cpu->cr >> 8) & 15u);
                n_cr_6 = ((cpu->cr >> 4) & 15u);
                n_cr_7 = ((cpu->cr >> 0) & 15u);
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
        }
    }
    n_801CD6BC: {
        /* @nimbus pc=801CD6BC word=D00100B0 op=stfs */
        cpu->pc = 0x801CD6BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xB0u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD6C0: {
        /* @nimbus pc=801CD6C0 word=ED8C482A op=fadds */
        cpu->pc = 0x801CD6C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_12 = v4;
                n_ps1_12 = v4;
                cpu->ps1[12] = n_ps1_12;
            } else {
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[7] = n_gpr_7;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[29] = n_gpr_29;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0x9u);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
                n_cr_1 = ((cpu->cr >> 24) & 15u);
                n_cr_2 = ((cpu->cr >> 20) & 15u);
                n_cr_3 = ((cpu->cr >> 16) & 15u);
                n_cr_4 = ((cpu->cr >> 12) & 15u);
                n_cr_5 = ((cpu->cr >> 8) & 15u);
                n_cr_6 = ((cpu->cr >> 4) & 15u);
                n_cr_7 = ((cpu->cr >> 0) & 15u);
            }
        } else {
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0x9u);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
        }
    }
    n_801CD6C4: {
        /* @nimbus pc=801CD6C4 word=D1A100A8 op=stfs */
        cpu->pc = 0x801CD6C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xA8u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD6C8: {
        /* @nimbus pc=801CD6C8 word=D18100AC op=stfs */
        cpu->pc = 0x801CD6C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xACu);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD6CC: {
        /* @nimbus pc=801CD6CC word=D16100D4 op=stfs */
        cpu->pc = 0x801CD6CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xD4u);
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD6D0: {
        /* @nimbus pc=801CD6D0 word=812100A8 op=lwz */
        cpu->pc = 0x801CD6D0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xA8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801CD6D4: {
        /* @nimbus pc=801CD6D4 word=816100AC op=lwz */
        cpu->pc = 0x801CD6D4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xACu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801CD6D8: {
        /* @nimbus pc=801CD6D8 word=814100B0 op=lwz */
        cpu->pc = 0x801CD6D8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xB0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_801CD6DC: {
        /* @nimbus pc=801CD6DC word=800100D4 op=lwz */
        cpu->pc = 0x801CD6DCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xD4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD6E0: {
        /* @nimbus pc=801CD6E0 word=91210098 op=stw */
        cpu->pc = 0x801CD6E0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x98u);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD6E4: {
        /* @nimbus pc=801CD6E4 word=9161009C op=stw */
        cpu->pc = 0x801CD6E4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x9Cu);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD6E8: {
        /* @nimbus pc=801CD6E8 word=914100A0 op=stw */
        cpu->pc = 0x801CD6E8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xA0u);
        const u32 v2 = n_gpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD6EC: {
        /* @nimbus pc=801CD6EC word=900100A4 op=stw */
        cpu->pc = 0x801CD6ECu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xA4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD6F0: {
        /* @nimbus pc=801CD6F0 word=912100C8 op=stw */
        cpu->pc = 0x801CD6F0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xC8u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD6F4: {
        /* @nimbus pc=801CD6F4 word=916100CC op=stw */
        cpu->pc = 0x801CD6F4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xCCu);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD6F8: {
        /* @nimbus pc=801CD6F8 word=914100D0 op=stw */
        cpu->pc = 0x801CD6F8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xD0u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD6FC: {
        /* @nimbus pc=801CD6FC word=7CE8382E op=lwzx */
        cpu->pc = 0x801CD6FCu;
        const u32 v0 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        const u32 v1 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        const u32 v2 = (v0 + v1);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_7 = v3;
    }
    n_801CD700: {
        /* @nimbus pc=801CD700 word=2C070000 op=cmpi */
        const u32 v0 = n_gpr_7;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801CD704: {
        /* @nimbus pc=801CD704 word=41820064 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801CD768;
        }
    }
    n_801CD708: {
        /* @nimbus pc=801CD708 word=A0070002 op=lhz */
        cpu->pc = 0x801CD708u;
        n_downcount -= 18;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x2u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD70C: {
        /* @nimbus pc=801CD70C word=39270004 op=addi */
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_9 = v1;
    }
    n_801CD710: {
        /* @nimbus pc=801CD710 word=913C0004 op=stw */
        cpu->pc = 0x801CD710u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD714: {
        /* @nimbus pc=801CD714 word=1FC60038 op=mulli */
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = ((u32)((((s64)(((s32)(v0)))) * (56ll))));
        n_gpr_30 = v1;
    }
    n_801CD718: {
        /* @nimbus pc=801CD718 word=90010060 op=stw */
        cpu->pc = 0x801CD718u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x60u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD71C: {
        /* @nimbus pc=801CD71C word=38A10088 op=addi */
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x88u);
        n_gpr_5 = v1;
    }
    n_801CD720: {
        /* @nimbus pc=801CD720 word=38000008 op=addi */
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_0 = v0;
    }
    n_801CD724: {
        /* @nimbus pc=801CD724 word=39810028 op=addi */
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_12 = v1;
    }
    n_801CD728: {
        /* @nimbus pc=801CD728 word=A1270002 op=lhz */
        cpu->pc = 0x801CD728u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x2u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801CD72C: {
        /* @nimbus pc=801CD72C word=7C0903A6 op=mtspr */
        cpu->pc = 0x801CD72Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_ctr = v0;
    }
    n_801CD730: {
        /* @nimbus pc=801CD730 word=A1670000 op=lhz */
        cpu->pc = 0x801CD730u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801CD734: {
        /* @nimbus pc=801CD734 word=7F2ACB78 op=or */
        const u32 v0 = n_gpr_25;
        const u32 v1 = n_gpr_25;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_801CD738: {
        /* @nimbus pc=801CD738 word=5529103A op=rlwinm */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (nimbus_rotl32(v0, 0x2u) & 0xFFFFFFFCu);
        n_gpr_9 = v1;
    }
    n_801CD73C: {
        /* @nimbus pc=801CD73C word=39290004 op=addi */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_9 = v1;
    }
    n_801CD740: {
        /* @nimbus pc=801CD740 word=7CE74A14 op=add */
        const u32 v0 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_7 = v3;
    }
    n_801CD744: {
        /* @nimbus pc=801CD744 word=71600001 op=andi. */
        n_downcount -= 2;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 & 0x1u);
        n_gpr_0 = v1;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_801CD748: {
        /* @nimbus pc=801CD748 word=4182000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801CD754;
        } else {
            cpu->gpr[0] = n_gpr_0;
        }
    }
    n_801CD74C: {
        /* @nimbus pc=801CD74C word=80070000 op=lwz */
        cpu->pc = 0x801CD74Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD750: {
        /* @nimbus pc=801CD750 word=38E70004 op=addi */
        const u32 v0 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_7 = v1;
    }
    n_801CD754: {
        /* @nimbus pc=801CD754 word=900A0000 op=stw */
        cpu->pc = 0x801CD754u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD758: {
        /* @nimbus pc=801CD758 word=394A0004 op=addi */
        const u32 v0 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_10 = v1;
    }
    n_801CD75C: {
        /* @nimbus pc=801CD75C word=556BF87E op=rlwinm */
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (nimbus_rotl32(v0, 0x1Fu) & 0x7FFFFFFFu);
        n_gpr_11 = v1;
    }
    n_801CD760: {
        /* @nimbus pc=801CD760 word=4200FFE4 op=bc */
        const u32 v0 = n_ctr;
        cpu->ctr = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[7] = n_gpr_7;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[12] = n_gpr_12;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[29] = n_gpr_29;
                cpu->gpr[30] = n_gpr_30;
                cpu->ctr = n_ctr;
                cpu->pc = 0x801CD744u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_801CD744;
        } else {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_801CD764: {
        /* @nimbus pc=801CD764 word=48000030 op=b */
        n_downcount -= 1;
        goto n_801CD794;
    }
    n_801CD768: {
        /* @nimbus pc=801CD768 word=39600008 op=addi */
        n_downcount -= 11;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_11 = v0;
    }
    n_801CD76C: {
        /* @nimbus pc=801CD76C word=1FC60038 op=mulli */
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = ((u32)((((s64)(((s32)(v0)))) * (56ll))));
        n_gpr_30 = v1;
    }
    n_801CD770: {
        /* @nimbus pc=801CD770 word=7D6903A6 op=mtspr */
        cpu->pc = 0x801CD770u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        n_ctr = v0;
    }
    n_801CD774: {
        /* @nimbus pc=801CD774 word=90E10060 op=stw */
        cpu->pc = 0x801CD774u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x60u);
        const u32 v2 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD778: {
        /* @nimbus pc=801CD778 word=38A10088 op=addi */
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x88u);
        n_gpr_5 = v1;
    }
    n_801CD77C: {
        /* @nimbus pc=801CD77C word=39810028 op=addi */
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_12 = v1;
    }
    n_801CD780: {
        /* @nimbus pc=801CD780 word=38000000 op=addi */
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_801CD784: {
        /* @nimbus pc=801CD784 word=39210084 op=addi */
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x84u);
        n_gpr_9 = v1;
    }
    n_801CD788: {
        /* @nimbus pc=801CD788 word=90090000 op=stw */
        n_cycle_801CD788 = true;
        cpu->pc = 0x801CD788u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD78C: {
        /* @nimbus pc=801CD78C word=3929FFFC op=addi */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xFFFFFFFCu);
        n_gpr_9 = v1;
    }
    n_801CD790: {
        /* @nimbus pc=801CD790 word=4200FFF8 op=bc */
        const u32 v0 = n_ctr;
        cpu->ctr = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[12] = n_gpr_12;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[29] = n_gpr_29;
                cpu->gpr[30] = n_gpr_30;
                cpu->ctr = n_ctr;
                cpu->pc = 0x801CD788u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_801CD788;
        } else {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->ctr = n_ctr;
        }
        if (n_cycle_801CD788) cpu->pc = 0x801CD794u;
        n_cycle_801CD788 = false;
    }
    n_801CD794: {
        /* @nimbus pc=801CD794 word=81610098 op=lwz */
        cpu->pc = 0x801CD794u;
        n_downcount -= 11;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x98u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801CD798: {
        /* @nimbus pc=801CD798 word=7F86E378 op=or */
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        cpu->gpr[28] = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_6 = v2;
    }
    n_801CD79C: {
        /* @nimbus pc=801CD79C word=8141009C op=lwz */
        cpu->pc = 0x801CD79Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x9Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_801CD7A0: {
        /* @nimbus pc=801CD7A0 word=7D886378 op=or */
        const u32 v0 = n_gpr_12;
        const u32 v1 = n_gpr_12;
        const u32 v2 = (v0 | v1);
        n_gpr_8 = v2;
    }
    n_801CD7A4: {
        /* @nimbus pc=801CD7A4 word=812100A0 op=lwz */
        cpu->pc = 0x801CD7A4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xA0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801CD7A8: {
        /* @nimbus pc=801CD7A8 word=38E00030 op=addi */
        const u32 v0 = (0x0u + 0x30u);
        n_gpr_7 = v0;
    }
    n_801CD7AC: {
        /* @nimbus pc=801CD7AC word=800100A4 op=lwz */
        cpu->pc = 0x801CD7ACu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xA4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD7B0: {
        /* @nimbus pc=801CD7B0 word=917D0028 op=stw */
        cpu->pc = 0x801CD7B0u;
        const u32 v0 = n_gpr_29;
        cpu->gpr[29] = n_gpr_29;
        const u32 v1 = (v0 + 0x28u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD7B4: {
        /* @nimbus pc=801CD7B4 word=9005000C op=stw */
        cpu->pc = 0x801CD7B4u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = (v0 + 0xCu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD7B8: {
        /* @nimbus pc=801CD7B8 word=91450004 op=stw */
        cpu->pc = 0x801CD7B8u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD7BC: {
        /* @nimbus pc=801CD7BC word=91250008 op=stw */
        cpu->pc = 0x801CD7BCu;
        const u32 v0 = n_gpr_5;
        cpu->gpr[5] = n_gpr_5;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD7C0: {
        /* @nimbus pc=801CD7C0 word=80060000 op=lwz */
        n_cycle_801CD7C0 = true;
        cpu->pc = 0x801CD7C0u;
        n_downcount -= 16;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD7C4: {
        /* @nimbus pc=801CD7C4 word=34E7FFE8 op=addic. */
        const u32 v0 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        const u64 v1 = ((((u64)(v0)) + ((u64)(0xFFFFFFE8u))) + 0x0ull);
        n_xer_ca = ((u32)(((u32)((v1 >> 0x20u)))) & 1u);
        cpu->xer = (cpu->xer & 0xDFFFFFFFu) | (((u32)(n_xer_ca) & 1u) << 29);
        const u32 v2 = ((u32)(v1));
        n_gpr_7 = v2;
        const u32 v3 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v2)) < (0)) ? 0x8u : ((v2 == 0x0u) ? 0x2u : 0x4u)) | v3)) & 15u);
    }
    n_801CD7C8: {
        /* @nimbus pc=801CD7C8 word=90080000 op=stw */
        cpu->pc = 0x801CD7C8u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD7CC: {
        /* @nimbus pc=801CD7CC word=80060004 op=lwz */
        cpu->pc = 0x801CD7CCu;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD7D0: {
        /* @nimbus pc=801CD7D0 word=90080004 op=stw */
        cpu->pc = 0x801CD7D0u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD7D4: {
        /* @nimbus pc=801CD7D4 word=80060008 op=lwz */
        cpu->pc = 0x801CD7D4u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD7D8: {
        /* @nimbus pc=801CD7D8 word=90080008 op=stw */
        cpu->pc = 0x801CD7D8u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD7DC: {
        /* @nimbus pc=801CD7DC word=8006000C op=lwz */
        cpu->pc = 0x801CD7DCu;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD7E0: {
        /* @nimbus pc=801CD7E0 word=9008000C op=stw */
        cpu->pc = 0x801CD7E0u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0xCu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD7E4: {
        /* @nimbus pc=801CD7E4 word=80060010 op=lwz */
        cpu->pc = 0x801CD7E4u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x10u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD7E8: {
        /* @nimbus pc=801CD7E8 word=90080010 op=stw */
        cpu->pc = 0x801CD7E8u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x10u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD7EC: {
        /* @nimbus pc=801CD7EC word=80060014 op=lwz */
        cpu->pc = 0x801CD7ECu;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x14u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD7F0: {
        /* @nimbus pc=801CD7F0 word=38C60018 op=addi */
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_6 = v1;
    }
    n_801CD7F4: {
        /* @nimbus pc=801CD7F4 word=90080014 op=stw */
        cpu->pc = 0x801CD7F4u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x14u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD7F8: {
        /* @nimbus pc=801CD7F8 word=39080018 op=addi */
        const u32 v0 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_8 = v1;
    }
    n_801CD7FC: {
        /* @nimbus pc=801CD7FC word=4082FFC4 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[7] = n_gpr_7;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[12] = n_gpr_12;
                cpu->gpr[30] = n_gpr_30;
                cpu->pc = 0x801CD7C0u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_801CD7C0;
        } else {
            cpu->gpr[7] = n_gpr_7;
        }
        if (n_cycle_801CD7C0) cpu->pc = 0x801CD800u;
        n_cycle_801CD7C0 = false;
    }
    n_801CD800: {
        /* @nimbus pc=801CD800 word=80060000 op=lwz */
        cpu->pc = 0x801CD800u;
        n_downcount -= 14;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD804: {
        /* @nimbus pc=801CD804 word=7CFE2214 op=add */
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = n_gpr_4;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_7 = v3;
    }
    n_801CD808: {
        /* @nimbus pc=801CD808 word=39200008 op=addi */
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_9 = v0;
    }
    n_801CD80C: {
        /* @nimbus pc=801CD80C word=394C0008 op=addi */
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_10 = v1;
    }
    n_801CD810: {
        /* @nimbus pc=801CD810 word=90080000 op=stw */
        cpu->pc = 0x801CD810u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD814: {
        /* @nimbus pc=801CD814 word=7D2903A6 op=mtspr */
        cpu->pc = 0x801CD814u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        n_ctr = v0;
    }
    n_801CD818: {
        /* @nimbus pc=801CD818 word=80060004 op=lwz */
        cpu->pc = 0x801CD818u;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD81C: {
        /* @nimbus pc=801CD81C word=90080004 op=stw */
        cpu->pc = 0x801CD81Cu;
        const u32 v0 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD820: {
        /* @nimbus pc=801CD820 word=80010028 op=lwz */
        cpu->pc = 0x801CD820u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD824: {
        /* @nimbus pc=801CD824 word=94070038 op=stwu */
        cpu->pc = 0x801CD824u;
        const u32 v0 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_7 = v1;
    }
    n_801CD828: {
        /* @nimbus pc=801CD828 word=8121002C op=lwz */
        cpu->pc = 0x801CD828u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x2Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801CD82C: {
        /* @nimbus pc=801CD82C word=39670008 op=addi */
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_11 = v1;
    }
    n_801CD830: {
        /* @nimbus pc=801CD830 word=91270004 op=stw */
        cpu->pc = 0x801CD830u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD834: {
        /* @nimbus pc=801CD834 word=800A0000 op=lwz */
        n_cycle_801CD834 = true;
        cpu->pc = 0x801CD834u;
        n_downcount -= 5;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD838: {
        /* @nimbus pc=801CD838 word=394A0004 op=addi */
        const u32 v0 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_10 = v1;
    }
    n_801CD83C: {
        /* @nimbus pc=801CD83C word=900B0000 op=stw */
        cpu->pc = 0x801CD83Cu;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD840: {
        /* @nimbus pc=801CD840 word=396B0004 op=addi */
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_11 = v1;
    }
    n_801CD844: {
        /* @nimbus pc=801CD844 word=4200FFF0 op=bc */
        const u32 v0 = n_ctr;
        cpu->ctr = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[7] = n_gpr_7;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[12] = n_gpr_12;
                cpu->ctr = n_ctr;
                cpu->pc = 0x801CD834u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_801CD834;
        } else {
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
        if (n_cycle_801CD834) cpu->pc = 0x801CD848u;
        n_cycle_801CD834 = false;
    }
    n_801CD848: {
        /* @nimbus pc=801CD848 word=810C0028 op=lwz */
        cpu->pc = 0x801CD848u;
        n_downcount -= 17;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x28u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_8 = v2;
    }
    n_801CD84C: {
        /* @nimbus pc=801CD84C word=392C0028 op=addi */
        const u32 v0 = n_gpr_12;
        cpu->gpr[12] = n_gpr_12;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_9 = v1;
    }
    n_801CD850: {
        /* @nimbus pc=801CD850 word=80090008 op=lwz */
        cpu->pc = 0x801CD850u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD854: {
        /* @nimbus pc=801CD854 word=39670028 op=addi */
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_11 = v1;
    }
    n_801CD858: {
        /* @nimbus pc=801CD858 word=81490004 op=lwz */
        cpu->pc = 0x801CD858u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_801CD85C: {
        /* @nimbus pc=801CD85C word=91070028 op=stw */
        cpu->pc = 0x801CD85Cu;
        const u32 v0 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        const u32 v1 = (v0 + 0x28u);
        const u32 v2 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD860: {
        /* @nimbus pc=801CD860 word=914B0004 op=stw */
        cpu->pc = 0x801CD860u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD864: {
        /* @nimbus pc=801CD864 word=900B0008 op=stw */
        cpu->pc = 0x801CD864u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD868: {
        /* @nimbus pc=801CD868 word=C009000C op=lfs */
        cpu->pc = 0x801CD868u;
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
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801CD86C: {
        /* @nimbus pc=801CD86C word=D00B000C op=stfs */
        cpu->pc = 0x801CD86Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801CD870: {
        /* @nimbus pc=801CD870 word=81240700 op=lwz */
        cpu->pc = 0x801CD870u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x700u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801CD874: {
        /* @nimbus pc=801CD874 word=39290001 op=addi */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_9 = v1;
    }
    n_801CD878: {
        /* @nimbus pc=801CD878 word=91240700 op=stw */
        cpu->pc = 0x801CD878u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x700u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801CD87C: {
        /* @nimbus pc=801CD87C word=817F0700 op=lwz */
        cpu->pc = 0x801CD87Cu;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x700u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801CD880: {
        /* @nimbus pc=801CD880 word=801B0054 op=lwz */
        cpu->pc = 0x801CD880u;
        const u32 v0 = n_gpr_27;
        const u32 v1 = (v0 + 0x54u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801CD884: {
        /* @nimbus pc=801CD884 word=7C0B0040 op=cmpl */
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((v0 < v1) ? 0x8u : ((v0 > v1) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_801CD888: {
        /* @nimbus pc=801CD888 word=4180FD64 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->pc = 0x801CD5ECu;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_801CD5EC;
        }
    }
    n_801CD88C: {
        /* @nimbus pc=801CD88C word=80640700 op=lwz */
        cpu->pc = 0x801CD88Cu;
        n_downcount -= 5;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x700u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_801CD890: {
        /* @nimbus pc=801CD890 word=1C630038 op=mulli */
        cpu->pc = 0x801CD890u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = ((u32)((((s64)(((s32)(v0)))) * (56ll))));
        n_gpr_3 = v1;
    }
    n_801CD894: {
        /* @nimbus pc=801CD894 word=7C641A14 op=add */
        cpu->pc = 0x801CD894u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801CD898: {
        /* @nimbus pc=801CD898 word=BB2100DC op=lmw */
        cpu->pc = 0x801CD898u;
        n_downcount -= 13;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xDCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_25 = v2;
        cpu->gpr[25] = n_gpr_25;
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_26 = v3;
        cpu->gpr[26] = n_gpr_26;
        u64 n_tx_v4;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x8u), 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        n_gpr_27 = v4;
        cpu->gpr[27] = n_gpr_27;
        u64 n_tx_v5;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0xCu), 4u, &n_tx_v5)) return;
        const u32 v5 = (u32)n_tx_v5;
        n_gpr_28 = v5;
        cpu->gpr[28] = n_gpr_28;
        u64 n_tx_v6;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x10u), 4u, &n_tx_v6)) return;
        const u32 v6 = (u32)n_tx_v6;
        n_gpr_29 = v6;
        cpu->gpr[29] = n_gpr_29;
        u64 n_tx_v7;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x14u), 4u, &n_tx_v7)) return;
        const u32 v7 = (u32)n_tx_v7;
        n_gpr_30 = v7;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v8;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x18u), 4u, &n_tx_v8)) return;
        const u32 v8 = (u32)n_tx_v8;
        n_gpr_31 = v8;
        cpu->gpr[31] = n_gpr_31;
    }
    n_801CD89C: {
        /* @nimbus pc=801CD89C word=382100F8 op=addi */
        cpu->pc = 0x801CD89Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xF8u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_801CD8A0: {
        /* @nimbus pc=801CD8A0 word=4E800020 op=bclr */
        cpu->pc = 0x801CD8A0u;
        const u32 v0 = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            return;
        }
    }
    cpu->pc = 0x801CD8A4u;
    cpu->downcount = n_downcount;
    return;
}

void func_801CD474(NimbusCPU *cpu) {
    NimbusHandTx2 frame;
    if (cpu->pc != 0x801CD474u || !nimbus_hand_tx2_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801CD474_base(cpu);
        return;
    }
    nimbus_hand_br_func_801CD474(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx2_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801CD474_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx2_commit(cpu, &frame);
    if (frame.indirect) NIMBUS_TEST_INDIRECT(frame.indirect_target, frame.indirect_return);
}

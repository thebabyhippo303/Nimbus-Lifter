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

/* Nimbus 0.1.0; options 6bb9da50f0d3994dbd808676b9bfbaecfb98e1779a1694c49ede15a33e2b3aa3. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_801C24D4(NimbusCPU *cpu) {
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
    u32 n_gpr_26 = cpu->gpr[26];
    u32 n_gpr_27 = cpu->gpr[27];
    u32 n_gpr_28 = cpu->gpr[28];
    u32 n_gpr_29 = cpu->gpr[29];
    u32 n_gpr_30 = cpu->gpr[30];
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
    f64 n_fpr_14 = cpu->fpr[14];
    f64 n_fpr_15 = cpu->fpr[15];
    f64 n_fpr_16 = cpu->fpr[16];
    f64 n_fpr_17 = cpu->fpr[17];
    f64 n_fpr_18 = cpu->fpr[18];
    f64 n_fpr_19 = cpu->fpr[19];
    f64 n_fpr_20 = cpu->fpr[20];
    f64 n_fpr_21 = cpu->fpr[21];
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
    f64 n_ps1_15 = cpu->ps1[15];
    f64 n_ps1_16 = cpu->ps1[16];
    f64 n_ps1_17 = cpu->ps1[17];
    f64 n_ps1_19 = cpu->ps1[19];
    f64 n_ps1_20 = cpu->ps1[20];
    f64 n_ps1_21 = cpu->ps1[21];
    f64 n_ps1_27 = cpu->ps1[27];
    f64 n_ps1_28 = cpu->ps1[28];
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
        case 0x801C24D4u: goto n_801C24D4;
        case 0x801C24D8u: goto n_801C24D8;
        case 0x801C24DCu: goto n_801C24DC;
        case 0x801C24E0u: goto n_801C24E0;
        case 0x801C24E4u: goto n_801C24E4;
        case 0x801C24E8u: goto n_801C24E8;
        case 0x801C24ECu: goto n_801C24EC;
        case 0x801C24F0u: goto n_801C24F0;
        case 0x801C24F4u: goto n_801C24F4;
        case 0x801C24F8u: goto n_801C24F8;
        case 0x801C24FCu: goto n_801C24FC;
        case 0x801C2500u: goto n_801C2500;
        case 0x801C2504u: goto n_801C2504;
        case 0x801C2508u: goto n_801C2508;
        case 0x801C250Cu: goto n_801C250C;
        case 0x801C2510u: goto n_801C2510;
        case 0x801C2514u: goto n_801C2514;
        case 0x801C2518u: goto n_801C2518;
        case 0x801C251Cu: goto n_801C251C;
        case 0x801C2520u: goto n_801C2520;
        case 0x801C2524u: goto n_801C2524;
        case 0x801C2528u: goto n_801C2528;
        case 0x801C252Cu: goto n_801C252C;
        case 0x801C2530u: goto n_801C2530;
        case 0x801C2534u: goto n_801C2534;
        case 0x801C2538u: goto n_801C2538;
        case 0x801C253Cu: goto n_801C253C;
        case 0x801C2540u: goto n_801C2540;
        case 0x801C2544u: goto n_801C2544;
        case 0x801C2548u: goto n_801C2548;
        case 0x801C254Cu: goto n_801C254C;
        case 0x801C2550u: goto n_801C2550;
        case 0x801C2554u: goto n_801C2554;
        case 0x801C2558u: goto n_801C2558;
        case 0x801C255Cu: goto n_801C255C;
        case 0x801C2560u: goto n_801C2560;
        case 0x801C2564u: goto n_801C2564;
        case 0x801C2568u: goto n_801C2568;
        case 0x801C256Cu: goto n_801C256C;
        case 0x801C2570u: goto n_801C2570;
        case 0x801C2574u: goto n_801C2574;
        case 0x801C2578u: goto n_801C2578;
        case 0x801C257Cu: goto n_801C257C;
        case 0x801C2580u: goto n_801C2580;
        case 0x801C2584u: goto n_801C2584;
        case 0x801C2588u: goto n_801C2588;
        case 0x801C258Cu: goto n_801C258C;
        case 0x801C2590u: goto n_801C2590;
        case 0x801C2594u: goto n_801C2594;
        case 0x801C2598u: goto n_801C2598;
        case 0x801C259Cu: goto n_801C259C;
        case 0x801C25A0u: goto n_801C25A0;
        case 0x801C25A4u: goto n_801C25A4;
        case 0x801C25A8u: goto n_801C25A8;
        case 0x801C25ACu: goto n_801C25AC;
        case 0x801C25B0u: goto n_801C25B0;
        case 0x801C25B4u: goto n_801C25B4;
        case 0x801C25B8u: goto n_801C25B8;
        case 0x801C25BCu: goto n_801C25BC;
        case 0x801C25C0u: goto n_801C25C0;
        case 0x801C25C4u: goto n_801C25C4;
        case 0x801C25C8u: goto n_801C25C8;
        case 0x801C25CCu: goto n_801C25CC;
        case 0x801C25D0u: goto n_801C25D0;
        case 0x801C25D4u: goto n_801C25D4;
        case 0x801C25D8u: goto n_801C25D8;
        case 0x801C25DCu: goto n_801C25DC;
        case 0x801C25E0u: goto n_801C25E0;
        case 0x801C25E4u: goto n_801C25E4;
        case 0x801C25E8u: goto n_801C25E8;
        case 0x801C25ECu: goto n_801C25EC;
        case 0x801C25F0u: goto n_801C25F0;
        case 0x801C25F4u: goto n_801C25F4;
        case 0x801C25F8u: goto n_801C25F8;
        case 0x801C25FCu: goto n_801C25FC;
        case 0x801C2600u: goto n_801C2600;
        case 0x801C2604u: goto n_801C2604;
        case 0x801C2608u: goto n_801C2608;
        case 0x801C260Cu: goto n_801C260C;
        case 0x801C2610u: goto n_801C2610;
        case 0x801C2614u: goto n_801C2614;
        case 0x801C2618u: goto n_801C2618;
        case 0x801C261Cu: goto n_801C261C;
        case 0x801C2620u: goto n_801C2620;
        case 0x801C2624u: goto n_801C2624;
        case 0x801C2628u: goto n_801C2628;
        case 0x801C262Cu: goto n_801C262C;
        case 0x801C2630u: goto n_801C2630;
        case 0x801C2634u: goto n_801C2634;
        case 0x801C2638u: goto n_801C2638;
        case 0x801C263Cu: goto n_801C263C;
        case 0x801C2640u: goto n_801C2640;
        case 0x801C2644u: goto n_801C2644;
        case 0x801C2648u: goto n_801C2648;
        case 0x801C264Cu: goto n_801C264C;
        case 0x801C2650u: goto n_801C2650;
        case 0x801C2654u: goto n_801C2654;
        case 0x801C2658u: goto n_801C2658;
        case 0x801C265Cu: goto n_801C265C;
        case 0x801C2660u: goto n_801C2660;
        case 0x801C2664u: goto n_801C2664;
        case 0x801C2668u: goto n_801C2668;
        case 0x801C266Cu: goto n_801C266C;
        case 0x801C2670u: goto n_801C2670;
        case 0x801C2674u: goto n_801C2674;
        case 0x801C2678u: goto n_801C2678;
        case 0x801C267Cu: goto n_801C267C;
        case 0x801C2680u: goto n_801C2680;
        case 0x801C2684u: goto n_801C2684;
        case 0x801C2688u: goto n_801C2688;
        case 0x801C268Cu: goto n_801C268C;
        case 0x801C2690u: goto n_801C2690;
        case 0x801C2694u: goto n_801C2694;
        case 0x801C2698u: goto n_801C2698;
        case 0x801C269Cu: goto n_801C269C;
        case 0x801C26A0u: goto n_801C26A0;
        case 0x801C26A4u: goto n_801C26A4;
        case 0x801C26A8u: goto n_801C26A8;
        case 0x801C26ACu: goto n_801C26AC;
        case 0x801C26B0u: goto n_801C26B0;
        case 0x801C26B4u: goto n_801C26B4;
        case 0x801C26B8u: goto n_801C26B8;
        case 0x801C26BCu: goto n_801C26BC;
        case 0x801C26C0u: goto n_801C26C0;
        case 0x801C26C4u: goto n_801C26C4;
        case 0x801C26C8u: goto n_801C26C8;
        case 0x801C26CCu: goto n_801C26CC;
        case 0x801C26D0u: goto n_801C26D0;
        case 0x801C26D4u: goto n_801C26D4;
        case 0x801C26D8u: goto n_801C26D8;
        case 0x801C26DCu: goto n_801C26DC;
        case 0x801C26E0u: goto n_801C26E0;
        case 0x801C26E4u: goto n_801C26E4;
        case 0x801C26E8u: goto n_801C26E8;
        case 0x801C26ECu: goto n_801C26EC;
        case 0x801C26F0u: goto n_801C26F0;
        case 0x801C26F4u: goto n_801C26F4;
        case 0x801C26F8u: goto n_801C26F8;
        case 0x801C26FCu: goto n_801C26FC;
        case 0x801C2700u: goto n_801C2700;
        case 0x801C2704u: goto n_801C2704;
        case 0x801C2708u: goto n_801C2708;
        case 0x801C270Cu: goto n_801C270C;
        case 0x801C2710u: goto n_801C2710;
        case 0x801C2714u: goto n_801C2714;
        case 0x801C2718u: goto n_801C2718;
        case 0x801C271Cu: goto n_801C271C;
        case 0x801C2720u: goto n_801C2720;
        case 0x801C2724u: goto n_801C2724;
        case 0x801C2728u: goto n_801C2728;
        case 0x801C272Cu: goto n_801C272C;
        case 0x801C2730u: goto n_801C2730;
        case 0x801C2734u: goto n_801C2734;
        case 0x801C2738u: goto n_801C2738;
        case 0x801C273Cu: goto n_801C273C;
        case 0x801C2740u: goto n_801C2740;
        case 0x801C2744u: goto n_801C2744;
        case 0x801C2748u: goto n_801C2748;
        case 0x801C274Cu: goto n_801C274C;
        case 0x801C2750u: goto n_801C2750;
        case 0x801C2754u: goto n_801C2754;
        case 0x801C2758u: goto n_801C2758;
        case 0x801C275Cu: goto n_801C275C;
        case 0x801C2760u: goto n_801C2760;
        case 0x801C2764u: goto n_801C2764;
        case 0x801C2768u: goto n_801C2768;
        case 0x801C276Cu: goto n_801C276C;
        case 0x801C2770u: goto n_801C2770;
        case 0x801C2774u: goto n_801C2774;
        case 0x801C2778u: goto n_801C2778;
        case 0x801C277Cu: goto n_801C277C;
        case 0x801C2780u: goto n_801C2780;
        case 0x801C2784u: goto n_801C2784;
        case 0x801C2788u: goto n_801C2788;
        case 0x801C278Cu: goto n_801C278C;
        case 0x801C2790u: goto n_801C2790;
        case 0x801C2794u: goto n_801C2794;
        case 0x801C2798u: goto n_801C2798;
        case 0x801C279Cu: goto n_801C279C;
        case 0x801C27A0u: goto n_801C27A0;
        case 0x801C27A4u: goto n_801C27A4;
        case 0x801C27A8u: goto n_801C27A8;
        case 0x801C27ACu: goto n_801C27AC;
        case 0x801C27B0u: goto n_801C27B0;
        case 0x801C27B4u: goto n_801C27B4;
        case 0x801C27B8u: goto n_801C27B8;
        case 0x801C27BCu: goto n_801C27BC;
        case 0x801C27C0u: goto n_801C27C0;
        case 0x801C27C4u: goto n_801C27C4;
        case 0x801C27C8u: goto n_801C27C8;
        case 0x801C27CCu: goto n_801C27CC;
        case 0x801C27D0u: goto n_801C27D0;
        case 0x801C27D4u: goto n_801C27D4;
        case 0x801C27D8u: goto n_801C27D8;
        case 0x801C27DCu: goto n_801C27DC;
        case 0x801C27E0u: goto n_801C27E0;
        case 0x801C27E4u: goto n_801C27E4;
        case 0x801C27E8u: goto n_801C27E8;
        case 0x801C27ECu: goto n_801C27EC;
        case 0x801C27F0u: goto n_801C27F0;
        case 0x801C27F4u: goto n_801C27F4;
        case 0x801C27F8u: goto n_801C27F8;
        case 0x801C27FCu: goto n_801C27FC;
        case 0x801C2800u: goto n_801C2800;
        case 0x801C2804u: goto n_801C2804;
        case 0x801C2808u: goto n_801C2808;
        case 0x801C280Cu: goto n_801C280C;
        case 0x801C2810u: goto n_801C2810;
        case 0x801C2814u: goto n_801C2814;
        case 0x801C2818u: goto n_801C2818;
        case 0x801C281Cu: goto n_801C281C;
        case 0x801C2820u: goto n_801C2820;
        case 0x801C2824u: goto n_801C2824;
        case 0x801C2828u: goto n_801C2828;
        case 0x801C282Cu: goto n_801C282C;
        case 0x801C2830u: goto n_801C2830;
        case 0x801C2834u: goto n_801C2834;
        case 0x801C2838u: goto n_801C2838;
        case 0x801C283Cu: goto n_801C283C;
        case 0x801C2840u: goto n_801C2840;
        case 0x801C2844u: goto n_801C2844;
        case 0x801C2848u: goto n_801C2848;
        case 0x801C284Cu: goto n_801C284C;
        case 0x801C2850u: goto n_801C2850;
        case 0x801C2854u: goto n_801C2854;
        case 0x801C2858u: goto n_801C2858;
        case 0x801C285Cu: goto n_801C285C;
        case 0x801C2860u: goto n_801C2860;
        case 0x801C2864u: goto n_801C2864;
        case 0x801C2868u: goto n_801C2868;
        case 0x801C286Cu: goto n_801C286C;
        case 0x801C2870u: goto n_801C2870;
        case 0x801C2874u: goto n_801C2874;
        case 0x801C2878u: goto n_801C2878;
        case 0x801C287Cu: goto n_801C287C;
        case 0x801C2880u: goto n_801C2880;
        case 0x801C2884u: goto n_801C2884;
        case 0x801C2888u: goto n_801C2888;
        case 0x801C288Cu: goto n_801C288C;
        case 0x801C2890u: goto n_801C2890;
        case 0x801C2894u: goto n_801C2894;
        case 0x801C2898u: goto n_801C2898;
        case 0x801C289Cu: goto n_801C289C;
        case 0x801C28A0u: goto n_801C28A0;
        case 0x801C28A4u: goto n_801C28A4;
        case 0x801C28A8u: goto n_801C28A8;
        case 0x801C28ACu: goto n_801C28AC;
        case 0x801C28B0u: goto n_801C28B0;
        case 0x801C28B4u: goto n_801C28B4;
        case 0x801C28B8u: goto n_801C28B8;
        case 0x801C28BCu: goto n_801C28BC;
        case 0x801C28C0u: goto n_801C28C0;
        case 0x801C28C4u: goto n_801C28C4;
        case 0x801C28C8u: goto n_801C28C8;
        case 0x801C28CCu: goto n_801C28CC;
        case 0x801C28D0u: goto n_801C28D0;
        case 0x801C28D4u: goto n_801C28D4;
        case 0x801C28D8u: goto n_801C28D8;
        case 0x801C28DCu: goto n_801C28DC;
        case 0x801C28E0u: goto n_801C28E0;
        case 0x801C28E4u: goto n_801C28E4;
        case 0x801C28E8u: goto n_801C28E8;
        case 0x801C28ECu: goto n_801C28EC;
        case 0x801C28F0u: goto n_801C28F0;
        case 0x801C28F4u: goto n_801C28F4;
        case 0x801C28F8u: goto n_801C28F8;
        case 0x801C28FCu: goto n_801C28FC;
        case 0x801C2900u: goto n_801C2900;
        case 0x801C2904u: goto n_801C2904;
        case 0x801C2908u: goto n_801C2908;
        case 0x801C290Cu: goto n_801C290C;
        case 0x801C2910u: goto n_801C2910;
        case 0x801C2914u: goto n_801C2914;
        case 0x801C2918u: goto n_801C2918;
        case 0x801C291Cu: goto n_801C291C;
        case 0x801C2920u: goto n_801C2920;
        case 0x801C2924u: goto n_801C2924;
        case 0x801C2928u: goto n_801C2928;
        case 0x801C292Cu: goto n_801C292C;
        case 0x801C2930u: goto n_801C2930;
        case 0x801C2934u: goto n_801C2934;
        case 0x801C2938u: goto n_801C2938;
        case 0x801C293Cu: goto n_801C293C;
        case 0x801C2940u: goto n_801C2940;
        case 0x801C2944u: goto n_801C2944;
        case 0x801C2948u: goto n_801C2948;
        case 0x801C294Cu: goto n_801C294C;
        case 0x801C2950u: goto n_801C2950;
        case 0x801C2954u: goto n_801C2954;
        case 0x801C2958u: goto n_801C2958;
        case 0x801C295Cu: goto n_801C295C;
        case 0x801C2960u: goto n_801C2960;
        case 0x801C2964u: goto n_801C2964;
        case 0x801C2968u: goto n_801C2968;
        case 0x801C296Cu: goto n_801C296C;
        case 0x801C2970u: goto n_801C2970;
        case 0x801C2974u: goto n_801C2974;
        case 0x801C2978u: goto n_801C2978;
        case 0x801C297Cu: goto n_801C297C;
        case 0x801C2980u: goto n_801C2980;
        case 0x801C2984u: goto n_801C2984;
        case 0x801C2988u: goto n_801C2988;
        case 0x801C298Cu: goto n_801C298C;
        case 0x801C2990u: goto n_801C2990;
        case 0x801C2994u: goto n_801C2994;
        case 0x801C2998u: goto n_801C2998;
        case 0x801C299Cu: goto n_801C299C;
        case 0x801C29A0u: goto n_801C29A0;
        case 0x801C29A4u: goto n_801C29A4;
        case 0x801C29A8u: goto n_801C29A8;
        case 0x801C29ACu: goto n_801C29AC;
        case 0x801C29B0u: goto n_801C29B0;
        case 0x801C29B4u: goto n_801C29B4;
        case 0x801C29B8u: goto n_801C29B8;
        case 0x801C29BCu: goto n_801C29BC;
        case 0x801C29C0u: goto n_801C29C0;
        case 0x801C29C4u: goto n_801C29C4;
        case 0x801C29C8u: goto n_801C29C8;
        case 0x801C29CCu: goto n_801C29CC;
        case 0x801C29D0u: goto n_801C29D0;
        case 0x801C29D4u: goto n_801C29D4;
        case 0x801C29D8u: goto n_801C29D8;
        case 0x801C29DCu: goto n_801C29DC;
        case 0x801C29E0u: goto n_801C29E0;
        case 0x801C29E4u: goto n_801C29E4;
        case 0x801C29E8u: goto n_801C29E8;
        case 0x801C29ECu: goto n_801C29EC;
        case 0x801C29F0u: goto n_801C29F0;
        case 0x801C29F4u: goto n_801C29F4;
        case 0x801C29F8u: goto n_801C29F8;
        case 0x801C29FCu: goto n_801C29FC;
        case 0x801C2A00u: goto n_801C2A00;
        case 0x801C2A04u: goto n_801C2A04;
        case 0x801C2A08u: goto n_801C2A08;
        case 0x801C2A0Cu: goto n_801C2A0C;
        case 0x801C2A10u: goto n_801C2A10;
        case 0x801C2A14u: goto n_801C2A14;
        case 0x801C2A18u: goto n_801C2A18;
        case 0x801C2A1Cu: goto n_801C2A1C;
        case 0x801C2A20u: goto n_801C2A20;
        case 0x801C2A24u: goto n_801C2A24;
        case 0x801C2A28u: goto n_801C2A28;
        case 0x801C2A2Cu: goto n_801C2A2C;
        case 0x801C2A30u: goto n_801C2A30;
        case 0x801C2A34u: goto n_801C2A34;
        case 0x801C2A38u: goto n_801C2A38;
        case 0x801C2A3Cu: goto n_801C2A3C;
        case 0x801C2A40u: goto n_801C2A40;
        case 0x801C2A44u: goto n_801C2A44;
        case 0x801C2A48u: goto n_801C2A48;
        case 0x801C2A4Cu: goto n_801C2A4C;
        case 0x801C2A50u: goto n_801C2A50;
        case 0x801C2A54u: goto n_801C2A54;
        case 0x801C2A58u: goto n_801C2A58;
        case 0x801C2A5Cu: goto n_801C2A5C;
        case 0x801C2A60u: goto n_801C2A60;
        case 0x801C2A64u: goto n_801C2A64;
        case 0x801C2A68u: goto n_801C2A68;
        case 0x801C2A6Cu: goto n_801C2A6C;
        case 0x801C2A70u: goto n_801C2A70;
        case 0x801C2A74u: goto n_801C2A74;
        case 0x801C2A78u: goto n_801C2A78;
        case 0x801C2A7Cu: goto n_801C2A7C;
        case 0x801C2A80u: goto n_801C2A80;
        case 0x801C2A84u: goto n_801C2A84;
        case 0x801C2A88u: goto n_801C2A88;
        case 0x801C2A8Cu: goto n_801C2A8C;
        case 0x801C2A90u: goto n_801C2A90;
        case 0x801C2A94u: goto n_801C2A94;
        case 0x801C2A98u: goto n_801C2A98;
        case 0x801C2A9Cu: goto n_801C2A9C;
        case 0x801C2AA0u: goto n_801C2AA0;
        case 0x801C2AA4u: goto n_801C2AA4;
        case 0x801C2AA8u: goto n_801C2AA8;
        case 0x801C2AACu: goto n_801C2AAC;
        case 0x801C2AB0u: goto n_801C2AB0;
        case 0x801C2AB4u: goto n_801C2AB4;
        case 0x801C2AB8u: goto n_801C2AB8;
        case 0x801C2ABCu: goto n_801C2ABC;
        case 0x801C2AC0u: goto n_801C2AC0;
        case 0x801C2AC4u: goto n_801C2AC4;
        case 0x801C2AC8u: goto n_801C2AC8;
        case 0x801C2ACCu: goto n_801C2ACC;
        case 0x801C2AD0u: goto n_801C2AD0;
        case 0x801C2AD4u: goto n_801C2AD4;
        case 0x801C2AD8u: goto n_801C2AD8;
        case 0x801C2ADCu: goto n_801C2ADC;
        case 0x801C2AE0u: goto n_801C2AE0;
        case 0x801C2AE4u: goto n_801C2AE4;
        case 0x801C2AE8u: goto n_801C2AE8;
        case 0x801C2AECu: goto n_801C2AEC;
        case 0x801C2AF0u: goto n_801C2AF0;
        case 0x801C2AF4u: goto n_801C2AF4;
        case 0x801C2AF8u: goto n_801C2AF8;
        case 0x801C2AFCu: goto n_801C2AFC;
        case 0x801C2B00u: goto n_801C2B00;
        case 0x801C2B04u: goto n_801C2B04;
        case 0x801C2B08u: goto n_801C2B08;
        case 0x801C2B0Cu: goto n_801C2B0C;
        case 0x801C2B10u: goto n_801C2B10;
        case 0x801C2B14u: goto n_801C2B14;
        case 0x801C2B18u: goto n_801C2B18;
        case 0x801C2B1Cu: goto n_801C2B1C;
        case 0x801C2B20u: goto n_801C2B20;
        case 0x801C2B24u: goto n_801C2B24;
        case 0x801C2B28u: goto n_801C2B28;
        case 0x801C2B2Cu: goto n_801C2B2C;
        case 0x801C2B30u: goto n_801C2B30;
        case 0x801C2B34u: goto n_801C2B34;
        case 0x801C2B38u: goto n_801C2B38;
        case 0x801C2B3Cu: goto n_801C2B3C;
        case 0x801C2B40u: goto n_801C2B40;
        case 0x801C2B44u: goto n_801C2B44;
        case 0x801C2B48u: goto n_801C2B48;
        case 0x801C2B4Cu: goto n_801C2B4C;
        case 0x801C2B50u: goto n_801C2B50;
        case 0x801C2B54u: goto n_801C2B54;
        case 0x801C2B58u: goto n_801C2B58;
        case 0x801C2B5Cu: goto n_801C2B5C;
        case 0x801C2B60u: goto n_801C2B60;
        case 0x801C2B64u: goto n_801C2B64;
        case 0x801C2B68u: goto n_801C2B68;
        case 0x801C2B6Cu: goto n_801C2B6C;
        case 0x801C2B70u: goto n_801C2B70;
        case 0x801C2B74u: goto n_801C2B74;
        case 0x801C2B78u: goto n_801C2B78;
        case 0x801C2B7Cu: goto n_801C2B7C;
        case 0x801C2B80u: goto n_801C2B80;
        case 0x801C2B84u: goto n_801C2B84;
        case 0x801C2B88u: goto n_801C2B88;
        case 0x801C2B8Cu: goto n_801C2B8C;
        case 0x801C2B90u: goto n_801C2B90;
        case 0x801C2B94u: goto n_801C2B94;
        case 0x801C2B98u: goto n_801C2B98;
        case 0x801C2B9Cu: goto n_801C2B9C;
        case 0x801C2BA0u: goto n_801C2BA0;
        case 0x801C2BA4u: goto n_801C2BA4;
        case 0x801C2BA8u: goto n_801C2BA8;
        case 0x801C2BACu: goto n_801C2BAC;
        case 0x801C2BB0u: goto n_801C2BB0;
        case 0x801C2BB4u: goto n_801C2BB4;
        case 0x801C2BB8u: goto n_801C2BB8;
        case 0x801C2BBCu: goto n_801C2BBC;
        case 0x801C2BC0u: goto n_801C2BC0;
        case 0x801C2BC4u: goto n_801C2BC4;
        case 0x801C2BC8u: goto n_801C2BC8;
        case 0x801C2BCCu: goto n_801C2BCC;
        case 0x801C2BD0u: goto n_801C2BD0;
        case 0x801C2BD4u: goto n_801C2BD4;
        case 0x801C2BD8u: goto n_801C2BD8;
        case 0x801C2BDCu: goto n_801C2BDC;
        case 0x801C2BE0u: goto n_801C2BE0;
        case 0x801C2BE4u: goto n_801C2BE4;
        case 0x801C2BE8u: goto n_801C2BE8;
        case 0x801C2BECu: goto n_801C2BEC;
        case 0x801C2BF0u: goto n_801C2BF0;
        case 0x801C2BF4u: goto n_801C2BF4;
        case 0x801C2BF8u: goto n_801C2BF8;
        case 0x801C2BFCu: goto n_801C2BFC;
        case 0x801C2C00u: goto n_801C2C00;
        case 0x801C2C04u: goto n_801C2C04;
        case 0x801C2C08u: goto n_801C2C08;
        case 0x801C2C0Cu: goto n_801C2C0C;
        case 0x801C2C10u: goto n_801C2C10;
        case 0x801C2C14u: goto n_801C2C14;
        case 0x801C2C18u: goto n_801C2C18;
        case 0x801C2C1Cu: goto n_801C2C1C;
        case 0x801C2C20u: goto n_801C2C20;
        case 0x801C2C24u: goto n_801C2C24;
        case 0x801C2C28u: goto n_801C2C28;
        case 0x801C2C2Cu: goto n_801C2C2C;
        case 0x801C2C30u: goto n_801C2C30;
        case 0x801C2C34u: goto n_801C2C34;
        case 0x801C2C38u: goto n_801C2C38;
        case 0x801C2C3Cu: goto n_801C2C3C;
        case 0x801C2C40u: goto n_801C2C40;
        case 0x801C2C44u: goto n_801C2C44;
        case 0x801C2C48u: goto n_801C2C48;
        case 0x801C2C4Cu: goto n_801C2C4C;
        case 0x801C2C50u: goto n_801C2C50;
        case 0x801C2C54u: goto n_801C2C54;
        case 0x801C2C58u: goto n_801C2C58;
        case 0x801C2C5Cu: goto n_801C2C5C;
        case 0x801C2C60u: goto n_801C2C60;
        case 0x801C2C64u: goto n_801C2C64;
        case 0x801C2C68u: goto n_801C2C68;
        case 0x801C2C6Cu: goto n_801C2C6C;
        case 0x801C2C70u: goto n_801C2C70;
        case 0x801C2C74u: goto n_801C2C74;
        case 0x801C2C78u: goto n_801C2C78;
        case 0x801C2C7Cu: goto n_801C2C7C;
        case 0x801C2C80u: goto n_801C2C80;
        case 0x801C2C84u: goto n_801C2C84;
        case 0x801C2C88u: goto n_801C2C88;
        case 0x801C2C8Cu: goto n_801C2C8C;
        case 0x801C2C90u: goto n_801C2C90;
        case 0x801C2C94u: goto n_801C2C94;
        case 0x801C2C98u: goto n_801C2C98;
        case 0x801C2C9Cu: goto n_801C2C9C;
        case 0x801C2CA0u: goto n_801C2CA0;
        case 0x801C2CA4u: goto n_801C2CA4;
        case 0x801C2CA8u: goto n_801C2CA8;
        case 0x801C2CACu: goto n_801C2CAC;
        case 0x801C2CB0u: goto n_801C2CB0;
        case 0x801C2CB4u: goto n_801C2CB4;
        case 0x801C2CB8u: goto n_801C2CB8;
        case 0x801C2CBCu: goto n_801C2CBC;
        case 0x801C2CC0u: goto n_801C2CC0;
        case 0x801C2CC4u: goto n_801C2CC4;
        case 0x801C2CC8u: goto n_801C2CC8;
        case 0x801C2CCCu: goto n_801C2CCC;
        case 0x801C2CD0u: goto n_801C2CD0;
        case 0x801C2CD4u: goto n_801C2CD4;
        case 0x801C2CD8u: goto n_801C2CD8;
        case 0x801C2CDCu: goto n_801C2CDC;
        case 0x801C2CE0u: goto n_801C2CE0;
        case 0x801C2CE4u: goto n_801C2CE4;
        case 0x801C2CE8u: goto n_801C2CE8;
        case 0x801C2CECu: goto n_801C2CEC;
        case 0x801C2CF0u: goto n_801C2CF0;
        case 0x801C2CF4u: goto n_801C2CF4;
        case 0x801C2CF8u: goto n_801C2CF8;
        case 0x801C2CFCu: goto n_801C2CFC;
        case 0x801C2D00u: goto n_801C2D00;
        case 0x801C2D04u: goto n_801C2D04;
        case 0x801C2D08u: goto n_801C2D08;
        case 0x801C2D0Cu: goto n_801C2D0C;
        case 0x801C2D10u: goto n_801C2D10;
        case 0x801C2D14u: goto n_801C2D14;
        case 0x801C2D18u: goto n_801C2D18;
        case 0x801C2D1Cu: goto n_801C2D1C;
        case 0x801C2D20u: goto n_801C2D20;
        case 0x801C2D24u: goto n_801C2D24;
        case 0x801C2D28u: goto n_801C2D28;
        case 0x801C2D2Cu: goto n_801C2D2C;
        case 0x801C2D30u: goto n_801C2D30;
        case 0x801C2D34u: goto n_801C2D34;
        case 0x801C2D38u: goto n_801C2D38;
        case 0x801C2D3Cu: goto n_801C2D3C;
        case 0x801C2D40u: goto n_801C2D40;
        case 0x801C2D44u: goto n_801C2D44;
        case 0x801C2D48u: goto n_801C2D48;
        case 0x801C2D4Cu: goto n_801C2D4C;
        case 0x801C2D50u: goto n_801C2D50;
        case 0x801C2D54u: goto n_801C2D54;
        case 0x801C2D58u: goto n_801C2D58;
        case 0x801C2D5Cu: goto n_801C2D5C;
        case 0x801C2D60u: goto n_801C2D60;
        case 0x801C2D64u: goto n_801C2D64;
        case 0x801C2D68u: goto n_801C2D68;
        case 0x801C2D6Cu: goto n_801C2D6C;
        case 0x801C2D70u: goto n_801C2D70;
        case 0x801C2D74u: goto n_801C2D74;
        case 0x801C2D78u: goto n_801C2D78;
        case 0x801C2D7Cu: goto n_801C2D7C;
        case 0x801C2D80u: goto n_801C2D80;
        case 0x801C2D84u: goto n_801C2D84;
        case 0x801C2D88u: goto n_801C2D88;
        case 0x801C2D8Cu: goto n_801C2D8C;
        case 0x801C2D90u: goto n_801C2D90;
        case 0x801C2D94u: goto n_801C2D94;
        case 0x801C2D98u: goto n_801C2D98;
        case 0x801C2D9Cu: goto n_801C2D9C;
        case 0x801C2DA0u: goto n_801C2DA0;
        case 0x801C2DA4u: goto n_801C2DA4;
        case 0x801C2DA8u: goto n_801C2DA8;
        case 0x801C2DACu: goto n_801C2DAC;
        case 0x801C2DB0u: goto n_801C2DB0;
        case 0x801C2DB4u: goto n_801C2DB4;
        case 0x801C2DB8u: goto n_801C2DB8;
        case 0x801C2DBCu: goto n_801C2DBC;
        case 0x801C2DC0u: goto n_801C2DC0;
        case 0x801C2DC4u: goto n_801C2DC4;
        case 0x801C2DC8u: goto n_801C2DC8;
        case 0x801C2DCCu: goto n_801C2DCC;
        case 0x801C2DD0u: goto n_801C2DD0;
        case 0x801C2DD4u: goto n_801C2DD4;
        case 0x801C2DD8u: goto n_801C2DD8;
        case 0x801C2DDCu: goto n_801C2DDC;
        case 0x801C2DE0u: goto n_801C2DE0;
        case 0x801C2DE4u: goto n_801C2DE4;
        case 0x801C2DE8u: goto n_801C2DE8;
        case 0x801C2DECu: goto n_801C2DEC;
        case 0x801C2DF0u: goto n_801C2DF0;
        case 0x801C2DF4u: goto n_801C2DF4;
        case 0x801C2DF8u: goto n_801C2DF8;
        case 0x801C2DFCu: goto n_801C2DFC;
        case 0x801C2E00u: goto n_801C2E00;
        case 0x801C2E04u: goto n_801C2E04;
        case 0x801C2E08u: goto n_801C2E08;
        case 0x801C2E0Cu: goto n_801C2E0C;
        case 0x801C2E10u: goto n_801C2E10;
        case 0x801C2E14u: goto n_801C2E14;
        case 0x801C2E18u: goto n_801C2E18;
        case 0x801C2E1Cu: goto n_801C2E1C;
        case 0x801C2E20u: goto n_801C2E20;
        case 0x801C2E24u: goto n_801C2E24;
        case 0x801C2E28u: goto n_801C2E28;
        case 0x801C2E2Cu: goto n_801C2E2C;
        case 0x801C2E30u: goto n_801C2E30;
        case 0x801C2E34u: goto n_801C2E34;
        case 0x801C2E38u: goto n_801C2E38;
        case 0x801C2E3Cu: goto n_801C2E3C;
        case 0x801C2E40u: goto n_801C2E40;
        case 0x801C2E44u: goto n_801C2E44;
        case 0x801C2E48u: goto n_801C2E48;
        case 0x801C2E4Cu: goto n_801C2E4C;
        case 0x801C2E50u: goto n_801C2E50;
        case 0x801C2E54u: goto n_801C2E54;
        case 0x801C2E58u: goto n_801C2E58;
        case 0x801C2E5Cu: goto n_801C2E5C;
        case 0x801C2E60u: goto n_801C2E60;
        case 0x801C2E64u: goto n_801C2E64;
        case 0x801C2E68u: goto n_801C2E68;
        case 0x801C2E6Cu: goto n_801C2E6C;
        case 0x801C2E70u: goto n_801C2E70;
        case 0x801C2E74u: goto n_801C2E74;
        case 0x801C2E78u: goto n_801C2E78;
        case 0x801C2E7Cu: goto n_801C2E7C;
        case 0x801C2E80u: goto n_801C2E80;
        case 0x801C2E84u: goto n_801C2E84;
        case 0x801C2E88u: goto n_801C2E88;
        case 0x801C2E8Cu: goto n_801C2E8C;
        case 0x801C2E90u: goto n_801C2E90;
        case 0x801C2E94u: goto n_801C2E94;
        case 0x801C2E98u: goto n_801C2E98;
        case 0x801C2E9Cu: goto n_801C2E9C;
        case 0x801C2EA0u: goto n_801C2EA0;
        case 0x801C2EA4u: goto n_801C2EA4;
        case 0x801C2EA8u: goto n_801C2EA8;
        case 0x801C2EACu: goto n_801C2EAC;
        case 0x801C2EB0u: goto n_801C2EB0;
        case 0x801C2EB4u: goto n_801C2EB4;
        case 0x801C2EB8u: goto n_801C2EB8;
        case 0x801C2EBCu: goto n_801C2EBC;
        case 0x801C2EC0u: goto n_801C2EC0;
        case 0x801C2EC4u: goto n_801C2EC4;
        case 0x801C2EC8u: goto n_801C2EC8;
        case 0x801C2ECCu: goto n_801C2ECC;
        case 0x801C2ED0u: goto n_801C2ED0;
        case 0x801C2ED4u: goto n_801C2ED4;
        case 0x801C2ED8u: goto n_801C2ED8;
        case 0x801C2EDCu: goto n_801C2EDC;
        case 0x801C2EE0u: goto n_801C2EE0;
        case 0x801C2EE4u: goto n_801C2EE4;
        case 0x801C2EE8u: goto n_801C2EE8;
        case 0x801C2EECu: goto n_801C2EEC;
        case 0x801C2EF0u: goto n_801C2EF0;
        case 0x801C2EF4u: goto n_801C2EF4;
        case 0x801C2EF8u: goto n_801C2EF8;
        case 0x801C2EFCu: goto n_801C2EFC;
        case 0x801C2F00u: goto n_801C2F00;
        case 0x801C2F04u: goto n_801C2F04;
        case 0x801C2F08u: goto n_801C2F08;
        case 0x801C2F0Cu: goto n_801C2F0C;
        case 0x801C2F10u: goto n_801C2F10;
        case 0x801C2F14u: goto n_801C2F14;
        case 0x801C2F18u: goto n_801C2F18;
        case 0x801C2F1Cu: goto n_801C2F1C;
        case 0x801C2F20u: goto n_801C2F20;
        case 0x801C2F24u: goto n_801C2F24;
        case 0x801C2F28u: goto n_801C2F28;
        case 0x801C2F2Cu: goto n_801C2F2C;
        case 0x801C2F30u: goto n_801C2F30;
        case 0x801C2F34u: goto n_801C2F34;
        case 0x801C2F38u: goto n_801C2F38;
        case 0x801C2F3Cu: goto n_801C2F3C;
        case 0x801C2F40u: goto n_801C2F40;
        case 0x801C2F44u: goto n_801C2F44;
        case 0x801C2F48u: goto n_801C2F48;
        case 0x801C2F4Cu: goto n_801C2F4C;
        case 0x801C2F50u: goto n_801C2F50;
        case 0x801C2F54u: goto n_801C2F54;
        case 0x801C2F58u: goto n_801C2F58;
        case 0x801C2F5Cu: goto n_801C2F5C;
        case 0x801C2F60u: goto n_801C2F60;
        case 0x801C2F64u: goto n_801C2F64;
        case 0x801C2F68u: goto n_801C2F68;
        case 0x801C2F6Cu: goto n_801C2F6C;
        case 0x801C2F70u: goto n_801C2F70;
        case 0x801C2F74u: goto n_801C2F74;
        case 0x801C2F78u: goto n_801C2F78;
        case 0x801C2F7Cu: goto n_801C2F7C;
        case 0x801C2F80u: goto n_801C2F80;
        case 0x801C2F84u: goto n_801C2F84;
        case 0x801C2F88u: goto n_801C2F88;
        case 0x801C2F8Cu: goto n_801C2F8C;
        case 0x801C2F90u: goto n_801C2F90;
        case 0x801C2F94u: goto n_801C2F94;
        case 0x801C2F98u: goto n_801C2F98;
        case 0x801C2F9Cu: goto n_801C2F9C;
        case 0x801C2FA0u: goto n_801C2FA0;
        case 0x801C2FA4u: goto n_801C2FA4;
        case 0x801C2FA8u: goto n_801C2FA8;
        case 0x801C2FACu: goto n_801C2FAC;
        case 0x801C2FB0u: goto n_801C2FB0;
        case 0x801C2FB4u: goto n_801C2FB4;
        case 0x801C2FB8u: goto n_801C2FB8;
        case 0x801C2FBCu: goto n_801C2FBC;
        case 0x801C2FC0u: goto n_801C2FC0;
        case 0x801C2FC4u: goto n_801C2FC4;
        case 0x801C2FC8u: goto n_801C2FC8;
        case 0x801C2FCCu: goto n_801C2FCC;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_801C24D4: {
        /* @nimbus pc=801C24D4 word=9421FE50 op=stwu */
        cpu->pc = 0x801C24D4u;
        n_downcount -= 34;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFE50u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_801C24D8: {
        /* @nimbus pc=801C24D8 word=D9C10120 op=stfd */
        cpu->pc = 0x801C24D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x120u);
        const f64 v3 = n_fpr_14;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C24DC: {
        /* @nimbus pc=801C24DC word=D9E10128 op=stfd */
        cpu->pc = 0x801C24DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x128u);
        const f64 v3 = n_fpr_15;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C24E0: {
        /* @nimbus pc=801C24E0 word=DA010130 op=stfd */
        cpu->pc = 0x801C24E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x130u);
        const f64 v3 = n_fpr_16;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C24E4: {
        /* @nimbus pc=801C24E4 word=DA210138 op=stfd */
        cpu->pc = 0x801C24E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x138u);
        const f64 v3 = n_fpr_17;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C24E8: {
        /* @nimbus pc=801C24E8 word=DA410140 op=stfd */
        cpu->pc = 0x801C24E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x140u);
        const f64 v3 = n_fpr_18;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C24EC: {
        /* @nimbus pc=801C24EC word=DA610148 op=stfd */
        cpu->pc = 0x801C24ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x148u);
        const f64 v3 = n_fpr_19;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C24F0: {
        /* @nimbus pc=801C24F0 word=DA810150 op=stfd */
        cpu->pc = 0x801C24F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x150u);
        const f64 v3 = n_fpr_20;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C24F4: {
        /* @nimbus pc=801C24F4 word=DAA10158 op=stfd */
        cpu->pc = 0x801C24F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x158u);
        const f64 v3 = n_fpr_21;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C24F8: {
        /* @nimbus pc=801C24F8 word=DAC10160 op=stfd */
        cpu->pc = 0x801C24F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x160u);
        const f64 v3 = n_fpr_22;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C24FC: {
        /* @nimbus pc=801C24FC word=DAE10168 op=stfd */
        cpu->pc = 0x801C24FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x168u);
        const f64 v3 = n_fpr_23;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C2500: {
        /* @nimbus pc=801C2500 word=DB010170 op=stfd */
        cpu->pc = 0x801C2500u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x170u);
        const f64 v3 = n_fpr_24;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C2504: {
        /* @nimbus pc=801C2504 word=DB210178 op=stfd */
        cpu->pc = 0x801C2504u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x178u);
        const f64 v3 = n_fpr_25;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C2508: {
        /* @nimbus pc=801C2508 word=DB410180 op=stfd */
        cpu->pc = 0x801C2508u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x180u);
        const f64 v3 = n_fpr_26;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C250C: {
        /* @nimbus pc=801C250C word=DB610188 op=stfd */
        cpu->pc = 0x801C250Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x188u);
        const f64 v3 = n_fpr_27;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C2510: {
        /* @nimbus pc=801C2510 word=DB810190 op=stfd */
        cpu->pc = 0x801C2510u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x190u);
        const f64 v3 = n_fpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C2514: {
        /* @nimbus pc=801C2514 word=DBA10198 op=stfd */
        cpu->pc = 0x801C2514u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x198u);
        const f64 v3 = n_fpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C2518: {
        /* @nimbus pc=801C2518 word=DBC101A0 op=stfd */
        cpu->pc = 0x801C2518u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x1A0u);
        const f64 v3 = n_fpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C251C: {
        /* @nimbus pc=801C251C word=DBE101A8 op=stfd */
        cpu->pc = 0x801C251Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x1A8u);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801C2520: {
        /* @nimbus pc=801C2520 word=BF410108 op=stmw */
        cpu->pc = 0x801C2520u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x108u);
        const u32 v2 = n_gpr_26;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_27;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
        const u32 v5 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, (u64)(v5))) return;
        const u32 v6 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x10u), 4u, (u64)(v6))) return;
        const u32 v7 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x14u), 4u, (u64)(v7))) return;
    }
    n_801C2524: {
        /* @nimbus pc=801C2524 word=7C7C1B78 op=or */
        cpu->pc = 0x801C2524u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_28 = v2;
    }
    n_801C2528: {
        /* @nimbus pc=801C2528 word=801C002C op=lwz */
        cpu->pc = 0x801C2528u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x2Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801C252C: {
        /* @nimbus pc=801C252C word=70090002 op=andi. */
        cpu->pc = 0x801C252Cu;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 & 0x2u);
        n_gpr_9 = v1;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_801C2530: {
        /* @nimbus pc=801C2530 word=4182000C op=bc */
        cpu->pc = 0x801C2530u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801C253C;
        } else {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
        }
    }
    n_801C2534: {
        /* @nimbus pc=801C2534 word=807C0034 op=lwz */
        cpu->pc = 0x801C2534u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_28;
        cpu->gpr[28] = n_gpr_28;
        const u32 v1 = (v0 + 0x34u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801C2538: {
        /* @nimbus pc=801C2538 word=48000A44 op=b */
        cpu->pc = 0x801C2538u;
        goto n_801C2F7C;
    }
    n_801C253C: {
        /* @nimbus pc=801C253C word=60000002 op=ori */
        cpu->pc = 0x801C253Cu;
        n_downcount -= 197;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (v0 | 0x2u);
        n_gpr_0 = v1;
    }
    n_801C2540: {
        /* @nimbus pc=801C2540 word=913C0034 op=stw */
        cpu->pc = 0x801C2540u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x34u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C2544: {
        /* @nimbus pc=801C2544 word=901C002C op=stw */
        cpu->pc = 0x801C2544u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x2Cu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C2548: {
        /* @nimbus pc=801C2548 word=39410038 op=addi */
        cpu->pc = 0x801C2548u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        n_gpr_10 = v1;
    }
    n_801C254C: {
        /* @nimbus pc=801C254C word=835C0024 op=lwz */
        cpu->pc = 0x801C254Cu;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x24u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_26 = v2;
    }
    n_801C2550: {
        /* @nimbus pc=801C2550 word=39010008 op=addi */
        cpu->pc = 0x801C2550u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_8 = v1;
    }
    n_801C2554: {
        /* @nimbus pc=801C2554 word=837C0028 op=lwz */
        cpu->pc = 0x801C2554u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x28u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_27 = v2;
    }
    n_801C2558: {
        /* @nimbus pc=801C2558 word=38C10018 op=addi */
        cpu->pc = 0x801C2558u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_6 = v1;
    }
    n_801C255C: {
        /* @nimbus pc=801C255C word=813A0020 op=lwz */
        cpu->pc = 0x801C255Cu;
        const u32 v0 = n_gpr_26;
        const u32 v1 = (v0 + 0x20u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C2560: {
        /* @nimbus pc=801C2560 word=38A10028 op=addi */
        cpu->pc = 0x801C2560u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_5 = v1;
    }
    n_801C2564: {
        /* @nimbus pc=801C2564 word=38E10068 op=addi */
        cpu->pc = 0x801C2564u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x68u);
        n_gpr_7 = v1;
    }
    n_801C2568: {
        /* @nimbus pc=801C2568 word=38810048 op=addi */
        cpu->pc = 0x801C2568u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        n_gpr_4 = v1;
    }
    n_801C256C: {
        /* @nimbus pc=801C256C word=C1A90000 op=lfs */
        cpu->pc = 0x801C256Cu;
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
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2570: {
        /* @nimbus pc=801C2570 word=38610058 op=addi */
        cpu->pc = 0x801C2570u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x58u);
        n_gpr_3 = v1;
    }
    n_801C2574: {
        /* @nimbus pc=801C2574 word=C1890008 op=lfs */
        cpu->pc = 0x801C2574u;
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
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C2578: {
        /* @nimbus pc=801C2578 word=398100D8 op=addi */
        cpu->pc = 0x801C2578u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xD8u);
        n_gpr_12 = v1;
    }
    n_801C257C: {
        /* @nimbus pc=801C257C word=C0090004 op=lfs */
        cpu->pc = 0x801C257Cu;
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
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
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
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2580: {
        /* @nimbus pc=801C2580 word=3BBB0010 op=addi */
        cpu->pc = 0x801C2580u;
        const u32 v0 = n_gpr_27;
        const u32 v1 = (v0 + 0x10u);
        n_gpr_29 = v1;
    }
    n_801C2584: {
        /* @nimbus pc=801C2584 word=D1A10038 op=stfs */
        cpu->pc = 0x801C2584u;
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
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2588: {
        /* @nimbus pc=801C2588 word=3FC08034 op=addis */
        cpu->pc = 0x801C2588u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_30 = v0;
    }
    n_801C258C: {
        /* @nimbus pc=801C258C word=D001003C op=stfs */
        cpu->pc = 0x801C258Cu;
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
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2590: {
        /* @nimbus pc=801C2590 word=3BFA0010 op=addi */
        cpu->pc = 0x801C2590u;
        const u32 v0 = n_gpr_26;
        const u32 v1 = (v0 + 0x10u);
        n_gpr_31 = v1;
    }
    n_801C2594: {
        /* @nimbus pc=801C2594 word=D1810040 op=stfs */
        cpu->pc = 0x801C2594u;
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
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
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
    n_801C2598: {
        /* @nimbus pc=801C2598 word=80010038 op=lwz */
        cpu->pc = 0x801C2598u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801C259C: {
        /* @nimbus pc=801C259C word=812A0004 op=lwz */
        cpu->pc = 0x801C259Cu;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C25A0: {
        /* @nimbus pc=801C25A0 word=816A0008 op=lwz */
        cpu->pc = 0x801C25A0u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801C25A4: {
        /* @nimbus pc=801C25A4 word=90010008 op=stw */
        cpu->pc = 0x801C25A4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C25A8: {
        /* @nimbus pc=801C25A8 word=91280004 op=stw */
        cpu->pc = 0x801C25A8u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C25AC: {
        /* @nimbus pc=801C25AC word=91680008 op=stw */
        cpu->pc = 0x801C25ACu;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C25B0: {
        /* @nimbus pc=801C25B0 word=813A0020 op=lwz */
        cpu->pc = 0x801C25B0u;
        const u32 v0 = n_gpr_26;
        const u32 v1 = (v0 + 0x20u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C25B4: {
        /* @nimbus pc=801C25B4 word=C1A9000C op=lfs */
        cpu->pc = 0x801C25B4u;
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
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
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
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C25B8: {
        /* @nimbus pc=801C25B8 word=C1890014 op=lfs */
        cpu->pc = 0x801C25B8u;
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
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C25BC: {
        /* @nimbus pc=801C25BC word=C0090010 op=lfs */
        cpu->pc = 0x801C25BCu;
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
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C25C0: {
        /* @nimbus pc=801C25C0 word=D1A10038 op=stfs */
        cpu->pc = 0x801C25C0u;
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
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C25C4: {
        /* @nimbus pc=801C25C4 word=D001003C op=stfs */
        cpu->pc = 0x801C25C4u;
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
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C25C8: {
        /* @nimbus pc=801C25C8 word=D1810040 op=stfs */
        cpu->pc = 0x801C25C8u;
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
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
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
    n_801C25CC: {
        /* @nimbus pc=801C25CC word=81210038 op=lwz */
        cpu->pc = 0x801C25CCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C25D0: {
        /* @nimbus pc=801C25D0 word=816A0004 op=lwz */
        cpu->pc = 0x801C25D0u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801C25D4: {
        /* @nimbus pc=801C25D4 word=800A0008 op=lwz */
        cpu->pc = 0x801C25D4u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801C25D8: {
        /* @nimbus pc=801C25D8 word=91210018 op=stw */
        cpu->pc = 0x801C25D8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C25DC: {
        /* @nimbus pc=801C25DC word=90060008 op=stw */
        cpu->pc = 0x801C25DCu;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C25E0: {
        /* @nimbus pc=801C25E0 word=91660004 op=stw */
        cpu->pc = 0x801C25E0u;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C25E4: {
        /* @nimbus pc=801C25E4 word=813A0020 op=lwz */
        cpu->pc = 0x801C25E4u;
        const u32 v0 = n_gpr_26;
        const u32 v1 = (v0 + 0x20u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C25E8: {
        /* @nimbus pc=801C25E8 word=C1A90018 op=lfs */
        cpu->pc = 0x801C25E8u;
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
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C25EC: {
        /* @nimbus pc=801C25EC word=C1890020 op=lfs */
        cpu->pc = 0x801C25ECu;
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
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C25F0: {
        /* @nimbus pc=801C25F0 word=C009001C op=lfs */
        cpu->pc = 0x801C25F0u;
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
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C25F4: {
        /* @nimbus pc=801C25F4 word=D1A10038 op=stfs */
        cpu->pc = 0x801C25F4u;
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
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C25F8: {
        /* @nimbus pc=801C25F8 word=D001003C op=stfs */
        cpu->pc = 0x801C25F8u;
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
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C25FC: {
        /* @nimbus pc=801C25FC word=D1810040 op=stfs */
        cpu->pc = 0x801C25FCu;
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
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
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
    n_801C2600: {
        /* @nimbus pc=801C2600 word=81210038 op=lwz */
        cpu->pc = 0x801C2600u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C2604: {
        /* @nimbus pc=801C2604 word=816A0004 op=lwz */
        cpu->pc = 0x801C2604u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801C2608: {
        /* @nimbus pc=801C2608 word=800A0008 op=lwz */
        cpu->pc = 0x801C2608u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801C260C: {
        /* @nimbus pc=801C260C word=91210028 op=stw */
        cpu->pc = 0x801C260Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C2610: {
        /* @nimbus pc=801C2610 word=90050008 op=stw */
        cpu->pc = 0x801C2610u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C2614: {
        /* @nimbus pc=801C2614 word=91650004 op=stw */
        cpu->pc = 0x801C2614u;
        const u32 v0 = n_gpr_5;
        cpu->gpr[5] = n_gpr_5;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C2618: {
        /* @nimbus pc=801C2618 word=813B0020 op=lwz */
        cpu->pc = 0x801C2618u;
        const u32 v0 = n_gpr_27;
        const u32 v1 = (v0 + 0x20u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C261C: {
        /* @nimbus pc=801C261C word=C1A90000 op=lfs */
        cpu->pc = 0x801C261Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2620: {
        /* @nimbus pc=801C2620 word=C1890008 op=lfs */
        cpu->pc = 0x801C2620u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C2624: {
        /* @nimbus pc=801C2624 word=C0090004 op=lfs */
        cpu->pc = 0x801C2624u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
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
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2628: {
        /* @nimbus pc=801C2628 word=D1A10068 op=stfs */
        cpu->pc = 0x801C2628u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x68u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C262C: {
        /* @nimbus pc=801C262C word=D001006C op=stfs */
        cpu->pc = 0x801C262Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x6Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2630: {
        /* @nimbus pc=801C2630 word=D1810070 op=stfs */
        cpu->pc = 0x801C2630u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x70u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2634: {
        /* @nimbus pc=801C2634 word=81210068 op=lwz */
        cpu->pc = 0x801C2634u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x68u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C2638: {
        /* @nimbus pc=801C2638 word=81670004 op=lwz */
        cpu->pc = 0x801C2638u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801C263C: {
        /* @nimbus pc=801C263C word=80070008 op=lwz */
        cpu->pc = 0x801C263Cu;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801C2640: {
        /* @nimbus pc=801C2640 word=91210038 op=stw */
        cpu->pc = 0x801C2640u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C2644: {
        /* @nimbus pc=801C2644 word=900A0008 op=stw */
        cpu->pc = 0x801C2644u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C2648: {
        /* @nimbus pc=801C2648 word=916A0004 op=stw */
        cpu->pc = 0x801C2648u;
        const u32 v0 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C264C: {
        /* @nimbus pc=801C264C word=813B0020 op=lwz */
        cpu->pc = 0x801C264Cu;
        const u32 v0 = n_gpr_27;
        const u32 v1 = (v0 + 0x20u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C2650: {
        /* @nimbus pc=801C2650 word=C1A9000C op=lfs */
        cpu->pc = 0x801C2650u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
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
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2654: {
        /* @nimbus pc=801C2654 word=C1890014 op=lfs */
        cpu->pc = 0x801C2654u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C2658: {
        /* @nimbus pc=801C2658 word=C0090010 op=lfs */
        cpu->pc = 0x801C2658u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C265C: {
        /* @nimbus pc=801C265C word=D1A10068 op=stfs */
        cpu->pc = 0x801C265Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x68u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2660: {
        /* @nimbus pc=801C2660 word=D001006C op=stfs */
        cpu->pc = 0x801C2660u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x6Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2664: {
        /* @nimbus pc=801C2664 word=D1810070 op=stfs */
        cpu->pc = 0x801C2664u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x70u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2668: {
        /* @nimbus pc=801C2668 word=80010068 op=lwz */
        cpu->pc = 0x801C2668u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x68u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801C266C: {
        /* @nimbus pc=801C266C word=81270004 op=lwz */
        cpu->pc = 0x801C266Cu;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C2670: {
        /* @nimbus pc=801C2670 word=81670008 op=lwz */
        cpu->pc = 0x801C2670u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801C2674: {
        /* @nimbus pc=801C2674 word=90010048 op=stw */
        cpu->pc = 0x801C2674u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C2678: {
        /* @nimbus pc=801C2678 word=91240004 op=stw */
        cpu->pc = 0x801C2678u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C267C: {
        /* @nimbus pc=801C267C word=91640008 op=stw */
        cpu->pc = 0x801C267Cu;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C2680: {
        /* @nimbus pc=801C2680 word=813B0020 op=lwz */
        cpu->pc = 0x801C2680u;
        const u32 v0 = n_gpr_27;
        const u32 v1 = (v0 + 0x20u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C2684: {
        /* @nimbus pc=801C2684 word=C1A90018 op=lfs */
        cpu->pc = 0x801C2684u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2688: {
        /* @nimbus pc=801C2688 word=C1890020 op=lfs */
        cpu->pc = 0x801C2688u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C268C: {
        /* @nimbus pc=801C268C word=C009001C op=lfs */
        cpu->pc = 0x801C268Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2690: {
        /* @nimbus pc=801C2690 word=D1A10068 op=stfs */
        cpu->pc = 0x801C2690u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x68u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2694: {
        /* @nimbus pc=801C2694 word=D001006C op=stfs */
        cpu->pc = 0x801C2694u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x6Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2698: {
        /* @nimbus pc=801C2698 word=D1810070 op=stfs */
        cpu->pc = 0x801C2698u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x70u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C269C: {
        /* @nimbus pc=801C269C word=80010068 op=lwz */
        cpu->pc = 0x801C269Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x68u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801C26A0: {
        /* @nimbus pc=801C26A0 word=81270008 op=lwz */
        cpu->pc = 0x801C26A0u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C26A4: {
        /* @nimbus pc=801C26A4 word=81670004 op=lwz */
        cpu->pc = 0x801C26A4u;
        const u32 v0 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801C26A8: {
        /* @nimbus pc=801C26A8 word=90010058 op=stw */
        cpu->pc = 0x801C26A8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x58u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C26AC: {
        /* @nimbus pc=801C26AC word=91230008 op=stw */
        cpu->pc = 0x801C26ACu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C26B0: {
        /* @nimbus pc=801C26B0 word=91630004 op=stw */
        cpu->pc = 0x801C26B0u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C26B4: {
        /* @nimbus pc=801C26B4 word=813A0024 op=lwz */
        cpu->pc = 0x801C26B4u;
        const u32 v0 = n_gpr_26;
        const u32 v1 = (v0 + 0x24u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801C26B8: {
        /* @nimbus pc=801C26B8 word=817B0024 op=lwz */
        cpu->pc = 0x801C26B8u;
        const u32 v0 = n_gpr_27;
        const u32 v1 = (v0 + 0x24u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801C26BC: {
        /* @nimbus pc=801C26BC word=C1890008 op=lfs */
        cpu->pc = 0x801C26BCu;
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
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C26C0: {
        /* @nimbus pc=801C26C0 word=C00B0008 op=lfs */
        cpu->pc = 0x801C26C0u;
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
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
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
    n_801C26C4: {
        /* @nimbus pc=801C26C4 word=C1690000 op=lfs */
        cpu->pc = 0x801C26C4u;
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
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C26C8: {
        /* @nimbus pc=801C26C8 word=EC2C0028 op=fsubs */
        cpu->pc = 0x801C26C8u;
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
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[8] = n_gpr_8;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[11] = n_gpr_11;
        cpu->gpr[12] = n_gpr_12;
        cpu->gpr[26] = n_gpr_26;
        cpu->gpr[27] = n_gpr_27;
        cpu->gpr[28] = n_gpr_28;
        cpu->gpr[29] = n_gpr_29;
        cpu->gpr[30] = n_gpr_30;
        cpu->gpr[31] = n_gpr_31;
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x1u, 0xCu, 0x0u);
    }
    n_801C26CC: {
        /* @nimbus pc=801C26CC word=C1AB0000 op=lfs */
        cpu->pc = 0x801C26CCu;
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
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C26D0: {
        /* @nimbus pc=801C26D0 word=C1890004 op=lfs */
        cpu->pc = 0x801C26D0u;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C26D4: {
        /* @nimbus pc=801C26D4 word=C00B0004 op=lfs */
        cpu->pc = 0x801C26D4u;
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
    n_801C26D8: {
        /* @nimbus pc=801C26D8 word=EC4B6828 op=fsubs */
        cpu->pc = 0x801C26D8u;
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
        nimbus_ppc_fsubs(cpu, 0x2u, 0xBu, 0xDu);
        n_fpr_2 = cpu->fpr[2];
    }
    n_801C26DC: {
        /* @nimbus pc=801C26DC word=D0410068 op=stfs */
        cpu->pc = 0x801C26DCu;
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
        const f64 v3 = n_fpr_2;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C26E0: {
        /* @nimbus pc=801C26E0 word=EC8C0028 op=fsubs */
        cpu->pc = 0x801C26E0u;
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
        nimbus_ppc_fsubs(cpu, 0x4u, 0xCu, 0x0u);
        n_fpr_1 = cpu->fpr[1];
        n_fpr_4 = cpu->fpr[4];
    }
    n_801C26E4: {
        /* @nimbus pc=801C26E4 word=D0210070 op=stfs */
        cpu->pc = 0x801C26E4u;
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
        const f64 v3 = n_fpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C26E8: {
        /* @nimbus pc=801C26E8 word=D081006C op=stfs */
        cpu->pc = 0x801C26E8u;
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
        const f64 v3 = n_fpr_4;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C26EC: {
        /* @nimbus pc=801C26EC word=C1610008 op=lfs */
        cpu->pc = 0x801C26ECu;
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C26F0: {
        /* @nimbus pc=801C26F0 word=C0080004 op=lfs */
        cpu->pc = 0x801C26F0u;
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
    n_801C26F4: {
        /* @nimbus pc=801C26F4 word=C1A80008 op=lfs */
        cpu->pc = 0x801C26F4u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C26F8: {
        /* @nimbus pc=801C26F8 word=ED4B00B2 op=fmuls */
        cpu->pc = 0x801C26F8u;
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
        nimbus_ppc_fmuls(cpu, 0xAu, 0xBu, 0x2u);
    }
    n_801C26FC: {
        /* @nimbus pc=801C26FC word=C2210038 op=lfs */
        cpu->pc = 0x801C26FCu;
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
        n_fpr_17 = v4;
        cpu->fpr[17] = n_fpr_17;
        n_ps1_17 = v4;
        cpu->ps1[17] = n_ps1_17;
    }
    n_801C2700: {
        /* @nimbus pc=801C2700 word=C201003C op=lfs */
        cpu->pc = 0x801C2700u;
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
        n_fpr_16 = v4;
        cpu->fpr[16] = n_fpr_16;
        n_ps1_16 = v4;
        cpu->ps1[16] = n_ps1_16;
    }
    n_801C2704: {
        /* @nimbus pc=801C2704 word=C1E10040 op=lfs */
        cpu->pc = 0x801C2704u;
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
        n_fpr_15 = v4;
        cpu->fpr[15] = n_fpr_15;
        n_ps1_15 = v4;
        cpu->ps1[15] = n_ps1_15;
    }
    n_801C2708: {
        /* @nimbus pc=801C2708 word=ED8B0472 op=fmuls */
        cpu->pc = 0x801C2708u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xBu, 0x11u);
    }
    n_801C270C: {
        /* @nimbus pc=801C270C word=EC000432 op=fmuls */
        cpu->pc = 0x801C270Cu;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x10u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2710: {
        /* @nimbus pc=801C2710 word=D18100D8 op=stfs */
        cpu->pc = 0x801C2710u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2714: {
        /* @nimbus pc=801C2714 word=EDAD03F2 op=fmuls */
        cpu->pc = 0x801C2714u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xFu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2718: {
        /* @nimbus pc=801C2718 word=D00100DC op=stfs */
        cpu->pc = 0x801C2718u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C271C: {
        /* @nimbus pc=801C271C word=D1A100E0 op=stfs */
        cpu->pc = 0x801C271Cu;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2720: {
        /* @nimbus pc=801C2720 word=C00C0004 op=lfs */
        cpu->pc = 0x801C2720u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2724: {
        /* @nimbus pc=801C2724 word=C1AC0008 op=lfs */
        cpu->pc = 0x801C2724u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2728: {
        /* @nimbus pc=801C2728 word=ED8C002A op=fadds */
        cpu->pc = 0x801C2728u;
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
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0x0u);
    }
    n_801C272C: {
        /* @nimbus pc=801C272C word=ED8C682A op=fadds */
        cpu->pc = 0x801C272Cu;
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
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0xDu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2730: {
        /* @nimbus pc=801C2730 word=D18100E8 op=stfs */
        cpu->pc = 0x801C2730u;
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
        const u32 v2 = (v1 + 0xE8u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2734: {
        /* @nimbus pc=801C2734 word=FE406210 op=fabs */
        cpu->pc = 0x801C2734u;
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
        n_fpr_18 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[18] = n_fpr_18;
    }
    n_801C2738: {
        /* @nimbus pc=801C2738 word=D1810078 op=stfs */
        cpu->pc = 0x801C2738u;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C273C: {
        /* @nimbus pc=801C273C word=C0010058 op=lfs */
        cpu->pc = 0x801C273Cu;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2740: {
        /* @nimbus pc=801C2740 word=C121005C op=lfs */
        cpu->pc = 0x801C2740u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801C2744: {
        /* @nimbus pc=801C2744 word=C1A10060 op=lfs */
        cpu->pc = 0x801C2744u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x60u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2748: {
        /* @nimbus pc=801C2748 word=C2A10048 op=lfs */
        cpu->pc = 0x801C2748u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x48u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_21 = v4;
        cpu->fpr[21] = n_fpr_21;
        n_ps1_21 = v4;
        cpu->ps1[21] = n_ps1_21;
    }
    n_801C274C: {
        /* @nimbus pc=801C274C word=D12100F0 op=stfs */
        cpu->pc = 0x801C274Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xF0u);
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2750: {
        /* @nimbus pc=801C2750 word=D1A100F4 op=stfs */
        cpu->pc = 0x801C2750u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xF4u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2754: {
        /* @nimbus pc=801C2754 word=ED8B0572 op=fmuls */
        cpu->pc = 0x801C2754u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xBu, 0x15u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801C2758: {
        /* @nimbus pc=801C2758 word=D00100EC op=stfs */
        cpu->pc = 0x801C2758u;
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
        const u32 v2 = (v1 + 0xECu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C275C: {
        /* @nimbus pc=801C275C word=ED6B0032 op=fmuls */
        cpu->pc = 0x801C275Cu;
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
        nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0x0u);
    }
    n_801C2760: {
        /* @nimbus pc=801C2760 word=C0080004 op=lfs */
        cpu->pc = 0x801C2760u;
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
    n_801C2764: {
        /* @nimbus pc=801C2764 word=C1A80008 op=lfs */
        cpu->pc = 0x801C2764u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2768: {
        /* @nimbus pc=801C2768 word=C281004C op=lfs */
        cpu->pc = 0x801C2768u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_20 = v4;
        cpu->fpr[20] = n_fpr_20;
        n_ps1_20 = v4;
        cpu->ps1[20] = n_ps1_20;
    }
    n_801C276C: {
        /* @nimbus pc=801C276C word=C2610050 op=lfs */
        cpu->pc = 0x801C276Cu;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_19 = v4;
        cpu->fpr[19] = n_fpr_19;
        n_ps1_19 = v4;
        cpu->ps1[19] = n_ps1_19;
    }
    n_801C2770: {
        /* @nimbus pc=801C2770 word=EC000532 op=fmuls */
        cpu->pc = 0x801C2770u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x14u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2774: {
        /* @nimbus pc=801C2774 word=D18100D8 op=stfs */
        cpu->pc = 0x801C2774u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2778: {
        /* @nimbus pc=801C2778 word=EDAD04F2 op=fmuls */
        cpu->pc = 0x801C2778u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x13u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C277C: {
        /* @nimbus pc=801C277C word=D00100DC op=stfs */
        cpu->pc = 0x801C277Cu;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2780: {
        /* @nimbus pc=801C2780 word=D1A100E0 op=stfs */
        cpu->pc = 0x801C2780u;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2784: {
        /* @nimbus pc=801C2784 word=C00C0004 op=lfs */
        cpu->pc = 0x801C2784u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2788: {
        /* @nimbus pc=801C2788 word=C1AC0008 op=lfs */
        cpu->pc = 0x801C2788u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C278C: {
        /* @nimbus pc=801C278C word=ED8C002A op=fadds */
        cpu->pc = 0x801C278Cu;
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
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0x0u);
    }
    n_801C2790: {
        /* @nimbus pc=801C2790 word=ED8C682A op=fadds */
        cpu->pc = 0x801C2790u;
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
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0xDu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2794: {
        /* @nimbus pc=801C2794 word=FFE06210 op=fabs */
        cpu->pc = 0x801C2794u;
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
        n_fpr_31 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
    }
    n_801C2798: {
        /* @nimbus pc=801C2798 word=D181007C op=stfs */
        cpu->pc = 0x801C2798u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x7Cu);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C279C: {
        /* @nimbus pc=801C279C word=D3E100FC op=stfs */
        cpu->pc = 0x801C279Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xFCu);
        const f64 v3 = n_fpr_31;
        cpu->fpr[31] = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C27A0: {
        /* @nimbus pc=801C27A0 word=C0080004 op=lfs */
        cpu->pc = 0x801C27A0u;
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
    n_801C27A4: {
        /* @nimbus pc=801C27A4 word=C1A80008 op=lfs */
        cpu->pc = 0x801C27A4u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C27A8: {
        /* @nimbus pc=801C27A8 word=EC000272 op=fmuls */
        cpu->pc = 0x801C27A8u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_11 = cpu->fpr[11];
    }
    n_801C27AC: {
        /* @nimbus pc=801C27AC word=D16100D8 op=stfs */
        cpu->pc = 0x801C27ACu;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C27B0: {
        /* @nimbus pc=801C27B0 word=C12100F4 op=lfs */
        cpu->pc = 0x801C27B0u;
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
        const u32 v2 = (v1 + 0xF4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801C27B4: {
        /* @nimbus pc=801C27B4 word=D00100DC op=stfs */
        cpu->pc = 0x801C27B4u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C27B8: {
        /* @nimbus pc=801C27B8 word=EDAD0272 op=fmuls */
        cpu->pc = 0x801C27B8u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x9u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C27BC: {
        /* @nimbus pc=801C27BC word=D1A100E0 op=stfs */
        cpu->pc = 0x801C27BCu;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C27C0: {
        /* @nimbus pc=801C27C0 word=C00C0004 op=lfs */
        cpu->pc = 0x801C27C0u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C27C4: {
        /* @nimbus pc=801C27C4 word=C1AC0008 op=lfs */
        cpu->pc = 0x801C27C4u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C27C8: {
        /* @nimbus pc=801C27C8 word=ED6B002A op=fadds */
        cpu->pc = 0x801C27C8u;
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
    }
    n_801C27CC: {
        /* @nimbus pc=801C27CC word=ED6B682A op=fadds */
        cpu->pc = 0x801C27CCu;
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
        nimbus_ppc_fadds(cpu, 0xBu, 0xBu, 0xDu);
        n_fpr_11 = cpu->fpr[11];
    }
    n_801C27D0: {
        /* @nimbus pc=801C27D0 word=D1610080 op=stfs */
        cpu->pc = 0x801C27D0u;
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C27D4: {
        /* @nimbus pc=801C27D4 word=FEC05A10 op=fabs */
        cpu->pc = 0x801C27D4u;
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
        n_fpr_22 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[22] = n_fpr_22;
    }
    n_801C27D8: {
        /* @nimbus pc=801C27D8 word=C0080008 op=lfs */
        cpu->pc = 0x801C27D8u;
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
    n_801C27DC: {
        /* @nimbus pc=801C27DC word=C1A80004 op=lfs */
        cpu->pc = 0x801C27DCu;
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
    n_801C27E0: {
        /* @nimbus pc=801C27E0 word=EC000072 op=fmuls */
        cpu->pc = 0x801C27E0u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x1u);
        n_fpr_10 = cpu->fpr[10];
    }
    n_801C27E4: {
        /* @nimbus pc=801C27E4 word=D14100D8 op=stfs */
        cpu->pc = 0x801C27E4u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C27E8: {
        /* @nimbus pc=801C27E8 word=EDAD0132 op=fmuls */
        cpu->pc = 0x801C27E8u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x4u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C27EC: {
        /* @nimbus pc=801C27EC word=D00100E0 op=stfs */
        cpu->pc = 0x801C27ECu;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C27F0: {
        /* @nimbus pc=801C27F0 word=D1A100DC op=stfs */
        cpu->pc = 0x801C27F0u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C27F4: {
        /* @nimbus pc=801C27F4 word=C00C0004 op=lfs */
        cpu->pc = 0x801C27F4u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C27F8: {
        /* @nimbus pc=801C27F8 word=C1AC0008 op=lfs */
        cpu->pc = 0x801C27F8u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C27FC: {
        /* @nimbus pc=801C27FC word=ED4A002A op=fadds */
        cpu->pc = 0x801C27FCu;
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
        nimbus_ppc_fadds(cpu, 0xAu, 0xAu, 0x0u);
        n_fpr_18 = cpu->fpr[18];
    }
    n_801C2800: {
        /* @nimbus pc=801C2800 word=D24100A0 op=stfs */
        cpu->pc = 0x801C2800u;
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
        const u32 v2 = (v1 + 0xA0u);
        const f64 v3 = n_fpr_18;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2804: {
        /* @nimbus pc=801C2804 word=ED4A682A op=fadds */
        cpu->pc = 0x801C2804u;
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
        nimbus_ppc_fadds(cpu, 0xAu, 0xAu, 0xDu);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_22 = cpu->fpr[22];
        n_fpr_31 = cpu->fpr[31];
    }
    n_801C2808: {
        /* @nimbus pc=801C2808 word=D3E100A4 op=stfs */
        cpu->pc = 0x801C2808u;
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
        const u32 v2 = (v1 + 0xA4u);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C280C: {
        /* @nimbus pc=801C280C word=D14100F8 op=stfs */
        cpu->pc = 0x801C280Cu;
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
        const u32 v2 = (v1 + 0xF8u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2810: {
        /* @nimbus pc=801C2810 word=FD205210 op=fabs */
        cpu->pc = 0x801C2810u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2814: {
        /* @nimbus pc=801C2814 word=D14100C8 op=stfs */
        cpu->pc = 0x801C2814u;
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
        const u32 v2 = (v1 + 0xC8u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2818: {
        /* @nimbus pc=801C2818 word=D2C100A8 op=stfs */
        cpu->pc = 0x801C2818u;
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
        const u32 v2 = (v1 + 0xA8u);
        const f64 v3 = n_fpr_22;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C281C: {
        /* @nimbus pc=801C281C word=C1BD0004 op=lfs */
        cpu->pc = 0x801C281Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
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
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2820: {
        /* @nimbus pc=801C2820 word=C19B0010 op=lfs */
        cpu->pc = 0x801C2820u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_27;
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
    n_801C2824: {
        /* @nimbus pc=801C2824 word=C17D0008 op=lfs */
        cpu->pc = 0x801C2824u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2828: {
        /* @nimbus pc=801C2828 word=EDAD07F2 op=fmuls */
        cpu->pc = 0x801C2828u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x1Fu);
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_18 = cpu->fpr[18];
    }
    n_801C282C: {
        /* @nimbus pc=801C282C word=C01A0010 op=lfs */
        cpu->pc = 0x801C282Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_26;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2830: {
        /* @nimbus pc=801C2830 word=ED8C6CBA op=fmadds */
        cpu->pc = 0x801C2830u;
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
        const f64 v2 = n_fpr_18;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_22 = cpu->fpr[22];
        if (v5) {
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801C2834: {
        /* @nimbus pc=801C2834 word=ED4B65BA op=fmadds */
        cpu->pc = 0x801C2834u;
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
        const f64 v1 = n_fpr_11;
        const f64 v2 = n_fpr_22;
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801C2838: {
        /* @nimbus pc=801C2838 word=EC00502A op=fadds */
        cpu->pc = 0x801C2838u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xAu);
    }
    n_801C283C: {
        /* @nimbus pc=801C283C word=EC004828 op=fsubs */
        cpu->pc = 0x801C283Cu;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801C2840: {
        /* @nimbus pc=801C2840 word=D01C0038 op=stfs */
        cpu->pc = 0x801C2840u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2844: {
        /* @nimbus pc=801C2844 word=C07E1900 op=lfs */
        cpu->pc = 0x801C2844u;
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
        const u32 v2 = (v1 + 0x1900u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_3 = v4;
        n_ps1_3 = v4;
        cpu->ps1[3] = n_ps1_3;
    }
    n_801C2848: {
        /* @nimbus pc=801C2848 word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2848u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[3] = n_fpr_3;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_3;
        cpu->fpr[3] = n_fpr_3;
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
    n_801C284C: {
        /* @nimbus pc=801C284C word=4180072C op=bc */
        cpu->pc = 0x801C284Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2850: {
        /* @nimbus pc=801C2850 word=C1610018 op=lfs */
        cpu->pc = 0x801C2850u;
        n_downcount -= 71;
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2854: {
        /* @nimbus pc=801C2854 word=C101001C op=lfs */
        cpu->pc = 0x801C2854u;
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
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801C2858: {
        /* @nimbus pc=801C2858 word=C0E10020 op=lfs */
        cpu->pc = 0x801C2858u;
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
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801C285C: {
        /* @nimbus pc=801C285C word=EDAB0472 op=fmuls */
        cpu->pc = 0x801C285Cu;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xBu, 0x11u);
    }
    n_801C2860: {
        /* @nimbus pc=801C2860 word=ED880432 op=fmuls */
        cpu->pc = 0x801C2860u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x8u, 0x10u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2864: {
        /* @nimbus pc=801C2864 word=D1A100D8 op=stfs */
        cpu->pc = 0x801C2864u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2868: {
        /* @nimbus pc=801C2868 word=EC0703F2 op=fmuls */
        cpu->pc = 0x801C2868u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x7u, 0xFu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C286C: {
        /* @nimbus pc=801C286C word=D18100DC op=stfs */
        cpu->pc = 0x801C286Cu;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2870: {
        /* @nimbus pc=801C2870 word=D00100E0 op=stfs */
        cpu->pc = 0x801C2870u;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2874: {
        /* @nimbus pc=801C2874 word=ED4B0572 op=fmuls */
        cpu->pc = 0x801C2874u;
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
        nimbus_ppc_fmuls(cpu, 0xAu, 0xBu, 0x15u);
    }
    n_801C2878: {
        /* @nimbus pc=801C2878 word=ECC80532 op=fmuls */
        cpu->pc = 0x801C2878u;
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
        nimbus_ppc_fmuls(cpu, 0x6u, 0x8u, 0x14u);
    }
    n_801C287C: {
        /* @nimbus pc=801C287C word=C3E100EC op=lfs */
        cpu->pc = 0x801C287Cu;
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
        const u32 v2 = (v1 + 0xECu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_31 = v4;
        cpu->fpr[31] = n_fpr_31;
        n_ps1_31 = v4;
        cpu->ps1[31] = n_ps1_31;
    }
    n_801C2880: {
        /* @nimbus pc=801C2880 word=C00C0004 op=lfs */
        cpu->pc = 0x801C2880u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2884: {
        /* @nimbus pc=801C2884 word=ECA704F2 op=fmuls */
        cpu->pc = 0x801C2884u;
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
        nimbus_ppc_fmuls(cpu, 0x5u, 0x7u, 0x13u);
    }
    n_801C2888: {
        /* @nimbus pc=801C2888 word=C18C0008 op=lfs */
        cpu->pc = 0x801C2888u;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C288C: {
        /* @nimbus pc=801C288C word=ED2B07F2 op=fmuls */
        cpu->pc = 0x801C288Cu;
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
        nimbus_ppc_fmuls(cpu, 0x9u, 0xBu, 0x1Fu);
    }
    n_801C2890: {
        /* @nimbus pc=801C2890 word=EDAD002A op=fadds */
        cpu->pc = 0x801C2890u;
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
        nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0x0u);
        n_fpr_6 = cpu->fpr[6];
    }
    n_801C2894: {
        /* @nimbus pc=801C2894 word=D0C100DC op=stfs */
        cpu->pc = 0x801C2894u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2898: {
        /* @nimbus pc=801C2898 word=EDCD602A op=fadds */
        cpu->pc = 0x801C2898u;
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
        nimbus_ppc_fadds(cpu, 0xEu, 0xDu, 0xCu);
        n_fpr_10 = cpu->fpr[10];
    }
    n_801C289C: {
        /* @nimbus pc=801C289C word=C00100F0 op=lfs */
        cpu->pc = 0x801C289Cu;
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
        const u32 v2 = (v1 + 0xF0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C28A0: {
        /* @nimbus pc=801C28A0 word=D14100D8 op=stfs */
        cpu->pc = 0x801C28A0u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C28A4: {
        /* @nimbus pc=801C28A4 word=ED6B00B2 op=fmuls */
        cpu->pc = 0x801C28A4u;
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
        nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0x2u);
        n_fpr_5 = cpu->fpr[5];
    }
    n_801C28A8: {
        /* @nimbus pc=801C28A8 word=D0A100E0 op=stfs */
        cpu->pc = 0x801C28A8u;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_5;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C28AC: {
        /* @nimbus pc=801C28AC word=ED880032 op=fmuls */
        cpu->pc = 0x801C28ACu;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x8u, 0x0u);
        n_fpr_14 = cpu->fpr[14];
    }
    n_801C28B0: {
        /* @nimbus pc=801C28B0 word=D1C10084 op=stfs */
        cpu->pc = 0x801C28B0u;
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
        const f64 v3 = n_fpr_14;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C28B4: {
        /* @nimbus pc=801C28B4 word=ED080132 op=fmuls */
        cpu->pc = 0x801C28B4u;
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
        nimbus_ppc_fmuls(cpu, 0x8u, 0x8u, 0x4u);
        n_fpr_14 = cpu->fpr[14];
    }
    n_801C28B8: {
        /* @nimbus pc=801C28B8 word=C1A100F4 op=lfs */
        cpu->pc = 0x801C28B8u;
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
        const u32 v2 = (v1 + 0xF4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C28BC: {
        /* @nimbus pc=801C28BC word=FEE07210 op=fabs */
        cpu->pc = 0x801C28BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_14;
        n_fpr_23 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[23] = n_fpr_23;
    }
    n_801C28C0: {
        /* @nimbus pc=801C28C0 word=C00C0004 op=lfs */
        cpu->pc = 0x801C28C0u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C28C4: {
        /* @nimbus pc=801C28C4 word=ECC70372 op=fmuls */
        cpu->pc = 0x801C28C4u;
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
        nimbus_ppc_fmuls(cpu, 0x6u, 0x7u, 0xDu);
    }
    n_801C28C8: {
        /* @nimbus pc=801C28C8 word=C1AC0008 op=lfs */
        cpu->pc = 0x801C28C8u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C28CC: {
        /* @nimbus pc=801C28CC word=ED4A002A op=fadds */
        cpu->pc = 0x801C28CCu;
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
        nimbus_ppc_fadds(cpu, 0xAu, 0xAu, 0x0u);
        n_fpr_9 = cpu->fpr[9];
    }
    n_801C28D0: {
        /* @nimbus pc=801C28D0 word=D12100D8 op=stfs */
        cpu->pc = 0x801C28D0u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C28D4: {
        /* @nimbus pc=801C28D4 word=ECE70072 op=fmuls */
        cpu->pc = 0x801C28D4u;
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
        nimbus_ppc_fmuls(cpu, 0x7u, 0x7u, 0x1u);
    }
    n_801C28D8: {
        /* @nimbus pc=801C28D8 word=ED4A682A op=fadds */
        cpu->pc = 0x801C28D8u;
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
        nimbus_ppc_fadds(cpu, 0xAu, 0xAu, 0xDu);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C28DC: {
        /* @nimbus pc=801C28DC word=D18100DC op=stfs */
        cpu->pc = 0x801C28DCu;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C28E0: {
        /* @nimbus pc=801C28E0 word=D0C100E0 op=stfs */
        cpu->pc = 0x801C28E0u;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C28E4: {
        /* @nimbus pc=801C28E4 word=FF205210 op=fabs */
        cpu->pc = 0x801C28E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        n_fpr_25 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[25] = n_fpr_25;
    }
    n_801C28E8: {
        /* @nimbus pc=801C28E8 word=D1410088 op=stfs */
        cpu->pc = 0x801C28E8u;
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
        const u32 v2 = (v1 + 0x88u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C28EC: {
        /* @nimbus pc=801C28EC word=D1410100 op=stfs */
        cpu->pc = 0x801C28ECu;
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
        const u32 v2 = (v1 + 0x100u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C28F0: {
        /* @nimbus pc=801C28F0 word=C00C0004 op=lfs */
        cpu->pc = 0x801C28F0u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C28F4: {
        /* @nimbus pc=801C28F4 word=C1AC0008 op=lfs */
        cpu->pc = 0x801C28F4u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C28F8: {
        /* @nimbus pc=801C28F8 word=ED29002A op=fadds */
        cpu->pc = 0x801C28F8u;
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
        nimbus_ppc_fadds(cpu, 0x9u, 0x9u, 0x0u);
        n_fpr_11 = cpu->fpr[11];
    }
    n_801C28FC: {
        /* @nimbus pc=801C28FC word=D16100D8 op=stfs */
        cpu->pc = 0x801C28FCu;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2900: {
        /* @nimbus pc=801C2900 word=ED29682A op=fadds */
        cpu->pc = 0x801C2900u;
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
        nimbus_ppc_fadds(cpu, 0x9u, 0x9u, 0xDu);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
    }
    n_801C2904: {
        /* @nimbus pc=801C2904 word=D10100DC op=stfs */
        cpu->pc = 0x801C2904u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2908: {
        /* @nimbus pc=801C2908 word=D121008C op=stfs */
        cpu->pc = 0x801C2908u;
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
        const u32 v2 = (v1 + 0x8Cu);
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C290C: {
        /* @nimbus pc=801C290C word=FF804A10 op=fabs */
        cpu->pc = 0x801C290Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_9;
        n_fpr_28 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[28] = n_fpr_28;
    }
    n_801C2910: {
        /* @nimbus pc=801C2910 word=D0E100E0 op=stfs */
        cpu->pc = 0x801C2910u;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2914: {
        /* @nimbus pc=801C2914 word=D1210104 op=stfs */
        cpu->pc = 0x801C2914u;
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
        const u32 v2 = (v1 + 0x104u);
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2918: {
        /* @nimbus pc=801C2918 word=C00C0004 op=lfs */
        cpu->pc = 0x801C2918u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C291C: {
        /* @nimbus pc=801C291C word=C1AC0008 op=lfs */
        cpu->pc = 0x801C291Cu;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2920: {
        /* @nimbus pc=801C2920 word=ED6B002A op=fadds */
        cpu->pc = 0x801C2920u;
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
        n_fpr_23 = cpu->fpr[23];
        n_fpr_25 = cpu->fpr[25];
    }
    n_801C2924: {
        /* @nimbus pc=801C2924 word=D2E100AC op=stfs */
        cpu->pc = 0x801C2924u;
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
        const u32 v2 = (v1 + 0xACu);
        const f64 v3 = n_fpr_23;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2928: {
        /* @nimbus pc=801C2928 word=D32100B0 op=stfs */
        cpu->pc = 0x801C2928u;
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
        const u32 v2 = (v1 + 0xB0u);
        const f64 v3 = n_fpr_25;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C292C: {
        /* @nimbus pc=801C292C word=EFCB682A op=fadds */
        cpu->pc = 0x801C292Cu;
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
        nimbus_ppc_fadds(cpu, 0x1Eu, 0xBu, 0xDu);
        n_fpr_28 = cpu->fpr[28];
        n_fpr_30 = cpu->fpr[30];
    }
    n_801C2930: {
        /* @nimbus pc=801C2930 word=D3C100CC op=stfs */
        cpu->pc = 0x801C2930u;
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
        const u32 v2 = (v1 + 0xCCu);
        const f64 v3 = n_fpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2934: {
        /* @nimbus pc=801C2934 word=FD20F210 op=fabs */
        cpu->pc = 0x801C2934u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_30;
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2938: {
        /* @nimbus pc=801C2938 word=D38100B4 op=stfs */
        cpu->pc = 0x801C2938u;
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
        const u32 v2 = (v1 + 0xB4u);
        const f64 v3 = n_fpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C293C: {
        /* @nimbus pc=801C293C word=C1BD0004 op=lfs */
        cpu->pc = 0x801C293Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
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
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2940: {
        /* @nimbus pc=801C2940 word=C19B0010 op=lfs */
        cpu->pc = 0x801C2940u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_27;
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
    n_801C2944: {
        /* @nimbus pc=801C2944 word=C17D0008 op=lfs */
        cpu->pc = 0x801C2944u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2948: {
        /* @nimbus pc=801C2948 word=EDAD0672 op=fmuls */
        cpu->pc = 0x801C2948u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x19u);
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_23 = cpu->fpr[23];
    }
    n_801C294C: {
        /* @nimbus pc=801C294C word=C01F0004 op=lfs */
        cpu->pc = 0x801C294Cu;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2950: {
        /* @nimbus pc=801C2950 word=ED8C6DFA op=fmadds */
        cpu->pc = 0x801C2950u;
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
        const f64 v2 = n_fpr_23;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_28 = cpu->fpr[28];
        if (v5) {
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801C2954: {
        /* @nimbus pc=801C2954 word=ED4B673A op=fmadds */
        cpu->pc = 0x801C2954u;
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
        const f64 v1 = n_fpr_11;
        const f64 v2 = n_fpr_28;
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801C2958: {
        /* @nimbus pc=801C2958 word=EC00502A op=fadds */
        cpu->pc = 0x801C2958u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xAu);
    }
    n_801C295C: {
        /* @nimbus pc=801C295C word=EC004828 op=fsubs */
        cpu->pc = 0x801C295Cu;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2960: {
        /* @nimbus pc=801C2960 word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2960u;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2964: {
        /* @nimbus pc=801C2964 word=D01C003C op=stfs */
        cpu->pc = 0x801C2964u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2968: {
        /* @nimbus pc=801C2968 word=41800610 op=bc */
        cpu->pc = 0x801C2968u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C296C: {
        /* @nimbus pc=801C296C word=C1610028 op=lfs */
        cpu->pc = 0x801C296Cu;
        n_downcount -= 69;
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2970: {
        /* @nimbus pc=801C2970 word=C101002C op=lfs */
        cpu->pc = 0x801C2970u;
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
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801C2974: {
        /* @nimbus pc=801C2974 word=C0E10030 op=lfs */
        cpu->pc = 0x801C2974u;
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
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801C2978: {
        /* @nimbus pc=801C2978 word=EDAB0472 op=fmuls */
        cpu->pc = 0x801C2978u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xBu, 0x11u);
    }
    n_801C297C: {
        /* @nimbus pc=801C297C word=ED880432 op=fmuls */
        cpu->pc = 0x801C297Cu;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x8u, 0x10u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2980: {
        /* @nimbus pc=801C2980 word=D1A100D8 op=stfs */
        cpu->pc = 0x801C2980u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2984: {
        /* @nimbus pc=801C2984 word=EC0703F2 op=fmuls */
        cpu->pc = 0x801C2984u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x7u, 0xFu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2988: {
        /* @nimbus pc=801C2988 word=D18100DC op=stfs */
        cpu->pc = 0x801C2988u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C298C: {
        /* @nimbus pc=801C298C word=D00100E0 op=stfs */
        cpu->pc = 0x801C298Cu;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2990: {
        /* @nimbus pc=801C2990 word=ED4B0572 op=fmuls */
        cpu->pc = 0x801C2990u;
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
        nimbus_ppc_fmuls(cpu, 0xAu, 0xBu, 0x15u);
    }
    n_801C2994: {
        /* @nimbus pc=801C2994 word=ECC80532 op=fmuls */
        cpu->pc = 0x801C2994u;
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
        nimbus_ppc_fmuls(cpu, 0x6u, 0x8u, 0x14u);
    }
    n_801C2998: {
        /* @nimbus pc=801C2998 word=C3E100EC op=lfs */
        cpu->pc = 0x801C2998u;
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
        const u32 v2 = (v1 + 0xECu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_31 = v4;
        cpu->fpr[31] = n_fpr_31;
        n_ps1_31 = v4;
        cpu->ps1[31] = n_ps1_31;
    }
    n_801C299C: {
        /* @nimbus pc=801C299C word=C00C0004 op=lfs */
        cpu->pc = 0x801C299Cu;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C29A0: {
        /* @nimbus pc=801C29A0 word=ECA704F2 op=fmuls */
        cpu->pc = 0x801C29A0u;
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
        nimbus_ppc_fmuls(cpu, 0x5u, 0x7u, 0x13u);
    }
    n_801C29A4: {
        /* @nimbus pc=801C29A4 word=C18C0008 op=lfs */
        cpu->pc = 0x801C29A4u;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C29A8: {
        /* @nimbus pc=801C29A8 word=ED2B07F2 op=fmuls */
        cpu->pc = 0x801C29A8u;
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
        nimbus_ppc_fmuls(cpu, 0x9u, 0xBu, 0x1Fu);
    }
    n_801C29AC: {
        /* @nimbus pc=801C29AC word=EDAD002A op=fadds */
        cpu->pc = 0x801C29ACu;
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
        nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0x0u);
        n_fpr_6 = cpu->fpr[6];
    }
    n_801C29B0: {
        /* @nimbus pc=801C29B0 word=D0C100DC op=stfs */
        cpu->pc = 0x801C29B0u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C29B4: {
        /* @nimbus pc=801C29B4 word=EF6D602A op=fadds */
        cpu->pc = 0x801C29B4u;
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
        nimbus_ppc_fadds(cpu, 0x1Bu, 0xDu, 0xCu);
        n_fpr_5 = cpu->fpr[5];
    }
    n_801C29B8: {
        /* @nimbus pc=801C29B8 word=C00100F0 op=lfs */
        cpu->pc = 0x801C29B8u;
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
        const u32 v2 = (v1 + 0xF0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C29BC: {
        /* @nimbus pc=801C29BC word=D0A100E0 op=stfs */
        cpu->pc = 0x801C29BCu;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_5;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C29C0: {
        /* @nimbus pc=801C29C0 word=ED6B00B2 op=fmuls */
        cpu->pc = 0x801C29C0u;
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
        nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0x2u);
        n_fpr_10 = cpu->fpr[10];
    }
    n_801C29C4: {
        /* @nimbus pc=801C29C4 word=D14100D8 op=stfs */
        cpu->pc = 0x801C29C4u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C29C8: {
        /* @nimbus pc=801C29C8 word=ED880032 op=fmuls */
        cpu->pc = 0x801C29C8u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x8u, 0x0u);
        n_fpr_27 = cpu->fpr[27];
    }
    n_801C29CC: {
        /* @nimbus pc=801C29CC word=D3610090 op=stfs */
        cpu->pc = 0x801C29CCu;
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
        const u32 v2 = (v1 + 0x90u);
        const f64 v3 = n_fpr_27;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C29D0: {
        /* @nimbus pc=801C29D0 word=ED080132 op=fmuls */
        cpu->pc = 0x801C29D0u;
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
        nimbus_ppc_fmuls(cpu, 0x8u, 0x8u, 0x4u);
        n_fpr_27 = cpu->fpr[27];
    }
    n_801C29D4: {
        /* @nimbus pc=801C29D4 word=C1A100F4 op=lfs */
        cpu->pc = 0x801C29D4u;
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
        const u32 v2 = (v1 + 0xF4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C29D8: {
        /* @nimbus pc=801C29D8 word=FCA0DA10 op=fabs */
        cpu->pc = 0x801C29D8u;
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
        n_fpr_5 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[5] = n_fpr_5;
    }
    n_801C29DC: {
        /* @nimbus pc=801C29DC word=C00C0004 op=lfs */
        cpu->pc = 0x801C29DCu;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C29E0: {
        /* @nimbus pc=801C29E0 word=ECC70372 op=fmuls */
        cpu->pc = 0x801C29E0u;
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
        nimbus_ppc_fmuls(cpu, 0x6u, 0x7u, 0xDu);
    }
    n_801C29E4: {
        /* @nimbus pc=801C29E4 word=C1AC0008 op=lfs */
        cpu->pc = 0x801C29E4u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C29E8: {
        /* @nimbus pc=801C29E8 word=ED4A002A op=fadds */
        cpu->pc = 0x801C29E8u;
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
        nimbus_ppc_fadds(cpu, 0xAu, 0xAu, 0x0u);
        n_fpr_9 = cpu->fpr[9];
    }
    n_801C29EC: {
        /* @nimbus pc=801C29EC word=D12100D8 op=stfs */
        cpu->pc = 0x801C29ECu;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C29F0: {
        /* @nimbus pc=801C29F0 word=ECE70072 op=fmuls */
        cpu->pc = 0x801C29F0u;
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
        nimbus_ppc_fmuls(cpu, 0x7u, 0x7u, 0x1u);
    }
    n_801C29F4: {
        /* @nimbus pc=801C29F4 word=EF4A682A op=fadds */
        cpu->pc = 0x801C29F4u;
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
        nimbus_ppc_fadds(cpu, 0x1Au, 0xAu, 0xDu);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_26 = cpu->fpr[26];
    }
    n_801C29F8: {
        /* @nimbus pc=801C29F8 word=D18100DC op=stfs */
        cpu->pc = 0x801C29F8u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C29FC: {
        /* @nimbus pc=801C29FC word=D0C100E0 op=stfs */
        cpu->pc = 0x801C29FCu;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A00: {
        /* @nimbus pc=801C2A00 word=FFE0D210 op=fabs */
        cpu->pc = 0x801C2A00u;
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
        n_fpr_31 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[31] = n_fpr_31;
    }
    n_801C2A04: {
        /* @nimbus pc=801C2A04 word=D3410094 op=stfs */
        cpu->pc = 0x801C2A04u;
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
        const u32 v2 = (v1 + 0x94u);
        const f64 v3 = n_fpr_26;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A08: {
        /* @nimbus pc=801C2A08 word=C00C0004 op=lfs */
        cpu->pc = 0x801C2A08u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2A0C: {
        /* @nimbus pc=801C2A0C word=C1AC0008 op=lfs */
        cpu->pc = 0x801C2A0Cu;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2A10: {
        /* @nimbus pc=801C2A10 word=ED29002A op=fadds */
        cpu->pc = 0x801C2A10u;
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
        nimbus_ppc_fadds(cpu, 0x9u, 0x9u, 0x0u);
        n_fpr_7 = cpu->fpr[7];
    }
    n_801C2A14: {
        /* @nimbus pc=801C2A14 word=D0E100E0 op=stfs */
        cpu->pc = 0x801C2A14u;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A18: {
        /* @nimbus pc=801C2A18 word=EF09682A op=fadds */
        cpu->pc = 0x801C2A18u;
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
        nimbus_ppc_fadds(cpu, 0x18u, 0x9u, 0xDu);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_24 = cpu->fpr[24];
    }
    n_801C2A1C: {
        /* @nimbus pc=801C2A1C word=D16100D8 op=stfs */
        cpu->pc = 0x801C2A1Cu;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A20: {
        /* @nimbus pc=801C2A20 word=D10100DC op=stfs */
        cpu->pc = 0x801C2A20u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A24: {
        /* @nimbus pc=801C2A24 word=FFA0C210 op=fabs */
        cpu->pc = 0x801C2A24u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_24;
        n_fpr_29 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[29] = n_fpr_29;
    }
    n_801C2A28: {
        /* @nimbus pc=801C2A28 word=D3010098 op=stfs */
        cpu->pc = 0x801C2A28u;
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
        const u32 v2 = (v1 + 0x98u);
        const f64 v3 = n_fpr_24;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A2C: {
        /* @nimbus pc=801C2A2C word=C00C0004 op=lfs */
        cpu->pc = 0x801C2A2Cu;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2A30: {
        /* @nimbus pc=801C2A30 word=C1AC0008 op=lfs */
        cpu->pc = 0x801C2A30u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2A34: {
        /* @nimbus pc=801C2A34 word=ED6B002A op=fadds */
        cpu->pc = 0x801C2A34u;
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
        n_fpr_5 = cpu->fpr[5];
    }
    n_801C2A38: {
        /* @nimbus pc=801C2A38 word=D0A100B8 op=stfs */
        cpu->pc = 0x801C2A38u;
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
        const u32 v2 = (v1 + 0xB8u);
        const f64 v3 = n_fpr_5;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A3C: {
        /* @nimbus pc=801C2A3C word=ECEB682A op=fadds */
        cpu->pc = 0x801C2A3Cu;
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
        nimbus_ppc_fadds(cpu, 0x7u, 0xBu, 0xDu);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_29 = cpu->fpr[29];
        n_fpr_31 = cpu->fpr[31];
    }
    n_801C2A40: {
        /* @nimbus pc=801C2A40 word=D3E100BC op=stfs */
        cpu->pc = 0x801C2A40u;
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
        const u32 v2 = (v1 + 0xBCu);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A44: {
        /* @nimbus pc=801C2A44 word=D0E100D0 op=stfs */
        cpu->pc = 0x801C2A44u;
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
        const u32 v2 = (v1 + 0xD0u);
        const f64 v3 = n_fpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A48: {
        /* @nimbus pc=801C2A48 word=FD203A10 op=fabs */
        cpu->pc = 0x801C2A48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2A4C: {
        /* @nimbus pc=801C2A4C word=D3A100C0 op=stfs */
        cpu->pc = 0x801C2A4Cu;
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
        const u32 v2 = (v1 + 0xC0u);
        const f64 v3 = n_fpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A50: {
        /* @nimbus pc=801C2A50 word=C1BD0004 op=lfs */
        cpu->pc = 0x801C2A50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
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
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2A54: {
        /* @nimbus pc=801C2A54 word=C19B0010 op=lfs */
        cpu->pc = 0x801C2A54u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_27;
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
    n_801C2A58: {
        /* @nimbus pc=801C2A58 word=C17D0008 op=lfs */
        cpu->pc = 0x801C2A58u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2A5C: {
        /* @nimbus pc=801C2A5C word=EDAD07F2 op=fmuls */
        cpu->pc = 0x801C2A5Cu;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x1Fu);
        n_fpr_5 = cpu->fpr[5];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2A60: {
        /* @nimbus pc=801C2A60 word=C01F0008 op=lfs */
        cpu->pc = 0x801C2A60u;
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
    n_801C2A64: {
        /* @nimbus pc=801C2A64 word=ED8C697A op=fmadds */
        cpu->pc = 0x801C2A64u;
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
        const f64 v2 = n_fpr_5;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_29 = cpu->fpr[29];
        if (v5) {
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801C2A68: {
        /* @nimbus pc=801C2A68 word=ED4B677A op=fmadds */
        cpu->pc = 0x801C2A68u;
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
        const f64 v1 = n_fpr_11;
        const f64 v2 = n_fpr_29;
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801C2A6C: {
        /* @nimbus pc=801C2A6C word=EC00502A op=fadds */
        cpu->pc = 0x801C2A6Cu;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xAu);
    }
    n_801C2A70: {
        /* @nimbus pc=801C2A70 word=EC004828 op=fsubs */
        cpu->pc = 0x801C2A70u;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2A74: {
        /* @nimbus pc=801C2A74 word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2A74u;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2A78: {
        /* @nimbus pc=801C2A78 word=D01C0040 op=stfs */
        cpu->pc = 0x801C2A78u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x40u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A7C: {
        /* @nimbus pc=801C2A7C word=418004FC op=bc */
        cpu->pc = 0x801C2A7Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2A80: {
        /* @nimbus pc=801C2A80 word=ED9100B2 op=fmuls */
        cpu->pc = 0x801C2A80u;
        n_downcount -= 23;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x11u, 0x2u);
    }
    n_801C2A84: {
        /* @nimbus pc=801C2A84 word=EC100132 op=fmuls */
        cpu->pc = 0x801C2A84u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x10u, 0x4u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2A88: {
        /* @nimbus pc=801C2A88 word=D18100D8 op=stfs */
        cpu->pc = 0x801C2A88u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A8C: {
        /* @nimbus pc=801C2A8C word=EDAF0072 op=fmuls */
        cpu->pc = 0x801C2A8Cu;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xFu, 0x1u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2A90: {
        /* @nimbus pc=801C2A90 word=D00100DC op=stfs */
        cpu->pc = 0x801C2A90u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A94: {
        /* @nimbus pc=801C2A94 word=D1A100E0 op=stfs */
        cpu->pc = 0x801C2A94u;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2A98: {
        /* @nimbus pc=801C2A98 word=C01F0004 op=lfs */
        cpu->pc = 0x801C2A98u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2A9C: {
        /* @nimbus pc=801C2A9C word=C1BA0010 op=lfs */
        cpu->pc = 0x801C2A9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_26;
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
    n_801C2AA0: {
        /* @nimbus pc=801C2AA0 word=C14C0004 op=lfs */
        cpu->pc = 0x801C2AA0u;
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2AA4: {
        /* @nimbus pc=801C2AA4 word=EC0005F2 op=fmuls */
        cpu->pc = 0x801C2AA4u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x17u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_18 = cpu->fpr[18];
    }
    n_801C2AA8: {
        /* @nimbus pc=801C2AA8 word=C13F0008 op=lfs */
        cpu->pc = 0x801C2AA8u;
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
    n_801C2AAC: {
        /* @nimbus pc=801C2AAC word=EDAD04BA op=fmadds */
        cpu->pc = 0x801C2AACu;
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
        const f64 v2 = n_fpr_18;
        const f64 v3 = n_fpr_0;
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
    n_801C2AB0: {
        /* @nimbus pc=801C2AB0 word=C16C0008 op=lfs */
        cpu->pc = 0x801C2AB0u;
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
    n_801C2AB4: {
        /* @nimbus pc=801C2AB4 word=ED8C502A op=fadds */
        cpu->pc = 0x801C2AB4u;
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
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0xAu);
        n_fpr_5 = cpu->fpr[5];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2AB8: {
        /* @nimbus pc=801C2AB8 word=C01B0010 op=lfs */
        cpu->pc = 0x801C2AB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_27;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2ABC: {
        /* @nimbus pc=801C2ABC word=ED09697A op=fmadds */
        cpu->pc = 0x801C2ABCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_9;
        const f64 v2 = n_fpr_5;
        const f64 v3 = n_fpr_13;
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
    n_801C2AC0: {
        /* @nimbus pc=801C2AC0 word=ED8C582A op=fadds */
        cpu->pc = 0x801C2AC0u;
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
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0xBu);
    }
    n_801C2AC4: {
        /* @nimbus pc=801C2AC4 word=EC08002A op=fadds */
        cpu->pc = 0x801C2AC4u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x8u, 0x0u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2AC8: {
        /* @nimbus pc=801C2AC8 word=FD206210 op=fabs */
        cpu->pc = 0x801C2AC8u;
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
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2ACC: {
        /* @nimbus pc=801C2ACC word=EC004828 op=fsubs */
        cpu->pc = 0x801C2ACCu;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2AD0: {
        /* @nimbus pc=801C2AD0 word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2AD0u;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2AD4: {
        /* @nimbus pc=801C2AD4 word=D01C0044 op=stfs */
        cpu->pc = 0x801C2AD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x44u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2AD8: {
        /* @nimbus pc=801C2AD8 word=418004A0 op=bc */
        cpu->pc = 0x801C2AD8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2ADC: {
        /* @nimbus pc=801C2ADC word=ED9500B2 op=fmuls */
        cpu->pc = 0x801C2ADCu;
        n_downcount -= 24;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x15u, 0x2u);
    }
    n_801C2AE0: {
        /* @nimbus pc=801C2AE0 word=C16100FC op=lfs */
        cpu->pc = 0x801C2AE0u;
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
        const u32 v2 = (v1 + 0xFCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2AE4: {
        /* @nimbus pc=801C2AE4 word=EC140132 op=fmuls */
        cpu->pc = 0x801C2AE4u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x14u, 0x4u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2AE8: {
        /* @nimbus pc=801C2AE8 word=D18100D8 op=stfs */
        cpu->pc = 0x801C2AE8u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2AEC: {
        /* @nimbus pc=801C2AEC word=EDB30072 op=fmuls */
        cpu->pc = 0x801C2AECu;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0x13u, 0x1u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2AF0: {
        /* @nimbus pc=801C2AF0 word=D00100DC op=stfs */
        cpu->pc = 0x801C2AF0u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2AF4: {
        /* @nimbus pc=801C2AF4 word=D1A100E0 op=stfs */
        cpu->pc = 0x801C2AF4u;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2AF8: {
        /* @nimbus pc=801C2AF8 word=C01F0004 op=lfs */
        cpu->pc = 0x801C2AF8u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2AFC: {
        /* @nimbus pc=801C2AFC word=C1BA0010 op=lfs */
        cpu->pc = 0x801C2AFCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_26;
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
    n_801C2B00: {
        /* @nimbus pc=801C2B00 word=EC000672 op=fmuls */
        cpu->pc = 0x801C2B00u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x19u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2B04: {
        /* @nimbus pc=801C2B04 word=C14C0004 op=lfs */
        cpu->pc = 0x801C2B04u;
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2B08: {
        /* @nimbus pc=801C2B08 word=EDAD02FA op=fmadds */
        cpu->pc = 0x801C2B08u;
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
        const f64 v2 = n_fpr_11;
        const f64 v3 = n_fpr_0;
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
    n_801C2B0C: {
        /* @nimbus pc=801C2B0C word=C13F0008 op=lfs */
        cpu->pc = 0x801C2B0Cu;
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
    n_801C2B10: {
        /* @nimbus pc=801C2B10 word=C16C0008 op=lfs */
        cpu->pc = 0x801C2B10u;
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
    n_801C2B14: {
        /* @nimbus pc=801C2B14 word=ED8C502A op=fadds */
        cpu->pc = 0x801C2B14u;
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
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0xAu);
        n_fpr_9 = cpu->fpr[9];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_31 = cpu->fpr[31];
    }
    n_801C2B18: {
        /* @nimbus pc=801C2B18 word=C01D0004 op=lfs */
        cpu->pc = 0x801C2B18u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2B1C: {
        /* @nimbus pc=801C2B1C word=ED096FFA op=fmadds */
        cpu->pc = 0x801C2B1Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_9;
        const f64 v2 = n_fpr_31;
        const f64 v3 = n_fpr_13;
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
    n_801C2B20: {
        /* @nimbus pc=801C2B20 word=ED8C582A op=fadds */
        cpu->pc = 0x801C2B20u;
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
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0xBu);
    }
    n_801C2B24: {
        /* @nimbus pc=801C2B24 word=EC08002A op=fadds */
        cpu->pc = 0x801C2B24u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x8u, 0x0u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2B28: {
        /* @nimbus pc=801C2B28 word=FD206210 op=fabs */
        cpu->pc = 0x801C2B28u;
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
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2B2C: {
        /* @nimbus pc=801C2B2C word=EC004828 op=fsubs */
        cpu->pc = 0x801C2B2Cu;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2B30: {
        /* @nimbus pc=801C2B30 word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2B30u;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2B34: {
        /* @nimbus pc=801C2B34 word=D01C0048 op=stfs */
        cpu->pc = 0x801C2B34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x48u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2B38: {
        /* @nimbus pc=801C2B38 word=41800440 op=bc */
        cpu->pc = 0x801C2B38u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2B3C: {
        /* @nimbus pc=801C2B3C word=C1A100EC op=lfs */
        cpu->pc = 0x801C2B3Cu;
        n_downcount -= 26;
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
        const u32 v2 = (v1 + 0xECu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2B40: {
        /* @nimbus pc=801C2B40 word=C12100F0 op=lfs */
        cpu->pc = 0x801C2B40u;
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
        const u32 v2 = (v1 + 0xF0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801C2B44: {
        /* @nimbus pc=801C2B44 word=C16100F4 op=lfs */
        cpu->pc = 0x801C2B44u;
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
        const u32 v2 = (v1 + 0xF4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2B48: {
        /* @nimbus pc=801C2B48 word=ED8D00B2 op=fmuls */
        cpu->pc = 0x801C2B48u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xDu, 0x2u);
    }
    n_801C2B4C: {
        /* @nimbus pc=801C2B4C word=EC090132 op=fmuls */
        cpu->pc = 0x801C2B4Cu;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x9u, 0x4u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2B50: {
        /* @nimbus pc=801C2B50 word=D18100D8 op=stfs */
        cpu->pc = 0x801C2B50u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2B54: {
        /* @nimbus pc=801C2B54 word=EDAB0072 op=fmuls */
        cpu->pc = 0x801C2B54u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xBu, 0x1u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2B58: {
        /* @nimbus pc=801C2B58 word=D00100DC op=stfs */
        cpu->pc = 0x801C2B58u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2B5C: {
        /* @nimbus pc=801C2B5C word=D1A100E0 op=stfs */
        cpu->pc = 0x801C2B5Cu;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2B60: {
        /* @nimbus pc=801C2B60 word=C01F0004 op=lfs */
        cpu->pc = 0x801C2B60u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2B64: {
        /* @nimbus pc=801C2B64 word=C1BA0010 op=lfs */
        cpu->pc = 0x801C2B64u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_26;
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
    n_801C2B68: {
        /* @nimbus pc=801C2B68 word=C14C0004 op=lfs */
        cpu->pc = 0x801C2B68u;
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2B6C: {
        /* @nimbus pc=801C2B6C word=EC000732 op=fmuls */
        cpu->pc = 0x801C2B6Cu;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x1Cu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_22 = cpu->fpr[22];
    }
    n_801C2B70: {
        /* @nimbus pc=801C2B70 word=C13F0008 op=lfs */
        cpu->pc = 0x801C2B70u;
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
    n_801C2B74: {
        /* @nimbus pc=801C2B74 word=EDAD05BA op=fmadds */
        cpu->pc = 0x801C2B74u;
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
        const f64 v2 = n_fpr_22;
        const f64 v3 = n_fpr_0;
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
    n_801C2B78: {
        /* @nimbus pc=801C2B78 word=C16C0008 op=lfs */
        cpu->pc = 0x801C2B78u;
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
    n_801C2B7C: {
        /* @nimbus pc=801C2B7C word=ED8C502A op=fadds */
        cpu->pc = 0x801C2B7Cu;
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
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0xAu);
        n_fpr_9 = cpu->fpr[9];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_29 = cpu->fpr[29];
    }
    n_801C2B80: {
        /* @nimbus pc=801C2B80 word=C01D0008 op=lfs */
        cpu->pc = 0x801C2B80u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2B84: {
        /* @nimbus pc=801C2B84 word=ED096F7A op=fmadds */
        cpu->pc = 0x801C2B84u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_9;
        const f64 v2 = n_fpr_29;
        const f64 v3 = n_fpr_13;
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
    n_801C2B88: {
        /* @nimbus pc=801C2B88 word=ED8C582A op=fadds */
        cpu->pc = 0x801C2B88u;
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
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0xBu);
    }
    n_801C2B8C: {
        /* @nimbus pc=801C2B8C word=EC08002A op=fadds */
        cpu->pc = 0x801C2B8Cu;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x8u, 0x0u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2B90: {
        /* @nimbus pc=801C2B90 word=FD206210 op=fabs */
        cpu->pc = 0x801C2B90u;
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
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2B94: {
        /* @nimbus pc=801C2B94 word=EC004828 op=fsubs */
        cpu->pc = 0x801C2B94u;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2B98: {
        /* @nimbus pc=801C2B98 word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2B98u;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2B9C: {
        /* @nimbus pc=801C2B9C word=D01C004C op=stfs */
        cpu->pc = 0x801C2B9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x4Cu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2BA0: {
        /* @nimbus pc=801C2BA0 word=418003D8 op=bc */
        cpu->pc = 0x801C2BA0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2BA4: {
        /* @nimbus pc=801C2BA4 word=C01F0008 op=lfs */
        cpu->pc = 0x801C2BA4u;
        n_downcount -= 17;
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
    n_801C2BA8: {
        /* @nimbus pc=801C2BA8 word=ED9E06F2 op=fmuls */
        cpu->pc = 0x801C2BA8u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x1Eu, 0x1Bu);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_14 = cpu->fpr[14];
    }
    n_801C2BAC: {
        /* @nimbus pc=801C2BAC word=C15F0004 op=lfs */
        cpu->pc = 0x801C2BACu;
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2BB0: {
        /* @nimbus pc=801C2BB0 word=ED8763B8 op=fmsubs */
        cpu->pc = 0x801C2BB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        const f64 v2 = n_fpr_14;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        if (v5) {
            n_fpr_12 = v4;
            cpu->fpr[12] = n_fpr_12;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801C2BB4: {
        /* @nimbus pc=801C2BB4 word=C12100FC op=lfs */
        cpu->pc = 0x801C2BB4u;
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
        const u32 v2 = (v1 + 0xFCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801C2BB8: {
        /* @nimbus pc=801C2BB8 word=EC0005F2 op=fmuls */
        cpu->pc = 0x801C2BB8u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x17u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_5 = cpu->fpr[5];
        n_fpr_10 = cpu->fpr[10];
    }
    n_801C2BBC: {
        /* @nimbus pc=801C2BBC word=C1BD0008 op=lfs */
        cpu->pc = 0x801C2BBCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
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
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2BC0: {
        /* @nimbus pc=801C2BC0 word=ED0A017A op=fmadds */
        cpu->pc = 0x801C2BC0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_5;
        const f64 v3 = n_fpr_0;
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
    n_801C2BC4: {
        /* @nimbus pc=801C2BC4 word=C17D0004 op=lfs */
        cpu->pc = 0x801C2BC4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2BC8: {
        /* @nimbus pc=801C2BC8 word=EDAD0272 op=fmuls */
        cpu->pc = 0x801C2BC8u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x9u);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_22 = cpu->fpr[22];
    }
    n_801C2BCC: {
        /* @nimbus pc=801C2BCC word=ED4B6DBA op=fmadds */
        cpu->pc = 0x801C2BCCu;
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
        const f64 v2 = n_fpr_22;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801C2BD0: {
        /* @nimbus pc=801C2BD0 word=EC08502A op=fadds */
        cpu->pc = 0x801C2BD0u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x8u, 0xAu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2BD4: {
        /* @nimbus pc=801C2BD4 word=FD206210 op=fabs */
        cpu->pc = 0x801C2BD4u;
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
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2BD8: {
        /* @nimbus pc=801C2BD8 word=EC004828 op=fsubs */
        cpu->pc = 0x801C2BD8u;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2BDC: {
        /* @nimbus pc=801C2BDC word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2BDCu;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2BE0: {
        /* @nimbus pc=801C2BE0 word=D01C0050 op=stfs */
        cpu->pc = 0x801C2BE0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x50u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2BE4: {
        /* @nimbus pc=801C2BE4 word=41800394 op=bc */
        cpu->pc = 0x801C2BE4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2BE8: {
        /* @nimbus pc=801C2BE8 word=C1610100 op=lfs */
        cpu->pc = 0x801C2BE8u;
        n_downcount -= 17;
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
        const u32 v2 = (v1 + 0x100u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2BEC: {
        /* @nimbus pc=801C2BEC word=ED9E06B2 op=fmuls */
        cpu->pc = 0x801C2BECu;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x1Eu, 0x1Au);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2BF0: {
        /* @nimbus pc=801C2BF0 word=C01F0008 op=lfs */
        cpu->pc = 0x801C2BF0u;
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
    n_801C2BF4: {
        /* @nimbus pc=801C2BF4 word=C15F0004 op=lfs */
        cpu->pc = 0x801C2BF4u;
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2BF8: {
        /* @nimbus pc=801C2BF8 word=ED8762F8 op=fmsubs */
        cpu->pc = 0x801C2BF8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        const f64 v2 = n_fpr_11;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        if (v5) {
            n_fpr_12 = v4;
            cpu->fpr[12] = n_fpr_12;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801C2BFC: {
        /* @nimbus pc=801C2BFC word=C1BD0008 op=lfs */
        cpu->pc = 0x801C2BFCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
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
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2C00: {
        /* @nimbus pc=801C2C00 word=EC000672 op=fmuls */
        cpu->pc = 0x801C2C00u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x19u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_31 = cpu->fpr[31];
    }
    n_801C2C04: {
        /* @nimbus pc=801C2C04 word=C17B0010 op=lfs */
        cpu->pc = 0x801C2C04u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_27;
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
    n_801C2C08: {
        /* @nimbus pc=801C2C08 word=ED0A07FA op=fmadds */
        cpu->pc = 0x801C2C08u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_31;
        const f64 v3 = n_fpr_0;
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
    n_801C2C0C: {
        /* @nimbus pc=801C2C0C word=EDAD04B2 op=fmuls */
        cpu->pc = 0x801C2C0Cu;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x12u);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_22 = cpu->fpr[22];
    }
    n_801C2C10: {
        /* @nimbus pc=801C2C10 word=ED4B6DBA op=fmadds */
        cpu->pc = 0x801C2C10u;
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
        const f64 v2 = n_fpr_22;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801C2C14: {
        /* @nimbus pc=801C2C14 word=EC08502A op=fadds */
        cpu->pc = 0x801C2C14u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x8u, 0xAu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2C18: {
        /* @nimbus pc=801C2C18 word=FD206210 op=fabs */
        cpu->pc = 0x801C2C18u;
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
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2C1C: {
        /* @nimbus pc=801C2C1C word=EC004828 op=fsubs */
        cpu->pc = 0x801C2C1Cu;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2C20: {
        /* @nimbus pc=801C2C20 word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2C20u;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2C24: {
        /* @nimbus pc=801C2C24 word=D01C0054 op=stfs */
        cpu->pc = 0x801C2C24u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x54u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2C28: {
        /* @nimbus pc=801C2C28 word=41800350 op=bc */
        cpu->pc = 0x801C2C28u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2C2C: {
        /* @nimbus pc=801C2C2C word=C1210104 op=lfs */
        cpu->pc = 0x801C2C2Cu;
        n_downcount -= 18;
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
        const u32 v2 = (v1 + 0x104u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801C2C30: {
        /* @nimbus pc=801C2C30 word=ED9E0632 op=fmuls */
        cpu->pc = 0x801C2C30u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x1Eu, 0x18u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2C34: {
        /* @nimbus pc=801C2C34 word=C1BF0008 op=lfs */
        cpu->pc = 0x801C2C34u;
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
    n_801C2C38: {
        /* @nimbus pc=801C2C38 word=C01D0004 op=lfs */
        cpu->pc = 0x801C2C38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2C3C: {
        /* @nimbus pc=801C2C3C word=ED876278 op=fmsubs */
        cpu->pc = 0x801C2C3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        const f64 v2 = n_fpr_9;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        if (v5) {
            n_fpr_12 = v4;
            cpu->fpr[12] = n_fpr_12;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801C2C40: {
        /* @nimbus pc=801C2C40 word=C12100FC op=lfs */
        cpu->pc = 0x801C2C40u;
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
        const u32 v2 = (v1 + 0xFCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801C2C44: {
        /* @nimbus pc=801C2C44 word=EDAD0732 op=fmuls */
        cpu->pc = 0x801C2C44u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x1Cu);
    }
    n_801C2C48: {
        /* @nimbus pc=801C2C48 word=C15B0010 op=lfs */
        cpu->pc = 0x801C2C48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_27;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2C4C: {
        /* @nimbus pc=801C2C4C word=EC0004B2 op=fmuls */
        cpu->pc = 0x801C2C4Cu;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x12u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_10 = cpu->fpr[10];
    }
    n_801C2C50: {
        /* @nimbus pc=801C2C50 word=C17F0004 op=lfs */
        cpu->pc = 0x801C2C50u;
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2C54: {
        /* @nimbus pc=801C2C54 word=ED4A027A op=fmadds */
        cpu->pc = 0x801C2C54u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_9;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_29 = cpu->fpr[29];
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801C2C58: {
        /* @nimbus pc=801C2C58 word=ED0B6F7A op=fmadds */
        cpu->pc = 0x801C2C58u;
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
        const f64 v2 = n_fpr_29;
        const f64 v3 = n_fpr_13;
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
    n_801C2C5C: {
        /* @nimbus pc=801C2C5C word=EC08502A op=fadds */
        cpu->pc = 0x801C2C5Cu;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x8u, 0xAu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2C60: {
        /* @nimbus pc=801C2C60 word=FD206210 op=fabs */
        cpu->pc = 0x801C2C60u;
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
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2C64: {
        /* @nimbus pc=801C2C64 word=EC004828 op=fsubs */
        cpu->pc = 0x801C2C64u;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2C68: {
        /* @nimbus pc=801C2C68 word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2C68u;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2C6C: {
        /* @nimbus pc=801C2C6C word=D01C0058 op=stfs */
        cpu->pc = 0x801C2C6Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x58u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2C70: {
        /* @nimbus pc=801C2C70 word=41800308 op=bc */
        cpu->pc = 0x801C2C70u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2C74: {
        /* @nimbus pc=801C2C74 word=C16100E8 op=lfs */
        cpu->pc = 0x801C2C74u;
        n_downcount -= 18;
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
        const u32 v2 = (v1 + 0xE8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2C78: {
        /* @nimbus pc=801C2C78 word=C01F0008 op=lfs */
        cpu->pc = 0x801C2C78u;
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
    n_801C2C7C: {
        /* @nimbus pc=801C2C7C word=C15A0010 op=lfs */
        cpu->pc = 0x801C2C7Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_26;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2C80: {
        /* @nimbus pc=801C2C80 word=ED8702F2 op=fmuls */
        cpu->pc = 0x801C2C80u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x7u, 0xBu);
    }
    n_801C2C84: {
        /* @nimbus pc=801C2C84 word=C1BD0008 op=lfs */
        cpu->pc = 0x801C2C84u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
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
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2C88: {
        /* @nimbus pc=801C2C88 word=EC0004B2 op=fmuls */
        cpu->pc = 0x801C2C88u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x12u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_5 = cpu->fpr[5];
        n_fpr_10 = cpu->fpr[10];
    }
    n_801C2C8C: {
        /* @nimbus pc=801C2C8C word=C12100F8 op=lfs */
        cpu->pc = 0x801C2C8Cu;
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
        const u32 v2 = (v1 + 0xF8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801C2C90: {
        /* @nimbus pc=801C2C90 word=ED0A017A op=fmadds */
        cpu->pc = 0x801C2C90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_5;
        const f64 v3 = n_fpr_0;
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
    n_801C2C94: {
        /* @nimbus pc=801C2C94 word=C17D0004 op=lfs */
        cpu->pc = 0x801C2C94u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2C98: {
        /* @nimbus pc=801C2C98 word=EDAD0672 op=fmuls */
        cpu->pc = 0x801C2C98u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x19u);
        n_fpr_9 = cpu->fpr[9];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_27 = cpu->fpr[27];
    }
    n_801C2C9C: {
        /* @nimbus pc=801C2C9C word=ED8966F8 op=fmsubs */
        cpu->pc = 0x801C2C9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_9;
        const f64 v2 = n_fpr_27;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_28 = cpu->fpr[28];
        if (v5) {
            n_fpr_12 = v4;
            cpu->fpr[12] = n_fpr_12;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801C2CA0: {
        /* @nimbus pc=801C2CA0 word=ED4B6F3A op=fmadds */
        cpu->pc = 0x801C2CA0u;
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
        const f64 v2 = n_fpr_28;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801C2CA4: {
        /* @nimbus pc=801C2CA4 word=EC08502A op=fadds */
        cpu->pc = 0x801C2CA4u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x8u, 0xAu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2CA8: {
        /* @nimbus pc=801C2CA8 word=FD206210 op=fabs */
        cpu->pc = 0x801C2CA8u;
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
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2CAC: {
        /* @nimbus pc=801C2CAC word=EC004828 op=fsubs */
        cpu->pc = 0x801C2CACu;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2CB0: {
        /* @nimbus pc=801C2CB0 word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2CB0u;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2CB4: {
        /* @nimbus pc=801C2CB4 word=D01C005C op=stfs */
        cpu->pc = 0x801C2CB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x5Cu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2CB8: {
        /* @nimbus pc=801C2CB8 word=418002C0 op=bc */
        cpu->pc = 0x801C2CB8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2CBC: {
        /* @nimbus pc=801C2CBC word=C01F0008 op=lfs */
        cpu->pc = 0x801C2CBCu;
        n_downcount -= 19;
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
    n_801C2CC0: {
        /* @nimbus pc=801C2CC0 word=C08100A4 op=lfs */
        cpu->pc = 0x801C2CC0u;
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
        const u32 v2 = (v1 + 0xA4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_4 = v4;
        cpu->fpr[4] = n_fpr_4;
        n_ps1_4 = v4;
        cpu->ps1[4] = n_ps1_4;
    }
    n_801C2CC4: {
        /* @nimbus pc=801C2CC4 word=C15F0000 op=lfs */
        cpu->pc = 0x801C2CC4u;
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
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2CC8: {
        /* @nimbus pc=801C2CC8 word=C19D0008 op=lfs */
        cpu->pc = 0x801C2CC8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2CCC: {
        /* @nimbus pc=801C2CCC word=EC000132 op=fmuls */
        cpu->pc = 0x801C2CCCu;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x4u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_31 = cpu->fpr[31];
    }
    n_801C2CD0: {
        /* @nimbus pc=801C2CD0 word=C041007C op=lfs */
        cpu->pc = 0x801C2CD0u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_2 = v4;
        cpu->fpr[2] = n_fpr_2;
        n_ps1_2 = v4;
        cpu->ps1[2] = n_ps1_2;
    }
    n_801C2CD4: {
        /* @nimbus pc=801C2CD4 word=ED0A07FA op=fmadds */
        cpu->pc = 0x801C2CD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_31;
        const f64 v3 = n_fpr_0;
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
    n_801C2CD8: {
        /* @nimbus pc=801C2CD8 word=C17D0000 op=lfs */
        cpu->pc = 0x801C2CD8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2CDC: {
        /* @nimbus pc=801C2CDC word=ED8C05F2 op=fmuls */
        cpu->pc = 0x801C2CDCu;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x17u);
    }
    n_801C2CE0: {
        /* @nimbus pc=801C2CE0 word=C0C100C8 op=lfs */
        cpu->pc = 0x801C2CE0u;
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
        const u32 v2 = (v1 + 0xC8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        cpu->fpr[6] = n_fpr_6;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801C2CE4: {
        /* @nimbus pc=801C2CE4 word=EDA700B2 op=fmuls */
        cpu->pc = 0x801C2CE4u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0x7u, 0x2u);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_28 = cpu->fpr[28];
    }
    n_801C2CE8: {
        /* @nimbus pc=801C2CE8 word=ED4B673A op=fmadds */
        cpu->pc = 0x801C2CE8u;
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
        const f64 v2 = n_fpr_28;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_26 = cpu->fpr[26];
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801C2CEC: {
        /* @nimbus pc=801C2CEC word=EDA66EB8 op=fmsubs */
        cpu->pc = 0x801C2CECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_6;
        const f64 v2 = n_fpr_26;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801C2CF0: {
        /* @nimbus pc=801C2CF0 word=EC08502A op=fadds */
        cpu->pc = 0x801C2CF0u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x8u, 0xAu);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2CF4: {
        /* @nimbus pc=801C2CF4 word=FD206A10 op=fabs */
        cpu->pc = 0x801C2CF4u;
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
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2CF8: {
        /* @nimbus pc=801C2CF8 word=EC004828 op=fsubs */
        cpu->pc = 0x801C2CF8u;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2CFC: {
        /* @nimbus pc=801C2CFC word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2CFCu;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2D00: {
        /* @nimbus pc=801C2D00 word=D01C0060 op=stfs */
        cpu->pc = 0x801C2D00u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x60u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2D04: {
        /* @nimbus pc=801C2D04 word=41800274 op=bc */
        cpu->pc = 0x801C2D04u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2D08: {
        /* @nimbus pc=801C2D08 word=C01F0008 op=lfs */
        cpu->pc = 0x801C2D08u;
        n_downcount -= 20;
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
    n_801C2D0C: {
        /* @nimbus pc=801C2D0C word=C19D0004 op=lfs */
        cpu->pc = 0x801C2D0Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2D10: {
        /* @nimbus pc=801C2D10 word=C3610080 op=lfs */
        cpu->pc = 0x801C2D10u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_27 = v4;
        cpu->fpr[27] = n_fpr_27;
        n_ps1_27 = v4;
        cpu->ps1[27] = n_ps1_27;
    }
    n_801C2D14: {
        /* @nimbus pc=801C2D14 word=C38100A8 op=lfs */
        cpu->pc = 0x801C2D14u;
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
        const u32 v2 = (v1 + 0xA8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_28 = v4;
        cpu->fpr[28] = n_fpr_28;
        n_ps1_28 = v4;
        cpu->ps1[28] = n_ps1_28;
    }
    n_801C2D18: {
        /* @nimbus pc=801C2D18 word=C0A100AC op=lfs */
        cpu->pc = 0x801C2D18u;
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
        const u32 v2 = (v1 + 0xACu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        cpu->fpr[5] = n_fpr_5;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_801C2D1C: {
        /* @nimbus pc=801C2D1C word=EDA706F2 op=fmuls */
        cpu->pc = 0x801C2D1Cu;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0x7u, 0x1Bu);
    }
    n_801C2D20: {
        /* @nimbus pc=801C2D20 word=C17F0000 op=lfs */
        cpu->pc = 0x801C2D20u;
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
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2D24: {
        /* @nimbus pc=801C2D24 word=EC000732 op=fmuls */
        cpu->pc = 0x801C2D24u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x1Cu);
    }
    n_801C2D28: {
        /* @nimbus pc=801C2D28 word=C15D0000 op=lfs */
        cpu->pc = 0x801C2D28u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2D2C: {
        /* @nimbus pc=801C2D2C word=ED8C0172 op=fmuls */
        cpu->pc = 0x801C2D2Cu;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x5u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_29 = cpu->fpr[29];
    }
    n_801C2D30: {
        /* @nimbus pc=801C2D30 word=C02100B0 op=lfs */
        cpu->pc = 0x801C2D30u;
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
        const u32 v2 = (v1 + 0xB0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_801C2D34: {
        /* @nimbus pc=801C2D34 word=ED0B077A op=fmadds */
        cpu->pc = 0x801C2D34u;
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
        const f64 v2 = n_fpr_29;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_24 = cpu->fpr[24];
        if (v5) {
            n_fpr_8 = v4;
            cpu->fpr[8] = n_fpr_8;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801C2D38: {
        /* @nimbus pc=801C2D38 word=EDA66E38 op=fmsubs */
        cpu->pc = 0x801C2D38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_6;
        const f64 v2 = n_fpr_24;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_1 = cpu->fpr[1];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_12 = cpu->fpr[12];
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801C2D3C: {
        /* @nimbus pc=801C2D3C word=ED4A607A op=fmadds */
        cpu->pc = 0x801C2D3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_1;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801C2D40: {
        /* @nimbus pc=801C2D40 word=EC08502A op=fadds */
        cpu->pc = 0x801C2D40u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x8u, 0xAu);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2D44: {
        /* @nimbus pc=801C2D44 word=FD206A10 op=fabs */
        cpu->pc = 0x801C2D44u;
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
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2D48: {
        /* @nimbus pc=801C2D48 word=EC004828 op=fsubs */
        cpu->pc = 0x801C2D48u;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2D4C: {
        /* @nimbus pc=801C2D4C word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2D4Cu;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2D50: {
        /* @nimbus pc=801C2D50 word=D01C0064 op=stfs */
        cpu->pc = 0x801C2D50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x64u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2D54: {
        /* @nimbus pc=801C2D54 word=41800224 op=bc */
        cpu->pc = 0x801C2D54u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2D58: {
        /* @nimbus pc=801C2D58 word=C01F0004 op=lfs */
        cpu->pc = 0x801C2D58u;
        n_downcount -= 22;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2D5C: {
        /* @nimbus pc=801C2D5C word=C16100A0 op=lfs */
        cpu->pc = 0x801C2D5Cu;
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
        const u32 v2 = (v1 + 0xA0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2D60: {
        /* @nimbus pc=801C2D60 word=C15F0000 op=lfs */
        cpu->pc = 0x801C2D60u;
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
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2D64: {
        /* @nimbus pc=801C2D64 word=EC0002F2 op=fmuls */
        cpu->pc = 0x801C2D64u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_5 = cpu->fpr[5];
        n_fpr_10 = cpu->fpr[10];
    }
    n_801C2D68: {
        /* @nimbus pc=801C2D68 word=C19D0008 op=lfs */
        cpu->pc = 0x801C2D68u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2D6C: {
        /* @nimbus pc=801C2D6C word=ED0A017A op=fmadds */
        cpu->pc = 0x801C2D6Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_5;
        const f64 v3 = n_fpr_0;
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
    n_801C2D70: {
        /* @nimbus pc=801C2D70 word=C1A10084 op=lfs */
        cpu->pc = 0x801C2D70u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2D74: {
        /* @nimbus pc=801C2D74 word=C3E100BC op=lfs */
        cpu->pc = 0x801C2D74u;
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
        const u32 v2 = (v1 + 0xBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_31 = v4;
        cpu->fpr[31] = n_fpr_31;
        n_ps1_31 = v4;
        cpu->ps1[31] = n_ps1_31;
    }
    n_801C2D78: {
        /* @nimbus pc=801C2D78 word=C13D0004 op=lfs */
        cpu->pc = 0x801C2D78u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2D7C: {
        /* @nimbus pc=801C2D7C word=EDA60372 op=fmuls */
        cpu->pc = 0x801C2D7Cu;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0x6u, 0xDu);
    }
    n_801C2D80: {
        /* @nimbus pc=801C2D80 word=C0E100CC op=lfs */
        cpu->pc = 0x801C2D80u;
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
        const u32 v2 = (v1 + 0xCCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801C2D84: {
        /* @nimbus pc=801C2D84 word=ED8C07F2 op=fmuls */
        cpu->pc = 0x801C2D84u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x1Fu);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2D88: {
        /* @nimbus pc=801C2D88 word=C3C10078 op=lfs */
        cpu->pc = 0x801C2D88u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_30 = v4;
        n_ps1_30 = v4;
        cpu->ps1[30] = n_ps1_30;
    }
    n_801C2D8C: {
        /* @nimbus pc=801C2D8C word=C0A100C0 op=lfs */
        cpu->pc = 0x801C2D8Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[30] = n_fpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        cpu->fpr[5] = n_fpr_5;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_801C2D90: {
        /* @nimbus pc=801C2D90 word=EDA76FB8 op=fmsubs */
        cpu->pc = 0x801C2D90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[30] = n_fpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        const f64 v2 = n_fpr_30;
        cpu->fpr[30] = n_fpr_30;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_5 = cpu->fpr[5];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_12 = cpu->fpr[12];
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801C2D94: {
        /* @nimbus pc=801C2D94 word=ED49617A op=fmadds */
        cpu->pc = 0x801C2D94u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_9;
        const f64 v2 = n_fpr_5;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801C2D98: {
        /* @nimbus pc=801C2D98 word=EC08502A op=fadds */
        cpu->pc = 0x801C2D98u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x8u, 0xAu);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2D9C: {
        /* @nimbus pc=801C2D9C word=FD206A10 op=fabs */
        cpu->pc = 0x801C2D9Cu;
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
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2DA0: {
        /* @nimbus pc=801C2DA0 word=EC004828 op=fsubs */
        cpu->pc = 0x801C2DA0u;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2DA4: {
        /* @nimbus pc=801C2DA4 word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2DA4u;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2DA8: {
        /* @nimbus pc=801C2DA8 word=D01C0068 op=stfs */
        cpu->pc = 0x801C2DA8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x68u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2DAC: {
        /* @nimbus pc=801C2DAC word=418001CC op=bc */
        cpu->pc = 0x801C2DACu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2DB0: {
        /* @nimbus pc=801C2DB0 word=C01F0004 op=lfs */
        cpu->pc = 0x801C2DB0u;
        n_downcount -= 18;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2DB4: {
        /* @nimbus pc=801C2DB4 word=C15F0000 op=lfs */
        cpu->pc = 0x801C2DB4u;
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
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2DB8: {
        /* @nimbus pc=801C2DB8 word=EC000132 op=fmuls */
        cpu->pc = 0x801C2DB8u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x4u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_1 = cpu->fpr[1];
        n_fpr_10 = cpu->fpr[10];
    }
    n_801C2DBC: {
        /* @nimbus pc=801C2DBC word=C19D0008 op=lfs */
        cpu->pc = 0x801C2DBCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2DC0: {
        /* @nimbus pc=801C2DC0 word=C1A10088 op=lfs */
        cpu->pc = 0x801C2DC0u;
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
        const u32 v2 = (v1 + 0x88u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2DC4: {
        /* @nimbus pc=801C2DC4 word=ED0A007A op=fmadds */
        cpu->pc = 0x801C2DC4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_1;
        const f64 v3 = n_fpr_0;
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
    n_801C2DC8: {
        /* @nimbus pc=801C2DC8 word=C08100B8 op=lfs */
        cpu->pc = 0x801C2DC8u;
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
        const u32 v2 = (v1 + 0xB8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_4 = v4;
        cpu->fpr[4] = n_fpr_4;
        n_ps1_4 = v4;
        cpu->ps1[4] = n_ps1_4;
    }
    n_801C2DCC: {
        /* @nimbus pc=801C2DCC word=C17D0000 op=lfs */
        cpu->pc = 0x801C2DCCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2DD0: {
        /* @nimbus pc=801C2DD0 word=EDA60372 op=fmuls */
        cpu->pc = 0x801C2DD0u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0x6u, 0xDu);
    }
    n_801C2DD4: {
        /* @nimbus pc=801C2DD4 word=ED8C0132 op=fmuls */
        cpu->pc = 0x801C2DD4u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x4u);
        n_fpr_5 = cpu->fpr[5];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2DD8: {
        /* @nimbus pc=801C2DD8 word=ED4B617A op=fmadds */
        cpu->pc = 0x801C2DD8u;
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
        const f64 v2 = n_fpr_5;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_2 = cpu->fpr[2];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801C2DDC: {
        /* @nimbus pc=801C2DDC word=EDA768B8 op=fmsubs */
        cpu->pc = 0x801C2DDCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        const f64 v2 = n_fpr_2;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801C2DE0: {
        /* @nimbus pc=801C2DE0 word=EC08502A op=fadds */
        cpu->pc = 0x801C2DE0u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x8u, 0xAu);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2DE4: {
        /* @nimbus pc=801C2DE4 word=FD206A10 op=fabs */
        cpu->pc = 0x801C2DE4u;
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
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2DE8: {
        /* @nimbus pc=801C2DE8 word=EC004828 op=fsubs */
        cpu->pc = 0x801C2DE8u;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2DEC: {
        /* @nimbus pc=801C2DEC word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2DECu;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801C2DF0: {
        /* @nimbus pc=801C2DF0 word=D01C006C op=stfs */
        cpu->pc = 0x801C2DF0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x6Cu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2DF4: {
        /* @nimbus pc=801C2DF4 word=41800184 op=bc */
        cpu->pc = 0x801C2DF4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2DF8: {
        /* @nimbus pc=801C2DF8 word=C19F0004 op=lfs */
        cpu->pc = 0x801C2DF8u;
        n_downcount -= 18;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C2DFC: {
        /* @nimbus pc=801C2DFC word=C01D0004 op=lfs */
        cpu->pc = 0x801C2DFCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801C2E00: {
        /* @nimbus pc=801C2E00 word=C1A1008C op=lfs */
        cpu->pc = 0x801C2E00u;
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
        const u32 v2 = (v1 + 0x8Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2E04: {
        /* @nimbus pc=801C2E04 word=ED8C0732 op=fmuls */
        cpu->pc = 0x801C2E04u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x1Cu);
    }
    n_801C2E08: {
        /* @nimbus pc=801C2E08 word=C13F0000 op=lfs */
        cpu->pc = 0x801C2E08u;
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
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801C2E0C: {
        /* @nimbus pc=801C2E0C word=EC000132 op=fmuls */
        cpu->pc = 0x801C2E0Cu;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x4u);
    }
    n_801C2E10: {
        /* @nimbus pc=801C2E10 word=C15D0000 op=lfs */
        cpu->pc = 0x801C2E10u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2E14: {
        /* @nimbus pc=801C2E14 word=EDA60372 op=fmuls */
        cpu->pc = 0x801C2E14u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0x6u, 0xDu);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_27 = cpu->fpr[27];
    }
    n_801C2E18: {
        /* @nimbus pc=801C2E18 word=C16100B4 op=lfs */
        cpu->pc = 0x801C2E18u;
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
        const u32 v2 = (v1 + 0xB4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2E1C: {
        /* @nimbus pc=801C2E1C word=EDA76EF8 op=fmsubs */
        cpu->pc = 0x801C2E1Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        const f64 v2 = n_fpr_27;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_31 = cpu->fpr[31];
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801C2E20: {
        /* @nimbus pc=801C2E20 word=ED4A07FA op=fmadds */
        cpu->pc = 0x801C2E20u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_31;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_9 = cpu->fpr[9];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801C2E24: {
        /* @nimbus pc=801C2E24 word=ED0962FA op=fmadds */
        cpu->pc = 0x801C2E24u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_9;
        const f64 v2 = n_fpr_11;
        const f64 v3 = n_fpr_12;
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
    n_801C2E28: {
        /* @nimbus pc=801C2E28 word=EC08502A op=fadds */
        cpu->pc = 0x801C2E28u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x8u, 0xAu);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2E2C: {
        /* @nimbus pc=801C2E2C word=FD206A10 op=fabs */
        cpu->pc = 0x801C2E2Cu;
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
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[9] = n_fpr_9;
    }
    n_801C2E30: {
        /* @nimbus pc=801C2E30 word=EC004828 op=fsubs */
        cpu->pc = 0x801C2E30u;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
    }
    n_801C2E34: {
        /* @nimbus pc=801C2E34 word=FC001800 op=fcmpu */
        cpu->pc = 0x801C2E34u;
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
        const f64 v2 = n_fpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_2 = cpu->fpr[2];
        n_fpr_3 = cpu->fpr[3];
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
    n_801C2E38: {
        /* @nimbus pc=801C2E38 word=D01C0070 op=stfs */
        cpu->pc = 0x801C2E38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x70u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2E3C: {
        /* @nimbus pc=801C2E3C word=4180013C op=bc */
        cpu->pc = 0x801C2E3Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_801C2F78;
        }
    }
    n_801C2E40: {
        /* @nimbus pc=801C2E40 word=38000001 op=addi */
        cpu->pc = 0x801C2E40u;
        n_downcount -= 78;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_801C2E44: {
        /* @nimbus pc=801C2E44 word=D3DC0080 op=stfs */
        cpu->pc = 0x801C2E44u;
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
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x80u);
        const f64 v3 = n_fpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2E48: {
        /* @nimbus pc=801C2E48 word=901C0034 op=stw */
        cpu->pc = 0x801C2E48u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x34u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C2E4C: {
        /* @nimbus pc=801C2E4C word=393C0080 op=addi */
        cpu->pc = 0x801C2E4Cu;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x80u);
        n_gpr_9 = v1;
    }
    n_801C2E50: {
        /* @nimbus pc=801C2E50 word=D0490004 op=stfs */
        cpu->pc = 0x801C2E50u;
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
        const u32 v2 = (v1 + 0x4u);
        const f64 v3 = n_fpr_2;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2E54: {
        /* @nimbus pc=801C2E54 word=3D608034 op=addis */
        cpu->pc = 0x801C2E54u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_11 = v0;
    }
    n_801C2E58: {
        /* @nimbus pc=801C2E58 word=38600001 op=addi */
        cpu->pc = 0x801C2E58u;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801C2E5C: {
        /* @nimbus pc=801C2E5C word=C1A10080 op=lfs */
        cpu->pc = 0x801C2E5Cu;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x80u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2E60: {
        /* @nimbus pc=801C2E60 word=D069000C op=stfs */
        cpu->pc = 0x801C2E60u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_3;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2E64: {
        /* @nimbus pc=801C2E64 word=D1A90008 op=stfs */
        cpu->pc = 0x801C2E64u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2E68: {
        /* @nimbus pc=801C2E68 word=C0010084 op=lfs */
        cpu->pc = 0x801C2E68u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x84u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2E6C: {
        /* @nimbus pc=801C2E6C word=D0090010 op=stfs */
        cpu->pc = 0x801C2E6Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2E70: {
        /* @nimbus pc=801C2E70 word=C1A10088 op=lfs */
        cpu->pc = 0x801C2E70u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x88u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2E74: {
        /* @nimbus pc=801C2E74 word=D1A90014 op=stfs */
        cpu->pc = 0x801C2E74u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0x14u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2E78: {
        /* @nimbus pc=801C2E78 word=C181008C op=lfs */
        cpu->pc = 0x801C2E78u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C2E7C: {
        /* @nimbus pc=801C2E7C word=D069001C op=stfs */
        cpu->pc = 0x801C2E7Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_3;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2E80: {
        /* @nimbus pc=801C2E80 word=D1890018 op=stfs */
        cpu->pc = 0x801C2E80u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2E84: {
        /* @nimbus pc=801C2E84 word=C0010090 op=lfs */
        cpu->pc = 0x801C2E84u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x90u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2E88: {
        /* @nimbus pc=801C2E88 word=D0090020 op=stfs */
        cpu->pc = 0x801C2E88u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2E8C: {
        /* @nimbus pc=801C2E8C word=C1A10094 op=lfs */
        cpu->pc = 0x801C2E8Cu;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x94u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2E90: {
        /* @nimbus pc=801C2E90 word=D1A90024 op=stfs */
        cpu->pc = 0x801C2E90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0x24u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2E94: {
        /* @nimbus pc=801C2E94 word=C0010098 op=lfs */
        cpu->pc = 0x801C2E94u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x98u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2E98: {
        /* @nimbus pc=801C2E98 word=D0690038 op=stfs */
        cpu->pc = 0x801C2E98u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_3;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2E9C: {
        /* @nimbus pc=801C2E9C word=D0090028 op=stfs */
        cpu->pc = 0x801C2E9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x28u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2EA0: {
        /* @nimbus pc=801C2EA0 word=D069002C op=stfs */
        cpu->pc = 0x801C2EA0u;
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
        const u32 v2 = (v1 + 0x2Cu);
        const f64 v3 = n_fpr_3;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2EA4: {
        /* @nimbus pc=801C2EA4 word=D0690030 op=stfs */
        cpu->pc = 0x801C2EA4u;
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
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_3;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2EA8: {
        /* @nimbus pc=801C2EA8 word=D0690034 op=stfs */
        cpu->pc = 0x801C2EA8u;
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
        const u32 v2 = (v1 + 0x34u);
        const f64 v3 = n_fpr_3;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2EAC: {
        /* @nimbus pc=801C2EAC word=C00B1904 op=lfs */
        cpu->pc = 0x801C2EACu;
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
        const u32 v1 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v2 = (v1 + 0x1904u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2EB0: {
        /* @nimbus pc=801C2EB0 word=D009003C op=stfs */
        cpu->pc = 0x801C2EB0u;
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
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2EB4: {
        /* @nimbus pc=801C2EB4 word=C1010068 op=lfs */
        cpu->pc = 0x801C2EB4u;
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
        const u32 v2 = (v1 + 0x68u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801C2EB8: {
        /* @nimbus pc=801C2EB8 word=C0C1006C op=lfs */
        cpu->pc = 0x801C2EB8u;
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
        const u32 v2 = (v1 + 0x6Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        cpu->fpr[6] = n_fpr_6;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801C2EBC: {
        /* @nimbus pc=801C2EBC word=C1410038 op=lfs */
        cpu->pc = 0x801C2EBCu;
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
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801C2EC0: {
        /* @nimbus pc=801C2EC0 word=C001003C op=lfs */
        cpu->pc = 0x801C2EC0u;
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
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2EC4: {
        /* @nimbus pc=801C2EC4 word=C0E10070 op=lfs */
        cpu->pc = 0x801C2EC4u;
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
        const u32 v2 = (v1 + 0x70u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801C2EC8: {
        /* @nimbus pc=801C2EC8 word=ED4A0232 op=fmuls */
        cpu->pc = 0x801C2EC8u;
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
        nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x8u);
    }
    n_801C2ECC: {
        /* @nimbus pc=801C2ECC word=C1A10040 op=lfs */
        cpu->pc = 0x801C2ECCu;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2ED0: {
        /* @nimbus pc=801C2ED0 word=EC0001B2 op=fmuls */
        cpu->pc = 0x801C2ED0u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x6u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801C2ED4: {
        /* @nimbus pc=801C2ED4 word=D00100DC op=stfs */
        cpu->pc = 0x801C2ED4u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2ED8: {
        /* @nimbus pc=801C2ED8 word=EDAD01F2 op=fmuls */
        cpu->pc = 0x801C2ED8u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x7u);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2EDC: {
        /* @nimbus pc=801C2EDC word=D14100D8 op=stfs */
        cpu->pc = 0x801C2EDCu;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2EE0: {
        /* @nimbus pc=801C2EE0 word=D1A100E0 op=stfs */
        cpu->pc = 0x801C2EE0u;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2EE4: {
        /* @nimbus pc=801C2EE4 word=C001004C op=lfs */
        cpu->pc = 0x801C2EE4u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2EE8: {
        /* @nimbus pc=801C2EE8 word=C1A10050 op=lfs */
        cpu->pc = 0x801C2EE8u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2EEC: {
        /* @nimbus pc=801C2EEC word=C18C0004 op=lfs */
        cpu->pc = 0x801C2EECu;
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
    n_801C2EF0: {
        /* @nimbus pc=801C2EF0 word=EC0001B2 op=fmuls */
        cpu->pc = 0x801C2EF0u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x6u);
    }
    n_801C2EF4: {
        /* @nimbus pc=801C2EF4 word=C12C0008 op=lfs */
        cpu->pc = 0x801C2EF4u;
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
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801C2EF8: {
        /* @nimbus pc=801C2EF8 word=EDAD01F2 op=fmuls */
        cpu->pc = 0x801C2EF8u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x7u);
    }
    n_801C2EFC: {
        /* @nimbus pc=801C2EFC word=C1610048 op=lfs */
        cpu->pc = 0x801C2EFCu;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801C2F00: {
        /* @nimbus pc=801C2F00 word=ED4A602A op=fadds */
        cpu->pc = 0x801C2F00u;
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
        n_fpr_0 = cpu->fpr[0];
    }
    n_801C2F04: {
        /* @nimbus pc=801C2F04 word=D00100DC op=stfs */
        cpu->pc = 0x801C2F04u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2F08: {
        /* @nimbus pc=801C2F08 word=ED4A482A op=fadds */
        cpu->pc = 0x801C2F08u;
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
        nimbus_ppc_fadds(cpu, 0xAu, 0xAu, 0x9u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2F0C: {
        /* @nimbus pc=801C2F0C word=D1A100E0 op=stfs */
        cpu->pc = 0x801C2F0Cu;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2F10: {
        /* @nimbus pc=801C2F10 word=ED6B0232 op=fmuls */
        cpu->pc = 0x801C2F10u;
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
        n_fpr_11 = cpu->fpr[11];
    }
    n_801C2F14: {
        /* @nimbus pc=801C2F14 word=C0010058 op=lfs */
        cpu->pc = 0x801C2F14u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801C2F18: {
        /* @nimbus pc=801C2F18 word=D16100D8 op=stfs */
        cpu->pc = 0x801C2F18u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2F1C: {
        /* @nimbus pc=801C2F1C word=C1A1005C op=lfs */
        cpu->pc = 0x801C2F1Cu;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801C2F20: {
        /* @nimbus pc=801C2F20 word=EC000232 op=fmuls */
        cpu->pc = 0x801C2F20u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
    }
    n_801C2F24: {
        /* @nimbus pc=801C2F24 word=C1810060 op=lfs */
        cpu->pc = 0x801C2F24u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C2F28: {
        /* @nimbus pc=801C2F28 word=C12C0004 op=lfs */
        cpu->pc = 0x801C2F28u;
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
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801C2F2C: {
        /* @nimbus pc=801C2F2C word=EDAD01B2 op=fmuls */
        cpu->pc = 0x801C2F2Cu;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x6u);
    }
    n_801C2F30: {
        /* @nimbus pc=801C2F30 word=C10C0008 op=lfs */
        cpu->pc = 0x801C2F30u;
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
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801C2F34: {
        /* @nimbus pc=801C2F34 word=ED8C01F2 op=fmuls */
        cpu->pc = 0x801C2F34u;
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
        n_fpr_0 = cpu->fpr[0];
    }
    n_801C2F38: {
        /* @nimbus pc=801C2F38 word=D00100D8 op=stfs */
        cpu->pc = 0x801C2F38u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2F3C: {
        /* @nimbus pc=801C2F3C word=ED6B482A op=fadds */
        cpu->pc = 0x801C2F3Cu;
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
        nimbus_ppc_fadds(cpu, 0xBu, 0xBu, 0x9u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801C2F40: {
        /* @nimbus pc=801C2F40 word=D1A100DC op=stfs */
        cpu->pc = 0x801C2F40u;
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
        const u32 v2 = (v1 + 0xDCu);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2F44: {
        /* @nimbus pc=801C2F44 word=ED6B402A op=fadds */
        cpu->pc = 0x801C2F44u;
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
        nimbus_ppc_fadds(cpu, 0xBu, 0xBu, 0x8u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801C2F48: {
        /* @nimbus pc=801C2F48 word=D18100E0 op=stfs */
        cpu->pc = 0x801C2F48u;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2F4C: {
        /* @nimbus pc=801C2F4C word=C1AC0004 op=lfs */
        cpu->pc = 0x801C2F4Cu;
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
    n_801C2F50: {
        /* @nimbus pc=801C2F50 word=C18C0008 op=lfs */
        cpu->pc = 0x801C2F50u;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801C2F54: {
        /* @nimbus pc=801C2F54 word=EC00682A op=fadds */
        cpu->pc = 0x801C2F54u;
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
        n_fpr_10 = cpu->fpr[10];
    }
    n_801C2F58: {
        /* @nimbus pc=801C2F58 word=D1490030 op=stfs */
        cpu->pc = 0x801C2F58u;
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2F5C: {
        /* @nimbus pc=801C2F5C word=EC00602A op=fadds */
        cpu->pc = 0x801C2F5Cu;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_11 = cpu->fpr[11];
    }
    n_801C2F60: {
        /* @nimbus pc=801C2F60 word=D1690034 op=stfs */
        cpu->pc = 0x801C2F60u;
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2F64: {
        /* @nimbus pc=801C2F64 word=D0090038 op=stfs */
        cpu->pc = 0x801C2F64u;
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
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801C2F68: {
        /* @nimbus pc=801C2F68 word=801C002C op=lwz */
        cpu->pc = 0x801C2F68u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x2Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801C2F6C: {
        /* @nimbus pc=801C2F6C word=60000008 op=ori */
        cpu->pc = 0x801C2F6Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (v0 | 0x8u);
        n_gpr_0 = v1;
    }
    n_801C2F70: {
        /* @nimbus pc=801C2F70 word=901C002C op=stw */
        cpu->pc = 0x801C2F70u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x2Cu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801C2F74: {
        /* @nimbus pc=801C2F74 word=48000008 op=b */
        cpu->pc = 0x801C2F74u;
        goto n_801C2F7C;
    }
    n_801C2F78: {
        /* @nimbus pc=801C2F78 word=38600000 op=addi */
        cpu->pc = 0x801C2F78u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801C2F7C: {
        /* @nimbus pc=801C2F7C word=BB410108 op=lmw */
        cpu->pc = 0x801C2F7Cu;
        n_downcount -= 31;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x108u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_26 = v2;
        cpu->gpr[26] = n_gpr_26;
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_27 = v3;
        cpu->gpr[27] = n_gpr_27;
        u64 n_tx_v4;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        n_gpr_28 = v4;
        cpu->gpr[28] = n_gpr_28;
        u64 n_tx_v5;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, &n_tx_v5)) return;
        const u32 v5 = (u32)n_tx_v5;
        n_gpr_29 = v5;
        cpu->gpr[29] = n_gpr_29;
        u64 n_tx_v6;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x10u), 4u, &n_tx_v6)) return;
        const u32 v6 = (u32)n_tx_v6;
        n_gpr_30 = v6;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v7;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x14u), 4u, &n_tx_v7)) return;
        const u32 v7 = (u32)n_tx_v7;
        n_gpr_31 = v7;
        cpu->gpr[31] = n_gpr_31;
    }
    n_801C2F80: {
        /* @nimbus pc=801C2F80 word=C9C10120 op=lfd */
        cpu->pc = 0x801C2F80u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x120u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_14 = nimbus_f64_from_bits(v3);
        cpu->fpr[14] = n_fpr_14;
    }
    n_801C2F84: {
        /* @nimbus pc=801C2F84 word=C9E10128 op=lfd */
        cpu->pc = 0x801C2F84u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x128u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_15 = nimbus_f64_from_bits(v3);
        cpu->fpr[15] = n_fpr_15;
    }
    n_801C2F88: {
        /* @nimbus pc=801C2F88 word=CA010130 op=lfd */
        cpu->pc = 0x801C2F88u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x130u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_16 = nimbus_f64_from_bits(v3);
        cpu->fpr[16] = n_fpr_16;
    }
    n_801C2F8C: {
        /* @nimbus pc=801C2F8C word=CA210138 op=lfd */
        cpu->pc = 0x801C2F8Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x138u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_17 = nimbus_f64_from_bits(v3);
        cpu->fpr[17] = n_fpr_17;
    }
    n_801C2F90: {
        /* @nimbus pc=801C2F90 word=CA410140 op=lfd */
        cpu->pc = 0x801C2F90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x140u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_18 = nimbus_f64_from_bits(v3);
        cpu->fpr[18] = n_fpr_18;
    }
    n_801C2F94: {
        /* @nimbus pc=801C2F94 word=CA610148 op=lfd */
        cpu->pc = 0x801C2F94u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x148u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_19 = nimbus_f64_from_bits(v3);
        cpu->fpr[19] = n_fpr_19;
    }
    n_801C2F98: {
        /* @nimbus pc=801C2F98 word=CA810150 op=lfd */
        cpu->pc = 0x801C2F98u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x150u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_20 = nimbus_f64_from_bits(v3);
        cpu->fpr[20] = n_fpr_20;
    }
    n_801C2F9C: {
        /* @nimbus pc=801C2F9C word=CAA10158 op=lfd */
        cpu->pc = 0x801C2F9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x158u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_21 = nimbus_f64_from_bits(v3);
        cpu->fpr[21] = n_fpr_21;
    }
    n_801C2FA0: {
        /* @nimbus pc=801C2FA0 word=CAC10160 op=lfd */
        cpu->pc = 0x801C2FA0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x160u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_22 = nimbus_f64_from_bits(v3);
        cpu->fpr[22] = n_fpr_22;
    }
    n_801C2FA4: {
        /* @nimbus pc=801C2FA4 word=CAE10168 op=lfd */
        cpu->pc = 0x801C2FA4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x168u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_23 = nimbus_f64_from_bits(v3);
        cpu->fpr[23] = n_fpr_23;
    }
    n_801C2FA8: {
        /* @nimbus pc=801C2FA8 word=CB010170 op=lfd */
        cpu->pc = 0x801C2FA8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x170u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_24 = nimbus_f64_from_bits(v3);
        cpu->fpr[24] = n_fpr_24;
    }
    n_801C2FAC: {
        /* @nimbus pc=801C2FAC word=CB210178 op=lfd */
        cpu->pc = 0x801C2FACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x178u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_25 = nimbus_f64_from_bits(v3);
        cpu->fpr[25] = n_fpr_25;
    }
    n_801C2FB0: {
        /* @nimbus pc=801C2FB0 word=CB410180 op=lfd */
        cpu->pc = 0x801C2FB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x180u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_26 = nimbus_f64_from_bits(v3);
        cpu->fpr[26] = n_fpr_26;
    }
    n_801C2FB4: {
        /* @nimbus pc=801C2FB4 word=CB610188 op=lfd */
        cpu->pc = 0x801C2FB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x188u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_27 = nimbus_f64_from_bits(v3);
        cpu->fpr[27] = n_fpr_27;
    }
    n_801C2FB8: {
        /* @nimbus pc=801C2FB8 word=CB810190 op=lfd */
        cpu->pc = 0x801C2FB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x190u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_28 = nimbus_f64_from_bits(v3);
        cpu->fpr[28] = n_fpr_28;
    }
    n_801C2FBC: {
        /* @nimbus pc=801C2FBC word=CBA10198 op=lfd */
        cpu->pc = 0x801C2FBCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x198u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_29 = nimbus_f64_from_bits(v3);
        cpu->fpr[29] = n_fpr_29;
    }
    n_801C2FC0: {
        /* @nimbus pc=801C2FC0 word=CBC101A0 op=lfd */
        cpu->pc = 0x801C2FC0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x1A0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_30 = nimbus_f64_from_bits(v3);
        cpu->fpr[30] = n_fpr_30;
    }
    n_801C2FC4: {
        /* @nimbus pc=801C2FC4 word=CBE101A8 op=lfd */
        cpu->pc = 0x801C2FC4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x1A8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_31 = nimbus_f64_from_bits(v3);
        cpu->fpr[31] = n_fpr_31;
    }
    n_801C2FC8: {
        /* @nimbus pc=801C2FC8 word=382101B0 op=addi */
        cpu->pc = 0x801C2FC8u;
        const u32 v0 = n_gpr_1;
        cpu->gpr[1] = n_gpr_1;
        const u32 v1 = (v0 + 0x1B0u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_801C2FCC: {
        /* @nimbus pc=801C2FCC word=4E800020 op=bclr */
        cpu->pc = 0x801C2FCCu;
        const u32 v0 = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            return;
        }
    }
    cpu->pc = 0x801C2FD0u;
    cpu->downcount = n_downcount;
    return;
}

void func_801C24D4(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x801C24D4u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801C24D4_base(cpu);
        return;
    }
    nimbus_hand_br_func_801C24D4(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801C24D4_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

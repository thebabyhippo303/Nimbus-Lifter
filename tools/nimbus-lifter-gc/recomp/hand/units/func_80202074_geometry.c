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

/* Nimbus 0.1.0; options bbd1ea0e760c5a9b8d9743a4b1d1afbaeb1a28f8f39f557b0d905220551ef3b9. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_80202074(NimbusCPU *cpu) {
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
    u32 n_gpr_27 = cpu->gpr[27];
    u32 n_gpr_28 = cpu->gpr[28];
    u32 n_gpr_29 = cpu->gpr[29];
    u32 n_gpr_30 = cpu->gpr[30];
    u32 n_gpr_31 = cpu->gpr[31];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_7 = cpu->fpr[7];
    f64 n_fpr_8 = cpu->fpr[8];
    f64 n_fpr_9 = cpu->fpr[9];
    f64 n_fpr_10 = cpu->fpr[10];
    f64 n_fpr_11 = cpu->fpr[11];
    f64 n_fpr_12 = cpu->fpr[12];
    f64 n_fpr_13 = cpu->fpr[13];
    f64 n_ps1_0 = cpu->ps1[0];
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
    u32 n_lr = cpu->lr;
    u32 n_ctr = cpu->ctr;
    s64 n_downcount = cpu->downcount;
    switch (cpu->pc) {
        case 0x80202074u: goto n_80202074;
        case 0x80202078u: goto n_80202078;
        case 0x8020207Cu: goto n_8020207C;
        case 0x80202080u: goto n_80202080;
        case 0x80202084u: goto n_80202084;
        case 0x80202088u: goto n_80202088;
        case 0x8020208Cu: goto n_8020208C;
        case 0x80202090u: goto n_80202090;
        case 0x80202094u: goto n_80202094;
        case 0x80202098u: goto n_80202098;
        case 0x8020209Cu: goto n_8020209C;
        case 0x802020A0u: goto n_802020A0;
        case 0x802020A4u: goto n_802020A4;
        case 0x802020A8u: goto n_802020A8;
        case 0x802020ACu: goto n_802020AC;
        case 0x802020B0u: goto n_802020B0;
        case 0x802020B4u: goto n_802020B4;
        case 0x802020B8u: goto n_802020B8;
        case 0x802020BCu: goto n_802020BC;
        case 0x802020C0u: goto n_802020C0;
        case 0x802020C4u: goto n_802020C4;
        case 0x802020C8u: goto n_802020C8;
        case 0x802020CCu: goto n_802020CC;
        case 0x802020D0u: goto n_802020D0;
        case 0x802020D4u: goto n_802020D4;
        case 0x802020D8u: goto n_802020D8;
        case 0x802020DCu: goto n_802020DC;
        case 0x802020E0u: goto n_802020E0;
        case 0x802020E4u: goto n_802020E4;
        case 0x802020E8u: goto n_802020E8;
        case 0x802020ECu: goto n_802020EC;
        case 0x802020F0u: goto n_802020F0;
        case 0x802020F4u: goto n_802020F4;
        case 0x802020F8u: goto n_802020F8;
        case 0x802020FCu: goto n_802020FC;
        case 0x80202100u: goto n_80202100;
        case 0x80202104u: goto n_80202104;
        case 0x80202108u: goto n_80202108;
        case 0x8020210Cu: goto n_8020210C;
        case 0x80202110u: goto n_80202110;
        case 0x80202114u: goto n_80202114;
        case 0x80202118u: goto n_80202118;
        case 0x8020211Cu: goto n_8020211C;
        case 0x80202120u: goto n_80202120;
        case 0x80202124u: goto n_80202124;
        case 0x80202128u: goto n_80202128;
        case 0x8020212Cu: goto n_8020212C;
        case 0x80202130u: goto n_80202130;
        case 0x80202134u: goto n_80202134;
        case 0x80202138u: goto n_80202138;
        case 0x8020213Cu: goto n_8020213C;
        case 0x80202140u: goto n_80202140;
        case 0x80202144u: goto n_80202144;
        case 0x80202148u: goto n_80202148;
        case 0x8020214Cu: goto n_8020214C;
        case 0x80202150u: goto n_80202150;
        case 0x80202154u: goto n_80202154;
        case 0x80202158u: goto n_80202158;
        case 0x8020215Cu: goto n_8020215C;
        case 0x80202160u: goto n_80202160;
        case 0x80202164u: goto n_80202164;
        case 0x80202168u: goto n_80202168;
        case 0x8020216Cu: goto n_8020216C;
        case 0x80202170u: goto n_80202170;
        case 0x80202174u: goto n_80202174;
        case 0x80202178u: goto n_80202178;
        case 0x8020217Cu: goto n_8020217C;
        case 0x80202180u: goto n_80202180;
        case 0x80202184u: goto n_80202184;
        case 0x80202188u: goto n_80202188;
        case 0x8020218Cu: goto n_8020218C;
        case 0x80202190u: goto n_80202190;
        case 0x80202194u: goto n_80202194;
        case 0x80202198u: goto n_80202198;
        case 0x8020219Cu: goto n_8020219C;
        case 0x802021A0u: goto n_802021A0;
        case 0x802021A4u: goto n_802021A4;
        case 0x802021A8u: goto n_802021A8;
        case 0x802021ACu: goto n_802021AC;
        case 0x802021B0u: goto n_802021B0;
        case 0x802021B4u: goto n_802021B4;
        case 0x802021B8u: goto n_802021B8;
        case 0x802021BCu: goto n_802021BC;
        case 0x802021C0u: goto n_802021C0;
        case 0x802021C4u: goto n_802021C4;
        case 0x802021C8u: goto n_802021C8;
        case 0x802021CCu: goto n_802021CC;
        case 0x802021D0u: goto n_802021D0;
        case 0x802021D4u: goto n_802021D4;
        case 0x802021D8u: goto n_802021D8;
        case 0x802021DCu: goto n_802021DC;
        case 0x802021E0u: goto n_802021E0;
        case 0x802021E4u: goto n_802021E4;
        case 0x802021E8u: goto n_802021E8;
        case 0x802021ECu: goto n_802021EC;
        case 0x802021F0u: goto n_802021F0;
        case 0x802021F4u: goto n_802021F4;
        case 0x802021F8u: goto n_802021F8;
        case 0x802021FCu: goto n_802021FC;
        case 0x80202200u: goto n_80202200;
        case 0x80202204u: goto n_80202204;
        case 0x80202208u: goto n_80202208;
        case 0x8020220Cu: goto n_8020220C;
        case 0x80202210u: goto n_80202210;
        case 0x80202214u: goto n_80202214;
        case 0x80202218u: goto n_80202218;
        case 0x8020221Cu: goto n_8020221C;
        case 0x80202220u: goto n_80202220;
        case 0x80202224u: goto n_80202224;
        case 0x80202228u: goto n_80202228;
        case 0x8020222Cu: goto n_8020222C;
        case 0x80202230u: goto n_80202230;
        case 0x80202234u: goto n_80202234;
        case 0x80202238u: goto n_80202238;
        case 0x8020223Cu: goto n_8020223C;
        case 0x80202240u: goto n_80202240;
        case 0x80202244u: goto n_80202244;
        case 0x80202248u: goto n_80202248;
        case 0x8020224Cu: goto n_8020224C;
        case 0x80202250u: goto n_80202250;
        case 0x80202254u: goto n_80202254;
        case 0x80202258u: goto n_80202258;
        case 0x8020225Cu: goto n_8020225C;
        case 0x80202260u: goto n_80202260;
        case 0x80202264u: goto n_80202264;
        case 0x80202268u: goto n_80202268;
        case 0x8020226Cu: goto n_8020226C;
        case 0x80202270u: goto n_80202270;
        case 0x80202274u: goto n_80202274;
        case 0x80202278u: goto n_80202278;
        case 0x8020227Cu: goto n_8020227C;
        case 0x80202280u: goto n_80202280;
        case 0x80202284u: goto n_80202284;
        case 0x80202288u: goto n_80202288;
        case 0x8020228Cu: goto n_8020228C;
        case 0x80202290u: goto n_80202290;
        case 0x80202294u: goto n_80202294;
        case 0x80202298u: goto n_80202298;
        case 0x8020229Cu: goto n_8020229C;
        case 0x802022A0u: goto n_802022A0;
        case 0x802022A4u: goto n_802022A4;
        case 0x802022A8u: goto n_802022A8;
        case 0x802022ACu: goto n_802022AC;
        case 0x802022B0u: goto n_802022B0;
        case 0x802022B4u: goto n_802022B4;
        case 0x802022B8u: goto n_802022B8;
        case 0x802022BCu: goto n_802022BC;
        case 0x802022C0u: goto n_802022C0;
        case 0x802022C4u: goto n_802022C4;
        case 0x802022C8u: goto n_802022C8;
        case 0x802022CCu: goto n_802022CC;
        case 0x802022D0u: goto n_802022D0;
        case 0x802022D4u: goto n_802022D4;
        case 0x802022D8u: goto n_802022D8;
        case 0x802022DCu: goto n_802022DC;
        case 0x802022E0u: goto n_802022E0;
        case 0x802022E4u: goto n_802022E4;
        case 0x802022E8u: goto n_802022E8;
        case 0x802022ECu: goto n_802022EC;
        case 0x802022F0u: goto n_802022F0;
        case 0x802022F4u: goto n_802022F4;
        case 0x802022F8u: goto n_802022F8;
        case 0x802022FCu: goto n_802022FC;
        case 0x80202300u: goto n_80202300;
        case 0x80202304u: goto n_80202304;
        case 0x80202308u: goto n_80202308;
        case 0x8020230Cu: goto n_8020230C;
        case 0x80202310u: goto n_80202310;
        case 0x80202314u: goto n_80202314;
        case 0x80202318u: goto n_80202318;
        case 0x8020231Cu: goto n_8020231C;
        case 0x80202320u: goto n_80202320;
        case 0x80202324u: goto n_80202324;
        case 0x80202328u: goto n_80202328;
        case 0x8020232Cu: goto n_8020232C;
        case 0x80202330u: goto n_80202330;
        case 0x80202334u: goto n_80202334;
        case 0x80202338u: goto n_80202338;
        case 0x8020233Cu: goto n_8020233C;
        case 0x80202340u: goto n_80202340;
        case 0x80202344u: goto n_80202344;
        case 0x80202348u: goto n_80202348;
        case 0x8020234Cu: goto n_8020234C;
        case 0x80202350u: goto n_80202350;
        case 0x80202354u: goto n_80202354;
        case 0x80202358u: goto n_80202358;
        case 0x8020235Cu: goto n_8020235C;
        case 0x80202360u: goto n_80202360;
        case 0x80202364u: goto n_80202364;
        case 0x80202368u: goto n_80202368;
        case 0x8020236Cu: goto n_8020236C;
        case 0x80202370u: goto n_80202370;
        case 0x80202374u: goto n_80202374;
        case 0x80202378u: goto n_80202378;
        case 0x8020237Cu: goto n_8020237C;
        case 0x80202380u: goto n_80202380;
        case 0x80202384u: goto n_80202384;
        case 0x80202388u: goto n_80202388;
        case 0x8020238Cu: goto n_8020238C;
        case 0x80202390u: goto n_80202390;
        case 0x80202394u: goto n_80202394;
        case 0x80202398u: goto n_80202398;
        case 0x8020239Cu: goto n_8020239C;
        case 0x802023A0u: goto n_802023A0;
        case 0x802023A4u: goto n_802023A4;
        case 0x802023A8u: goto n_802023A8;
        case 0x802023ACu: goto n_802023AC;
        case 0x802023B0u: goto n_802023B0;
        case 0x802023B4u: goto n_802023B4;
        case 0x802023B8u: goto n_802023B8;
        case 0x802023BCu: goto n_802023BC;
        case 0x802023C0u: goto n_802023C0;
        case 0x802023C4u: goto n_802023C4;
        case 0x802023C8u: goto n_802023C8;
        case 0x802023CCu: goto n_802023CC;
        case 0x802023D0u: goto n_802023D0;
        case 0x802023D4u: goto n_802023D4;
        case 0x802023D8u: goto n_802023D8;
        case 0x802023DCu: goto n_802023DC;
        case 0x802023E0u: goto n_802023E0;
        case 0x802023E4u: goto n_802023E4;
        case 0x802023E8u: goto n_802023E8;
        case 0x802023ECu: goto n_802023EC;
        case 0x802023F0u: goto n_802023F0;
        case 0x802023F4u: goto n_802023F4;
        case 0x802023F8u: goto n_802023F8;
        case 0x802023FCu: goto n_802023FC;
        case 0x80202400u: goto n_80202400;
        case 0x80202404u: goto n_80202404;
        case 0x80202408u: goto n_80202408;
        case 0x8020240Cu: goto n_8020240C;
        case 0x80202410u: goto n_80202410;
        case 0x80202414u: goto n_80202414;
        case 0x80202418u: goto n_80202418;
        case 0x8020241Cu: goto n_8020241C;
        case 0x80202420u: goto n_80202420;
        case 0x80202424u: goto n_80202424;
        case 0x80202428u: goto n_80202428;
        case 0x8020242Cu: goto n_8020242C;
        case 0x80202430u: goto n_80202430;
        case 0x80202434u: goto n_80202434;
        case 0x80202438u: goto n_80202438;
        case 0x8020243Cu: goto n_8020243C;
        case 0x80202440u: goto n_80202440;
        case 0x80202444u: goto n_80202444;
        case 0x80202448u: goto n_80202448;
        case 0x8020244Cu: goto n_8020244C;
        case 0x80202450u: goto n_80202450;
        case 0x80202454u: goto n_80202454;
        case 0x80202458u: goto n_80202458;
        case 0x8020245Cu: goto n_8020245C;
        case 0x80202460u: goto n_80202460;
        case 0x80202464u: goto n_80202464;
        case 0x80202468u: goto n_80202468;
        case 0x8020246Cu: goto n_8020246C;
        case 0x80202470u: goto n_80202470;
        case 0x80202474u: goto n_80202474;
        case 0x80202478u: goto n_80202478;
        case 0x8020247Cu: goto n_8020247C;
        case 0x80202480u: goto n_80202480;
        case 0x80202484u: goto n_80202484;
        case 0x80202488u: goto n_80202488;
        case 0x8020248Cu: goto n_8020248C;
        case 0x80202490u: goto n_80202490;
        case 0x80202494u: goto n_80202494;
        case 0x80202498u: goto n_80202498;
        case 0x8020249Cu: goto n_8020249C;
        case 0x802024A0u: goto n_802024A0;
        case 0x802024A4u: goto n_802024A4;
        case 0x802024A8u: goto n_802024A8;
        case 0x802024ACu: goto n_802024AC;
        case 0x802024B0u: goto n_802024B0;
        case 0x802024B4u: goto n_802024B4;
        case 0x802024B8u: goto n_802024B8;
        case 0x802024BCu: goto n_802024BC;
        case 0x802024C0u: goto n_802024C0;
        case 0x802024C4u: goto n_802024C4;
        case 0x802024C8u: goto n_802024C8;
        case 0x802024CCu: goto n_802024CC;
        case 0x802024D0u: goto n_802024D0;
        case 0x802024D4u: goto n_802024D4;
        case 0x802024D8u: goto n_802024D8;
        case 0x802024DCu: goto n_802024DC;
        case 0x802024E0u: goto n_802024E0;
        case 0x802024E4u: goto n_802024E4;
        case 0x802024E8u: goto n_802024E8;
        case 0x802024ECu: goto n_802024EC;
        case 0x802024F0u: goto n_802024F0;
        case 0x802024F4u: goto n_802024F4;
        case 0x802024F8u: goto n_802024F8;
        case 0x802024FCu: goto n_802024FC;
        case 0x80202500u: goto n_80202500;
        case 0x80202504u: goto n_80202504;
        case 0x80202508u: goto n_80202508;
        case 0x8020250Cu: goto n_8020250C;
        case 0x80202510u: goto n_80202510;
        case 0x80202514u: goto n_80202514;
        case 0x80202518u: goto n_80202518;
        case 0x8020251Cu: goto n_8020251C;
        case 0x80202520u: goto n_80202520;
        case 0x80202524u: goto n_80202524;
        case 0x80202528u: goto n_80202528;
        case 0x8020252Cu: goto n_8020252C;
        case 0x80202530u: goto n_80202530;
        case 0x80202534u: goto n_80202534;
        case 0x80202538u: goto n_80202538;
        case 0x8020253Cu: goto n_8020253C;
        case 0x80202540u: goto n_80202540;
        case 0x80202544u: goto n_80202544;
        case 0x80202548u: goto n_80202548;
        case 0x8020254Cu: goto n_8020254C;
        case 0x80202550u: goto n_80202550;
        case 0x80202554u: goto n_80202554;
        case 0x80202558u: goto n_80202558;
        case 0x8020255Cu: goto n_8020255C;
        case 0x80202560u: goto n_80202560;
        case 0x80202564u: goto n_80202564;
        case 0x80202568u: goto n_80202568;
        case 0x8020256Cu: goto n_8020256C;
        case 0x80202570u: goto n_80202570;
        case 0x80202574u: goto n_80202574;
        case 0x80202578u: goto n_80202578;
        case 0x8020257Cu: goto n_8020257C;
        case 0x80202580u: goto n_80202580;
        case 0x80202584u: goto n_80202584;
        case 0x80202588u: goto n_80202588;
        case 0x8020258Cu: goto n_8020258C;
        case 0x80202590u: goto n_80202590;
        case 0x80202594u: goto n_80202594;
        case 0x80202598u: goto n_80202598;
        case 0x8020259Cu: goto n_8020259C;
        case 0x802025A0u: goto n_802025A0;
        case 0x802025A4u: goto n_802025A4;
        case 0x802025A8u: goto n_802025A8;
        case 0x802025ACu: goto n_802025AC;
        case 0x802025B0u: goto n_802025B0;
        case 0x802025B4u: goto n_802025B4;
        case 0x802025B8u: goto n_802025B8;
        case 0x802025BCu: goto n_802025BC;
        case 0x802025C0u: goto n_802025C0;
        case 0x802025C4u: goto n_802025C4;
        case 0x802025C8u: goto n_802025C8;
        case 0x802025CCu: goto n_802025CC;
        case 0x802025D0u: goto n_802025D0;
        case 0x802025D4u: goto n_802025D4;
        case 0x802025D8u: goto n_802025D8;
        case 0x802025DCu: goto n_802025DC;
        case 0x802025E0u: goto n_802025E0;
        case 0x802025E4u: goto n_802025E4;
        case 0x802025E8u: goto n_802025E8;
        case 0x802025ECu: goto n_802025EC;
        case 0x802025F0u: goto n_802025F0;
        case 0x802025F4u: goto n_802025F4;
        case 0x802025F8u: goto n_802025F8;
        case 0x802025FCu: goto n_802025FC;
        case 0x80202600u: goto n_80202600;
        case 0x80202604u: goto n_80202604;
        case 0x80202608u: goto n_80202608;
        case 0x8020260Cu: goto n_8020260C;
        case 0x80202610u: goto n_80202610;
        case 0x80202614u: goto n_80202614;
        case 0x80202618u: goto n_80202618;
        case 0x8020261Cu: goto n_8020261C;
        case 0x80202620u: goto n_80202620;
        case 0x80202624u: goto n_80202624;
        case 0x80202628u: goto n_80202628;
        case 0x8020262Cu: goto n_8020262C;
        case 0x80202630u: goto n_80202630;
        case 0x80202634u: goto n_80202634;
        case 0x80202638u: goto n_80202638;
        case 0x8020263Cu: goto n_8020263C;
        case 0x80202640u: goto n_80202640;
        case 0x80202644u: goto n_80202644;
        case 0x80202648u: goto n_80202648;
        case 0x8020264Cu: goto n_8020264C;
        case 0x80202650u: goto n_80202650;
        case 0x80202654u: goto n_80202654;
        case 0x80202658u: goto n_80202658;
        case 0x8020265Cu: goto n_8020265C;
        case 0x80202660u: goto n_80202660;
        case 0x80202664u: goto n_80202664;
        case 0x80202668u: goto n_80202668;
        case 0x8020266Cu: goto n_8020266C;
        case 0x80202670u: goto n_80202670;
        case 0x80202674u: goto n_80202674;
        case 0x80202678u: goto n_80202678;
        case 0x8020267Cu: goto n_8020267C;
        case 0x80202680u: goto n_80202680;
        case 0x80202684u: goto n_80202684;
        case 0x80202688u: goto n_80202688;
        case 0x8020268Cu: goto n_8020268C;
        case 0x80202690u: goto n_80202690;
        case 0x80202694u: goto n_80202694;
        case 0x80202698u: goto n_80202698;
        case 0x8020269Cu: goto n_8020269C;
        case 0x802026A0u: goto n_802026A0;
        case 0x802026A4u: goto n_802026A4;
        case 0x802026A8u: goto n_802026A8;
        case 0x802026ACu: goto n_802026AC;
        case 0x802026B0u: goto n_802026B0;
        case 0x802026B4u: goto n_802026B4;
        case 0x802026B8u: goto n_802026B8;
        case 0x802026BCu: goto n_802026BC;
        case 0x802026C0u: goto n_802026C0;
        case 0x802026C4u: goto n_802026C4;
        case 0x802026C8u: goto n_802026C8;
        case 0x802026CCu: goto n_802026CC;
        case 0x802026D0u: goto n_802026D0;
        case 0x802026D4u: goto n_802026D4;
        case 0x802026D8u: goto n_802026D8;
        case 0x802026DCu: goto n_802026DC;
        case 0x802026E0u: goto n_802026E0;
        case 0x802026E4u: goto n_802026E4;
        case 0x802026E8u: goto n_802026E8;
        case 0x802026ECu: goto n_802026EC;
        case 0x802026F0u: goto n_802026F0;
        case 0x802026F4u: goto n_802026F4;
        case 0x802026F8u: goto n_802026F8;
        case 0x802026FCu: goto n_802026FC;
        case 0x80202700u: goto n_80202700;
        case 0x80202704u: goto n_80202704;
        case 0x80202708u: goto n_80202708;
        case 0x8020270Cu: goto n_8020270C;
        case 0x80202710u: goto n_80202710;
        case 0x80202714u: goto n_80202714;
        case 0x80202718u: goto n_80202718;
        case 0x8020271Cu: goto n_8020271C;
        case 0x80202720u: goto n_80202720;
        case 0x80202724u: goto n_80202724;
        case 0x80202728u: goto n_80202728;
        case 0x8020272Cu: goto n_8020272C;
        case 0x80202730u: goto n_80202730;
        case 0x80202734u: goto n_80202734;
        case 0x80202738u: goto n_80202738;
        case 0x8020273Cu: goto n_8020273C;
        case 0x80202740u: goto n_80202740;
        case 0x80202744u: goto n_80202744;
        case 0x80202748u: goto n_80202748;
        case 0x8020274Cu: goto n_8020274C;
        case 0x80202750u: goto n_80202750;
        case 0x80202754u: goto n_80202754;
        case 0x80202758u: goto n_80202758;
        case 0x8020275Cu: goto n_8020275C;
        case 0x80202760u: goto n_80202760;
        case 0x80202764u: goto n_80202764;
        case 0x80202768u: goto n_80202768;
        case 0x8020276Cu: goto n_8020276C;
        case 0x80202770u: goto n_80202770;
        case 0x80202774u: goto n_80202774;
        case 0x80202778u: goto n_80202778;
        case 0x8020277Cu: goto n_8020277C;
        case 0x80202780u: goto n_80202780;
        case 0x80202784u: goto n_80202784;
        case 0x80202788u: goto n_80202788;
        case 0x8020278Cu: goto n_8020278C;
        case 0x80202790u: goto n_80202790;
        case 0x80202794u: goto n_80202794;
        case 0x80202798u: goto n_80202798;
        case 0x8020279Cu: goto n_8020279C;
        case 0x802027A0u: goto n_802027A0;
        case 0x802027A4u: goto n_802027A4;
        case 0x802027A8u: goto n_802027A8;
        case 0x802027ACu: goto n_802027AC;
        case 0x802027B0u: goto n_802027B0;
        case 0x802027B4u: goto n_802027B4;
        case 0x802027B8u: goto n_802027B8;
        case 0x802027BCu: goto n_802027BC;
        case 0x802027C0u: goto n_802027C0;
        case 0x802027C4u: goto n_802027C4;
        case 0x802027C8u: goto n_802027C8;
        case 0x802027CCu: goto n_802027CC;
        case 0x802027D0u: goto n_802027D0;
        case 0x802027D4u: goto n_802027D4;
        case 0x802027D8u: goto n_802027D8;
        case 0x802027DCu: goto n_802027DC;
        case 0x802027E0u: goto n_802027E0;
        case 0x802027E4u: goto n_802027E4;
        case 0x802027E8u: goto n_802027E8;
        case 0x802027ECu: goto n_802027EC;
        case 0x802027F0u: goto n_802027F0;
        case 0x802027F4u: goto n_802027F4;
        case 0x802027F8u: goto n_802027F8;
        case 0x802027FCu: goto n_802027FC;
        case 0x80202800u: goto n_80202800;
        case 0x80202804u: goto n_80202804;
        case 0x80202808u: goto n_80202808;
        case 0x8020280Cu: goto n_8020280C;
        case 0x80202810u: goto n_80202810;
        case 0x80202814u: goto n_80202814;
        case 0x80202818u: goto n_80202818;
        case 0x8020281Cu: goto n_8020281C;
        case 0x80202820u: goto n_80202820;
        case 0x80202824u: goto n_80202824;
        case 0x80202828u: goto n_80202828;
        case 0x8020282Cu: goto n_8020282C;
        case 0x80202830u: goto n_80202830;
        case 0x80202834u: goto n_80202834;
        case 0x80202838u: goto n_80202838;
        case 0x8020283Cu: goto n_8020283C;
        case 0x80202840u: goto n_80202840;
        case 0x80202844u: goto n_80202844;
        case 0x80202848u: goto n_80202848;
        case 0x8020284Cu: goto n_8020284C;
        case 0x80202850u: goto n_80202850;
        case 0x80202854u: goto n_80202854;
        case 0x80202858u: goto n_80202858;
        case 0x8020285Cu: goto n_8020285C;
        case 0x80202860u: goto n_80202860;
        case 0x80202864u: goto n_80202864;
        case 0x80202868u: goto n_80202868;
        case 0x8020286Cu: goto n_8020286C;
        case 0x80202870u: goto n_80202870;
        case 0x80202874u: goto n_80202874;
        case 0x80202878u: goto n_80202878;
        case 0x8020287Cu: goto n_8020287C;
        case 0x80202880u: goto n_80202880;
        case 0x80202884u: goto n_80202884;
        case 0x80202888u: goto n_80202888;
        case 0x8020288Cu: goto n_8020288C;
        case 0x80202890u: goto n_80202890;
        case 0x80202894u: goto n_80202894;
        case 0x80202898u: goto n_80202898;
        case 0x8020289Cu: goto n_8020289C;
        case 0x802028A0u: goto n_802028A0;
        case 0x802028A4u: goto n_802028A4;
        case 0x802028A8u: goto n_802028A8;
        case 0x802028ACu: goto n_802028AC;
        case 0x802028B0u: goto n_802028B0;
        case 0x802028B4u: goto n_802028B4;
        case 0x802028B8u: goto n_802028B8;
        case 0x802028BCu: goto n_802028BC;
        case 0x802028C0u: goto n_802028C0;
        case 0x802028C4u: goto n_802028C4;
        case 0x802028C8u: goto n_802028C8;
        case 0x802028CCu: goto n_802028CC;
        case 0x802028D0u: goto n_802028D0;
        case 0x802028D4u: goto n_802028D4;
        case 0x802028D8u: goto n_802028D8;
        case 0x802028DCu: goto n_802028DC;
        case 0x802028E0u: goto n_802028E0;
        case 0x802028E4u: goto n_802028E4;
        case 0x802028E8u: goto n_802028E8;
        case 0x802028ECu: goto n_802028EC;
        case 0x802028F0u: goto n_802028F0;
        case 0x802028F4u: goto n_802028F4;
        case 0x802028F8u: goto n_802028F8;
        case 0x802028FCu: goto n_802028FC;
        case 0x80202900u: goto n_80202900;
        case 0x80202904u: goto n_80202904;
        case 0x80202908u: goto n_80202908;
        case 0x8020290Cu: goto n_8020290C;
        case 0x80202910u: goto n_80202910;
        case 0x80202914u: goto n_80202914;
        case 0x80202918u: goto n_80202918;
        case 0x8020291Cu: goto n_8020291C;
        case 0x80202920u: goto n_80202920;
        case 0x80202924u: goto n_80202924;
        case 0x80202928u: goto n_80202928;
        case 0x8020292Cu: goto n_8020292C;
        case 0x80202930u: goto n_80202930;
        case 0x80202934u: goto n_80202934;
        case 0x80202938u: goto n_80202938;
        case 0x8020293Cu: goto n_8020293C;
        case 0x80202940u: goto n_80202940;
        case 0x80202944u: goto n_80202944;
        case 0x80202948u: goto n_80202948;
        case 0x8020294Cu: goto n_8020294C;
        case 0x80202950u: goto n_80202950;
        case 0x80202954u: goto n_80202954;
        case 0x80202958u: goto n_80202958;
        case 0x8020295Cu: goto n_8020295C;
        case 0x80202960u: goto n_80202960;
        case 0x80202964u: goto n_80202964;
        case 0x80202968u: goto n_80202968;
        case 0x8020296Cu: goto n_8020296C;
        case 0x80202970u: goto n_80202970;
        case 0x80202974u: goto n_80202974;
        case 0x80202978u: goto n_80202978;
        case 0x8020297Cu: goto n_8020297C;
        case 0x80202980u: goto n_80202980;
        case 0x80202984u: goto n_80202984;
        case 0x80202988u: goto n_80202988;
        case 0x8020298Cu: goto n_8020298C;
        case 0x80202990u: goto n_80202990;
        case 0x80202994u: goto n_80202994;
        case 0x80202998u: goto n_80202998;
        case 0x8020299Cu: goto n_8020299C;
        case 0x802029A0u: goto n_802029A0;
        case 0x802029A4u: goto n_802029A4;
        case 0x802029A8u: goto n_802029A8;
        case 0x802029ACu: goto n_802029AC;
        case 0x802029B0u: goto n_802029B0;
        case 0x802029B4u: goto n_802029B4;
        case 0x802029B8u: goto n_802029B8;
        case 0x802029BCu: goto n_802029BC;
        case 0x802029C0u: goto n_802029C0;
        case 0x802029C4u: goto n_802029C4;
        case 0x802029C8u: goto n_802029C8;
        case 0x802029CCu: goto n_802029CC;
        case 0x802029D0u: goto n_802029D0;
        case 0x802029D4u: goto n_802029D4;
        case 0x802029D8u: goto n_802029D8;
        case 0x802029DCu: goto n_802029DC;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_80202074: {
        /* @nimbus pc=80202074 word=9421FFD0 op=stwu */
        cpu->pc = 0x80202074u;
        n_downcount -= 87;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFFD0u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_80202078: {
        /* @nimbus pc=80202078 word=BF61001C op=stmw */
        cpu->pc = 0x80202078u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        const u32 v2 = n_gpr_27;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_28;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_29;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
        const u32 v5 = n_gpr_30;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0xCu), 4u, (u64)(v5))) return;
        const u32 v6 = n_gpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x10u), 4u, (u64)(v6))) return;
    }
    n_8020207C: {
        /* @nimbus pc=8020207C word=80040000 op=lwz */
        cpu->pc = 0x8020207Cu;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80202080: {
        /* @nimbus pc=80202080 word=3D20803B op=addis */
        cpu->pc = 0x80202080u;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_9 = v0;
    }
    n_80202084: {
        /* @nimbus pc=80202084 word=81440004 op=lwz */
        cpu->pc = 0x80202084u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_80202088: {
        /* @nimbus pc=80202088 word=3989CE84 op=addi */
        cpu->pc = 0x80202088u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_12 = v1;
    }
    n_8020208C: {
        /* @nimbus pc=8020208C word=80E40008 op=lwz */
        cpu->pc = 0x8020208Cu;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_7 = v2;
    }
    n_80202090: {
        /* @nimbus pc=80202090 word=390C000C op=addi */
        cpu->pc = 0x80202090u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_8 = v1;
    }
    n_80202094: {
        /* @nimbus pc=80202094 word=9009CE84 op=stw */
        cpu->pc = 0x80202094u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80202098: {
        /* @nimbus pc=80202098 word=3964000C op=addi */
        cpu->pc = 0x80202098u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_8020209C: {
        /* @nimbus pc=8020209C word=90EC0008 op=stw */
        cpu->pc = 0x8020209Cu;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802020A0: {
        /* @nimbus pc=802020A0 word=38CC0018 op=addi */
        cpu->pc = 0x802020A0u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_6 = v1;
    }
    n_802020A4: {
        /* @nimbus pc=802020A4 word=914C0004 op=stw */
        cpu->pc = 0x802020A4u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802020A8: {
        /* @nimbus pc=802020A8 word=3BAC0024 op=addi */
        cpu->pc = 0x802020A8u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x24u);
        n_gpr_29 = v1;
    }
    n_802020AC: {
        /* @nimbus pc=802020AC word=3B8C0030 op=addi */
        cpu->pc = 0x802020ACu;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x30u);
        n_gpr_28 = v1;
    }
    n_802020B0: {
        /* @nimbus pc=802020B0 word=38EC003C op=addi */
        cpu->pc = 0x802020B0u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x3Cu);
        n_gpr_7 = v1;
    }
    n_802020B4: {
        /* @nimbus pc=802020B4 word=81240000 op=lwz */
        cpu->pc = 0x802020B4u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_802020B8: {
        /* @nimbus pc=802020B8 word=3BCC0048 op=addi */
        cpu->pc = 0x802020B8u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x48u);
        n_gpr_30 = v1;
    }
    n_802020BC: {
        /* @nimbus pc=802020BC word=81440004 op=lwz */
        cpu->pc = 0x802020BCu;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_802020C0: {
        /* @nimbus pc=802020C0 word=3B6C0054 op=addi */
        cpu->pc = 0x802020C0u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x54u);
        n_gpr_27 = v1;
    }
    n_802020C4: {
        /* @nimbus pc=802020C4 word=80040008 op=lwz */
        cpu->pc = 0x802020C4u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_802020C8: {
        /* @nimbus pc=802020C8 word=7CBF2B78 op=or */
        cpu->pc = 0x802020C8u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_31 = v2;
    }
    n_802020CC: {
        /* @nimbus pc=802020CC word=912C000C op=stw */
        cpu->pc = 0x802020CCu;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0xCu);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802020D0: {
        /* @nimbus pc=802020D0 word=38A10008 op=addi */
        cpu->pc = 0x802020D0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_5 = v1;
    }
    n_802020D4: {
        /* @nimbus pc=802020D4 word=90080008 op=stw */
        cpu->pc = 0x802020D4u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802020D8: {
        /* @nimbus pc=802020D8 word=91480004 op=stw */
        cpu->pc = 0x802020D8u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802020DC: {
        /* @nimbus pc=802020DC word=C00B0008 op=lfs */
        cpu->pc = 0x802020DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[12] = n_gpr_12;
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
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802020E0: {
        /* @nimbus pc=802020E0 word=D0080008 op=stfs */
        cpu->pc = 0x802020E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802020E4: {
        /* @nimbus pc=802020E4 word=80040004 op=lwz */
        cpu->pc = 0x802020E4u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_802020E8: {
        /* @nimbus pc=802020E8 word=81440000 op=lwz */
        cpu->pc = 0x802020E8u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_802020EC: {
        /* @nimbus pc=802020EC word=81240008 op=lwz */
        cpu->pc = 0x802020ECu;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_802020F0: {
        /* @nimbus pc=802020F0 word=90060004 op=stw */
        cpu->pc = 0x802020F0u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802020F4: {
        /* @nimbus pc=802020F4 word=914C0018 op=stw */
        cpu->pc = 0x802020F4u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802020F8: {
        /* @nimbus pc=802020F8 word=91260008 op=stw */
        cpu->pc = 0x802020F8u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802020FC: {
        /* @nimbus pc=802020FC word=C00B0004 op=lfs */
        cpu->pc = 0x802020FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80202100: {
        /* @nimbus pc=80202100 word=D0060004 op=stfs */
        cpu->pc = 0x80202100u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v2 = (v1 + 0x4u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202104: {
        /* @nimbus pc=80202104 word=8124000C op=lwz */
        cpu->pc = 0x80202104u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80202108: {
        /* @nimbus pc=80202108 word=814B0004 op=lwz */
        cpu->pc = 0x80202108u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_8020210C: {
        /* @nimbus pc=8020210C word=800B0008 op=lwz */
        cpu->pc = 0x8020210Cu;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80202110: {
        /* @nimbus pc=80202110 word=912C0024 op=stw */
        cpu->pc = 0x80202110u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x24u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80202114: {
        /* @nimbus pc=80202114 word=901D0008 op=stw */
        cpu->pc = 0x80202114u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80202118: {
        /* @nimbus pc=80202118 word=915D0004 op=stw */
        cpu->pc = 0x80202118u;
        const u32 v0 = n_gpr_29;
        cpu->gpr[29] = n_gpr_29;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8020211C: {
        /* @nimbus pc=8020211C word=C0040000 op=lfs */
        cpu->pc = 0x8020211Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80202120: {
        /* @nimbus pc=80202120 word=D00C0024 op=stfs */
        cpu->pc = 0x80202120u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_12;
        const u32 v2 = (v1 + 0x24u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202124: {
        /* @nimbus pc=80202124 word=81240000 op=lwz */
        cpu->pc = 0x80202124u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80202128: {
        /* @nimbus pc=80202128 word=81440004 op=lwz */
        cpu->pc = 0x80202128u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_8020212C: {
        /* @nimbus pc=8020212C word=80040008 op=lwz */
        cpu->pc = 0x8020212Cu;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80202130: {
        /* @nimbus pc=80202130 word=912C0030 op=stw */
        cpu->pc = 0x80202130u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80202134: {
        /* @nimbus pc=80202134 word=901C0008 op=stw */
        cpu->pc = 0x80202134u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80202138: {
        /* @nimbus pc=80202138 word=915C0004 op=stw */
        cpu->pc = 0x80202138u;
        const u32 v0 = n_gpr_28;
        cpu->gpr[28] = n_gpr_28;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8020213C: {
        /* @nimbus pc=8020213C word=C004000C op=lfs */
        cpu->pc = 0x8020213Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80202140: {
        /* @nimbus pc=80202140 word=D00C0030 op=stfs */
        cpu->pc = 0x80202140u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_12;
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202144: {
        /* @nimbus pc=80202144 word=800B0004 op=lwz */
        cpu->pc = 0x80202144u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80202148: {
        /* @nimbus pc=80202148 word=8144000C op=lwz */
        cpu->pc = 0x80202148u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_8020214C: {
        /* @nimbus pc=8020214C word=812B0008 op=lwz */
        cpu->pc = 0x8020214Cu;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80202150: {
        /* @nimbus pc=80202150 word=90070004 op=stw */
        cpu->pc = 0x80202150u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80202154: {
        /* @nimbus pc=80202154 word=914C003C op=stw */
        cpu->pc = 0x80202154u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x3Cu);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80202158: {
        /* @nimbus pc=80202158 word=91270008 op=stw */
        cpu->pc = 0x80202158u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8020215C: {
        /* @nimbus pc=8020215C word=C0040004 op=lfs */
        cpu->pc = 0x8020215Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80202160: {
        /* @nimbus pc=80202160 word=D0070004 op=stfs */
        cpu->pc = 0x80202160u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        const u32 v2 = (v1 + 0x4u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202164: {
        /* @nimbus pc=80202164 word=8124000C op=lwz */
        cpu->pc = 0x80202164u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80202168: {
        /* @nimbus pc=80202168 word=814B0004 op=lwz */
        cpu->pc = 0x80202168u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_8020216C: {
        /* @nimbus pc=8020216C word=800B0008 op=lwz */
        cpu->pc = 0x8020216Cu;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80202170: {
        /* @nimbus pc=80202170 word=912C0048 op=stw */
        cpu->pc = 0x80202170u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x48u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80202174: {
        /* @nimbus pc=80202174 word=901E0008 op=stw */
        cpu->pc = 0x80202174u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80202178: {
        /* @nimbus pc=80202178 word=915E0004 op=stw */
        cpu->pc = 0x80202178u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8020217C: {
        /* @nimbus pc=8020217C word=C0040008 op=lfs */
        cpu->pc = 0x8020217Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80202180: {
        /* @nimbus pc=80202180 word=D01E0008 op=stfs */
        cpu->pc = 0x80202180u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202184: {
        /* @nimbus pc=80202184 word=800B0008 op=lwz */
        cpu->pc = 0x80202184u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80202188: {
        /* @nimbus pc=80202188 word=8144000C op=lwz */
        cpu->pc = 0x80202188u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_8020218C: {
        /* @nimbus pc=8020218C word=812B0004 op=lwz */
        cpu->pc = 0x8020218Cu;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80202190: {
        /* @nimbus pc=80202190 word=901B0008 op=stw */
        cpu->pc = 0x80202190u;
        const u32 v0 = n_gpr_27;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80202194: {
        /* @nimbus pc=80202194 word=914C0054 op=stw */
        cpu->pc = 0x80202194u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = (v0 + 0x54u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80202198: {
        /* @nimbus pc=80202198 word=913B0004 op=stw */
        cpu->pc = 0x80202198u;
        const u32 v0 = n_gpr_27;
        cpu->gpr[27] = n_gpr_27;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8020219C: {
        /* @nimbus pc=8020219C word=800301D0 op=lwz */
        cpu->pc = 0x8020219Cu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x1D0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_802021A0: {
        /* @nimbus pc=802021A0 word=2C000000 op=cmpi */
        cpu->pc = 0x802021A0u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_802021A4: {
        /* @nimbus pc=802021A4 word=4182008C op=bc */
        cpu->pc = 0x802021A4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[12] = n_gpr_12;
            goto n_80202230;
        }
    }
    n_802021A8: {
        /* @nimbus pc=802021A8 word=38000008 op=addi */
        cpu->pc = 0x802021A8u;
        n_downcount -= 11;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_0 = v0;
    }
    n_802021AC: {
        /* @nimbus pc=802021AC word=3D208034 op=addis */
        cpu->pc = 0x802021ACu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_802021B0: {
        /* @nimbus pc=802021B0 word=7C0903A6 op=mtspr */
        cpu->pc = 0x802021B0u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_ctr = v0;
    }
    n_802021B4: {
        /* @nimbus pc=802021B4 word=C1095BC0 op=lfs */
        cpu->pc = 0x802021B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_802021B8: {
        /* @nimbus pc=802021B8 word=C12300E0 op=lfs */
        cpu->pc = 0x802021B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xE0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_802021BC: {
        /* @nimbus pc=802021BC word=7CAA2B78 op=or */
        cpu->pc = 0x802021BCu;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_802021C0: {
        /* @nimbus pc=802021C0 word=C14300EC op=lfs */
        cpu->pc = 0x802021C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[12] = n_gpr_12;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xECu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_802021C4: {
        /* @nimbus pc=802021C4 word=7D866378 op=or */
        cpu->pc = 0x802021C4u;
        const u32 v0 = n_gpr_12;
        const u32 v1 = n_gpr_12;
        cpu->gpr[12] = n_gpr_12;
        const u32 v2 = (v0 | v1);
        n_gpr_6 = v2;
    }
    n_802021C8: {
        /* @nimbus pc=802021C8 word=39200000 op=addi */
        cpu->pc = 0x802021C8u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_9 = v0;
    }
    n_802021CC: {
        /* @nimbus pc=802021CC word=396300E0 op=addi */
        cpu->pc = 0x802021CCu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xE0u);
        n_gpr_11 = v1;
    }
    n_802021D0: {
        /* @nimbus pc=802021D0 word=C1AB0004 op=lfs */
        cpu->pc = 0x802021D0u;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802021D4: {
        /* @nimbus pc=802021D4 word=C0060004 op=lfs */
        cpu->pc = 0x802021D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802021D8: {
        /* @nimbus pc=802021D8 word=C16B0008 op=lfs */
        cpu->pc = 0x802021D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_802021DC: {
        /* @nimbus pc=802021DC word=C1860008 op=lfs */
        cpu->pc = 0x802021DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802021E0: {
        /* @nimbus pc=802021E0 word=EC000372 op=fmuls */
        cpu->pc = 0x802021E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[6] = n_gpr_6;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[31] = n_gpr_31;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_802021E4: {
        /* @nimbus pc=802021E4 word=D001000C op=stfs */
        cpu->pc = 0x802021E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802021E8: {
        /* @nimbus pc=802021E8 word=ED8C02F2 op=fmuls */
        cpu->pc = 0x802021E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[6] = n_gpr_6;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[31] = n_gpr_31;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xBu);
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xBu);
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xBu);
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_802021EC: {
        /* @nimbus pc=802021EC word=C1A60000 op=lfs */
        cpu->pc = 0x802021ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802021F0: {
        /* @nimbus pc=802021F0 word=D1810010 op=stfs */
        cpu->pc = 0x802021F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802021F4: {
        /* @nimbus pc=802021F4 word=EDAD0272 op=fmuls */
        cpu->pc = 0x802021F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[6] = n_gpr_6;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[31] = n_gpr_31;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x9u);
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x9u);
                n_fpr_8 = cpu->fpr[8];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x9u);
            n_fpr_8 = cpu->fpr[8];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802021F8: {
        /* @nimbus pc=802021F8 word=C00A0004 op=lfs */
        cpu->pc = 0x802021F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802021FC: {
        /* @nimbus pc=802021FC word=C18A0008 op=lfs */
        cpu->pc = 0x802021FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202200: {
        /* @nimbus pc=80202200 word=EC0D002A op=fadds */
        cpu->pc = 0x80202200u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0xDu, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0xDu, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202204: {
        /* @nimbus pc=80202204 word=D1A10008 op=stfs */
        cpu->pc = 0x80202204u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202208: {
        /* @nimbus pc=80202208 word=EC00602A op=fadds */
        cpu->pc = 0x80202208u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_10 = cpu->fpr[10];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_10 = cpu->fpr[10];
        }
    }
    n_8020220C: {
        /* @nimbus pc=8020220C word=EC00502A op=fadds */
        cpu->pc = 0x8020220Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->ctr = n_ctr;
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
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_8 = cpu->fpr[8];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
        }
    }
    n_80202210: {
        /* @nimbus pc=80202210 word=FC004000 op=fcmpu */
        cpu->pc = 0x80202210u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[5] = n_gpr_5;
        cpu->gpr[6] = n_gpr_6;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->gpr[31] = n_gpr_31;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_10 = cpu->fpr[10];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_80202214: {
        /* @nimbus pc=80202214 word=4C620382 op=cror */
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
    n_80202218: {
        /* @nimbus pc=80202218 word=41830010 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80202228;
        }
    }
    n_8020221C: {
        /* @nimbus pc=8020221C word=38C6000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_6;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_6 = v1;
    }
    n_80202220: {
        /* @nimbus pc=80202220 word=39290001 op=addi */
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_9 = v1;
    }
    n_80202224: {
        /* @nimbus pc=80202224 word=4200FFAC op=bc */
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[6] = n_gpr_6;
                cpu->gpr[9] = n_gpr_9;
                cpu->ctr = n_ctr;
                cpu->pc = 0x802021D0u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_802021D0;
        } else {
            cpu->gpr[6] = n_gpr_6;
            cpu->ctr = n_ctr;
        }
    }
    n_80202228: {
        /* @nimbus pc=80202228 word=2C090008 op=cmpi */
        cpu->pc = 0x80202228u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x8u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x8u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8020222C: {
        /* @nimbus pc=8020222C word=41820780 op=bc */
        cpu->pc = 0x8020222Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_802029AC;
        }
    }
    n_80202230: {
        /* @nimbus pc=80202230 word=2C1F0000 op=cmpi */
        cpu->pc = 0x80202230u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202234: {
        /* @nimbus pc=80202234 word=41820424 op=bc */
        cpu->pc = 0x80202234u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[31] = n_gpr_31;
            goto n_80202658;
        }
    }
    n_80202238: {
        /* @nimbus pc=80202238 word=880301CC op=lbz */
        cpu->pc = 0x80202238u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x1CCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 1u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8020223C: {
        /* @nimbus pc=8020223C word=2C000000 op=cmpi */
        cpu->pc = 0x8020223Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202240: {
        /* @nimbus pc=80202240 word=408200B0 op=bc */
        cpu->pc = 0x80202240u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_802022F0;
        }
    }
    n_80202244: {
        /* @nimbus pc=80202244 word=39000008 op=addi */
        cpu->pc = 0x80202244u;
        n_downcount -= 12;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_8 = v0;
    }
    n_80202248: {
        /* @nimbus pc=80202248 word=3D208034 op=addis */
        cpu->pc = 0x80202248u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_8020224C: {
        /* @nimbus pc=8020224C word=7D0903A6 op=mtspr */
        cpu->pc = 0x8020224Cu;
        const u32 v0 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        n_ctr = v0;
    }
    n_80202250: {
        /* @nimbus pc=80202250 word=3D60803B op=addis */
        cpu->pc = 0x80202250u;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_11 = v0;
    }
    n_80202254: {
        /* @nimbus pc=80202254 word=C0E95BC0 op=lfs */
        cpu->pc = 0x80202254u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_80202258: {
        /* @nimbus pc=80202258 word=396BCE84 op=addi */
        cpu->pc = 0x80202258u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_11 = v1;
    }
    n_8020225C: {
        /* @nimbus pc=8020225C word=C1030090 op=lfs */
        cpu->pc = 0x8020225Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x90u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_80202260: {
        /* @nimbus pc=80202260 word=38000000 op=addi */
        cpu->pc = 0x80202260u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_80202264: {
        /* @nimbus pc=80202264 word=C123009C op=lfs */
        cpu->pc = 0x80202264u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x9Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80202268: {
        /* @nimbus pc=80202268 word=39430090 op=addi */
        cpu->pc = 0x80202268u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x90u);
        n_gpr_10 = v1;
    }
    n_8020226C: {
        /* @nimbus pc=8020226C word=7CA92B78 op=or */
        cpu->pc = 0x8020226Cu;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_9 = v2;
    }
    n_80202270: {
        /* @nimbus pc=80202270 word=C16A0004 op=lfs */
        cpu->pc = 0x80202270u;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80202274: {
        /* @nimbus pc=80202274 word=C14A0008 op=lfs */
        cpu->pc = 0x80202274u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80202278: {
        /* @nimbus pc=80202278 word=C00B0000 op=lfs */
        cpu->pc = 0x80202278u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_8020227C: {
        /* @nimbus pc=8020227C word=C1AB0004 op=lfs */
        cpu->pc = 0x8020227Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80202280: {
        /* @nimbus pc=80202280 word=C18B0008 op=lfs */
        cpu->pc = 0x80202280u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202284: {
        /* @nimbus pc=80202284 word=EC000232 op=fmuls */
        cpu->pc = 0x80202284u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[31] = n_gpr_31;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202288: {
        /* @nimbus pc=80202288 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x80202288u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[31] = n_gpr_31;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_8020228C: {
        /* @nimbus pc=8020228C word=D0010008 op=stfs */
        cpu->pc = 0x8020228Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202290: {
        /* @nimbus pc=80202290 word=ED8C02B2 op=fmuls */
        cpu->pc = 0x80202290u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[31] = n_gpr_31;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202294: {
        /* @nimbus pc=80202294 word=D1A1000C op=stfs */
        cpu->pc = 0x80202294u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202298: {
        /* @nimbus pc=80202298 word=D1810010 op=stfs */
        cpu->pc = 0x80202298u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8020229C: {
        /* @nimbus pc=8020229C word=C1A90004 op=lfs */
        cpu->pc = 0x8020229Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802022A0: {
        /* @nimbus pc=802022A0 word=C1890008 op=lfs */
        cpu->pc = 0x802022A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802022A4: {
        /* @nimbus pc=802022A4 word=EC00682A op=fadds */
        cpu->pc = 0x802022A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_802022A8: {
        /* @nimbus pc=802022A8 word=EC00602A op=fadds */
        cpu->pc = 0x802022A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
        }
    }
    n_802022AC: {
        /* @nimbus pc=802022AC word=EC00482A op=fadds */
        cpu->pc = 0x802022ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_802022B0: {
        /* @nimbus pc=802022B0 word=FC003800 op=fcmpu */
        cpu->pc = 0x802022B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[0] = n_gpr_0;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[5] = n_gpr_5;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->gpr[31] = n_gpr_31;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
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
    n_802022B4: {
        /* @nimbus pc=802022B4 word=4C620382 op=cror */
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
    n_802022B8: {
        /* @nimbus pc=802022B8 word=4183000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_802022C4;
        }
    }
    n_802022BC: {
        /* @nimbus pc=802022BC word=60000001 op=ori */
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 | 0x1u);
        n_gpr_0 = v1;
    }
    n_802022C0: {
        /* @nimbus pc=802022C0 word=48000008 op=b */
        goto n_802022C8;
    }
    n_802022C4: {
        /* @nimbus pc=802022C4 word=60000002 op=ori */
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 | 0x2u);
        n_gpr_0 = v1;
    }
    n_802022C8: {
        /* @nimbus pc=802022C8 word=396B000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_802022CC: {
        /* @nimbus pc=802022CC word=2C000003 op=cmpi */
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x3u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x3u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_802022D0: {
        /* @nimbus pc=802022D0 word=41820008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[11] = n_gpr_11;
            goto n_802022D8;
        }
    }
    n_802022D4: {
        /* @nimbus pc=802022D4 word=4200FF9C op=bc */
        n_downcount -= 1;
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->pc = 0x80202270u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_80202270;
        } else {
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_802022D8: {
        /* @nimbus pc=802022D8 word=2F800001 op=cmpi */
        cpu->pc = 0x802022D8u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_7 = ((u32)((((((s32)(v0)) < ((s32)(0x1u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_802022DC: {
        /* @nimbus pc=802022DC word=419E06D0 op=bc */
        cpu->pc = 0x802022DCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1u) & 0x1u) == 0x1u))) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            goto n_802029AC;
        }
    }
    n_802022E0: {
        /* @nimbus pc=802022E0 word=40820010 op=bc */
        cpu->pc = 0x802022E0u;
        n_downcount -= 1;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        cpu->cr = (cpu->cr & 0xFFFFFFF0u) | (((u32)(n_cr_7) & 15u) << 0);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_802022F0;
        }
    }
    n_802022E4: {
        /* @nimbus pc=802022E4 word=38000002 op=addi */
        cpu->pc = 0x802022E4u;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x2u);
        n_gpr_0 = v0;
    }
    n_802022E8: {
        /* @nimbus pc=802022E8 word=981F0000 op=stb */
        cpu->pc = 0x802022E8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_802022EC: {
        /* @nimbus pc=802022EC word=48000404 op=b */
        cpu->pc = 0x802022ECu;
        goto n_802026F0;
    }
    n_802022F0: {
        /* @nimbus pc=802022F0 word=39000008 op=addi */
        cpu->pc = 0x802022F0u;
        n_downcount -= 12;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_8 = v0;
    }
    n_802022F4: {
        /* @nimbus pc=802022F4 word=3D208034 op=addis */
        cpu->pc = 0x802022F4u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_802022F8: {
        /* @nimbus pc=802022F8 word=7D0903A6 op=mtspr */
        cpu->pc = 0x802022F8u;
        const u32 v0 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        n_ctr = v0;
    }
    n_802022FC: {
        /* @nimbus pc=802022FC word=3D60803B op=addis */
        cpu->pc = 0x802022FCu;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_11 = v0;
    }
    n_80202300: {
        /* @nimbus pc=80202300 word=C0E95BC0 op=lfs */
        cpu->pc = 0x80202300u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_80202304: {
        /* @nimbus pc=80202304 word=396BCE84 op=addi */
        cpu->pc = 0x80202304u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_11 = v1;
    }
    n_80202308: {
        /* @nimbus pc=80202308 word=C1030080 op=lfs */
        cpu->pc = 0x80202308u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x80u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_8020230C: {
        /* @nimbus pc=8020230C word=38000000 op=addi */
        cpu->pc = 0x8020230Cu;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_80202310: {
        /* @nimbus pc=80202310 word=C123008C op=lfs */
        cpu->pc = 0x80202310u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x8Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80202314: {
        /* @nimbus pc=80202314 word=39430080 op=addi */
        cpu->pc = 0x80202314u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x80u);
        n_gpr_10 = v1;
    }
    n_80202318: {
        /* @nimbus pc=80202318 word=7CA92B78 op=or */
        cpu->pc = 0x80202318u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_9 = v2;
    }
    n_8020231C: {
        /* @nimbus pc=8020231C word=C16A0004 op=lfs */
        cpu->pc = 0x8020231Cu;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80202320: {
        /* @nimbus pc=80202320 word=C14A0008 op=lfs */
        cpu->pc = 0x80202320u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80202324: {
        /* @nimbus pc=80202324 word=C00B0000 op=lfs */
        cpu->pc = 0x80202324u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80202328: {
        /* @nimbus pc=80202328 word=C1AB0004 op=lfs */
        cpu->pc = 0x80202328u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8020232C: {
        /* @nimbus pc=8020232C word=C18B0008 op=lfs */
        cpu->pc = 0x8020232Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202330: {
        /* @nimbus pc=80202330 word=EC000232 op=fmuls */
        cpu->pc = 0x80202330u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[31] = n_gpr_31;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202334: {
        /* @nimbus pc=80202334 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x80202334u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[31] = n_gpr_31;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202338: {
        /* @nimbus pc=80202338 word=D0010008 op=stfs */
        cpu->pc = 0x80202338u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8020233C: {
        /* @nimbus pc=8020233C word=ED8C02B2 op=fmuls */
        cpu->pc = 0x8020233Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->gpr[31] = n_gpr_31;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202340: {
        /* @nimbus pc=80202340 word=D1A1000C op=stfs */
        cpu->pc = 0x80202340u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202344: {
        /* @nimbus pc=80202344 word=D1810010 op=stfs */
        cpu->pc = 0x80202344u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202348: {
        /* @nimbus pc=80202348 word=C1A90004 op=lfs */
        cpu->pc = 0x80202348u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8020234C: {
        /* @nimbus pc=8020234C word=C1890008 op=lfs */
        cpu->pc = 0x8020234Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202350: {
        /* @nimbus pc=80202350 word=EC00682A op=fadds */
        cpu->pc = 0x80202350u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80202354: {
        /* @nimbus pc=80202354 word=EC00602A op=fadds */
        cpu->pc = 0x80202354u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
        }
    }
    n_80202358: {
        /* @nimbus pc=80202358 word=EC00482A op=fadds */
        cpu->pc = 0x80202358u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->gpr[31] = n_gpr_31;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_8020235C: {
        /* @nimbus pc=8020235C word=FC003800 op=fcmpu */
        cpu->pc = 0x8020235Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[0] = n_gpr_0;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[5] = n_gpr_5;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->gpr[31] = n_gpr_31;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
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
    n_80202360: {
        /* @nimbus pc=80202360 word=4C620382 op=cror */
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
    n_80202364: {
        /* @nimbus pc=80202364 word=4183000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80202370;
        }
    }
    n_80202368: {
        /* @nimbus pc=80202368 word=60000001 op=ori */
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 | 0x1u);
        n_gpr_0 = v1;
    }
    n_8020236C: {
        /* @nimbus pc=8020236C word=48000008 op=b */
        goto n_80202374;
    }
    n_80202370: {
        /* @nimbus pc=80202370 word=60000002 op=ori */
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 | 0x2u);
        n_gpr_0 = v1;
    }
    n_80202374: {
        /* @nimbus pc=80202374 word=396B000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_80202378: {
        /* @nimbus pc=80202378 word=2C000003 op=cmpi */
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x3u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x3u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8020237C: {
        /* @nimbus pc=8020237C word=41820008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[11] = n_gpr_11;
            goto n_80202384;
        }
    }
    n_80202380: {
        /* @nimbus pc=80202380 word=4200FF9C op=bc */
        n_downcount -= 1;
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->pc = 0x8020231Cu;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_8020231C;
        } else {
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_80202384: {
        /* @nimbus pc=80202384 word=2F800001 op=cmpi */
        cpu->pc = 0x80202384u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_7 = ((u32)((((((s32)(v0)) < ((s32)(0x1u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202388: {
        /* @nimbus pc=80202388 word=419E0624 op=bc */
        cpu->pc = 0x80202388u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1u) & 0x1u) == 0x1u))) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            goto n_802029AC;
        }
    }
    n_8020238C: {
        /* @nimbus pc=8020238C word=40820010 op=bc */
        cpu->pc = 0x8020238Cu;
        n_downcount -= 1;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        cpu->cr = (cpu->cr & 0xFFFFFFF0u) | (((u32)(n_cr_7) & 15u) << 0);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8020239C;
        }
    }
    n_80202390: {
        /* @nimbus pc=80202390 word=38000001 op=addi */
        cpu->pc = 0x80202390u;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_80202394: {
        /* @nimbus pc=80202394 word=981F0000 op=stb */
        cpu->pc = 0x80202394u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_80202398: {
        /* @nimbus pc=80202398 word=480003E4 op=b */
        cpu->pc = 0x80202398u;
        goto n_8020277C;
    }
    n_8020239C: {
        /* @nimbus pc=8020239C word=39000008 op=addi */
        cpu->pc = 0x8020239Cu;
        n_downcount -= 12;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_8 = v0;
    }
    n_802023A0: {
        /* @nimbus pc=802023A0 word=3D208034 op=addis */
        cpu->pc = 0x802023A0u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_802023A4: {
        /* @nimbus pc=802023A4 word=7D0903A6 op=mtspr */
        cpu->pc = 0x802023A4u;
        const u32 v0 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        n_ctr = v0;
    }
    n_802023A8: {
        /* @nimbus pc=802023A8 word=3D60803B op=addis */
        cpu->pc = 0x802023A8u;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_11 = v0;
    }
    n_802023AC: {
        /* @nimbus pc=802023AC word=C0E95BC0 op=lfs */
        cpu->pc = 0x802023ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_802023B0: {
        /* @nimbus pc=802023B0 word=396BCE84 op=addi */
        cpu->pc = 0x802023B0u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_11 = v1;
    }
    n_802023B4: {
        /* @nimbus pc=802023B4 word=C10300A0 op=lfs */
        cpu->pc = 0x802023B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xA0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_802023B8: {
        /* @nimbus pc=802023B8 word=38000000 op=addi */
        cpu->pc = 0x802023B8u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_802023BC: {
        /* @nimbus pc=802023BC word=C12300AC op=lfs */
        cpu->pc = 0x802023BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xACu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_802023C0: {
        /* @nimbus pc=802023C0 word=394300A0 op=addi */
        cpu->pc = 0x802023C0u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xA0u);
        n_gpr_10 = v1;
    }
    n_802023C4: {
        /* @nimbus pc=802023C4 word=7CA92B78 op=or */
        cpu->pc = 0x802023C4u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_9 = v2;
    }
    n_802023C8: {
        /* @nimbus pc=802023C8 word=C16A0004 op=lfs */
        cpu->pc = 0x802023C8u;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_802023CC: {
        /* @nimbus pc=802023CC word=C14A0008 op=lfs */
        cpu->pc = 0x802023CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_802023D0: {
        /* @nimbus pc=802023D0 word=C00B0000 op=lfs */
        cpu->pc = 0x802023D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802023D4: {
        /* @nimbus pc=802023D4 word=C1AB0004 op=lfs */
        cpu->pc = 0x802023D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802023D8: {
        /* @nimbus pc=802023D8 word=C18B0008 op=lfs */
        cpu->pc = 0x802023D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802023DC: {
        /* @nimbus pc=802023DC word=EC000232 op=fmuls */
        cpu->pc = 0x802023DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802023E0: {
        /* @nimbus pc=802023E0 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x802023E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802023E4: {
        /* @nimbus pc=802023E4 word=D0010008 op=stfs */
        cpu->pc = 0x802023E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802023E8: {
        /* @nimbus pc=802023E8 word=ED8C02B2 op=fmuls */
        cpu->pc = 0x802023E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802023EC: {
        /* @nimbus pc=802023EC word=D1A1000C op=stfs */
        cpu->pc = 0x802023ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802023F0: {
        /* @nimbus pc=802023F0 word=D1810010 op=stfs */
        cpu->pc = 0x802023F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802023F4: {
        /* @nimbus pc=802023F4 word=C1A90004 op=lfs */
        cpu->pc = 0x802023F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802023F8: {
        /* @nimbus pc=802023F8 word=C1890008 op=lfs */
        cpu->pc = 0x802023F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802023FC: {
        /* @nimbus pc=802023FC word=EC00682A op=fadds */
        cpu->pc = 0x802023FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80202400: {
        /* @nimbus pc=80202400 word=EC00602A op=fadds */
        cpu->pc = 0x80202400u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
        }
    }
    n_80202404: {
        /* @nimbus pc=80202404 word=EC00482A op=fadds */
        cpu->pc = 0x80202404u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_80202408: {
        /* @nimbus pc=80202408 word=FC003800 op=fcmpu */
        cpu->pc = 0x80202408u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[0] = n_gpr_0;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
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
    n_8020240C: {
        /* @nimbus pc=8020240C word=4C620382 op=cror */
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
    n_80202410: {
        /* @nimbus pc=80202410 word=4183000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8020241C;
        }
    }
    n_80202414: {
        /* @nimbus pc=80202414 word=60000001 op=ori */
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 | 0x1u);
        n_gpr_0 = v1;
    }
    n_80202418: {
        /* @nimbus pc=80202418 word=48000008 op=b */
        goto n_80202420;
    }
    n_8020241C: {
        /* @nimbus pc=8020241C word=60000002 op=ori */
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 | 0x2u);
        n_gpr_0 = v1;
    }
    n_80202420: {
        /* @nimbus pc=80202420 word=396B000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_80202424: {
        /* @nimbus pc=80202424 word=2C000003 op=cmpi */
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x3u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x3u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202428: {
        /* @nimbus pc=80202428 word=41820008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[11] = n_gpr_11;
            goto n_80202430;
        }
    }
    n_8020242C: {
        /* @nimbus pc=8020242C word=4200FF9C op=bc */
        n_downcount -= 1;
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->pc = 0x802023C8u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_802023C8;
        } else {
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_80202430: {
        /* @nimbus pc=80202430 word=2F800001 op=cmpi */
        cpu->pc = 0x80202430u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_7 = ((u32)((((((s32)(v0)) < ((s32)(0x1u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202434: {
        /* @nimbus pc=80202434 word=419E0578 op=bc */
        cpu->pc = 0x80202434u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1u) & 0x1u) == 0x1u))) {
            cpu->gpr[0] = n_gpr_0;
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            goto n_802029AC;
        }
    }
    n_80202438: {
        /* @nimbus pc=80202438 word=4082000C op=bc */
        cpu->pc = 0x80202438u;
        n_downcount -= 1;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        cpu->cr = (cpu->cr & 0xFFFFFFF0u) | (((u32)(n_cr_7) & 15u) << 0);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            cpu->gpr[0] = n_gpr_0;
            goto n_80202444;
        }
    }
    n_8020243C: {
        /* @nimbus pc=8020243C word=981F0000 op=stb */
        cpu->pc = 0x8020243Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_80202440: {
        /* @nimbus pc=80202440 word=480003C8 op=b */
        cpu->pc = 0x80202440u;
        goto n_80202808;
    }
    n_80202444: {
        /* @nimbus pc=80202444 word=39000008 op=addi */
        cpu->pc = 0x80202444u;
        n_downcount -= 12;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_8 = v0;
    }
    n_80202448: {
        /* @nimbus pc=80202448 word=3D208034 op=addis */
        cpu->pc = 0x80202448u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_8020244C: {
        /* @nimbus pc=8020244C word=7D0903A6 op=mtspr */
        cpu->pc = 0x8020244Cu;
        const u32 v0 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        n_ctr = v0;
    }
    n_80202450: {
        /* @nimbus pc=80202450 word=3D60803B op=addis */
        cpu->pc = 0x80202450u;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_11 = v0;
    }
    n_80202454: {
        /* @nimbus pc=80202454 word=C0E95BC0 op=lfs */
        cpu->pc = 0x80202454u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_80202458: {
        /* @nimbus pc=80202458 word=396BCE84 op=addi */
        cpu->pc = 0x80202458u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_11 = v1;
    }
    n_8020245C: {
        /* @nimbus pc=8020245C word=C10300B0 op=lfs */
        cpu->pc = 0x8020245Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xB0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_80202460: {
        /* @nimbus pc=80202460 word=38000000 op=addi */
        cpu->pc = 0x80202460u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_80202464: {
        /* @nimbus pc=80202464 word=C12300BC op=lfs */
        cpu->pc = 0x80202464u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80202468: {
        /* @nimbus pc=80202468 word=394300B0 op=addi */
        cpu->pc = 0x80202468u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xB0u);
        n_gpr_10 = v1;
    }
    n_8020246C: {
        /* @nimbus pc=8020246C word=7CA92B78 op=or */
        cpu->pc = 0x8020246Cu;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_9 = v2;
    }
    n_80202470: {
        /* @nimbus pc=80202470 word=C16A0004 op=lfs */
        cpu->pc = 0x80202470u;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80202474: {
        /* @nimbus pc=80202474 word=C14A0008 op=lfs */
        cpu->pc = 0x80202474u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80202478: {
        /* @nimbus pc=80202478 word=C00B0000 op=lfs */
        cpu->pc = 0x80202478u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_8020247C: {
        /* @nimbus pc=8020247C word=C1AB0004 op=lfs */
        cpu->pc = 0x8020247Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80202480: {
        /* @nimbus pc=80202480 word=C18B0008 op=lfs */
        cpu->pc = 0x80202480u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202484: {
        /* @nimbus pc=80202484 word=EC000232 op=fmuls */
        cpu->pc = 0x80202484u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202488: {
        /* @nimbus pc=80202488 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x80202488u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_8020248C: {
        /* @nimbus pc=8020248C word=D0010008 op=stfs */
        cpu->pc = 0x8020248Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202490: {
        /* @nimbus pc=80202490 word=ED8C02B2 op=fmuls */
        cpu->pc = 0x80202490u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202494: {
        /* @nimbus pc=80202494 word=D1A1000C op=stfs */
        cpu->pc = 0x80202494u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202498: {
        /* @nimbus pc=80202498 word=D1810010 op=stfs */
        cpu->pc = 0x80202498u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8020249C: {
        /* @nimbus pc=8020249C word=C1A90004 op=lfs */
        cpu->pc = 0x8020249Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802024A0: {
        /* @nimbus pc=802024A0 word=C1890008 op=lfs */
        cpu->pc = 0x802024A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802024A4: {
        /* @nimbus pc=802024A4 word=EC00682A op=fadds */
        cpu->pc = 0x802024A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_802024A8: {
        /* @nimbus pc=802024A8 word=EC00602A op=fadds */
        cpu->pc = 0x802024A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
        }
    }
    n_802024AC: {
        /* @nimbus pc=802024AC word=EC00482A op=fadds */
        cpu->pc = 0x802024ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_802024B0: {
        /* @nimbus pc=802024B0 word=FC003800 op=fcmpu */
        cpu->pc = 0x802024B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[0] = n_gpr_0;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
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
    n_802024B4: {
        /* @nimbus pc=802024B4 word=4C620382 op=cror */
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
    n_802024B8: {
        /* @nimbus pc=802024B8 word=4183000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_802024C4;
        }
    }
    n_802024BC: {
        /* @nimbus pc=802024BC word=60000001 op=ori */
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 | 0x1u);
        n_gpr_0 = v1;
    }
    n_802024C0: {
        /* @nimbus pc=802024C0 word=48000008 op=b */
        goto n_802024C8;
    }
    n_802024C4: {
        /* @nimbus pc=802024C4 word=60000002 op=ori */
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 | 0x2u);
        n_gpr_0 = v1;
    }
    n_802024C8: {
        /* @nimbus pc=802024C8 word=396B000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_802024CC: {
        /* @nimbus pc=802024CC word=2C000003 op=cmpi */
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x3u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x3u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_802024D0: {
        /* @nimbus pc=802024D0 word=41820008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[11] = n_gpr_11;
            goto n_802024D8;
        }
    }
    n_802024D4: {
        /* @nimbus pc=802024D4 word=4200FF9C op=bc */
        n_downcount -= 1;
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->pc = 0x80202470u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_80202470;
        } else {
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_802024D8: {
        /* @nimbus pc=802024D8 word=2F800001 op=cmpi */
        cpu->pc = 0x802024D8u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_7 = ((u32)((((((s32)(v0)) < ((s32)(0x1u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_802024DC: {
        /* @nimbus pc=802024DC word=419E04D0 op=bc */
        cpu->pc = 0x802024DCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1u) & 0x1u) == 0x1u))) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            goto n_802029AC;
        }
    }
    n_802024E0: {
        /* @nimbus pc=802024E0 word=40820010 op=bc */
        cpu->pc = 0x802024E0u;
        n_downcount -= 1;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        cpu->cr = (cpu->cr & 0xFFFFFFF0u) | (((u32)(n_cr_7) & 15u) << 0);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_802024F0;
        }
    }
    n_802024E4: {
        /* @nimbus pc=802024E4 word=38000004 op=addi */
        cpu->pc = 0x802024E4u;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x4u);
        n_gpr_0 = v0;
    }
    n_802024E8: {
        /* @nimbus pc=802024E8 word=981F0000 op=stb */
        cpu->pc = 0x802024E8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_802024EC: {
        /* @nimbus pc=802024EC word=480003A8 op=b */
        cpu->pc = 0x802024ECu;
        goto n_80202894;
    }
    n_802024F0: {
        /* @nimbus pc=802024F0 word=39000008 op=addi */
        cpu->pc = 0x802024F0u;
        n_downcount -= 12;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_8 = v0;
    }
    n_802024F4: {
        /* @nimbus pc=802024F4 word=3D208034 op=addis */
        cpu->pc = 0x802024F4u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_802024F8: {
        /* @nimbus pc=802024F8 word=7D0903A6 op=mtspr */
        cpu->pc = 0x802024F8u;
        const u32 v0 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        n_ctr = v0;
    }
    n_802024FC: {
        /* @nimbus pc=802024FC word=3D60803B op=addis */
        cpu->pc = 0x802024FCu;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_11 = v0;
    }
    n_80202500: {
        /* @nimbus pc=80202500 word=C0E95BC0 op=lfs */
        cpu->pc = 0x80202500u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_80202504: {
        /* @nimbus pc=80202504 word=396BCE84 op=addi */
        cpu->pc = 0x80202504u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_11 = v1;
    }
    n_80202508: {
        /* @nimbus pc=80202508 word=C10300C0 op=lfs */
        cpu->pc = 0x80202508u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_8020250C: {
        /* @nimbus pc=8020250C word=38000000 op=addi */
        cpu->pc = 0x8020250Cu;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_80202510: {
        /* @nimbus pc=80202510 word=C12300CC op=lfs */
        cpu->pc = 0x80202510u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xCCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80202514: {
        /* @nimbus pc=80202514 word=394300C0 op=addi */
        cpu->pc = 0x80202514u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xC0u);
        n_gpr_10 = v1;
    }
    n_80202518: {
        /* @nimbus pc=80202518 word=7CA92B78 op=or */
        cpu->pc = 0x80202518u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_9 = v2;
    }
    n_8020251C: {
        /* @nimbus pc=8020251C word=C16A0004 op=lfs */
        cpu->pc = 0x8020251Cu;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80202520: {
        /* @nimbus pc=80202520 word=C14A0008 op=lfs */
        cpu->pc = 0x80202520u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80202524: {
        /* @nimbus pc=80202524 word=C00B0000 op=lfs */
        cpu->pc = 0x80202524u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80202528: {
        /* @nimbus pc=80202528 word=C1AB0004 op=lfs */
        cpu->pc = 0x80202528u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8020252C: {
        /* @nimbus pc=8020252C word=C18B0008 op=lfs */
        cpu->pc = 0x8020252Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202530: {
        /* @nimbus pc=80202530 word=EC000232 op=fmuls */
        cpu->pc = 0x80202530u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202534: {
        /* @nimbus pc=80202534 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x80202534u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202538: {
        /* @nimbus pc=80202538 word=D0010008 op=stfs */
        cpu->pc = 0x80202538u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8020253C: {
        /* @nimbus pc=8020253C word=ED8C02B2 op=fmuls */
        cpu->pc = 0x8020253Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202540: {
        /* @nimbus pc=80202540 word=D1A1000C op=stfs */
        cpu->pc = 0x80202540u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202544: {
        /* @nimbus pc=80202544 word=D1810010 op=stfs */
        cpu->pc = 0x80202544u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202548: {
        /* @nimbus pc=80202548 word=C1A90004 op=lfs */
        cpu->pc = 0x80202548u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8020254C: {
        /* @nimbus pc=8020254C word=C1890008 op=lfs */
        cpu->pc = 0x8020254Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202550: {
        /* @nimbus pc=80202550 word=EC00682A op=fadds */
        cpu->pc = 0x80202550u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80202554: {
        /* @nimbus pc=80202554 word=EC00602A op=fadds */
        cpu->pc = 0x80202554u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
        }
    }
    n_80202558: {
        /* @nimbus pc=80202558 word=EC00482A op=fadds */
        cpu->pc = 0x80202558u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_8020255C: {
        /* @nimbus pc=8020255C word=FC003800 op=fcmpu */
        cpu->pc = 0x8020255Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[0] = n_gpr_0;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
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
    n_80202560: {
        /* @nimbus pc=80202560 word=4C620382 op=cror */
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
    n_80202564: {
        /* @nimbus pc=80202564 word=4183000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80202570;
        }
    }
    n_80202568: {
        /* @nimbus pc=80202568 word=60000001 op=ori */
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 | 0x1u);
        n_gpr_0 = v1;
    }
    n_8020256C: {
        /* @nimbus pc=8020256C word=48000008 op=b */
        goto n_80202574;
    }
    n_80202570: {
        /* @nimbus pc=80202570 word=60000002 op=ori */
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 | 0x2u);
        n_gpr_0 = v1;
    }
    n_80202574: {
        /* @nimbus pc=80202574 word=396B000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_80202578: {
        /* @nimbus pc=80202578 word=2C000003 op=cmpi */
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x3u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x3u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8020257C: {
        /* @nimbus pc=8020257C word=41820008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[11] = n_gpr_11;
            goto n_80202584;
        }
    }
    n_80202580: {
        /* @nimbus pc=80202580 word=4200FF9C op=bc */
        n_downcount -= 1;
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->pc = 0x8020251Cu;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_8020251C;
        } else {
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_80202584: {
        /* @nimbus pc=80202584 word=2F800001 op=cmpi */
        cpu->pc = 0x80202584u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_7 = ((u32)((((((s32)(v0)) < ((s32)(0x1u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202588: {
        /* @nimbus pc=80202588 word=419E0424 op=bc */
        cpu->pc = 0x80202588u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1u) & 0x1u) == 0x1u))) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            goto n_802029AC;
        }
    }
    n_8020258C: {
        /* @nimbus pc=8020258C word=40820010 op=bc */
        cpu->pc = 0x8020258Cu;
        n_downcount -= 1;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        cpu->cr = (cpu->cr & 0xFFFFFFF0u) | (((u32)(n_cr_7) & 15u) << 0);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8020259C;
        }
    }
    n_80202590: {
        /* @nimbus pc=80202590 word=38000005 op=addi */
        cpu->pc = 0x80202590u;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x5u);
        n_gpr_0 = v0;
    }
    n_80202594: {
        /* @nimbus pc=80202594 word=981F0000 op=stb */
        cpu->pc = 0x80202594u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_80202598: {
        /* @nimbus pc=80202598 word=48000388 op=b */
        cpu->pc = 0x80202598u;
        goto n_80202920;
    }
    n_8020259C: {
        /* @nimbus pc=8020259C word=39400008 op=addi */
        cpu->pc = 0x8020259Cu;
        n_downcount -= 12;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_10 = v0;
    }
    n_802025A0: {
        /* @nimbus pc=802025A0 word=3D208034 op=addis */
        cpu->pc = 0x802025A0u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_802025A4: {
        /* @nimbus pc=802025A4 word=7D4903A6 op=mtspr */
        cpu->pc = 0x802025A4u;
        const u32 v0 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        n_ctr = v0;
    }
    n_802025A8: {
        /* @nimbus pc=802025A8 word=C10300DC op=lfs */
        cpu->pc = 0x802025A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xDCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_802025AC: {
        /* @nimbus pc=802025AC word=C0E95BC0 op=lfs */
        cpu->pc = 0x802025ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_802025B0: {
        /* @nimbus pc=802025B0 word=3D60803B op=addis */
        cpu->pc = 0x802025B0u;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_11 = v0;
    }
    n_802025B4: {
        /* @nimbus pc=802025B4 word=C12300D0 op=lfs */
        cpu->pc = 0x802025B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xD0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_802025B8: {
        /* @nimbus pc=802025B8 word=7CA92B78 op=or */
        cpu->pc = 0x802025B8u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_9 = v2;
    }
    n_802025BC: {
        /* @nimbus pc=802025BC word=396BCE84 op=addi */
        cpu->pc = 0x802025BCu;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_11 = v1;
    }
    n_802025C0: {
        /* @nimbus pc=802025C0 word=38000000 op=addi */
        cpu->pc = 0x802025C0u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_802025C4: {
        /* @nimbus pc=802025C4 word=386300D0 op=addi */
        cpu->pc = 0x802025C4u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xD0u);
        n_gpr_3 = v1;
    }
    n_802025C8: {
        /* @nimbus pc=802025C8 word=C1630004 op=lfs */
        cpu->pc = 0x802025C8u;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_802025CC: {
        /* @nimbus pc=802025CC word=C1430008 op=lfs */
        cpu->pc = 0x802025CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_802025D0: {
        /* @nimbus pc=802025D0 word=C00B0000 op=lfs */
        cpu->pc = 0x802025D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802025D4: {
        /* @nimbus pc=802025D4 word=C1AB0004 op=lfs */
        cpu->pc = 0x802025D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802025D8: {
        /* @nimbus pc=802025D8 word=C18B0008 op=lfs */
        cpu->pc = 0x802025D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802025DC: {
        /* @nimbus pc=802025DC word=EC000272 op=fmuls */
        cpu->pc = 0x802025DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[3] = n_gpr_3;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x9u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802025E0: {
        /* @nimbus pc=802025E0 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x802025E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[3] = n_gpr_3;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802025E4: {
        /* @nimbus pc=802025E4 word=D0010008 op=stfs */
        cpu->pc = 0x802025E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802025E8: {
        /* @nimbus pc=802025E8 word=ED8C02B2 op=fmuls */
        cpu->pc = 0x802025E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[0] = n_gpr_0;
                    cpu->gpr[3] = n_gpr_3;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802025EC: {
        /* @nimbus pc=802025EC word=D1A1000C op=stfs */
        cpu->pc = 0x802025ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802025F0: {
        /* @nimbus pc=802025F0 word=D1810010 op=stfs */
        cpu->pc = 0x802025F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802025F4: {
        /* @nimbus pc=802025F4 word=C1A90004 op=lfs */
        cpu->pc = 0x802025F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802025F8: {
        /* @nimbus pc=802025F8 word=C1890008 op=lfs */
        cpu->pc = 0x802025F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802025FC: {
        /* @nimbus pc=802025FC word=EC00682A op=fadds */
        cpu->pc = 0x802025FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80202600: {
        /* @nimbus pc=80202600 word=EC00602A op=fadds */
        cpu->pc = 0x80202600u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
        }
    }
    n_80202604: {
        /* @nimbus pc=80202604 word=EC00402A op=fadds */
        cpu->pc = 0x80202604u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_80202608: {
        /* @nimbus pc=80202608 word=FC003800 op=fcmpu */
        cpu->pc = 0x80202608u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[0] = n_gpr_0;
        cpu->gpr[3] = n_gpr_3;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[11] = n_gpr_11;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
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
    n_8020260C: {
        /* @nimbus pc=8020260C word=4C620382 op=cror */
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
    n_80202610: {
        /* @nimbus pc=80202610 word=4183000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8020261C;
        }
    }
    n_80202614: {
        /* @nimbus pc=80202614 word=60000001 op=ori */
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 | 0x1u);
        n_gpr_0 = v1;
    }
    n_80202618: {
        /* @nimbus pc=80202618 word=48000008 op=b */
        goto n_80202620;
    }
    n_8020261C: {
        /* @nimbus pc=8020261C word=60000002 op=ori */
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 | 0x2u);
        n_gpr_0 = v1;
    }
    n_80202620: {
        /* @nimbus pc=80202620 word=396B000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_80202624: {
        /* @nimbus pc=80202624 word=2C000003 op=cmpi */
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x3u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x3u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202628: {
        /* @nimbus pc=80202628 word=41820008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[11] = n_gpr_11;
            goto n_80202630;
        }
    }
    n_8020262C: {
        /* @nimbus pc=8020262C word=4200FF9C op=bc */
        n_downcount -= 1;
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[0] = n_gpr_0;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->pc = 0x802025C8u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_802025C8;
        } else {
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_80202630: {
        /* @nimbus pc=80202630 word=2F800001 op=cmpi */
        cpu->pc = 0x80202630u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_7 = ((u32)((((((s32)(v0)) < ((s32)(0x1u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202634: {
        /* @nimbus pc=80202634 word=419E0378 op=bc */
        cpu->pc = 0x80202634u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1u) & 0x1u) == 0x1u))) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            goto n_802029AC;
        }
    }
    n_80202638: {
        /* @nimbus pc=80202638 word=40820010 op=bc */
        cpu->pc = 0x80202638u;
        n_downcount -= 1;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        cpu->cr = (cpu->cr & 0xFFFFFFF0u) | (((u32)(n_cr_7) & 15u) << 0);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80202648;
        }
    }
    n_8020263C: {
        /* @nimbus pc=8020263C word=38000006 op=addi */
        cpu->pc = 0x8020263Cu;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x6u);
        n_gpr_0 = v0;
    }
    n_80202640: {
        /* @nimbus pc=80202640 word=981F0000 op=stb */
        cpu->pc = 0x80202640u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_80202644: {
        /* @nimbus pc=80202644 word=4800038C op=b */
        cpu->pc = 0x80202644u;
        goto n_802029D0;
    }
    n_80202648: {
        /* @nimbus pc=80202648 word=38000000 op=addi */
        cpu->pc = 0x80202648u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_8020264C: {
        /* @nimbus pc=8020264C word=38600001 op=addi */
        cpu->pc = 0x8020264Cu;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80202650: {
        /* @nimbus pc=80202650 word=981F0000 op=stb */
        cpu->pc = 0x80202650u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_80202654: {
        /* @nimbus pc=80202654 word=48000380 op=b */
        cpu->pc = 0x80202654u;
        goto n_802029D4;
    }
    n_80202658: {
        /* @nimbus pc=80202658 word=880301CC op=lbz */
        cpu->pc = 0x80202658u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x1CCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 1u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8020265C: {
        /* @nimbus pc=8020265C word=2C000000 op=cmpi */
        cpu->pc = 0x8020265Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202660: {
        /* @nimbus pc=80202660 word=40820090 op=bc */
        cpu->pc = 0x80202660u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_802026F0;
        }
    }
    n_80202664: {
        /* @nimbus pc=80202664 word=38000008 op=addi */
        cpu->pc = 0x80202664u;
        n_downcount -= 12;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_0 = v0;
    }
    n_80202668: {
        /* @nimbus pc=80202668 word=3D208034 op=addis */
        cpu->pc = 0x80202668u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_8020266C: {
        /* @nimbus pc=8020266C word=7C0903A6 op=mtspr */
        cpu->pc = 0x8020266Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_ctr = v0;
    }
    n_80202670: {
        /* @nimbus pc=80202670 word=3D60803B op=addis */
        cpu->pc = 0x80202670u;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_11 = v0;
    }
    n_80202674: {
        /* @nimbus pc=80202674 word=C0E95BC0 op=lfs */
        cpu->pc = 0x80202674u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_80202678: {
        /* @nimbus pc=80202678 word=396BCE84 op=addi */
        cpu->pc = 0x80202678u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_11 = v1;
    }
    n_8020267C: {
        /* @nimbus pc=8020267C word=C1030090 op=lfs */
        cpu->pc = 0x8020267Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x90u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_80202680: {
        /* @nimbus pc=80202680 word=39200000 op=addi */
        cpu->pc = 0x80202680u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_9 = v0;
    }
    n_80202684: {
        /* @nimbus pc=80202684 word=C123009C op=lfs */
        cpu->pc = 0x80202684u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x9Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80202688: {
        /* @nimbus pc=80202688 word=39030090 op=addi */
        cpu->pc = 0x80202688u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x90u);
        n_gpr_8 = v1;
    }
    n_8020268C: {
        /* @nimbus pc=8020268C word=7CAA2B78 op=or */
        cpu->pc = 0x8020268Cu;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_80202690: {
        /* @nimbus pc=80202690 word=C1680004 op=lfs */
        cpu->pc = 0x80202690u;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80202694: {
        /* @nimbus pc=80202694 word=C1480008 op=lfs */
        cpu->pc = 0x80202694u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80202698: {
        /* @nimbus pc=80202698 word=C00B0000 op=lfs */
        cpu->pc = 0x80202698u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_8020269C: {
        /* @nimbus pc=8020269C word=C1AB0004 op=lfs */
        cpu->pc = 0x8020269Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802026A0: {
        /* @nimbus pc=802026A0 word=C18B0008 op=lfs */
        cpu->pc = 0x802026A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802026A4: {
        /* @nimbus pc=802026A4 word=EC000232 op=fmuls */
        cpu->pc = 0x802026A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802026A8: {
        /* @nimbus pc=802026A8 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x802026A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802026AC: {
        /* @nimbus pc=802026AC word=D0010008 op=stfs */
        cpu->pc = 0x802026ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802026B0: {
        /* @nimbus pc=802026B0 word=ED8C02B2 op=fmuls */
        cpu->pc = 0x802026B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802026B4: {
        /* @nimbus pc=802026B4 word=D1A1000C op=stfs */
        cpu->pc = 0x802026B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802026B8: {
        /* @nimbus pc=802026B8 word=D1810010 op=stfs */
        cpu->pc = 0x802026B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802026BC: {
        /* @nimbus pc=802026BC word=C1AA0004 op=lfs */
        cpu->pc = 0x802026BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802026C0: {
        /* @nimbus pc=802026C0 word=C18A0008 op=lfs */
        cpu->pc = 0x802026C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802026C4: {
        /* @nimbus pc=802026C4 word=EC00682A op=fadds */
        cpu->pc = 0x802026C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_802026C8: {
        /* @nimbus pc=802026C8 word=EC00602A op=fadds */
        cpu->pc = 0x802026C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
        }
    }
    n_802026CC: {
        /* @nimbus pc=802026CC word=EC00482A op=fadds */
        cpu->pc = 0x802026CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_802026D0: {
        /* @nimbus pc=802026D0 word=FC003800 op=fcmpu */
        cpu->pc = 0x802026D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[5] = n_gpr_5;
        cpu->gpr[8] = n_gpr_8;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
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
    n_802026D4: {
        /* @nimbus pc=802026D4 word=4C620382 op=cror */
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
    n_802026D8: {
        /* @nimbus pc=802026D8 word=41830010 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_802026E8;
        }
    }
    n_802026DC: {
        /* @nimbus pc=802026DC word=396B000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_802026E0: {
        /* @nimbus pc=802026E0 word=39290001 op=addi */
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_9 = v1;
    }
    n_802026E4: {
        /* @nimbus pc=802026E4 word=4200FFAC op=bc */
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->pc = 0x80202690u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_80202690;
        } else {
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_802026E8: {
        /* @nimbus pc=802026E8 word=2C090008 op=cmpi */
        cpu->pc = 0x802026E8u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x8u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x8u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_802026EC: {
        /* @nimbus pc=802026EC word=418202C0 op=bc */
        cpu->pc = 0x802026ECu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_802029AC;
        }
    }
    n_802026F0: {
        /* @nimbus pc=802026F0 word=38000008 op=addi */
        cpu->pc = 0x802026F0u;
        n_downcount -= 12;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_0 = v0;
    }
    n_802026F4: {
        /* @nimbus pc=802026F4 word=3D208034 op=addis */
        cpu->pc = 0x802026F4u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_802026F8: {
        /* @nimbus pc=802026F8 word=7C0903A6 op=mtspr */
        cpu->pc = 0x802026F8u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_ctr = v0;
    }
    n_802026FC: {
        /* @nimbus pc=802026FC word=3D60803B op=addis */
        cpu->pc = 0x802026FCu;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_11 = v0;
    }
    n_80202700: {
        /* @nimbus pc=80202700 word=C0E95BC0 op=lfs */
        cpu->pc = 0x80202700u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_80202704: {
        /* @nimbus pc=80202704 word=396BCE84 op=addi */
        cpu->pc = 0x80202704u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_11 = v1;
    }
    n_80202708: {
        /* @nimbus pc=80202708 word=C1030080 op=lfs */
        cpu->pc = 0x80202708u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x80u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_8020270C: {
        /* @nimbus pc=8020270C word=39200000 op=addi */
        cpu->pc = 0x8020270Cu;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_9 = v0;
    }
    n_80202710: {
        /* @nimbus pc=80202710 word=C123008C op=lfs */
        cpu->pc = 0x80202710u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x8Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80202714: {
        /* @nimbus pc=80202714 word=39030080 op=addi */
        cpu->pc = 0x80202714u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x80u);
        n_gpr_8 = v1;
    }
    n_80202718: {
        /* @nimbus pc=80202718 word=7CAA2B78 op=or */
        cpu->pc = 0x80202718u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_8020271C: {
        /* @nimbus pc=8020271C word=C1680004 op=lfs */
        cpu->pc = 0x8020271Cu;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80202720: {
        /* @nimbus pc=80202720 word=C1480008 op=lfs */
        cpu->pc = 0x80202720u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80202724: {
        /* @nimbus pc=80202724 word=C00B0000 op=lfs */
        cpu->pc = 0x80202724u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80202728: {
        /* @nimbus pc=80202728 word=C1AB0004 op=lfs */
        cpu->pc = 0x80202728u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8020272C: {
        /* @nimbus pc=8020272C word=C18B0008 op=lfs */
        cpu->pc = 0x8020272Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202730: {
        /* @nimbus pc=80202730 word=EC000232 op=fmuls */
        cpu->pc = 0x80202730u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202734: {
        /* @nimbus pc=80202734 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x80202734u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202738: {
        /* @nimbus pc=80202738 word=D0010008 op=stfs */
        cpu->pc = 0x80202738u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8020273C: {
        /* @nimbus pc=8020273C word=ED8C02B2 op=fmuls */
        cpu->pc = 0x8020273Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[5] = n_gpr_5;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202740: {
        /* @nimbus pc=80202740 word=D1A1000C op=stfs */
        cpu->pc = 0x80202740u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202744: {
        /* @nimbus pc=80202744 word=D1810010 op=stfs */
        cpu->pc = 0x80202744u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202748: {
        /* @nimbus pc=80202748 word=C1AA0004 op=lfs */
        cpu->pc = 0x80202748u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8020274C: {
        /* @nimbus pc=8020274C word=C18A0008 op=lfs */
        cpu->pc = 0x8020274Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202750: {
        /* @nimbus pc=80202750 word=EC00682A op=fadds */
        cpu->pc = 0x80202750u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80202754: {
        /* @nimbus pc=80202754 word=EC00602A op=fadds */
        cpu->pc = 0x80202754u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
        }
    }
    n_80202758: {
        /* @nimbus pc=80202758 word=EC00482A op=fadds */
        cpu->pc = 0x80202758u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[5] = n_gpr_5;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_8020275C: {
        /* @nimbus pc=8020275C word=FC003800 op=fcmpu */
        cpu->pc = 0x8020275Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[5] = n_gpr_5;
        cpu->gpr[8] = n_gpr_8;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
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
    n_80202760: {
        /* @nimbus pc=80202760 word=4C620382 op=cror */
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
    n_80202764: {
        /* @nimbus pc=80202764 word=41830010 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80202774;
        }
    }
    n_80202768: {
        /* @nimbus pc=80202768 word=396B000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_8020276C: {
        /* @nimbus pc=8020276C word=39290001 op=addi */
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_9 = v1;
    }
    n_80202770: {
        /* @nimbus pc=80202770 word=4200FFAC op=bc */
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->pc = 0x8020271Cu;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_8020271C;
        } else {
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_80202774: {
        /* @nimbus pc=80202774 word=2C090008 op=cmpi */
        cpu->pc = 0x80202774u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x8u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x8u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202778: {
        /* @nimbus pc=80202778 word=41820234 op=bc */
        cpu->pc = 0x80202778u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_802029AC;
        }
    }
    n_8020277C: {
        /* @nimbus pc=8020277C word=38000008 op=addi */
        cpu->pc = 0x8020277Cu;
        n_downcount -= 12;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_0 = v0;
    }
    n_80202780: {
        /* @nimbus pc=80202780 word=3D208034 op=addis */
        cpu->pc = 0x80202780u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80202784: {
        /* @nimbus pc=80202784 word=7C0903A6 op=mtspr */
        cpu->pc = 0x80202784u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_ctr = v0;
    }
    n_80202788: {
        /* @nimbus pc=80202788 word=3D60803B op=addis */
        cpu->pc = 0x80202788u;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_11 = v0;
    }
    n_8020278C: {
        /* @nimbus pc=8020278C word=C0E95BC0 op=lfs */
        cpu->pc = 0x8020278Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_80202790: {
        /* @nimbus pc=80202790 word=396BCE84 op=addi */
        cpu->pc = 0x80202790u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_11 = v1;
    }
    n_80202794: {
        /* @nimbus pc=80202794 word=C10300A0 op=lfs */
        cpu->pc = 0x80202794u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xA0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_80202798: {
        /* @nimbus pc=80202798 word=39200000 op=addi */
        cpu->pc = 0x80202798u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_9 = v0;
    }
    n_8020279C: {
        /* @nimbus pc=8020279C word=C12300AC op=lfs */
        cpu->pc = 0x8020279Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xACu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_802027A0: {
        /* @nimbus pc=802027A0 word=390300A0 op=addi */
        cpu->pc = 0x802027A0u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xA0u);
        n_gpr_8 = v1;
    }
    n_802027A4: {
        /* @nimbus pc=802027A4 word=7CAA2B78 op=or */
        cpu->pc = 0x802027A4u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_802027A8: {
        /* @nimbus pc=802027A8 word=C1680004 op=lfs */
        cpu->pc = 0x802027A8u;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_802027AC: {
        /* @nimbus pc=802027AC word=C1480008 op=lfs */
        cpu->pc = 0x802027ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_802027B0: {
        /* @nimbus pc=802027B0 word=C00B0000 op=lfs */
        cpu->pc = 0x802027B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802027B4: {
        /* @nimbus pc=802027B4 word=C1AB0004 op=lfs */
        cpu->pc = 0x802027B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802027B8: {
        /* @nimbus pc=802027B8 word=C18B0008 op=lfs */
        cpu->pc = 0x802027B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802027BC: {
        /* @nimbus pc=802027BC word=EC000232 op=fmuls */
        cpu->pc = 0x802027BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802027C0: {
        /* @nimbus pc=802027C0 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x802027C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802027C4: {
        /* @nimbus pc=802027C4 word=D0010008 op=stfs */
        cpu->pc = 0x802027C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802027C8: {
        /* @nimbus pc=802027C8 word=ED8C02B2 op=fmuls */
        cpu->pc = 0x802027C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802027CC: {
        /* @nimbus pc=802027CC word=D1A1000C op=stfs */
        cpu->pc = 0x802027CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802027D0: {
        /* @nimbus pc=802027D0 word=D1810010 op=stfs */
        cpu->pc = 0x802027D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802027D4: {
        /* @nimbus pc=802027D4 word=C1AA0004 op=lfs */
        cpu->pc = 0x802027D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802027D8: {
        /* @nimbus pc=802027D8 word=C18A0008 op=lfs */
        cpu->pc = 0x802027D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802027DC: {
        /* @nimbus pc=802027DC word=EC00682A op=fadds */
        cpu->pc = 0x802027DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_802027E0: {
        /* @nimbus pc=802027E0 word=EC00602A op=fadds */
        cpu->pc = 0x802027E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
        }
    }
    n_802027E4: {
        /* @nimbus pc=802027E4 word=EC00482A op=fadds */
        cpu->pc = 0x802027E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_802027E8: {
        /* @nimbus pc=802027E8 word=FC003800 op=fcmpu */
        cpu->pc = 0x802027E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[8] = n_gpr_8;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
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
    n_802027EC: {
        /* @nimbus pc=802027EC word=4C620382 op=cror */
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
    n_802027F0: {
        /* @nimbus pc=802027F0 word=41830010 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80202800;
        }
    }
    n_802027F4: {
        /* @nimbus pc=802027F4 word=396B000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_802027F8: {
        /* @nimbus pc=802027F8 word=39290001 op=addi */
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_9 = v1;
    }
    n_802027FC: {
        /* @nimbus pc=802027FC word=4200FFAC op=bc */
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->pc = 0x802027A8u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_802027A8;
        } else {
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_80202800: {
        /* @nimbus pc=80202800 word=2C090008 op=cmpi */
        cpu->pc = 0x80202800u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x8u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x8u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202804: {
        /* @nimbus pc=80202804 word=418201A8 op=bc */
        cpu->pc = 0x80202804u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_802029AC;
        }
    }
    n_80202808: {
        /* @nimbus pc=80202808 word=38000008 op=addi */
        cpu->pc = 0x80202808u;
        n_downcount -= 12;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_0 = v0;
    }
    n_8020280C: {
        /* @nimbus pc=8020280C word=3D208034 op=addis */
        cpu->pc = 0x8020280Cu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80202810: {
        /* @nimbus pc=80202810 word=7C0903A6 op=mtspr */
        cpu->pc = 0x80202810u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_ctr = v0;
    }
    n_80202814: {
        /* @nimbus pc=80202814 word=3D60803B op=addis */
        cpu->pc = 0x80202814u;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_11 = v0;
    }
    n_80202818: {
        /* @nimbus pc=80202818 word=C0E95BC0 op=lfs */
        cpu->pc = 0x80202818u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_8020281C: {
        /* @nimbus pc=8020281C word=396BCE84 op=addi */
        cpu->pc = 0x8020281Cu;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_11 = v1;
    }
    n_80202820: {
        /* @nimbus pc=80202820 word=C10300B0 op=lfs */
        cpu->pc = 0x80202820u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xB0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_80202824: {
        /* @nimbus pc=80202824 word=39200000 op=addi */
        cpu->pc = 0x80202824u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_9 = v0;
    }
    n_80202828: {
        /* @nimbus pc=80202828 word=C12300BC op=lfs */
        cpu->pc = 0x80202828u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_8020282C: {
        /* @nimbus pc=8020282C word=390300B0 op=addi */
        cpu->pc = 0x8020282Cu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xB0u);
        n_gpr_8 = v1;
    }
    n_80202830: {
        /* @nimbus pc=80202830 word=7CAA2B78 op=or */
        cpu->pc = 0x80202830u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_80202834: {
        /* @nimbus pc=80202834 word=C1680004 op=lfs */
        cpu->pc = 0x80202834u;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80202838: {
        /* @nimbus pc=80202838 word=C1480008 op=lfs */
        cpu->pc = 0x80202838u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_8020283C: {
        /* @nimbus pc=8020283C word=C00B0000 op=lfs */
        cpu->pc = 0x8020283Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80202840: {
        /* @nimbus pc=80202840 word=C1AB0004 op=lfs */
        cpu->pc = 0x80202840u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80202844: {
        /* @nimbus pc=80202844 word=C18B0008 op=lfs */
        cpu->pc = 0x80202844u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202848: {
        /* @nimbus pc=80202848 word=EC000232 op=fmuls */
        cpu->pc = 0x80202848u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_8020284C: {
        /* @nimbus pc=8020284C word=EDAD02F2 op=fmuls */
        cpu->pc = 0x8020284Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202850: {
        /* @nimbus pc=80202850 word=D0010008 op=stfs */
        cpu->pc = 0x80202850u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202854: {
        /* @nimbus pc=80202854 word=ED8C02B2 op=fmuls */
        cpu->pc = 0x80202854u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202858: {
        /* @nimbus pc=80202858 word=D1A1000C op=stfs */
        cpu->pc = 0x80202858u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8020285C: {
        /* @nimbus pc=8020285C word=D1810010 op=stfs */
        cpu->pc = 0x8020285Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202860: {
        /* @nimbus pc=80202860 word=C1AA0004 op=lfs */
        cpu->pc = 0x80202860u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80202864: {
        /* @nimbus pc=80202864 word=C18A0008 op=lfs */
        cpu->pc = 0x80202864u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202868: {
        /* @nimbus pc=80202868 word=EC00682A op=fadds */
        cpu->pc = 0x80202868u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_8020286C: {
        /* @nimbus pc=8020286C word=EC00602A op=fadds */
        cpu->pc = 0x8020286Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
        }
    }
    n_80202870: {
        /* @nimbus pc=80202870 word=EC00482A op=fadds */
        cpu->pc = 0x80202870u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_80202874: {
        /* @nimbus pc=80202874 word=FC003800 op=fcmpu */
        cpu->pc = 0x80202874u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[8] = n_gpr_8;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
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
    n_80202878: {
        /* @nimbus pc=80202878 word=4C620382 op=cror */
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
    n_8020287C: {
        /* @nimbus pc=8020287C word=41830010 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8020288C;
        }
    }
    n_80202880: {
        /* @nimbus pc=80202880 word=396B000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_80202884: {
        /* @nimbus pc=80202884 word=39290001 op=addi */
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_9 = v1;
    }
    n_80202888: {
        /* @nimbus pc=80202888 word=4200FFAC op=bc */
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->pc = 0x80202834u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_80202834;
        } else {
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_8020288C: {
        /* @nimbus pc=8020288C word=2C090008 op=cmpi */
        cpu->pc = 0x8020288Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x8u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x8u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202890: {
        /* @nimbus pc=80202890 word=4182011C op=bc */
        cpu->pc = 0x80202890u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_802029AC;
        }
    }
    n_80202894: {
        /* @nimbus pc=80202894 word=38000008 op=addi */
        cpu->pc = 0x80202894u;
        n_downcount -= 12;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_0 = v0;
    }
    n_80202898: {
        /* @nimbus pc=80202898 word=3D208034 op=addis */
        cpu->pc = 0x80202898u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_8020289C: {
        /* @nimbus pc=8020289C word=7C0903A6 op=mtspr */
        cpu->pc = 0x8020289Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_ctr = v0;
    }
    n_802028A0: {
        /* @nimbus pc=802028A0 word=3D60803B op=addis */
        cpu->pc = 0x802028A0u;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_11 = v0;
    }
    n_802028A4: {
        /* @nimbus pc=802028A4 word=C0E95BC0 op=lfs */
        cpu->pc = 0x802028A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_802028A8: {
        /* @nimbus pc=802028A8 word=396BCE84 op=addi */
        cpu->pc = 0x802028A8u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_11 = v1;
    }
    n_802028AC: {
        /* @nimbus pc=802028AC word=C10300C0 op=lfs */
        cpu->pc = 0x802028ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_802028B0: {
        /* @nimbus pc=802028B0 word=39200000 op=addi */
        cpu->pc = 0x802028B0u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_9 = v0;
    }
    n_802028B4: {
        /* @nimbus pc=802028B4 word=C12300CC op=lfs */
        cpu->pc = 0x802028B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xCCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_802028B8: {
        /* @nimbus pc=802028B8 word=390300C0 op=addi */
        cpu->pc = 0x802028B8u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xC0u);
        n_gpr_8 = v1;
    }
    n_802028BC: {
        /* @nimbus pc=802028BC word=7CAA2B78 op=or */
        cpu->pc = 0x802028BCu;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_802028C0: {
        /* @nimbus pc=802028C0 word=C1680004 op=lfs */
        cpu->pc = 0x802028C0u;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_802028C4: {
        /* @nimbus pc=802028C4 word=C1480008 op=lfs */
        cpu->pc = 0x802028C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_802028C8: {
        /* @nimbus pc=802028C8 word=C00B0000 op=lfs */
        cpu->pc = 0x802028C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_802028CC: {
        /* @nimbus pc=802028CC word=C1AB0004 op=lfs */
        cpu->pc = 0x802028CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802028D0: {
        /* @nimbus pc=802028D0 word=C18B0008 op=lfs */
        cpu->pc = 0x802028D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802028D4: {
        /* @nimbus pc=802028D4 word=EC000232 op=fmuls */
        cpu->pc = 0x802028D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802028D8: {
        /* @nimbus pc=802028D8 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x802028D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802028DC: {
        /* @nimbus pc=802028DC word=D0010008 op=stfs */
        cpu->pc = 0x802028DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802028E0: {
        /* @nimbus pc=802028E0 word=ED8C02B2 op=fmuls */
        cpu->pc = 0x802028E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[8] = n_gpr_8;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_802028E4: {
        /* @nimbus pc=802028E4 word=D1A1000C op=stfs */
        cpu->pc = 0x802028E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802028E8: {
        /* @nimbus pc=802028E8 word=D1810010 op=stfs */
        cpu->pc = 0x802028E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_802028EC: {
        /* @nimbus pc=802028EC word=C1AA0004 op=lfs */
        cpu->pc = 0x802028ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_802028F0: {
        /* @nimbus pc=802028F0 word=C18A0008 op=lfs */
        cpu->pc = 0x802028F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_802028F4: {
        /* @nimbus pc=802028F4 word=EC00682A op=fadds */
        cpu->pc = 0x802028F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_802028F8: {
        /* @nimbus pc=802028F8 word=EC00602A op=fadds */
        cpu->pc = 0x802028F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
        }
    }
    n_802028FC: {
        /* @nimbus pc=802028FC word=EC00482A op=fadds */
        cpu->pc = 0x802028FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[8] = n_gpr_8;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_80202900: {
        /* @nimbus pc=80202900 word=FC003800 op=fcmpu */
        cpu->pc = 0x80202900u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[8] = n_gpr_8;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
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
    n_80202904: {
        /* @nimbus pc=80202904 word=4C620382 op=cror */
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
    n_80202908: {
        /* @nimbus pc=80202908 word=41830010 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80202918;
        }
    }
    n_8020290C: {
        /* @nimbus pc=8020290C word=396B000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_80202910: {
        /* @nimbus pc=80202910 word=39290001 op=addi */
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_9 = v1;
    }
    n_80202914: {
        /* @nimbus pc=80202914 word=4200FFAC op=bc */
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->pc = 0x802028C0u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_802028C0;
        } else {
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_80202918: {
        /* @nimbus pc=80202918 word=2C090008 op=cmpi */
        cpu->pc = 0x80202918u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x8u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x8u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8020291C: {
        /* @nimbus pc=8020291C word=41820090 op=bc */
        cpu->pc = 0x8020291Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_802029AC;
        }
    }
    n_80202920: {
        /* @nimbus pc=80202920 word=39000008 op=addi */
        cpu->pc = 0x80202920u;
        n_downcount -= 12;
        const u32 v0 = (0x0u + 0x8u);
        n_gpr_8 = v0;
    }
    n_80202924: {
        /* @nimbus pc=80202924 word=3D208034 op=addis */
        cpu->pc = 0x80202924u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80202928: {
        /* @nimbus pc=80202928 word=7D0903A6 op=mtspr */
        cpu->pc = 0x80202928u;
        const u32 v0 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        n_ctr = v0;
    }
    n_8020292C: {
        /* @nimbus pc=8020292C word=C10300DC op=lfs */
        cpu->pc = 0x8020292Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xDCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_80202930: {
        /* @nimbus pc=80202930 word=C0E95BC0 op=lfs */
        cpu->pc = 0x80202930u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x5BC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_80202934: {
        /* @nimbus pc=80202934 word=3D60803B op=addis */
        cpu->pc = 0x80202934u;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_11 = v0;
    }
    n_80202938: {
        /* @nimbus pc=80202938 word=C12300D0 op=lfs */
        cpu->pc = 0x80202938u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xD0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_8020293C: {
        /* @nimbus pc=8020293C word=7CAA2B78 op=or */
        cpu->pc = 0x8020293Cu;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_80202940: {
        /* @nimbus pc=80202940 word=396BCE84 op=addi */
        cpu->pc = 0x80202940u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0xFFFFCE84u);
        n_gpr_11 = v1;
    }
    n_80202944: {
        /* @nimbus pc=80202944 word=39200000 op=addi */
        cpu->pc = 0x80202944u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_9 = v0;
    }
    n_80202948: {
        /* @nimbus pc=80202948 word=386300D0 op=addi */
        cpu->pc = 0x80202948u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xD0u);
        n_gpr_3 = v1;
    }
    n_8020294C: {
        /* @nimbus pc=8020294C word=C1630004 op=lfs */
        cpu->pc = 0x8020294Cu;
        n_downcount -= 19;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80202950: {
        /* @nimbus pc=80202950 word=C1430008 op=lfs */
        cpu->pc = 0x80202950u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80202954: {
        /* @nimbus pc=80202954 word=C00B0000 op=lfs */
        cpu->pc = 0x80202954u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80202958: {
        /* @nimbus pc=80202958 word=C1AB0004 op=lfs */
        cpu->pc = 0x80202958u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8020295C: {
        /* @nimbus pc=8020295C word=C18B0008 op=lfs */
        cpu->pc = 0x8020295Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202960: {
        /* @nimbus pc=80202960 word=EC000272 op=fmuls */
        cpu->pc = 0x80202960u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[3] = n_gpr_3;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x9u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202964: {
        /* @nimbus pc=80202964 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x80202964u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[3] = n_gpr_3;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202968: {
        /* @nimbus pc=80202968 word=D0010008 op=stfs */
        cpu->pc = 0x80202968u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8020296C: {
        /* @nimbus pc=8020296C word=ED8C02B2 op=fmuls */
        cpu->pc = 0x8020296Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[3] = n_gpr_3;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->ctr = n_ctr;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202970: {
        /* @nimbus pc=80202970 word=D1A1000C op=stfs */
        cpu->pc = 0x80202970u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202974: {
        /* @nimbus pc=80202974 word=D1810010 op=stfs */
        cpu->pc = 0x80202974u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80202978: {
        /* @nimbus pc=80202978 word=C1AA0004 op=lfs */
        cpu->pc = 0x80202978u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8020297C: {
        /* @nimbus pc=8020297C word=C18A0008 op=lfs */
        cpu->pc = 0x8020297Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202980: {
        /* @nimbus pc=80202980 word=EC00682A op=fadds */
        cpu->pc = 0x80202980u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80202984: {
        /* @nimbus pc=80202984 word=EC00602A op=fadds */
        cpu->pc = 0x80202984u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
        }
    }
    n_80202988: {
        /* @nimbus pc=80202988 word=EC00402A op=fadds */
        cpu->pc = 0x80202988u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[3] = n_gpr_3;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x8u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x8u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_8020298C: {
        /* @nimbus pc=8020298C word=FC003800 op=fcmpu */
        cpu->pc = 0x8020298Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->ctr = n_ctr;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[3] = n_gpr_3;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->ctr = n_ctr;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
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
    n_80202990: {
        /* @nimbus pc=80202990 word=4C620382 op=cror */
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
    n_80202994: {
        /* @nimbus pc=80202994 word=41830010 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_802029A4;
        }
    }
    n_80202998: {
        /* @nimbus pc=80202998 word=396B000C op=addi */
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0xCu);
        n_gpr_11 = v1;
    }
    n_8020299C: {
        /* @nimbus pc=8020299C word=39290001 op=addi */
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_9 = v1;
    }
    n_802029A0: {
        /* @nimbus pc=802029A0 word=4200FFAC op=bc */
        const u32 v0 = n_ctr;
        const u32 v1 = (v0 - 0x1u);
        n_ctr = v1;
        if ((v1 != 0x0u)) {
            const s64 v2 = n_downcount;
            if ((v2 <= (-256ll))) {
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->ctr = n_ctr;
                cpu->pc = 0x8020294Cu;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_8020294C;
        } else {
            cpu->gpr[11] = n_gpr_11;
            cpu->ctr = n_ctr;
        }
    }
    n_802029A4: {
        /* @nimbus pc=802029A4 word=2C090008 op=cmpi */
        cpu->pc = 0x802029A4u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x8u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x8u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_802029A8: {
        /* @nimbus pc=802029A8 word=40820028 op=bc */
        cpu->pc = 0x802029A8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_802029D0;
        }
    }
    n_802029AC: {
        /* @nimbus pc=802029AC word=3D20803B op=addis */
        cpu->pc = 0x802029ACu;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_9 = v0;
    }
    n_802029B0: {
        /* @nimbus pc=802029B0 word=8169D7EC op=lwz */
        cpu->pc = 0x802029B0u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xFFFFD7ECu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_802029B4: {
        /* @nimbus pc=802029B4 word=2C0B0000 op=cmpi */
        cpu->pc = 0x802029B4u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_802029B8: {
        /* @nimbus pc=802029B8 word=41820010 op=bc */
        cpu->pc = 0x802029B8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        cpu->cr = (cpu->cr & 0xFFFFFFF0u) | (((u32)(n_cr_7) & 15u) << 0);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[11] = n_gpr_11;
            goto n_802029C8;
        }
    }
    n_802029BC: {
        /* @nimbus pc=802029BC word=812B0390 op=lwz */
        cpu->pc = 0x802029BCu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x390u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_802029C0: {
        /* @nimbus pc=802029C0 word=39290001 op=addi */
        cpu->pc = 0x802029C0u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_9 = v1;
    }
    n_802029C4: {
        /* @nimbus pc=802029C4 word=912B0390 op=stw */
        cpu->pc = 0x802029C4u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x390u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_802029C8: {
        /* @nimbus pc=802029C8 word=38600000 op=addi */
        cpu->pc = 0x802029C8u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_802029CC: {
        /* @nimbus pc=802029CC word=48000008 op=b */
        cpu->pc = 0x802029CCu;
        goto n_802029D4;
    }
    n_802029D0: {
        /* @nimbus pc=802029D0 word=38600001 op=addi */
        cpu->pc = 0x802029D0u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_802029D4: {
        /* @nimbus pc=802029D4 word=BB61001C op=lmw */
        cpu->pc = 0x802029D4u;
        n_downcount -= 13;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_27 = v2;
        cpu->gpr[27] = n_gpr_27;
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_28 = v3;
        cpu->gpr[28] = n_gpr_28;
        u64 n_tx_v4;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x8u), 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        n_gpr_29 = v4;
        cpu->gpr[29] = n_gpr_29;
        u64 n_tx_v5;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0xCu), 4u, &n_tx_v5)) return;
        const u32 v5 = (u32)n_tx_v5;
        n_gpr_30 = v5;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v6;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x10u), 4u, &n_tx_v6)) return;
        const u32 v6 = (u32)n_tx_v6;
        n_gpr_31 = v6;
        cpu->gpr[31] = n_gpr_31;
    }
    n_802029D8: {
        /* @nimbus pc=802029D8 word=38210030 op=addi */
        cpu->pc = 0x802029D8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x30u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_802029DC: {
        /* @nimbus pc=802029DC word=4E800020 op=bclr */
        cpu->pc = 0x802029DCu;
        const u32 v0 = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            return;
        }
    }
    cpu->pc = 0x802029E0u;
    cpu->downcount = n_downcount;
    return;
}

void func_80202074(NimbusCPU *cpu) {
    NimbusHandTx2 frame;
    if (cpu->pc != 0x80202074u || !nimbus_hand_tx2_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_80202074_base(cpu);
        return;
    }
    nimbus_hand_br_func_80202074(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx2_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_80202074_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx2_commit(cpu, &frame);
    if (frame.indirect) NIMBUS_TEST_INDIRECT(frame.indirect_target, frame.indirect_return);
}

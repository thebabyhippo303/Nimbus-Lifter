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

/* Nimbus 0.1.0; options 43a56beb6469a9df99054506d37a15415a70bcaa2078f7ee64a01bf514b5291a. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_801AAFB8(NimbusCPU *cpu) {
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
    u32 n_gpr_23 = cpu->gpr[23];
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
    f64 n_fpr_31 = cpu->fpr[31];
    f64 n_ps1_0 = cpu->ps1[0];
    f64 n_ps1_1 = cpu->ps1[1];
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
    u32 n_xer_ca = ((cpu->xer >> 29) & 1u);
    u32 n_lr = cpu->lr;
    s64 n_downcount = cpu->downcount;
    bool n_cycle_801AB504 = false;
    switch (cpu->pc) {
        case 0x801AAFB8u: goto n_801AAFB8;
        case 0x801AAFBCu: goto n_801AAFBC;
        case 0x801AAFC0u: goto n_801AAFC0;
        case 0x801AAFC4u: goto n_801AAFC4;
        case 0x801AAFC8u: goto n_801AAFC8;
        case 0x801AAFCCu: goto n_801AAFCC;
        case 0x801AAFD0u: goto n_801AAFD0;
        case 0x801AAFD4u: goto n_801AAFD4;
        case 0x801AAFD8u: goto n_801AAFD8;
        case 0x801AAFDCu: goto n_801AAFDC;
        case 0x801AAFE0u: goto n_801AAFE0;
        case 0x801AAFE4u: goto n_801AAFE4;
        case 0x801AAFE8u: goto n_801AAFE8;
        case 0x801AAFECu: goto n_801AAFEC;
        case 0x801AAFF0u: goto n_801AAFF0;
        case 0x801AAFF4u: goto n_801AAFF4;
        case 0x801AAFF8u: goto n_801AAFF8;
        case 0x801AAFFCu: goto n_801AAFFC;
        case 0x801AB000u: goto n_801AB000;
        case 0x801AB004u: goto n_801AB004;
        case 0x801AB008u: goto n_801AB008;
        case 0x801AB00Cu: goto n_801AB00C;
        case 0x801AB010u: goto n_801AB010;
        case 0x801AB014u: goto n_801AB014;
        case 0x801AB018u: goto n_801AB018;
        case 0x801AB01Cu: goto n_801AB01C;
        case 0x801AB020u: goto n_801AB020;
        case 0x801AB024u: goto n_801AB024;
        case 0x801AB028u: goto n_801AB028;
        case 0x801AB02Cu: goto n_801AB02C;
        case 0x801AB030u: goto n_801AB030;
        case 0x801AB034u: goto n_801AB034;
        case 0x801AB038u: goto n_801AB038;
        case 0x801AB03Cu: goto n_801AB03C;
        case 0x801AB040u: goto n_801AB040;
        case 0x801AB044u: goto n_801AB044;
        case 0x801AB048u: goto n_801AB048;
        case 0x801AB04Cu: goto n_801AB04C;
        case 0x801AB050u: goto n_801AB050;
        case 0x801AB054u: goto n_801AB054;
        case 0x801AB058u: goto n_801AB058;
        case 0x801AB05Cu: goto n_801AB05C;
        case 0x801AB060u: goto n_801AB060;
        case 0x801AB064u: goto n_801AB064;
        case 0x801AB068u: goto n_801AB068;
        case 0x801AB06Cu: goto n_801AB06C;
        case 0x801AB070u: goto n_801AB070;
        case 0x801AB074u: goto n_801AB074;
        case 0x801AB078u: goto n_801AB078;
        case 0x801AB07Cu: goto n_801AB07C;
        case 0x801AB080u: goto n_801AB080;
        case 0x801AB084u: goto n_801AB084;
        case 0x801AB088u: goto n_801AB088;
        case 0x801AB08Cu: goto n_801AB08C;
        case 0x801AB090u: goto n_801AB090;
        case 0x801AB094u: goto n_801AB094;
        case 0x801AB098u: goto n_801AB098;
        case 0x801AB09Cu: goto n_801AB09C;
        case 0x801AB0A0u: goto n_801AB0A0;
        case 0x801AB0A4u: goto n_801AB0A4;
        case 0x801AB0A8u: goto n_801AB0A8;
        case 0x801AB0ACu: goto n_801AB0AC;
        case 0x801AB0B0u: goto n_801AB0B0;
        case 0x801AB0B4u: goto n_801AB0B4;
        case 0x801AB0B8u: goto n_801AB0B8;
        case 0x801AB0BCu: goto n_801AB0BC;
        case 0x801AB0C0u: goto n_801AB0C0;
        case 0x801AB0C4u: goto n_801AB0C4;
        case 0x801AB0C8u: goto n_801AB0C8;
        case 0x801AB0CCu: goto n_801AB0CC;
        case 0x801AB0D0u: goto n_801AB0D0;
        case 0x801AB0D4u: goto n_801AB0D4;
        case 0x801AB0D8u: goto n_801AB0D8;
        case 0x801AB0DCu: goto n_801AB0DC;
        case 0x801AB0E0u: goto n_801AB0E0;
        case 0x801AB0E4u: goto n_801AB0E4;
        case 0x801AB0E8u: goto n_801AB0E8;
        case 0x801AB0ECu: goto n_801AB0EC;
        case 0x801AB0F0u: goto n_801AB0F0;
        case 0x801AB0F4u: goto n_801AB0F4;
        case 0x801AB0F8u: goto n_801AB0F8;
        case 0x801AB0FCu: goto n_801AB0FC;
        case 0x801AB100u: goto n_801AB100;
        case 0x801AB104u: goto n_801AB104;
        case 0x801AB108u: goto n_801AB108;
        case 0x801AB10Cu: goto n_801AB10C;
        case 0x801AB110u: goto n_801AB110;
        case 0x801AB114u: goto n_801AB114;
        case 0x801AB118u: goto n_801AB118;
        case 0x801AB11Cu: goto n_801AB11C;
        case 0x801AB120u: goto n_801AB120;
        case 0x801AB124u: goto n_801AB124;
        case 0x801AB128u: goto n_801AB128;
        case 0x801AB12Cu: goto n_801AB12C;
        case 0x801AB130u: goto n_801AB130;
        case 0x801AB134u: goto n_801AB134;
        case 0x801AB138u: goto n_801AB138;
        case 0x801AB13Cu: goto n_801AB13C;
        case 0x801AB140u: goto n_801AB140;
        case 0x801AB144u: goto n_801AB144;
        case 0x801AB148u: goto n_801AB148;
        case 0x801AB14Cu: goto n_801AB14C;
        case 0x801AB150u: goto n_801AB150;
        case 0x801AB154u: goto n_801AB154;
        case 0x801AB158u: goto n_801AB158;
        case 0x801AB15Cu: goto n_801AB15C;
        case 0x801AB160u: goto n_801AB160;
        case 0x801AB164u: goto n_801AB164;
        case 0x801AB168u: goto n_801AB168;
        case 0x801AB16Cu: goto n_801AB16C;
        case 0x801AB170u: goto n_801AB170;
        case 0x801AB174u: goto n_801AB174;
        case 0x801AB178u: goto n_801AB178;
        case 0x801AB17Cu: goto n_801AB17C;
        case 0x801AB180u: goto n_801AB180;
        case 0x801AB184u: goto n_801AB184;
        case 0x801AB188u: goto n_801AB188;
        case 0x801AB18Cu: goto n_801AB18C;
        case 0x801AB190u: goto n_801AB190;
        case 0x801AB194u: goto n_801AB194;
        case 0x801AB198u: goto n_801AB198;
        case 0x801AB19Cu: goto n_801AB19C;
        case 0x801AB1A0u: goto n_801AB1A0;
        case 0x801AB1A4u: goto n_801AB1A4;
        case 0x801AB1A8u: goto n_801AB1A8;
        case 0x801AB1ACu: goto n_801AB1AC;
        case 0x801AB1B0u: goto n_801AB1B0;
        case 0x801AB1B4u: goto n_801AB1B4;
        case 0x801AB1B8u: goto n_801AB1B8;
        case 0x801AB1BCu: goto n_801AB1BC;
        case 0x801AB1C0u: goto n_801AB1C0;
        case 0x801AB1C4u: goto n_801AB1C4;
        case 0x801AB1C8u: goto n_801AB1C8;
        case 0x801AB1CCu: goto n_801AB1CC;
        case 0x801AB1D0u: goto n_801AB1D0;
        case 0x801AB1D4u: goto n_801AB1D4;
        case 0x801AB1D8u: goto n_801AB1D8;
        case 0x801AB1DCu: goto n_801AB1DC;
        case 0x801AB1E0u: goto n_801AB1E0;
        case 0x801AB1E4u: goto n_801AB1E4;
        case 0x801AB1E8u: goto n_801AB1E8;
        case 0x801AB1ECu: goto n_801AB1EC;
        case 0x801AB1F0u: goto n_801AB1F0;
        case 0x801AB1F4u: goto n_801AB1F4;
        case 0x801AB1F8u: goto n_801AB1F8;
        case 0x801AB1FCu: goto n_801AB1FC;
        case 0x801AB200u: goto n_801AB200;
        case 0x801AB204u: goto n_801AB204;
        case 0x801AB208u: goto n_801AB208;
        case 0x801AB20Cu: goto n_801AB20C;
        case 0x801AB210u: goto n_801AB210;
        case 0x801AB214u: goto n_801AB214;
        case 0x801AB218u: goto n_801AB218;
        case 0x801AB21Cu: goto n_801AB21C;
        case 0x801AB220u: goto n_801AB220;
        case 0x801AB224u: goto n_801AB224;
        case 0x801AB228u: goto n_801AB228;
        case 0x801AB22Cu: goto n_801AB22C;
        case 0x801AB230u: goto n_801AB230;
        case 0x801AB234u: goto n_801AB234;
        case 0x801AB238u: goto n_801AB238;
        case 0x801AB23Cu: goto n_801AB23C;
        case 0x801AB240u: goto n_801AB240;
        case 0x801AB244u: goto n_801AB244;
        case 0x801AB248u: goto n_801AB248;
        case 0x801AB24Cu: goto n_801AB24C;
        case 0x801AB250u: goto n_801AB250;
        case 0x801AB254u: goto n_801AB254;
        case 0x801AB258u: goto n_801AB258;
        case 0x801AB25Cu: goto n_801AB25C;
        case 0x801AB260u: goto n_801AB260;
        case 0x801AB264u: goto n_801AB264;
        case 0x801AB268u: goto n_801AB268;
        case 0x801AB26Cu: goto n_801AB26C;
        case 0x801AB270u: goto n_801AB270;
        case 0x801AB274u: goto n_801AB274;
        case 0x801AB278u: goto n_801AB278;
        case 0x801AB27Cu: goto n_801AB27C;
        case 0x801AB280u: goto n_801AB280;
        case 0x801AB284u: goto n_801AB284;
        case 0x801AB288u: goto n_801AB288;
        case 0x801AB28Cu: goto n_801AB28C;
        case 0x801AB290u: goto n_801AB290;
        case 0x801AB294u: goto n_801AB294;
        case 0x801AB298u: goto n_801AB298;
        case 0x801AB29Cu: goto n_801AB29C;
        case 0x801AB2A0u: goto n_801AB2A0;
        case 0x801AB2A4u: goto n_801AB2A4;
        case 0x801AB2A8u: goto n_801AB2A8;
        case 0x801AB2ACu: goto n_801AB2AC;
        case 0x801AB2B0u: goto n_801AB2B0;
        case 0x801AB2B4u: goto n_801AB2B4;
        case 0x801AB2B8u: goto n_801AB2B8;
        case 0x801AB2BCu: goto n_801AB2BC;
        case 0x801AB2C0u: goto n_801AB2C0;
        case 0x801AB2C4u: goto n_801AB2C4;
        case 0x801AB2C8u: goto n_801AB2C8;
        case 0x801AB2CCu: goto n_801AB2CC;
        case 0x801AB2D0u: goto n_801AB2D0;
        case 0x801AB2D4u: goto n_801AB2D4;
        case 0x801AB2D8u: goto n_801AB2D8;
        case 0x801AB2DCu: goto n_801AB2DC;
        case 0x801AB2E0u: goto n_801AB2E0;
        case 0x801AB2E4u: goto n_801AB2E4;
        case 0x801AB2E8u: goto n_801AB2E8;
        case 0x801AB2ECu: goto n_801AB2EC;
        case 0x801AB2F0u: goto n_801AB2F0;
        case 0x801AB2F4u: goto n_801AB2F4;
        case 0x801AB2F8u: goto n_801AB2F8;
        case 0x801AB2FCu: goto n_801AB2FC;
        case 0x801AB300u: goto n_801AB300;
        case 0x801AB304u: goto n_801AB304;
        case 0x801AB308u: goto n_801AB308;
        case 0x801AB30Cu: goto n_801AB30C;
        case 0x801AB310u: goto n_801AB310;
        case 0x801AB314u: goto n_801AB314;
        case 0x801AB318u: goto n_801AB318;
        case 0x801AB31Cu: goto n_801AB31C;
        case 0x801AB320u: goto n_801AB320;
        case 0x801AB324u: goto n_801AB324;
        case 0x801AB328u: goto n_801AB328;
        case 0x801AB32Cu: goto n_801AB32C;
        case 0x801AB330u: goto n_801AB330;
        case 0x801AB334u: goto n_801AB334;
        case 0x801AB338u: goto n_801AB338;
        case 0x801AB33Cu: goto n_801AB33C;
        case 0x801AB340u: goto n_801AB340;
        case 0x801AB344u: goto n_801AB344;
        case 0x801AB348u: goto n_801AB348;
        case 0x801AB34Cu: goto n_801AB34C;
        case 0x801AB350u: goto n_801AB350;
        case 0x801AB354u: goto n_801AB354;
        case 0x801AB358u: goto n_801AB358;
        case 0x801AB35Cu: goto n_801AB35C;
        case 0x801AB360u: goto n_801AB360;
        case 0x801AB364u: goto n_801AB364;
        case 0x801AB368u: goto n_801AB368;
        case 0x801AB36Cu: goto n_801AB36C;
        case 0x801AB370u: goto n_801AB370;
        case 0x801AB374u: goto n_801AB374;
        case 0x801AB378u: goto n_801AB378;
        case 0x801AB37Cu: goto n_801AB37C;
        case 0x801AB380u: goto n_801AB380;
        case 0x801AB384u: goto n_801AB384;
        case 0x801AB388u: goto n_801AB388;
        case 0x801AB38Cu: goto n_801AB38C;
        case 0x801AB390u: goto n_801AB390;
        case 0x801AB394u: goto n_801AB394;
        case 0x801AB398u: goto n_801AB398;
        case 0x801AB39Cu: goto n_801AB39C;
        case 0x801AB3A0u: goto n_801AB3A0;
        case 0x801AB3A4u: goto n_801AB3A4;
        case 0x801AB3A8u: goto n_801AB3A8;
        case 0x801AB3ACu: goto n_801AB3AC;
        case 0x801AB3B0u: goto n_801AB3B0;
        case 0x801AB3B4u: goto n_801AB3B4;
        case 0x801AB3B8u: goto n_801AB3B8;
        case 0x801AB3BCu: goto n_801AB3BC;
        case 0x801AB3C0u: goto n_801AB3C0;
        case 0x801AB3C4u: goto n_801AB3C4;
        case 0x801AB3C8u: goto n_801AB3C8;
        case 0x801AB3CCu: goto n_801AB3CC;
        case 0x801AB3D0u: goto n_801AB3D0;
        case 0x801AB3D4u: goto n_801AB3D4;
        case 0x801AB3D8u: goto n_801AB3D8;
        case 0x801AB3DCu: goto n_801AB3DC;
        case 0x801AB3E0u: goto n_801AB3E0;
        case 0x801AB3E4u: goto n_801AB3E4;
        case 0x801AB3E8u: goto n_801AB3E8;
        case 0x801AB3ECu: goto n_801AB3EC;
        case 0x801AB3F0u: goto n_801AB3F0;
        case 0x801AB3F4u: goto n_801AB3F4;
        case 0x801AB3F8u: goto n_801AB3F8;
        case 0x801AB3FCu: goto n_801AB3FC;
        case 0x801AB400u: goto n_801AB400;
        case 0x801AB404u: goto n_801AB404;
        case 0x801AB408u: goto n_801AB408;
        case 0x801AB40Cu: goto n_801AB40C;
        case 0x801AB410u: goto n_801AB410;
        case 0x801AB414u: goto n_801AB414;
        case 0x801AB418u: goto n_801AB418;
        case 0x801AB41Cu: goto n_801AB41C;
        case 0x801AB420u: goto n_801AB420;
        case 0x801AB424u: goto n_801AB424;
        case 0x801AB428u: goto n_801AB428;
        case 0x801AB42Cu: goto n_801AB42C;
        case 0x801AB430u: goto n_801AB430;
        case 0x801AB434u: goto n_801AB434;
        case 0x801AB438u: goto n_801AB438;
        case 0x801AB43Cu: goto n_801AB43C;
        case 0x801AB440u: goto n_801AB440;
        case 0x801AB444u: goto n_801AB444;
        case 0x801AB448u: goto n_801AB448;
        case 0x801AB44Cu: goto n_801AB44C;
        case 0x801AB450u: goto n_801AB450;
        case 0x801AB454u: goto n_801AB454;
        case 0x801AB458u: goto n_801AB458;
        case 0x801AB45Cu: goto n_801AB45C;
        case 0x801AB460u: goto n_801AB460;
        case 0x801AB464u: goto n_801AB464;
        case 0x801AB468u: goto n_801AB468;
        case 0x801AB46Cu: goto n_801AB46C;
        case 0x801AB470u: goto n_801AB470;
        case 0x801AB474u: goto n_801AB474;
        case 0x801AB478u: goto n_801AB478;
        case 0x801AB47Cu: goto n_801AB47C;
        case 0x801AB480u: goto n_801AB480;
        case 0x801AB484u: goto n_801AB484;
        case 0x801AB488u: goto n_801AB488;
        case 0x801AB48Cu: goto n_801AB48C;
        case 0x801AB490u: goto n_801AB490;
        case 0x801AB494u: goto n_801AB494;
        case 0x801AB498u: goto n_801AB498;
        case 0x801AB49Cu: goto n_801AB49C;
        case 0x801AB4A0u: goto n_801AB4A0;
        case 0x801AB4A4u: goto n_801AB4A4;
        case 0x801AB4A8u: goto n_801AB4A8;
        case 0x801AB4ACu: goto n_801AB4AC;
        case 0x801AB4B0u: goto n_801AB4B0;
        case 0x801AB4B4u: goto n_801AB4B4;
        case 0x801AB4B8u: goto n_801AB4B8;
        case 0x801AB4BCu: goto n_801AB4BC;
        case 0x801AB4C0u: goto n_801AB4C0;
        case 0x801AB4C4u: goto n_801AB4C4;
        case 0x801AB4C8u: goto n_801AB4C8;
        case 0x801AB4CCu: goto n_801AB4CC;
        case 0x801AB4D0u: goto n_801AB4D0;
        case 0x801AB4D4u: goto n_801AB4D4;
        case 0x801AB4D8u: goto n_801AB4D8;
        case 0x801AB4DCu: goto n_801AB4DC;
        case 0x801AB4E0u: goto n_801AB4E0;
        case 0x801AB4E4u: goto n_801AB4E4;
        case 0x801AB4E8u: goto n_801AB4E8;
        case 0x801AB4ECu: goto n_801AB4EC;
        case 0x801AB4F0u: goto n_801AB4F0;
        case 0x801AB4F4u: goto n_801AB4F4;
        case 0x801AB4F8u: goto n_801AB4F8;
        case 0x801AB4FCu: goto n_801AB4FC;
        case 0x801AB500u: goto n_801AB500;
        case 0x801AB504u: goto n_801AB504;
        case 0x801AB508u: goto n_801AB508;
        case 0x801AB50Cu: goto n_801AB50C;
        case 0x801AB510u: goto n_801AB510;
        case 0x801AB514u: goto n_801AB514;
        case 0x801AB518u: goto n_801AB518;
        case 0x801AB51Cu: goto n_801AB51C;
        case 0x801AB520u: goto n_801AB520;
        case 0x801AB524u: goto n_801AB524;
        case 0x801AB528u: goto n_801AB528;
        case 0x801AB52Cu: goto n_801AB52C;
        case 0x801AB530u: goto n_801AB530;
        case 0x801AB534u: goto n_801AB534;
        case 0x801AB538u: goto n_801AB538;
        case 0x801AB53Cu: goto n_801AB53C;
        case 0x801AB540u: goto n_801AB540;
        case 0x801AB544u: goto n_801AB544;
        case 0x801AB548u: goto n_801AB548;
        case 0x801AB54Cu: goto n_801AB54C;
        case 0x801AB550u: goto n_801AB550;
        case 0x801AB554u: goto n_801AB554;
        case 0x801AB558u: goto n_801AB558;
        case 0x801AB55Cu: goto n_801AB55C;
        case 0x801AB560u: goto n_801AB560;
        case 0x801AB564u: goto n_801AB564;
        case 0x801AB568u: goto n_801AB568;
        case 0x801AB56Cu: goto n_801AB56C;
        case 0x801AB570u: goto n_801AB570;
        case 0x801AB574u: goto n_801AB574;
        case 0x801AB578u: goto n_801AB578;
        case 0x801AB57Cu: goto n_801AB57C;
        case 0x801AB580u: goto n_801AB580;
        case 0x801AB584u: goto n_801AB584;
        case 0x801AB588u: goto n_801AB588;
        case 0x801AB58Cu: goto n_801AB58C;
        case 0x801AB590u: goto n_801AB590;
        case 0x801AB594u: goto n_801AB594;
        case 0x801AB598u: goto n_801AB598;
        case 0x801AB59Cu: goto n_801AB59C;
        case 0x801AB5A0u: goto n_801AB5A0;
        case 0x801AB5A4u: goto n_801AB5A4;
        case 0x801AB5A8u: goto n_801AB5A8;
        case 0x801AB5ACu: goto n_801AB5AC;
        case 0x801AB5B0u: goto n_801AB5B0;
        case 0x801AB5B4u: goto n_801AB5B4;
        case 0x801AB5B8u: goto n_801AB5B8;
        case 0x801AB5BCu: goto n_801AB5BC;
        case 0x801AB5C0u: goto n_801AB5C0;
        case 0x801AB5C4u: goto n_801AB5C4;
        case 0x801AB5C8u: goto n_801AB5C8;
        case 0x801AB5CCu: goto n_801AB5CC;
        case 0x801AB5D0u: goto n_801AB5D0;
        case 0x801AB5D4u: goto n_801AB5D4;
        case 0x801AB5D8u: goto n_801AB5D8;
        case 0x801AB5DCu: goto n_801AB5DC;
        case 0x801AB5E0u: goto n_801AB5E0;
        case 0x801AB5E4u: goto n_801AB5E4;
        case 0x801AB5E8u: goto n_801AB5E8;
        case 0x801AB5ECu: goto n_801AB5EC;
        case 0x801AB5F0u: goto n_801AB5F0;
        case 0x801AB5F4u: goto n_801AB5F4;
        case 0x801AB5F8u: goto n_801AB5F8;
        case 0x801AB5FCu: goto n_801AB5FC;
        case 0x801AB600u: goto n_801AB600;
        case 0x801AB604u: goto n_801AB604;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_801AAFB8: {
        /* @nimbus pc=801AAFB8 word=9421FF48 op=stwu */
        cpu->pc = 0x801AAFB8u;
        n_downcount -= 45;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFF48u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_801AAFBC: {
        /* @nimbus pc=801AAFBC word=7C0802A6 op=mfspr */
        cpu->pc = 0x801AAFBCu;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_801AAFC0: {
        /* @nimbus pc=801AAFC0 word=DBE100B0 op=stfd */
        cpu->pc = 0x801AAFC0u;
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
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AAFC4: {
        /* @nimbus pc=801AAFC4 word=BEE1008C op=stmw */
        cpu->pc = 0x801AAFC4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8Cu);
        const u32 v2 = n_gpr_23;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_24;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_25;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
        const u32 v5 = n_gpr_26;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, (u64)(v5))) return;
        const u32 v6 = n_gpr_27;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x10u), 4u, (u64)(v6))) return;
        const u32 v7 = n_gpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x14u), 4u, (u64)(v7))) return;
        const u32 v8 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x18u), 4u, (u64)(v8))) return;
        const u32 v9 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x1Cu), 4u, (u64)(v9))) return;
        const u32 v10 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x20u), 4u, (u64)(v10))) return;
    }
    n_801AAFC8: {
        /* @nimbus pc=801AAFC8 word=900100BC op=stw */
        cpu->pc = 0x801AAFC8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xBCu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AAFCC: {
        /* @nimbus pc=801AAFCC word=C1430014 op=lfs */
        cpu->pc = 0x801AAFCCu;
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
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AAFD0: {
        /* @nimbus pc=801AAFD0 word=3D608034 op=addis */
        cpu->pc = 0x801AAFD0u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_11 = v0;
    }
    n_801AAFD4: {
        /* @nimbus pc=801AAFD4 word=C1230018 op=lfs */
        cpu->pc = 0x801AAFD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AAFD8: {
        /* @nimbus pc=801AAFD8 word=7C9D2378 op=or */
        cpu->pc = 0x801AAFD8u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v0 | v1);
        n_gpr_29 = v2;
        cpu->gpr[29] = n_gpr_29;
    }
    n_801AAFDC: {
        /* @nimbus pc=801AAFDC word=C103000C op=lfs */
        cpu->pc = 0x801AAFDCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AAFE0: {
        /* @nimbus pc=801AAFE0 word=7CB92B78 op=or */
        cpu->pc = 0x801AAFE0u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_25 = v2;
        cpu->gpr[25] = n_gpr_25;
    }
    n_801AAFE4: {
        /* @nimbus pc=801AAFE4 word=C0A3001C op=lfs */
        cpu->pc = 0x801AAFE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        cpu->fpr[5] = n_fpr_5;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_801AAFE8: {
        /* @nimbus pc=801AAFE8 word=EC0902B2 op=fmuls */
        cpu->pc = 0x801AAFE8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x9u, 0xAu);
    }
    n_801AAFEC: {
        /* @nimbus pc=801AAFEC word=C0E30020 op=lfs */
        cpu->pc = 0x801AAFECu;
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
    n_801AAFF0: {
        /* @nimbus pc=801AAFF0 word=7CD83378 op=or */
        cpu->pc = 0x801AAFF0u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v0 | v1);
        n_gpr_24 = v2;
        cpu->gpr[24] = n_gpr_24;
    }
    n_801AAFF4: {
        /* @nimbus pc=801AAFF4 word=C1A30010 op=lfs */
        cpu->pc = 0x801AAFF4u;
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
    n_801AAFF8: {
        /* @nimbus pc=801AAFF8 word=ED4502B2 op=fmuls */
        cpu->pc = 0x801AAFF8u;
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
        nimbus_ppc_fmuls(cpu, 0xAu, 0x5u, 0xAu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
    }
    n_801AAFFC: {
        /* @nimbus pc=801AAFFC word=C1830004 op=lfs */
        cpu->pc = 0x801AAFFCu;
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
    n_801AB000: {
        /* @nimbus pc=801AB000 word=EC0801F8 op=fmsubs */
        cpu->pc = 0x801AB000u;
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
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        if (v5) {
            n_fpr_0 = v4;
            cpu->fpr[0] = n_fpr_0;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801AB004: {
        /* @nimbus pc=801AB004 word=ED290372 op=fmuls */
        cpu->pc = 0x801AB004u;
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
        nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xDu);
    }
    n_801AB008: {
        /* @nimbus pc=801AB008 word=C1630000 op=lfs */
        cpu->pc = 0x801AB008u;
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
    n_801AB00C: {
        /* @nimbus pc=801AB00C word=ED8C0032 op=fmuls */
        cpu->pc = 0x801AB00Cu;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x0u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AB010: {
        /* @nimbus pc=801AB010 word=C0C30008 op=lfs */
        cpu->pc = 0x801AB010u;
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
    n_801AB014: {
        /* @nimbus pc=801AB014 word=EDAD51F8 op=fmsubs */
        cpu->pc = 0x801AB014u;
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
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_10;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_5 = cpu->fpr[5];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB018: {
        /* @nimbus pc=801AB018 word=C00B1374 op=lfs */
        cpu->pc = 0x801AB018u;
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
        const u32 v2 = (v1 + 0x1374u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB01C: {
        /* @nimbus pc=801AB01C word=ED084978 op=fmsubs */
        cpu->pc = 0x801AB01Cu;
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
        const f64 v2 = n_fpr_5;
        const f64 v3 = n_fpr_9;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_8 = v4;
            cpu->fpr[8] = n_fpr_8;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB020: {
        /* @nimbus pc=801AB020 word=7CF73B78 op=or */
        cpu->pc = 0x801AB020u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = n_gpr_7;
        const u32 v2 = (v0 | v1);
        n_gpr_23 = v2;
        cpu->gpr[23] = n_gpr_23;
    }
    n_801AB024: {
        /* @nimbus pc=801AB024 word=ED6B6378 op=fmsubs */
        cpu->pc = 0x801AB024u;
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
        const f64 v2 = n_fpr_13;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_11 = cpu->fpr[11];
        if (v5) {
            n_fpr_11 = v4;
            n_ps1_11 = v4;
            cpu->ps1[11] = n_ps1_11;
        }
    }
    n_801AB028: {
        /* @nimbus pc=801AB028 word=7D1C4378 op=or */
        cpu->pc = 0x801AB028u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v0 | v1);
        n_gpr_28 = v2;
        cpu->gpr[28] = n_gpr_28;
    }
    n_801AB02C: {
        /* @nimbus pc=801AB02C word=ED465A3A op=fmadds */
        cpu->pc = 0x801AB02Cu;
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
        const f64 v1 = n_fpr_6;
        const f64 v2 = n_fpr_8;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_10 = cpu->fpr[10];
        if (v5) {
            n_fpr_10 = v4;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801AB030: {
        /* @nimbus pc=801AB030 word=7D3B4B78 op=or */
        cpu->pc = 0x801AB030u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v0 | v1);
        n_gpr_27 = v2;
        cpu->gpr[27] = n_gpr_27;
    }
    n_801AB034: {
        /* @nimbus pc=801AB034 word=7D5A5378 op=or */
        cpu->pc = 0x801AB034u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v0 | v1);
        n_gpr_26 = v2;
        cpu->gpr[26] = n_gpr_26;
    }
    n_801AB038: {
        /* @nimbus pc=801AB038 word=FC0A0000 op=fcmpu */
        cpu->pc = 0x801AB038u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        const f64 v2 = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_801AB03C: {
        /* @nimbus pc=801AB03C word=4C620B82 op=cror */
        cpu->pc = 0x801AB03Cu;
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
    n_801AB040: {
        /* @nimbus pc=801AB040 word=41830020 op=bc */
        cpu->pc = 0x801AB040u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801AB060;
        }
    }
    n_801AB044: {
        /* @nimbus pc=801AB044 word=3D208034 op=addis */
        cpu->pc = 0x801AB044u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801AB048: {
        /* @nimbus pc=801AB048 word=C0091378 op=lfs */
        cpu->pc = 0x801AB048u;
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
        const u32 v2 = (v1 + 0x1378u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB04C: {
        /* @nimbus pc=801AB04C word=FC0A0000 op=fcmpu */
        cpu->pc = 0x801AB04Cu;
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
        const f64 v1 = n_fpr_10;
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
    n_801AB050: {
        /* @nimbus pc=801AB050 word=4C620382 op=cror */
        cpu->pc = 0x801AB050u;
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
    n_801AB054: {
        /* @nimbus pc=801AB054 word=4183000C op=bc */
        cpu->pc = 0x801AB054u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801AB060;
        }
    }
    n_801AB058: {
        /* @nimbus pc=801AB058 word=38600000 op=addi */
        cpu->pc = 0x801AB058u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801AB05C: {
        /* @nimbus pc=801AB05C word=48000594 op=b */
        cpu->pc = 0x801AB05Cu;
        goto n_801AB5F0;
    }
    n_801AB060: {
        /* @nimbus pc=801AB060 word=C0030000 op=lfs */
        cpu->pc = 0x801AB060u;
        n_downcount -= 55;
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
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB064: {
        /* @nimbus pc=801AB064 word=3BE10038 op=addi */
        cpu->pc = 0x801AB064u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        n_gpr_31 = v1;
    }
    n_801AB068: {
        /* @nimbus pc=801AB068 word=C1A30004 op=lfs */
        cpu->pc = 0x801AB068u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AB06C: {
        /* @nimbus pc=801AB06C word=3BC10008 op=addi */
        cpu->pc = 0x801AB06Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_30 = v1;
    }
    n_801AB070: {
        /* @nimbus pc=801AB070 word=C1830008 op=lfs */
        cpu->pc = 0x801AB070u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB074: {
        /* @nimbus pc=801AB074 word=39410018 op=addi */
        cpu->pc = 0x801AB074u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_10 = v1;
    }
    n_801AB078: {
        /* @nimbus pc=801AB078 word=D0010038 op=stfs */
        cpu->pc = 0x801AB078u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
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
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB07C: {
        /* @nimbus pc=801AB07C word=39010028 op=addi */
        cpu->pc = 0x801AB07Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_8 = v1;
    }
    n_801AB080: {
        /* @nimbus pc=801AB080 word=D1A1003C op=stfs */
        cpu->pc = 0x801AB080u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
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
    n_801AB084: {
        /* @nimbus pc=801AB084 word=38E10048 op=addi */
        cpu->pc = 0x801AB084u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        n_gpr_7 = v1;
    }
    n_801AB088: {
        /* @nimbus pc=801AB088 word=D1810040 op=stfs */
        cpu->pc = 0x801AB088u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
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
    n_801AB08C: {
        /* @nimbus pc=801AB08C word=80010038 op=lwz */
        cpu->pc = 0x801AB08Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB090: {
        /* @nimbus pc=801AB090 word=813F0004 op=lwz */
        cpu->pc = 0x801AB090u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AB094: {
        /* @nimbus pc=801AB094 word=817F0008 op=lwz */
        cpu->pc = 0x801AB094u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801AB098: {
        /* @nimbus pc=801AB098 word=90010008 op=stw */
        cpu->pc = 0x801AB098u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB09C: {
        /* @nimbus pc=801AB09C word=C183000C op=lfs */
        cpu->pc = 0x801AB09Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB0A0: {
        /* @nimbus pc=801AB0A0 word=913E0004 op=stw */
        cpu->pc = 0x801AB0A0u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB0A4: {
        /* @nimbus pc=801AB0A4 word=917E0008 op=stw */
        cpu->pc = 0x801AB0A4u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB0A8: {
        /* @nimbus pc=801AB0A8 word=C0030010 op=lfs */
        cpu->pc = 0x801AB0A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB0AC: {
        /* @nimbus pc=801AB0AC word=C1A30014 op=lfs */
        cpu->pc = 0x801AB0ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AB0B0: {
        /* @nimbus pc=801AB0B0 word=D1810038 op=stfs */
        cpu->pc = 0x801AB0B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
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
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB0B4: {
        /* @nimbus pc=801AB0B4 word=D001003C op=stfs */
        cpu->pc = 0x801AB0B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB0B8: {
        /* @nimbus pc=801AB0B8 word=D1A10040 op=stfs */
        cpu->pc = 0x801AB0B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x40u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB0BC: {
        /* @nimbus pc=801AB0BC word=80010038 op=lwz */
        cpu->pc = 0x801AB0BCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB0C0: {
        /* @nimbus pc=801AB0C0 word=817F0004 op=lwz */
        cpu->pc = 0x801AB0C0u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801AB0C4: {
        /* @nimbus pc=801AB0C4 word=813F0008 op=lwz */
        cpu->pc = 0x801AB0C4u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AB0C8: {
        /* @nimbus pc=801AB0C8 word=90010018 op=stw */
        cpu->pc = 0x801AB0C8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB0CC: {
        /* @nimbus pc=801AB0CC word=C1830018 op=lfs */
        cpu->pc = 0x801AB0CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB0D0: {
        /* @nimbus pc=801AB0D0 word=912A0008 op=stw */
        cpu->pc = 0x801AB0D0u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB0D4: {
        /* @nimbus pc=801AB0D4 word=916A0004 op=stw */
        cpu->pc = 0x801AB0D4u;
        const u32 v0 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB0D8: {
        /* @nimbus pc=801AB0D8 word=C1A30020 op=lfs */
        cpu->pc = 0x801AB0D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AB0DC: {
        /* @nimbus pc=801AB0DC word=C003001C op=lfs */
        cpu->pc = 0x801AB0DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB0E0: {
        /* @nimbus pc=801AB0E0 word=D1810038 op=stfs */
        cpu->pc = 0x801AB0E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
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
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB0E4: {
        /* @nimbus pc=801AB0E4 word=D001003C op=stfs */
        cpu->pc = 0x801AB0E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB0E8: {
        /* @nimbus pc=801AB0E8 word=D1A10040 op=stfs */
        cpu->pc = 0x801AB0E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x40u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB0EC: {
        /* @nimbus pc=801AB0EC word=81210038 op=lwz */
        cpu->pc = 0x801AB0ECu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AB0F0: {
        /* @nimbus pc=801AB0F0 word=817F0004 op=lwz */
        cpu->pc = 0x801AB0F0u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801AB0F4: {
        /* @nimbus pc=801AB0F4 word=801F0008 op=lwz */
        cpu->pc = 0x801AB0F4u;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB0F8: {
        /* @nimbus pc=801AB0F8 word=91210028 op=stw */
        cpu->pc = 0x801AB0F8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB0FC: {
        /* @nimbus pc=801AB0FC word=90080008 op=stw */
        cpu->pc = 0x801AB0FCu;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB100: {
        /* @nimbus pc=801AB100 word=91680004 op=stw */
        cpu->pc = 0x801AB100u;
        const u32 v0 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB104: {
        /* @nimbus pc=801AB104 word=C01E0004 op=lfs */
        cpu->pc = 0x801AB104u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[30] = n_gpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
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
    n_801AB108: {
        /* @nimbus pc=801AB108 word=C1BE0008 op=lfs */
        cpu->pc = 0x801AB108u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[30] = n_gpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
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
    n_801AB10C: {
        /* @nimbus pc=801AB10C word=C0210008 op=lfs */
        cpu->pc = 0x801AB10Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_801AB110: {
        /* @nimbus pc=801AB110 word=EC000032 op=fmuls */
        cpu->pc = 0x801AB110u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[7] = n_gpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[7] = n_gpr_7;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x0u);
    }
    n_801AB114: {
        /* @nimbus pc=801AB114 word=EDAD0372 op=fmuls */
        cpu->pc = 0x801AB114u;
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
        n_fpr_0 = cpu->fpr[0];
    }
    n_801AB118: {
        /* @nimbus pc=801AB118 word=D001004C op=stfs */
        cpu->pc = 0x801AB118u;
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
    n_801AB11C: {
        /* @nimbus pc=801AB11C word=EC210072 op=fmuls */
        cpu->pc = 0x801AB11Cu;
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
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AB120: {
        /* @nimbus pc=801AB120 word=D1A10050 op=stfs */
        cpu->pc = 0x801AB120u;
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB124: {
        /* @nimbus pc=801AB124 word=D0210048 op=stfs */
        cpu->pc = 0x801AB124u;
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
    n_801AB128: {
        /* @nimbus pc=801AB128 word=C0070004 op=lfs */
        cpu->pc = 0x801AB128u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_7;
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
    n_801AB12C: {
        /* @nimbus pc=801AB12C word=C1A70008 op=lfs */
        cpu->pc = 0x801AB12Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_7;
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
    n_801AB130: {
        /* @nimbus pc=801AB130 word=EC21002A op=fadds */
        cpu->pc = 0x801AB130u;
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
    n_801AB134: {
        /* @nimbus pc=801AB134 word=EC21682A op=fadds */
        cpu->pc = 0x801AB134u;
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
    n_801AB138: {
        /* @nimbus pc=801AB138 word=4BFB4941 op=b */
        cpu->pc = 0x801AB138u;
        n_lr = 0x801AB13Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x8015FA78u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801AB13C: {
        /* @nimbus pc=801AB13C word=D0390000 op=stfs */
        cpu->pc = 0x801AB13Cu;
        n_downcount -= 93;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_25;
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB140: {
        /* @nimbus pc=801AB140 word=3D208034 op=addis */
        cpu->pc = 0x801AB140u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801AB144: {
        /* @nimbus pc=801AB144 word=C1A10008 op=lfs */
        cpu->pc = 0x801AB144u;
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
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AB148: {
        /* @nimbus pc=801AB148 word=C3E9137C op=lfs */
        cpu->pc = 0x801AB148u;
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
        const u32 v2 = (v1 + 0x137Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_31 = v4;
        cpu->fpr[31] = n_fpr_31;
        n_ps1_31 = v4;
        cpu->ps1[31] = n_ps1_31;
    }
    n_801AB14C: {
        /* @nimbus pc=801AB14C word=C19E0004 op=lfs */
        cpu->pc = 0x801AB14Cu;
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
    n_801AB150: {
        /* @nimbus pc=801AB150 word=EC3F0824 op=fdivs */
        cpu->pc = 0x801AB150u;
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
        nimbus_ppc_fdivs(cpu, 0x1u, 0x1Fu, 0x1u);
    }
    n_801AB154: {
        /* @nimbus pc=801AB154 word=C01E0008 op=lfs */
        cpu->pc = 0x801AB154u;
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
    n_801AB158: {
        /* @nimbus pc=801AB158 word=EDAD0072 op=fmuls */
        cpu->pc = 0x801AB158u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x1u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AB15C: {
        /* @nimbus pc=801AB15C word=D1A10058 op=stfs */
        cpu->pc = 0x801AB15Cu;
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
    n_801AB160: {
        /* @nimbus pc=801AB160 word=EC000072 op=fmuls */
        cpu->pc = 0x801AB160u;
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
    }
    n_801AB164: {
        /* @nimbus pc=801AB164 word=ED8C0072 op=fmuls */
        cpu->pc = 0x801AB164u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x1u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
    }
    n_801AB168: {
        /* @nimbus pc=801AB168 word=D0010060 op=stfs */
        cpu->pc = 0x801AB168u;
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB16C: {
        /* @nimbus pc=801AB16C word=D181005C op=stfs */
        cpu->pc = 0x801AB16Cu;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB170: {
        /* @nimbus pc=801AB170 word=80010058 op=lwz */
        cpu->pc = 0x801AB170u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x58u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB174: {
        /* @nimbus pc=801AB174 word=8121005C op=lwz */
        cpu->pc = 0x801AB174u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x5Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AB178: {
        /* @nimbus pc=801AB178 word=81610060 op=lwz */
        cpu->pc = 0x801AB178u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x60u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801AB17C: {
        /* @nimbus pc=801AB17C word=90010008 op=stw */
        cpu->pc = 0x801AB17Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB180: {
        /* @nimbus pc=801AB180 word=913E0004 op=stw */
        cpu->pc = 0x801AB180u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB184: {
        /* @nimbus pc=801AB184 word=917E0008 op=stw */
        cpu->pc = 0x801AB184u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB188: {
        /* @nimbus pc=801AB188 word=9121003C op=stw */
        cpu->pc = 0x801AB188u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB18C: {
        /* @nimbus pc=801AB18C word=80010008 op=lwz */
        cpu->pc = 0x801AB18Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB190: {
        /* @nimbus pc=801AB190 word=91610040 op=stw */
        cpu->pc = 0x801AB190u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x40u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB194: {
        /* @nimbus pc=801AB194 word=90010038 op=stw */
        cpu->pc = 0x801AB194u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB198: {
        /* @nimbus pc=801AB198 word=C1410008 op=lfs */
        cpu->pc = 0x801AB198u;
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB19C: {
        /* @nimbus pc=801AB19C word=C1BE0004 op=lfs */
        cpu->pc = 0x801AB19Cu;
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
    n_801AB1A0: {
        /* @nimbus pc=801AB1A0 word=C19E0008 op=lfs */
        cpu->pc = 0x801AB1A0u;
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
    n_801AB1A4: {
        /* @nimbus pc=801AB1A4 word=C1210018 op=lfs */
        cpu->pc = 0x801AB1A4u;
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
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB1A8: {
        /* @nimbus pc=801AB1A8 word=C101001C op=lfs */
        cpu->pc = 0x801AB1A8u;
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
    n_801AB1AC: {
        /* @nimbus pc=801AB1AC word=C0E10020 op=lfs */
        cpu->pc = 0x801AB1ACu;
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
    n_801AB1B0: {
        /* @nimbus pc=801AB1B0 word=EC0A0272 op=fmuls */
        cpu->pc = 0x801AB1B0u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0xAu, 0x9u);
    }
    n_801AB1B4: {
        /* @nimbus pc=801AB1B4 word=EDAD0232 op=fmuls */
        cpu->pc = 0x801AB1B4u;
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
    }
    n_801AB1B8: {
        /* @nimbus pc=801AB1B8 word=D0010038 op=stfs */
        cpu->pc = 0x801AB1B8u;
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB1BC: {
        /* @nimbus pc=801AB1BC word=ED8C01F2 op=fmuls */
        cpu->pc = 0x801AB1BCu;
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
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AB1C0: {
        /* @nimbus pc=801AB1C0 word=D1A1003C op=stfs */
        cpu->pc = 0x801AB1C0u;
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB1C4: {
        /* @nimbus pc=801AB1C4 word=D1810040 op=stfs */
        cpu->pc = 0x801AB1C4u;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB1C8: {
        /* @nimbus pc=801AB1C8 word=C1BF0004 op=lfs */
        cpu->pc = 0x801AB1C8u;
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
    n_801AB1CC: {
        /* @nimbus pc=801AB1CC word=C17F0008 op=lfs */
        cpu->pc = 0x801AB1CCu;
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB1D0: {
        /* @nimbus pc=801AB1D0 word=EC00682A op=fadds */
        cpu->pc = 0x801AB1D0u;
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
    }
    n_801AB1D4: {
        /* @nimbus pc=801AB1D4 word=C19E0004 op=lfs */
        cpu->pc = 0x801AB1D4u;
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
    n_801AB1D8: {
        /* @nimbus pc=801AB1D8 word=EC00582A op=fadds */
        cpu->pc = 0x801AB1D8u;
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
    n_801AB1DC: {
        /* @nimbus pc=801AB1DC word=C0DE0008 op=lfs */
        cpu->pc = 0x801AB1DCu;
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
    n_801AB1E0: {
        /* @nimbus pc=801AB1E0 word=ED4A0032 op=fmuls */
        cpu->pc = 0x801AB1E0u;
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
        nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x0u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801AB1E4: {
        /* @nimbus pc=801AB1E4 word=D01C0000 op=stfs */
        cpu->pc = 0x801AB1E4u;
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
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB1E8: {
        /* @nimbus pc=801AB1E8 word=ECC60032 op=fmuls */
        cpu->pc = 0x801AB1E8u;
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
        nimbus_ppc_fmuls(cpu, 0x6u, 0x6u, 0x0u);
        n_fpr_10 = cpu->fpr[10];
    }
    n_801AB1EC: {
        /* @nimbus pc=801AB1EC word=D1410048 op=stfs */
        cpu->pc = 0x801AB1ECu;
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB1F0: {
        /* @nimbus pc=801AB1F0 word=ED8C0032 op=fmuls */
        cpu->pc = 0x801AB1F0u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x0u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801AB1F4: {
        /* @nimbus pc=801AB1F4 word=D181004C op=stfs */
        cpu->pc = 0x801AB1F4u;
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
    n_801AB1F8: {
        /* @nimbus pc=801AB1F8 word=ED295028 op=fsubs */
        cpu->pc = 0x801AB1F8u;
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
        nimbus_ppc_fsubs(cpu, 0x9u, 0x9u, 0xAu);
    }
    n_801AB1FC: {
        /* @nimbus pc=801AB1FC word=ED086028 op=fsubs */
        cpu->pc = 0x801AB1FCu;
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
        nimbus_ppc_fsubs(cpu, 0x8u, 0x8u, 0xCu);
        n_fpr_9 = cpu->fpr[9];
    }
    n_801AB200: {
        /* @nimbus pc=801AB200 word=D1210068 op=stfs */
        cpu->pc = 0x801AB200u;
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
    n_801AB204: {
        /* @nimbus pc=801AB204 word=ECE73028 op=fsubs */
        cpu->pc = 0x801AB204u;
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
        nimbus_ppc_fsubs(cpu, 0x7u, 0x7u, 0x6u);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
    }
    n_801AB208: {
        /* @nimbus pc=801AB208 word=D101006C op=stfs */
        cpu->pc = 0x801AB208u;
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
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB20C: {
        /* @nimbus pc=801AB20C word=D0E10070 op=stfs */
        cpu->pc = 0x801AB20Cu;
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
        const f64 v3 = n_fpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB210: {
        /* @nimbus pc=801AB210 word=80010068 op=lwz */
        cpu->pc = 0x801AB210u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x68u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB214: {
        /* @nimbus pc=801AB214 word=8121006C op=lwz */
        cpu->pc = 0x801AB214u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x6Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AB218: {
        /* @nimbus pc=801AB218 word=81610070 op=lwz */
        cpu->pc = 0x801AB218u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x70u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801AB21C: {
        /* @nimbus pc=801AB21C word=90010018 op=stw */
        cpu->pc = 0x801AB21Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB220: {
        /* @nimbus pc=801AB220 word=9121001C op=stw */
        cpu->pc = 0x801AB220u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB224: {
        /* @nimbus pc=801AB224 word=91610020 op=stw */
        cpu->pc = 0x801AB224u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x20u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB228: {
        /* @nimbus pc=801AB228 word=C0210018 op=lfs */
        cpu->pc = 0x801AB228u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_801AB22C: {
        /* @nimbus pc=801AB22C word=C001001C op=lfs */
        cpu->pc = 0x801AB22Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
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
    n_801AB230: {
        /* @nimbus pc=801AB230 word=C1A10020 op=lfs */
        cpu->pc = 0x801AB230u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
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
    n_801AB234: {
        /* @nimbus pc=801AB234 word=EC210072 op=fmuls */
        cpu->pc = 0x801AB234u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[0] = n_gpr_0;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0x1u);
    }
    n_801AB238: {
        /* @nimbus pc=801AB238 word=90010038 op=stw */
        cpu->pc = 0x801AB238u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB23C: {
        /* @nimbus pc=801AB23C word=EC000032 op=fmuls */
        cpu->pc = 0x801AB23Cu;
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
    }
    n_801AB240: {
        /* @nimbus pc=801AB240 word=9121003C op=stw */
        cpu->pc = 0x801AB240u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB244: {
        /* @nimbus pc=801AB244 word=EDAD0372 op=fmuls */
        cpu->pc = 0x801AB244u;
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
        n_fpr_0 = cpu->fpr[0];
        n_fpr_1 = cpu->fpr[1];
        n_fpr_6 = cpu->fpr[6];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AB248: {
        /* @nimbus pc=801AB248 word=91610040 op=stw */
        cpu->pc = 0x801AB248u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x40u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB24C: {
        /* @nimbus pc=801AB24C word=D0C10050 op=stfs */
        cpu->pc = 0x801AB24Cu;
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
        const f64 v3 = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB250: {
        /* @nimbus pc=801AB250 word=D0210038 op=stfs */
        cpu->pc = 0x801AB250u;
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
        const f64 v3 = n_fpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB254: {
        /* @nimbus pc=801AB254 word=D001003C op=stfs */
        cpu->pc = 0x801AB254u;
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
    n_801AB258: {
        /* @nimbus pc=801AB258 word=D1A10040 op=stfs */
        cpu->pc = 0x801AB258u;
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
    n_801AB25C: {
        /* @nimbus pc=801AB25C word=C01F0004 op=lfs */
        cpu->pc = 0x801AB25Cu;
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
    n_801AB260: {
        /* @nimbus pc=801AB260 word=C1BF0008 op=lfs */
        cpu->pc = 0x801AB260u;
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
    n_801AB264: {
        /* @nimbus pc=801AB264 word=EC21002A op=fadds */
        cpu->pc = 0x801AB264u;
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
    n_801AB268: {
        /* @nimbus pc=801AB268 word=EC21682A op=fadds */
        cpu->pc = 0x801AB268u;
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
    n_801AB26C: {
        /* @nimbus pc=801AB26C word=4BFB480D op=b */
        cpu->pc = 0x801AB26Cu;
        n_lr = 0x801AB270u;
        cpu->lr = n_lr;
        cpu->pc = 0x8015FA78u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801AB270: {
        /* @nimbus pc=801AB270 word=ED5F0824 op=fdivs */
        cpu->pc = 0x801AB270u;
        n_downcount -= 120;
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
        nimbus_ppc_fdivs(cpu, 0xAu, 0x1Fu, 0x1u);
        n_fpr_1 = cpu->fpr[1];
    }
    n_801AB274: {
        /* @nimbus pc=801AB274 word=D0380000 op=stfs */
        cpu->pc = 0x801AB274u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_24;
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB278: {
        /* @nimbus pc=801AB278 word=C0010018 op=lfs */
        cpu->pc = 0x801AB278u;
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
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB27C: {
        /* @nimbus pc=801AB27C word=C1A1001C op=lfs */
        cpu->pc = 0x801AB27Cu;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AB280: {
        /* @nimbus pc=801AB280 word=C1810020 op=lfs */
        cpu->pc = 0x801AB280u;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB284: {
        /* @nimbus pc=801AB284 word=C13C0000 op=lfs */
        cpu->pc = 0x801AB284u;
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
    n_801AB288: {
        /* @nimbus pc=801AB288 word=C0C10028 op=lfs */
        cpu->pc = 0x801AB288u;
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
    n_801AB28C: {
        /* @nimbus pc=801AB28C word=C0A1002C op=lfs */
        cpu->pc = 0x801AB28Cu;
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
    n_801AB290: {
        /* @nimbus pc=801AB290 word=C0810030 op=lfs */
        cpu->pc = 0x801AB290u;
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
        n_fpr_4 = v4;
        cpu->fpr[4] = n_fpr_4;
        n_ps1_4 = v4;
        cpu->ps1[4] = n_ps1_4;
    }
    n_801AB294: {
        /* @nimbus pc=801AB294 word=C0E10008 op=lfs */
        cpu->pc = 0x801AB294u;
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
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB298: {
        /* @nimbus pc=801AB298 word=EC0002B2 op=fmuls */
        cpu->pc = 0x801AB298u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xAu);
    }
    n_801AB29C: {
        /* @nimbus pc=801AB29C word=EDAD02B2 op=fmuls */
        cpu->pc = 0x801AB29Cu;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801AB2A0: {
        /* @nimbus pc=801AB2A0 word=D0010048 op=stfs */
        cpu->pc = 0x801AB2A0u;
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB2A4: {
        /* @nimbus pc=801AB2A4 word=ED8C02B2 op=fmuls */
        cpu->pc = 0x801AB2A4u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AB2A8: {
        /* @nimbus pc=801AB2A8 word=D1A1004C op=stfs */
        cpu->pc = 0x801AB2A8u;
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
    n_801AB2AC: {
        /* @nimbus pc=801AB2AC word=D1810050 op=stfs */
        cpu->pc = 0x801AB2ACu;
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
    n_801AB2B0: {
        /* @nimbus pc=801AB2B0 word=ED6701B2 op=fmuls */
        cpu->pc = 0x801AB2B0u;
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
        nimbus_ppc_fmuls(cpu, 0xBu, 0x7u, 0x6u);
    }
    n_801AB2B4: {
        /* @nimbus pc=801AB2B4 word=81610048 op=lwz */
        cpu->pc = 0x801AB2B4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801AB2B8: {
        /* @nimbus pc=801AB2B8 word=ED2902B2 op=fmuls */
        cpu->pc = 0x801AB2B8u;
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
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xAu);
    }
    n_801AB2BC: {
        /* @nimbus pc=801AB2BC word=8001004C op=lwz */
        cpu->pc = 0x801AB2BCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x4Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB2C0: {
        /* @nimbus pc=801AB2C0 word=81210050 op=lwz */
        cpu->pc = 0x801AB2C0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x50u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AB2C4: {
        /* @nimbus pc=801AB2C4 word=91610038 op=stw */
        cpu->pc = 0x801AB2C4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB2C8: {
        /* @nimbus pc=801AB2C8 word=9001003C op=stw */
        cpu->pc = 0x801AB2C8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB2CC: {
        /* @nimbus pc=801AB2CC word=91210040 op=stw */
        cpu->pc = 0x801AB2CCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x40u);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB2D0: {
        /* @nimbus pc=801AB2D0 word=91610018 op=stw */
        cpu->pc = 0x801AB2D0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB2D4: {
        /* @nimbus pc=801AB2D4 word=9001001C op=stw */
        cpu->pc = 0x801AB2D4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB2D8: {
        /* @nimbus pc=801AB2D8 word=91210020 op=stw */
        cpu->pc = 0x801AB2D8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x20u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB2DC: {
        /* @nimbus pc=801AB2DC word=C1410018 op=lfs */
        cpu->pc = 0x801AB2DCu;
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB2E0: {
        /* @nimbus pc=801AB2E0 word=C01E0004 op=lfs */
        cpu->pc = 0x801AB2E0u;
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
    n_801AB2E4: {
        /* @nimbus pc=801AB2E4 word=C1BE0008 op=lfs */
        cpu->pc = 0x801AB2E4u;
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
    n_801AB2E8: {
        /* @nimbus pc=801AB2E8 word=ED8A01B2 op=fmuls */
        cpu->pc = 0x801AB2E8u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xAu, 0x6u);
    }
    n_801AB2EC: {
        /* @nimbus pc=801AB2EC word=EC000172 op=fmuls */
        cpu->pc = 0x801AB2ECu;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x5u);
        n_fpr_11 = cpu->fpr[11];
    }
    n_801AB2F0: {
        /* @nimbus pc=801AB2F0 word=D1610038 op=stfs */
        cpu->pc = 0x801AB2F0u;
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB2F4: {
        /* @nimbus pc=801AB2F4 word=EDAD0132 op=fmuls */
        cpu->pc = 0x801AB2F4u;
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
        n_fpr_9 = cpu->fpr[9];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AB2F8: {
        /* @nimbus pc=801AB2F8 word=D001003C op=stfs */
        cpu->pc = 0x801AB2F8u;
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
    n_801AB2FC: {
        /* @nimbus pc=801AB2FC word=D1A10040 op=stfs */
        cpu->pc = 0x801AB2FCu;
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
    n_801AB300: {
        /* @nimbus pc=801AB300 word=D13C0000 op=stfs */
        cpu->pc = 0x801AB300u;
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
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB304: {
        /* @nimbus pc=801AB304 word=C121001C op=lfs */
        cpu->pc = 0x801AB304u;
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
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB308: {
        /* @nimbus pc=801AB308 word=C01F0004 op=lfs */
        cpu->pc = 0x801AB308u;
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
    n_801AB30C: {
        /* @nimbus pc=801AB30C word=C1BF0008 op=lfs */
        cpu->pc = 0x801AB30Cu;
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
    n_801AB310: {
        /* @nimbus pc=801AB310 word=ED6B002A op=fadds */
        cpu->pc = 0x801AB310u;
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
    n_801AB314: {
        /* @nimbus pc=801AB314 word=C1010020 op=lfs */
        cpu->pc = 0x801AB314u;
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
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB318: {
        /* @nimbus pc=801AB318 word=ED6B682A op=fadds */
        cpu->pc = 0x801AB318u;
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
    n_801AB31C: {
        /* @nimbus pc=801AB31C word=D17B0000 op=stfs */
        cpu->pc = 0x801AB31Cu;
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
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB320: {
        /* @nimbus pc=801AB320 word=EDA90172 op=fmuls */
        cpu->pc = 0x801AB320u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0x5u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801AB324: {
        /* @nimbus pc=801AB324 word=D1810038 op=stfs */
        cpu->pc = 0x801AB324u;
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
    n_801AB328: {
        /* @nimbus pc=801AB328 word=EC080132 op=fmuls */
        cpu->pc = 0x801AB328u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x4u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AB32C: {
        /* @nimbus pc=801AB32C word=D1A1003C op=stfs */
        cpu->pc = 0x801AB32Cu;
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB330: {
        /* @nimbus pc=801AB330 word=D0010040 op=stfs */
        cpu->pc = 0x801AB330u;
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
    n_801AB334: {
        /* @nimbus pc=801AB334 word=C1BF0004 op=lfs */
        cpu->pc = 0x801AB334u;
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
    n_801AB338: {
        /* @nimbus pc=801AB338 word=C17F0008 op=lfs */
        cpu->pc = 0x801AB338u;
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB33C: {
        /* @nimbus pc=801AB33C word=ED8C682A op=fadds */
        cpu->pc = 0x801AB33Cu;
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
    }
    n_801AB340: {
        /* @nimbus pc=801AB340 word=C01E0004 op=lfs */
        cpu->pc = 0x801AB340u;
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
    n_801AB344: {
        /* @nimbus pc=801AB344 word=C1BE0008 op=lfs */
        cpu->pc = 0x801AB344u;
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
    n_801AB348: {
        /* @nimbus pc=801AB348 word=ED8C582A op=fadds */
        cpu->pc = 0x801AB348u;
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
        n_fpr_12 = cpu->fpr[12];
    }
    n_801AB34C: {
        /* @nimbus pc=801AB34C word=D19A0000 op=stfs */
        cpu->pc = 0x801AB34Cu;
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
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB350: {
        /* @nimbus pc=801AB350 word=ED4A0332 op=fmuls */
        cpu->pc = 0x801AB350u;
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
        nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0xCu);
        n_fpr_10 = cpu->fpr[10];
    }
    n_801AB354: {
        /* @nimbus pc=801AB354 word=D1410068 op=stfs */
        cpu->pc = 0x801AB354u;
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB358: {
        /* @nimbus pc=801AB358 word=ED290332 op=fmuls */
        cpu->pc = 0x801AB358u;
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
    }
    n_801AB35C: {
        /* @nimbus pc=801AB35C word=ED080332 op=fmuls */
        cpu->pc = 0x801AB35Cu;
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
        nimbus_ppc_fmuls(cpu, 0x8u, 0x8u, 0xCu);
        n_fpr_9 = cpu->fpr[9];
    }
    n_801AB360: {
        /* @nimbus pc=801AB360 word=C17B0000 op=lfs */
        cpu->pc = 0x801AB360u;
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
    n_801AB364: {
        /* @nimbus pc=801AB364 word=D121006C op=stfs */
        cpu->pc = 0x801AB364u;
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
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB368: {
        /* @nimbus pc=801AB368 word=ECE702F2 op=fmuls */
        cpu->pc = 0x801AB368u;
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
        nimbus_ppc_fmuls(cpu, 0x7u, 0x7u, 0xBu);
        n_fpr_8 = cpu->fpr[8];
    }
    n_801AB36C: {
        /* @nimbus pc=801AB36C word=D1010070 op=stfs */
        cpu->pc = 0x801AB36Cu;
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
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB370: {
        /* @nimbus pc=801AB370 word=EC0002F2 op=fmuls */
        cpu->pc = 0x801AB370u;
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
        n_fpr_7 = cpu->fpr[7];
    }
    n_801AB374: {
        /* @nimbus pc=801AB374 word=D0E10058 op=stfs */
        cpu->pc = 0x801AB374u;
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
        const f64 v3 = n_fpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB378: {
        /* @nimbus pc=801AB378 word=ED47502A op=fadds */
        cpu->pc = 0x801AB378u;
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
        nimbus_ppc_fadds(cpu, 0xAu, 0x7u, 0xAu);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801AB37C: {
        /* @nimbus pc=801AB37C word=D001005C op=stfs */
        cpu->pc = 0x801AB37Cu;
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB380: {
        /* @nimbus pc=801AB380 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x801AB380u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xBu);
        n_fpr_10 = cpu->fpr[10];
    }
    n_801AB384: {
        /* @nimbus pc=801AB384 word=D1410048 op=stfs */
        cpu->pc = 0x801AB384u;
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB388: {
        /* @nimbus pc=801AB388 word=EC00482A op=fadds */
        cpu->pc = 0x801AB388u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x9u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AB38C: {
        /* @nimbus pc=801AB38C word=D1A10060 op=stfs */
        cpu->pc = 0x801AB38Cu;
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
    n_801AB390: {
        /* @nimbus pc=801AB390 word=ECC65028 op=fsubs */
        cpu->pc = 0x801AB390u;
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
        nimbus_ppc_fsubs(cpu, 0x6u, 0x6u, 0xAu);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801AB394: {
        /* @nimbus pc=801AB394 word=D001004C op=stfs */
        cpu->pc = 0x801AB394u;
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
    n_801AB398: {
        /* @nimbus pc=801AB398 word=EDAD402A op=fadds */
        cpu->pc = 0x801AB398u;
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
        nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0x8u);
        n_fpr_6 = cpu->fpr[6];
    }
    n_801AB39C: {
        /* @nimbus pc=801AB39C word=D0C10078 op=stfs */
        cpu->pc = 0x801AB39Cu;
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
        const f64 v3 = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB3A0: {
        /* @nimbus pc=801AB3A0 word=ECA50028 op=fsubs */
        cpu->pc = 0x801AB3A0u;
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
        nimbus_ppc_fsubs(cpu, 0x5u, 0x5u, 0x0u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AB3A4: {
        /* @nimbus pc=801AB3A4 word=D1A10050 op=stfs */
        cpu->pc = 0x801AB3A4u;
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB3A8: {
        /* @nimbus pc=801AB3A8 word=EC846828 op=fsubs */
        cpu->pc = 0x801AB3A8u;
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
        nimbus_ppc_fsubs(cpu, 0x4u, 0x4u, 0xDu);
        n_fpr_4 = cpu->fpr[4];
        n_fpr_5 = cpu->fpr[5];
    }
    n_801AB3AC: {
        /* @nimbus pc=801AB3AC word=D0A1007C op=stfs */
        cpu->pc = 0x801AB3ACu;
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
        const f64 v3 = n_fpr_5;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB3B0: {
        /* @nimbus pc=801AB3B0 word=80010078 op=lwz */
        cpu->pc = 0x801AB3B0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x78u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB3B4: {
        /* @nimbus pc=801AB3B4 word=D0810080 op=stfs */
        cpu->pc = 0x801AB3B4u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x80u);
        const f64 v3 = n_fpr_4;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB3B8: {
        /* @nimbus pc=801AB3B8 word=8121007C op=lwz */
        cpu->pc = 0x801AB3B8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x7Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AB3BC: {
        /* @nimbus pc=801AB3BC word=81610080 op=lwz */
        cpu->pc = 0x801AB3BCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x80u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801AB3C0: {
        /* @nimbus pc=801AB3C0 word=90010028 op=stw */
        cpu->pc = 0x801AB3C0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB3C4: {
        /* @nimbus pc=801AB3C4 word=9121002C op=stw */
        cpu->pc = 0x801AB3C4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x2Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB3C8: {
        /* @nimbus pc=801AB3C8 word=91610030 op=stw */
        cpu->pc = 0x801AB3C8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB3CC: {
        /* @nimbus pc=801AB3CC word=C0210028 op=lfs */
        cpu->pc = 0x801AB3CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_801AB3D0: {
        /* @nimbus pc=801AB3D0 word=C1A1002C op=lfs */
        cpu->pc = 0x801AB3D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x2Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AB3D4: {
        /* @nimbus pc=801AB3D4 word=90010038 op=stw */
        cpu->pc = 0x801AB3D4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB3D8: {
        /* @nimbus pc=801AB3D8 word=EC210072 op=fmuls */
        cpu->pc = 0x801AB3D8u;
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
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0x1u);
    }
    n_801AB3DC: {
        /* @nimbus pc=801AB3DC word=C0010030 op=lfs */
        cpu->pc = 0x801AB3DCu;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB3E0: {
        /* @nimbus pc=801AB3E0 word=EDAD0372 op=fmuls */
        cpu->pc = 0x801AB3E0u;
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
    n_801AB3E4: {
        /* @nimbus pc=801AB3E4 word=9121003C op=stw */
        cpu->pc = 0x801AB3E4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB3E8: {
        /* @nimbus pc=801AB3E8 word=91610040 op=stw */
        cpu->pc = 0x801AB3E8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x40u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB3EC: {
        /* @nimbus pc=801AB3EC word=EC000032 op=fmuls */
        cpu->pc = 0x801AB3ECu;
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
        n_fpr_1 = cpu->fpr[1];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AB3F0: {
        /* @nimbus pc=801AB3F0 word=D0210038 op=stfs */
        cpu->pc = 0x801AB3F0u;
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
        const f64 v3 = n_fpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB3F4: {
        /* @nimbus pc=801AB3F4 word=D1A1003C op=stfs */
        cpu->pc = 0x801AB3F4u;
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB3F8: {
        /* @nimbus pc=801AB3F8 word=D0010040 op=stfs */
        cpu->pc = 0x801AB3F8u;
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
    n_801AB3FC: {
        /* @nimbus pc=801AB3FC word=C1BF0004 op=lfs */
        cpu->pc = 0x801AB3FCu;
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
    n_801AB400: {
        /* @nimbus pc=801AB400 word=C01F0008 op=lfs */
        cpu->pc = 0x801AB400u;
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
    n_801AB404: {
        /* @nimbus pc=801AB404 word=EC21682A op=fadds */
        cpu->pc = 0x801AB404u;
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
    n_801AB408: {
        /* @nimbus pc=801AB408 word=EC21002A op=fadds */
        cpu->pc = 0x801AB408u;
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
    n_801AB40C: {
        /* @nimbus pc=801AB40C word=4BFB466D op=b */
        cpu->pc = 0x801AB40Cu;
        n_lr = 0x801AB410u;
        cpu->lr = n_lr;
        cpu->pc = 0x8015FA78u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801AB410: {
        /* @nimbus pc=801AB410 word=ED5F0824 op=fdivs */
        cpu->pc = 0x801AB410u;
        n_downcount -= 74;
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
        nimbus_ppc_fdivs(cpu, 0xAu, 0x1Fu, 0x1u);
        n_fpr_1 = cpu->fpr[1];
    }
    n_801AB414: {
        /* @nimbus pc=801AB414 word=C1610028 op=lfs */
        cpu->pc = 0x801AB414u;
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
    n_801AB418: {
        /* @nimbus pc=801AB418 word=D0370000 op=stfs */
        cpu->pc = 0x801AB418u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_23;
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB41C: {
        /* @nimbus pc=801AB41C word=3D408034 op=addis */
        cpu->pc = 0x801AB41Cu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_10 = v0;
    }
    n_801AB420: {
        /* @nimbus pc=801AB420 word=C1A1002C op=lfs */
        cpu->pc = 0x801AB420u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x2Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AB424: {
        /* @nimbus pc=801AB424 word=C0010030 op=lfs */
        cpu->pc = 0x801AB424u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB428: {
        /* @nimbus pc=801AB428 word=C19B0000 op=lfs */
        cpu->pc = 0x801AB428u;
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
        const u32 v1 = n_gpr_27;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB42C: {
        /* @nimbus pc=801AB42C word=C0E10018 op=lfs */
        cpu->pc = 0x801AB42Cu;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB430: {
        /* @nimbus pc=801AB430 word=C101001C op=lfs */
        cpu->pc = 0x801AB430u;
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
    n_801AB434: {
        /* @nimbus pc=801AB434 word=C1210020 op=lfs */
        cpu->pc = 0x801AB434u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB438: {
        /* @nimbus pc=801AB438 word=C0C10008 op=lfs */
        cpu->pc = 0x801AB438u;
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
        const u32 v1 = n_gpr_1;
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
    n_801AB43C: {
        /* @nimbus pc=801AB43C word=ED6B02B2 op=fmuls */
        cpu->pc = 0x801AB43Cu;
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
        nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xAu);
    }
    n_801AB440: {
        /* @nimbus pc=801AB440 word=EDAD02B2 op=fmuls */
        cpu->pc = 0x801AB440u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
        n_fpr_11 = cpu->fpr[11];
    }
    n_801AB444: {
        /* @nimbus pc=801AB444 word=D1610048 op=stfs */
        cpu->pc = 0x801AB444u;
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB448: {
        /* @nimbus pc=801AB448 word=EC0002B2 op=fmuls */
        cpu->pc = 0x801AB448u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xAu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AB44C: {
        /* @nimbus pc=801AB44C word=D1A1004C op=stfs */
        cpu->pc = 0x801AB44Cu;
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
    n_801AB450: {
        /* @nimbus pc=801AB450 word=D0010050 op=stfs */
        cpu->pc = 0x801AB450u;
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
    n_801AB454: {
        /* @nimbus pc=801AB454 word=ED8C02B2 op=fmuls */
        cpu->pc = 0x801AB454u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xAu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801AB458: {
        /* @nimbus pc=801AB458 word=D19B0000 op=stfs */
        cpu->pc = 0x801AB458u;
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
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB45C: {
        /* @nimbus pc=801AB45C word=80010048 op=lwz */
        cpu->pc = 0x801AB45Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB460: {
        /* @nimbus pc=801AB460 word=8121004C op=lwz */
        cpu->pc = 0x801AB460u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x4Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AB464: {
        /* @nimbus pc=801AB464 word=81610050 op=lwz */
        cpu->pc = 0x801AB464u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x50u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801AB468: {
        /* @nimbus pc=801AB468 word=90010038 op=stw */
        cpu->pc = 0x801AB468u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB46C: {
        /* @nimbus pc=801AB46C word=9121003C op=stw */
        cpu->pc = 0x801AB46Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB470: {
        /* @nimbus pc=801AB470 word=91610040 op=stw */
        cpu->pc = 0x801AB470u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x40u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB474: {
        /* @nimbus pc=801AB474 word=C01A0000 op=lfs */
        cpu->pc = 0x801AB474u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_26;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB478: {
        /* @nimbus pc=801AB478 word=90010028 op=stw */
        cpu->pc = 0x801AB478u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB47C: {
        /* @nimbus pc=801AB47C word=9121002C op=stw */
        cpu->pc = 0x801AB47Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x2Cu);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB480: {
        /* @nimbus pc=801AB480 word=EC0002B2 op=fmuls */
        cpu->pc = 0x801AB480u;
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
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xAu);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801AB484: {
        /* @nimbus pc=801AB484 word=91610030 op=stw */
        cpu->pc = 0x801AB484u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB488: {
        /* @nimbus pc=801AB488 word=D01A0000 op=stfs */
        cpu->pc = 0x801AB488u;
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
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB48C: {
        /* @nimbus pc=801AB48C word=C0010028 op=lfs */
        cpu->pc = 0x801AB48Cu;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB490: {
        /* @nimbus pc=801AB490 word=C15E0008 op=lfs */
        cpu->pc = 0x801AB490u;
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
    n_801AB494: {
        /* @nimbus pc=801AB494 word=C17E0004 op=lfs */
        cpu->pc = 0x801AB494u;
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
    n_801AB498: {
        /* @nimbus pc=801AB498 word=ED800272 op=fmuls */
        cpu->pc = 0x801AB498u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x0u, 0x9u);
        n_fpr_6 = cpu->fpr[6];
    }
    n_801AB49C: {
        /* @nimbus pc=801AB49C word=D0DD0000 op=stfs */
        cpu->pc = 0x801AB49Cu;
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
        const f64 v3 = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB4A0: {
        /* @nimbus pc=801AB4A0 word=EC800232 op=fmuls */
        cpu->pc = 0x801AB4A0u;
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
        nimbus_ppc_fmuls(cpu, 0x4u, 0x0u, 0x8u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
    }
    n_801AB4A4: {
        /* @nimbus pc=801AB4A4 word=D17D0004 op=stfs */
        cpu->pc = 0x801AB4A4u;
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB4A8: {
        /* @nimbus pc=801AB4A8 word=D15D0008 op=stfs */
        cpu->pc = 0x801AB4A8u;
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB4AC: {
        /* @nimbus pc=801AB4AC word=D0FD000C op=stfs */
        cpu->pc = 0x801AB4ACu;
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
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB4B0: {
        /* @nimbus pc=801AB4B0 word=D11D0010 op=stfs */
        cpu->pc = 0x801AB4B0u;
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
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB4B4: {
        /* @nimbus pc=801AB4B4 word=D13D0014 op=stfs */
        cpu->pc = 0x801AB4B4u;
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
        const u32 v2 = (v1 + 0x14u);
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB4B8: {
        /* @nimbus pc=801AB4B8 word=D01D0018 op=stfs */
        cpu->pc = 0x801AB4B8u;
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
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB4BC: {
        /* @nimbus pc=801AB4BC word=C1A1002C op=lfs */
        cpu->pc = 0x801AB4BCu;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AB4C0: {
        /* @nimbus pc=801AB4C0 word=C0010030 op=lfs */
        cpu->pc = 0x801AB4C0u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB4C4: {
        /* @nimbus pc=801AB4C4 word=ED2D0272 op=fmuls */
        cpu->pc = 0x801AB4C4u;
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
        nimbus_ppc_fmuls(cpu, 0x9u, 0xDu, 0x9u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_12 = cpu->fpr[12];
    }
    n_801AB4C8: {
        /* @nimbus pc=801AB4C8 word=C0AA1380 op=lfs */
        cpu->pc = 0x801AB4C8u;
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
        const u32 v2 = (v1 + 0x1380u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        cpu->fpr[5] = n_fpr_5;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_801AB4CC: {
        /* @nimbus pc=801AB4CC word=ED876038 op=fmsubs */
        cpu->pc = 0x801AB4CCu;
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
        const f64 v2 = n_fpr_0;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_12 = v4;
            cpu->fpr[12] = n_fpr_12;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB4D0: {
        /* @nimbus pc=801AB4D0 word=D1BD001C op=stfs */
        cpu->pc = 0x801AB4D0u;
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
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB4D4: {
        /* @nimbus pc=801AB4D4 word=ED6B0332 op=fmuls */
        cpu->pc = 0x801AB4D4u;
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
        nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xCu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
    }
    n_801AB4D8: {
        /* @nimbus pc=801AB4D8 word=D01D0020 op=stfs */
        cpu->pc = 0x801AB4D8u;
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
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB4DC: {
        /* @nimbus pc=801AB4DC word=ED084838 op=fmsubs */
        cpu->pc = 0x801AB4DCu;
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
        const f64 v2 = n_fpr_0;
        const f64 v3 = n_fpr_9;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_4 = cpu->fpr[4];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_8 = v4;
            cpu->fpr[8] = n_fpr_8;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB4E0: {
        /* @nimbus pc=801AB4E0 word=ECE72378 op=fmsubs */
        cpu->pc = 0x801AB4E0u;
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
        const f64 v2 = n_fpr_13;
        const f64 v3 = n_fpr_4;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_11 = cpu->fpr[11];
        if (v5) {
            n_fpr_7 = v4;
            cpu->fpr[7] = n_fpr_7;
            n_ps1_7 = v4;
            cpu->ps1[7] = n_ps1_7;
        }
    }
    n_801AB4E4: {
        /* @nimbus pc=801AB4E4 word=ECC65A38 op=fmsubs */
        cpu->pc = 0x801AB4E4u;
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
        const f64 v2 = n_fpr_8;
        const f64 v3 = n_fpr_11;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_10 = cpu->fpr[10];
        if (v5) {
            n_fpr_6 = v4;
            n_ps1_6 = v4;
            cpu->ps1[6] = n_ps1_6;
        }
    }
    n_801AB4E8: {
        /* @nimbus pc=801AB4E8 word=ED4A31FA op=fmadds */
        cpu->pc = 0x801AB4E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[6] = n_fpr_6;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_5 = cpu->fpr[5];
        n_fpr_10 = cpu->fpr[10];
        if (v5) {
            n_fpr_10 = v4;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801AB4EC: {
        /* @nimbus pc=801AB4EC word=FC0A2800 op=fcmpu */
        cpu->pc = 0x801AB4ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        const f64 v2 = n_fpr_5;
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
    n_801AB4F0: {
        /* @nimbus pc=801AB4F0 word=4C620B82 op=cror */
        cpu->pc = 0x801AB4F0u;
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
    n_801AB4F4: {
        /* @nimbus pc=801AB4F4 word=418300F8 op=bc */
        cpu->pc = 0x801AB4F4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801AB5EC;
        }
    }
    n_801AB4F8: {
        /* @nimbus pc=801AB4F8 word=7FE9FB78 op=or */
        cpu->pc = 0x801AB4F8u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_9 = v2;
    }
    n_801AB4FC: {
        /* @nimbus pc=801AB4FC word=7FA4EB78 op=or */
        cpu->pc = 0x801AB4FCu;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_4 = v2;
    }
    n_801AB500: {
        /* @nimbus pc=801AB500 word=39600018 op=addi */
        cpu->pc = 0x801AB500u;
        const u32 v0 = (0x0u + 0x18u);
        n_gpr_11 = v0;
    }
    n_801AB504: {
        /* @nimbus pc=801AB504 word=80040000 op=lwz */
        n_cycle_801AB504 = true;
        cpu->pc = 0x801AB504u;
        n_downcount -= 16;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB508: {
        /* @nimbus pc=801AB508 word=356BFFE8 op=addic. */
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u64 v1 = ((((u64)(v0)) + ((u64)(0xFFFFFFE8u))) + 0x0ull);
        n_xer_ca = ((u32)(((u32)((v1 >> 0x20u)))) & 1u);
        cpu->xer = (cpu->xer & 0xDFFFFFFFu) | (((u32)(n_xer_ca) & 1u) << 29);
        const u32 v2 = ((u32)(v1));
        n_gpr_11 = v2;
        const u32 v3 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v2)) < (0)) ? 0x8u : ((v2 == 0x0u) ? 0x2u : 0x4u)) | v3)) & 15u);
    }
    n_801AB50C: {
        /* @nimbus pc=801AB50C word=90090000 op=stw */
        cpu->pc = 0x801AB50Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB510: {
        /* @nimbus pc=801AB510 word=80040004 op=lwz */
        cpu->pc = 0x801AB510u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB514: {
        /* @nimbus pc=801AB514 word=90090004 op=stw */
        cpu->pc = 0x801AB514u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB518: {
        /* @nimbus pc=801AB518 word=80040008 op=lwz */
        cpu->pc = 0x801AB518u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB51C: {
        /* @nimbus pc=801AB51C word=90090008 op=stw */
        cpu->pc = 0x801AB51Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB520: {
        /* @nimbus pc=801AB520 word=8004000C op=lwz */
        cpu->pc = 0x801AB520u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB524: {
        /* @nimbus pc=801AB524 word=9009000C op=stw */
        cpu->pc = 0x801AB524u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xCu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB528: {
        /* @nimbus pc=801AB528 word=80040010 op=lwz */
        cpu->pc = 0x801AB528u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x10u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB52C: {
        /* @nimbus pc=801AB52C word=90090010 op=stw */
        cpu->pc = 0x801AB52Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x10u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB530: {
        /* @nimbus pc=801AB530 word=80040014 op=lwz */
        cpu->pc = 0x801AB530u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x14u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB534: {
        /* @nimbus pc=801AB534 word=38840018 op=addi */
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_4 = v1;
    }
    n_801AB538: {
        /* @nimbus pc=801AB538 word=90090014 op=stw */
        cpu->pc = 0x801AB538u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x14u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB53C: {
        /* @nimbus pc=801AB53C word=39290018 op=addi */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_9 = v1;
    }
    n_801AB540: {
        /* @nimbus pc=801AB540 word=4082FFC4 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->gpr[4] = n_gpr_4;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->pc = 0x801AB504u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_801AB504;
        } else {
            cpu->gpr[11] = n_gpr_11;
        }
        if (n_cycle_801AB504) cpu->pc = 0x801AB544u;
        n_cycle_801AB504 = false;
    }
    n_801AB544: {
        /* @nimbus pc=801AB544 word=80040000 op=lwz */
        cpu->pc = 0x801AB544u;
        n_downcount -= 42;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB548: {
        /* @nimbus pc=801AB548 word=C0190000 op=lfs */
        cpu->pc = 0x801AB548u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_25;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB54C: {
        /* @nimbus pc=801AB54C word=90090000 op=stw */
        cpu->pc = 0x801AB54Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB550: {
        /* @nimbus pc=801AB550 word=80040004 op=lwz */
        cpu->pc = 0x801AB550u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB554: {
        /* @nimbus pc=801AB554 word=FC000050 op=fneg */
        cpu->pc = 0x801AB554u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[4] = n_gpr_4;
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        n_fpr_0 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AB558: {
        /* @nimbus pc=801AB558 word=90090004 op=stw */
        cpu->pc = 0x801AB558u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB55C: {
        /* @nimbus pc=801AB55C word=80040008 op=lwz */
        cpu->pc = 0x801AB55Cu;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB560: {
        /* @nimbus pc=801AB560 word=D0190000 op=stfs */
        cpu->pc = 0x801AB560u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_25;
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB564: {
        /* @nimbus pc=801AB564 word=90090008 op=stw */
        cpu->pc = 0x801AB564u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AB568: {
        /* @nimbus pc=801AB568 word=C0180000 op=lfs */
        cpu->pc = 0x801AB568u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_24;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB56C: {
        /* @nimbus pc=801AB56C word=C0C10038 op=lfs */
        cpu->pc = 0x801AB56Cu;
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
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AB570: {
        /* @nimbus pc=801AB570 word=FC000050 op=fneg */
        cpu->pc = 0x801AB570u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        n_fpr_0 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AB574: {
        /* @nimbus pc=801AB574 word=C0A1003C op=lfs */
        cpu->pc = 0x801AB574u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_801AB578: {
        /* @nimbus pc=801AB578 word=D0180000 op=stfs */
        cpu->pc = 0x801AB578u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_24;
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB57C: {
        /* @nimbus pc=801AB57C word=FCC03050 op=fneg */
        cpu->pc = 0x801AB57Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        n_fpr_6 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AB580: {
        /* @nimbus pc=801AB580 word=C0E10040 op=lfs */
        cpu->pc = 0x801AB580u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x40u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB584: {
        /* @nimbus pc=801AB584 word=FCA02850 op=fneg */
        cpu->pc = 0x801AB584u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_5;
        cpu->fpr[5] = n_fpr_5;
        n_fpr_5 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AB588: {
        /* @nimbus pc=801AB588 word=C0170000 op=lfs */
        cpu->pc = 0x801AB588u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_23;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB58C: {
        /* @nimbus pc=801AB58C word=C1210044 op=lfs */
        cpu->pc = 0x801AB58Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x44u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB590: {
        /* @nimbus pc=801AB590 word=FCE03850 op=fneg */
        cpu->pc = 0x801AB590u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        n_fpr_7 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AB594: {
        /* @nimbus pc=801AB594 word=C1010048 op=lfs */
        cpu->pc = 0x801AB594u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x48u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB598: {
        /* @nimbus pc=801AB598 word=FC000050 op=fneg */
        cpu->pc = 0x801AB598u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        n_fpr_0 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AB59C: {
        /* @nimbus pc=801AB59C word=C141004C op=lfs */
        cpu->pc = 0x801AB59Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x4Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB5A0: {
        /* @nimbus pc=801AB5A0 word=FD204850 op=fneg */
        cpu->pc = 0x801AB5A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        n_fpr_9 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AB5A4: {
        /* @nimbus pc=801AB5A4 word=C1610050 op=lfs */
        cpu->pc = 0x801AB5A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x50u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB5A8: {
        /* @nimbus pc=801AB5A8 word=FD004050 op=fneg */
        cpu->pc = 0x801AB5A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        n_fpr_8 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AB5AC: {
        /* @nimbus pc=801AB5AC word=C1810054 op=lfs */
        cpu->pc = 0x801AB5ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x54u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB5B0: {
        /* @nimbus pc=801AB5B0 word=FD405050 op=fneg */
        cpu->pc = 0x801AB5B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        n_fpr_10 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AB5B4: {
        /* @nimbus pc=801AB5B4 word=C1A10058 op=lfs */
        cpu->pc = 0x801AB5B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x58u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AB5B8: {
        /* @nimbus pc=801AB5B8 word=FD605850 op=fneg */
        cpu->pc = 0x801AB5B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        n_fpr_11 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AB5BC: {
        /* @nimbus pc=801AB5BC word=D0C10038 op=stfs */
        cpu->pc = 0x801AB5BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB5C0: {
        /* @nimbus pc=801AB5C0 word=FD806050 op=fneg */
        cpu->pc = 0x801AB5C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        n_fpr_12 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AB5C4: {
        /* @nimbus pc=801AB5C4 word=D0A1003C op=stfs */
        cpu->pc = 0x801AB5C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_5;
        cpu->fpr[5] = n_fpr_5;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB5C8: {
        /* @nimbus pc=801AB5C8 word=FDA06850 op=fneg */
        cpu->pc = 0x801AB5C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        n_fpr_13 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AB5CC: {
        /* @nimbus pc=801AB5CC word=D0170000 op=stfs */
        cpu->pc = 0x801AB5CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_23;
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB5D0: {
        /* @nimbus pc=801AB5D0 word=D0E10040 op=stfs */
        cpu->pc = 0x801AB5D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x40u);
        const f64 v3 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB5D4: {
        /* @nimbus pc=801AB5D4 word=D1210044 op=stfs */
        cpu->pc = 0x801AB5D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x44u);
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB5D8: {
        /* @nimbus pc=801AB5D8 word=D1010048 op=stfs */
        cpu->pc = 0x801AB5D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x48u);
        const f64 v3 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB5DC: {
        /* @nimbus pc=801AB5DC word=D141004C op=stfs */
        cpu->pc = 0x801AB5DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x4Cu);
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB5E0: {
        /* @nimbus pc=801AB5E0 word=D1610050 op=stfs */
        cpu->pc = 0x801AB5E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x50u);
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB5E4: {
        /* @nimbus pc=801AB5E4 word=D1810054 op=stfs */
        cpu->pc = 0x801AB5E4u;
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
        const u32 v2 = (v1 + 0x54u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB5E8: {
        /* @nimbus pc=801AB5E8 word=D1A10058 op=stfs */
        cpu->pc = 0x801AB5E8u;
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
        const u32 v2 = (v1 + 0x58u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB5EC: {
        /* @nimbus pc=801AB5EC word=38600001 op=addi */
        cpu->pc = 0x801AB5ECu;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801AB5F0: {
        /* @nimbus pc=801AB5F0 word=800100BC op=lwz */
        cpu->pc = 0x801AB5F0u;
        n_downcount -= 17;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xBCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AB5F4: {
        /* @nimbus pc=801AB5F4 word=7C0803A6 op=mtspr */
        cpu->pc = 0x801AB5F4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801AB5F8: {
        /* @nimbus pc=801AB5F8 word=BAE1008C op=lmw */
        cpu->pc = 0x801AB5F8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_23 = v2;
        cpu->gpr[23] = n_gpr_23;
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_24 = v3;
        cpu->gpr[24] = n_gpr_24;
        u64 n_tx_v4;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        n_gpr_25 = v4;
        cpu->gpr[25] = n_gpr_25;
        u64 n_tx_v5;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, &n_tx_v5)) return;
        const u32 v5 = (u32)n_tx_v5;
        n_gpr_26 = v5;
        cpu->gpr[26] = n_gpr_26;
        u64 n_tx_v6;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x10u), 4u, &n_tx_v6)) return;
        const u32 v6 = (u32)n_tx_v6;
        n_gpr_27 = v6;
        cpu->gpr[27] = n_gpr_27;
        u64 n_tx_v7;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x14u), 4u, &n_tx_v7)) return;
        const u32 v7 = (u32)n_tx_v7;
        n_gpr_28 = v7;
        cpu->gpr[28] = n_gpr_28;
        u64 n_tx_v8;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x18u), 4u, &n_tx_v8)) return;
        const u32 v8 = (u32)n_tx_v8;
        n_gpr_29 = v8;
        cpu->gpr[29] = n_gpr_29;
        u64 n_tx_v9;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x1Cu), 4u, &n_tx_v9)) return;
        const u32 v9 = (u32)n_tx_v9;
        n_gpr_30 = v9;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v10;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x20u), 4u, &n_tx_v10)) return;
        const u32 v10 = (u32)n_tx_v10;
        n_gpr_31 = v10;
        cpu->gpr[31] = n_gpr_31;
    }
    n_801AB5FC: {
        /* @nimbus pc=801AB5FC word=CBE100B0 op=lfd */
        cpu->pc = 0x801AB5FCu;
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
        const u32 v2 = (v1 + 0xB0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_31 = nimbus_f64_from_bits(v3);
        cpu->fpr[31] = n_fpr_31;
    }
    n_801AB600: {
        /* @nimbus pc=801AB600 word=382100B8 op=addi */
        cpu->pc = 0x801AB600u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xB8u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_801AB604: {
        /* @nimbus pc=801AB604 word=4E800020 op=bclr */
        cpu->pc = 0x801AB604u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x801AB608u;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x801AB13Cu:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            n_fpr_1 = cpu->fpr[1];
            goto n_801AB13C;
        case 0x801AB270u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_24 = cpu->gpr[24];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            goto n_801AB270;
        case 0x801AB410u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_23 = cpu->gpr[23];
            n_gpr_24 = cpu->gpr[24];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_801AB410;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_801AAFB8(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x801AAFB8u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801AAFB8_base(cpu);
        return;
    }
    nimbus_hand_br_func_801AAFB8(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801AAFB8_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

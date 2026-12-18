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

/* Nimbus 0.1.0; options 9f0e83926ca426f147418fd108f55503f40323e979d9e90970bce8d4f7353f5b. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_801ACFFC(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_5 = cpu->gpr[5];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_11 = cpu->gpr[11];
    u32 n_gpr_27 = cpu->gpr[27];
    u32 n_gpr_28 = cpu->gpr[28];
    u32 n_gpr_29 = cpu->gpr[29];
    u32 n_gpr_30 = cpu->gpr[30];
    u32 n_gpr_31 = cpu->gpr[31];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_1 = cpu->fpr[1];
    f64 n_fpr_9 = cpu->fpr[9];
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
    f64 n_ps1_9 = cpu->ps1[9];
    f64 n_ps1_10 = cpu->ps1[10];
    f64 n_ps1_11 = cpu->ps1[11];
    f64 n_ps1_12 = cpu->ps1[12];
    f64 n_ps1_13 = cpu->ps1[13];
    f64 n_ps1_29 = cpu->ps1[29];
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
        case 0x801ACFFCu: goto n_801ACFFC;
        case 0x801AD000u: goto n_801AD000;
        case 0x801AD004u: goto n_801AD004;
        case 0x801AD008u: goto n_801AD008;
        case 0x801AD00Cu: goto n_801AD00C;
        case 0x801AD010u: goto n_801AD010;
        case 0x801AD014u: goto n_801AD014;
        case 0x801AD018u: goto n_801AD018;
        case 0x801AD01Cu: goto n_801AD01C;
        case 0x801AD020u: goto n_801AD020;
        case 0x801AD024u: goto n_801AD024;
        case 0x801AD028u: goto n_801AD028;
        case 0x801AD02Cu: goto n_801AD02C;
        case 0x801AD030u: goto n_801AD030;
        case 0x801AD034u: goto n_801AD034;
        case 0x801AD038u: goto n_801AD038;
        case 0x801AD03Cu: goto n_801AD03C;
        case 0x801AD040u: goto n_801AD040;
        case 0x801AD044u: goto n_801AD044;
        case 0x801AD048u: goto n_801AD048;
        case 0x801AD04Cu: goto n_801AD04C;
        case 0x801AD050u: goto n_801AD050;
        case 0x801AD054u: goto n_801AD054;
        case 0x801AD058u: goto n_801AD058;
        case 0x801AD05Cu: goto n_801AD05C;
        case 0x801AD060u: goto n_801AD060;
        case 0x801AD064u: goto n_801AD064;
        case 0x801AD068u: goto n_801AD068;
        case 0x801AD06Cu: goto n_801AD06C;
        case 0x801AD070u: goto n_801AD070;
        case 0x801AD074u: goto n_801AD074;
        case 0x801AD078u: goto n_801AD078;
        case 0x801AD07Cu: goto n_801AD07C;
        case 0x801AD080u: goto n_801AD080;
        case 0x801AD084u: goto n_801AD084;
        case 0x801AD088u: goto n_801AD088;
        case 0x801AD08Cu: goto n_801AD08C;
        case 0x801AD090u: goto n_801AD090;
        case 0x801AD094u: goto n_801AD094;
        case 0x801AD098u: goto n_801AD098;
        case 0x801AD09Cu: goto n_801AD09C;
        case 0x801AD0A0u: goto n_801AD0A0;
        case 0x801AD0A4u: goto n_801AD0A4;
        case 0x801AD0A8u: goto n_801AD0A8;
        case 0x801AD0ACu: goto n_801AD0AC;
        case 0x801AD0B0u: goto n_801AD0B0;
        case 0x801AD0B4u: goto n_801AD0B4;
        case 0x801AD0B8u: goto n_801AD0B8;
        case 0x801AD0BCu: goto n_801AD0BC;
        case 0x801AD0C0u: goto n_801AD0C0;
        case 0x801AD0C4u: goto n_801AD0C4;
        case 0x801AD0C8u: goto n_801AD0C8;
        case 0x801AD0CCu: goto n_801AD0CC;
        case 0x801AD0D0u: goto n_801AD0D0;
        case 0x801AD0D4u: goto n_801AD0D4;
        case 0x801AD0D8u: goto n_801AD0D8;
        case 0x801AD0DCu: goto n_801AD0DC;
        case 0x801AD0E0u: goto n_801AD0E0;
        case 0x801AD0E4u: goto n_801AD0E4;
        case 0x801AD0E8u: goto n_801AD0E8;
        case 0x801AD0ECu: goto n_801AD0EC;
        case 0x801AD0F0u: goto n_801AD0F0;
        case 0x801AD0F4u: goto n_801AD0F4;
        case 0x801AD0F8u: goto n_801AD0F8;
        case 0x801AD0FCu: goto n_801AD0FC;
        case 0x801AD100u: goto n_801AD100;
        case 0x801AD104u: goto n_801AD104;
        case 0x801AD108u: goto n_801AD108;
        case 0x801AD10Cu: goto n_801AD10C;
        case 0x801AD110u: goto n_801AD110;
        case 0x801AD114u: goto n_801AD114;
        case 0x801AD118u: goto n_801AD118;
        case 0x801AD11Cu: goto n_801AD11C;
        case 0x801AD120u: goto n_801AD120;
        case 0x801AD124u: goto n_801AD124;
        case 0x801AD128u: goto n_801AD128;
        case 0x801AD12Cu: goto n_801AD12C;
        case 0x801AD130u: goto n_801AD130;
        case 0x801AD134u: goto n_801AD134;
        case 0x801AD138u: goto n_801AD138;
        case 0x801AD13Cu: goto n_801AD13C;
        case 0x801AD140u: goto n_801AD140;
        case 0x801AD144u: goto n_801AD144;
        case 0x801AD148u: goto n_801AD148;
        case 0x801AD14Cu: goto n_801AD14C;
        case 0x801AD150u: goto n_801AD150;
        case 0x801AD154u: goto n_801AD154;
        case 0x801AD158u: goto n_801AD158;
        case 0x801AD15Cu: goto n_801AD15C;
        case 0x801AD160u: goto n_801AD160;
        case 0x801AD164u: goto n_801AD164;
        case 0x801AD168u: goto n_801AD168;
        case 0x801AD16Cu: goto n_801AD16C;
        case 0x801AD170u: goto n_801AD170;
        case 0x801AD174u: goto n_801AD174;
        case 0x801AD178u: goto n_801AD178;
        case 0x801AD17Cu: goto n_801AD17C;
        case 0x801AD180u: goto n_801AD180;
        case 0x801AD184u: goto n_801AD184;
        case 0x801AD188u: goto n_801AD188;
        case 0x801AD18Cu: goto n_801AD18C;
        case 0x801AD190u: goto n_801AD190;
        case 0x801AD194u: goto n_801AD194;
        case 0x801AD198u: goto n_801AD198;
        case 0x801AD19Cu: goto n_801AD19C;
        case 0x801AD1A0u: goto n_801AD1A0;
        case 0x801AD1A4u: goto n_801AD1A4;
        case 0x801AD1A8u: goto n_801AD1A8;
        case 0x801AD1ACu: goto n_801AD1AC;
        case 0x801AD1B0u: goto n_801AD1B0;
        case 0x801AD1B4u: goto n_801AD1B4;
        case 0x801AD1B8u: goto n_801AD1B8;
        case 0x801AD1BCu: goto n_801AD1BC;
        case 0x801AD1C0u: goto n_801AD1C0;
        case 0x801AD1C4u: goto n_801AD1C4;
        case 0x801AD1C8u: goto n_801AD1C8;
        case 0x801AD1CCu: goto n_801AD1CC;
        case 0x801AD1D0u: goto n_801AD1D0;
        case 0x801AD1D4u: goto n_801AD1D4;
        case 0x801AD1D8u: goto n_801AD1D8;
        case 0x801AD1DCu: goto n_801AD1DC;
        case 0x801AD1E0u: goto n_801AD1E0;
        case 0x801AD1E4u: goto n_801AD1E4;
        case 0x801AD1E8u: goto n_801AD1E8;
        case 0x801AD1ECu: goto n_801AD1EC;
        case 0x801AD1F0u: goto n_801AD1F0;
        case 0x801AD1F4u: goto n_801AD1F4;
        case 0x801AD1F8u: goto n_801AD1F8;
        case 0x801AD1FCu: goto n_801AD1FC;
        case 0x801AD200u: goto n_801AD200;
        case 0x801AD204u: goto n_801AD204;
        case 0x801AD208u: goto n_801AD208;
        case 0x801AD20Cu: goto n_801AD20C;
        case 0x801AD210u: goto n_801AD210;
        case 0x801AD214u: goto n_801AD214;
        case 0x801AD218u: goto n_801AD218;
        case 0x801AD21Cu: goto n_801AD21C;
        case 0x801AD220u: goto n_801AD220;
        case 0x801AD224u: goto n_801AD224;
        case 0x801AD228u: goto n_801AD228;
        case 0x801AD22Cu: goto n_801AD22C;
        case 0x801AD230u: goto n_801AD230;
        case 0x801AD234u: goto n_801AD234;
        case 0x801AD238u: goto n_801AD238;
        case 0x801AD23Cu: goto n_801AD23C;
        case 0x801AD240u: goto n_801AD240;
        case 0x801AD244u: goto n_801AD244;
        case 0x801AD248u: goto n_801AD248;
        case 0x801AD24Cu: goto n_801AD24C;
        case 0x801AD250u: goto n_801AD250;
        case 0x801AD254u: goto n_801AD254;
        case 0x801AD258u: goto n_801AD258;
        case 0x801AD25Cu: goto n_801AD25C;
        case 0x801AD260u: goto n_801AD260;
        case 0x801AD264u: goto n_801AD264;
        case 0x801AD268u: goto n_801AD268;
        case 0x801AD26Cu: goto n_801AD26C;
        case 0x801AD270u: goto n_801AD270;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_801ACFFC: {
        /* @nimbus pc=801ACFFC word=9421FF80 op=stwu */
        cpu->pc = 0x801ACFFCu;
        n_downcount -= 48;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFF80u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_801AD000: {
        /* @nimbus pc=801AD000 word=7C0802A6 op=mfspr */
        cpu->pc = 0x801AD000u;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_801AD004: {
        /* @nimbus pc=801AD004 word=DB810060 op=stfd */
        cpu->pc = 0x801AD004u;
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
    n_801AD008: {
        /* @nimbus pc=801AD008 word=DBA10068 op=stfd */
        cpu->pc = 0x801AD008u;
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
    n_801AD00C: {
        /* @nimbus pc=801AD00C word=DBC10070 op=stfd */
        cpu->pc = 0x801AD00Cu;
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
    n_801AD010: {
        /* @nimbus pc=801AD010 word=DBE10078 op=stfd */
        cpu->pc = 0x801AD010u;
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
    n_801AD014: {
        /* @nimbus pc=801AD014 word=BF61004C op=stmw */
        cpu->pc = 0x801AD014u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x4Cu);
        const u32 v2 = n_gpr_27;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
        const u32 v5 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, (u64)(v5))) return;
        const u32 v6 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x10u), 4u, (u64)(v6))) return;
    }
    n_801AD018: {
        /* @nimbus pc=801AD018 word=90010084 op=stw */
        cpu->pc = 0x801AD018u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x84u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AD01C: {
        /* @nimbus pc=801AD01C word=7C7F1B78 op=or */
        cpu->pc = 0x801AD01Cu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_31 = v2;
    }
    n_801AD020: {
        /* @nimbus pc=801AD020 word=3BA10008 op=addi */
        cpu->pc = 0x801AD020u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_29 = v1;
    }
    n_801AD024: {
        /* @nimbus pc=801AD024 word=C13F0004 op=lfs */
        cpu->pc = 0x801AD024u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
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
    n_801AD028: {
        /* @nimbus pc=801AD028 word=7C9C2378 op=or */
        cpu->pc = 0x801AD028u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v0 | v1);
        n_gpr_28 = v2;
    }
    n_801AD02C: {
        /* @nimbus pc=801AD02C word=C1BF0000 op=lfs */
        cpu->pc = 0x801AD02Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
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
    n_801AD030: {
        /* @nimbus pc=801AD030 word=3D208034 op=addis */
        cpu->pc = 0x801AD030u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801AD034: {
        /* @nimbus pc=801AD034 word=C01F0008 op=lfs */
        cpu->pc = 0x801AD034u;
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
            cpu->gpr[31] = n_gpr_31;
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
    n_801AD038: {
        /* @nimbus pc=801AD038 word=ED890272 op=fmuls */
        cpu->pc = 0x801AD038u;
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
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[28] = n_gpr_28;
        cpu->gpr[29] = n_gpr_29;
        cpu->gpr[31] = n_gpr_31;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0x9u);
    }
    n_801AD03C: {
        /* @nimbus pc=801AD03C word=EDAD0372 op=fmuls */
        cpu->pc = 0x801AD03Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_12 = cpu->fpr[12];
    }
    n_801AD040: {
        /* @nimbus pc=801AD040 word=D181000C op=stfs */
        cpu->pc = 0x801AD040u;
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
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD044: {
        /* @nimbus pc=801AD044 word=EC000032 op=fmuls */
        cpu->pc = 0x801AD044u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801AD048: {
        /* @nimbus pc=801AD048 word=D1A10008 op=stfs */
        cpu->pc = 0x801AD048u;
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD04C: {
        /* @nimbus pc=801AD04C word=D0010010 op=stfs */
        cpu->pc = 0x801AD04Cu;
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
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD050: {
        /* @nimbus pc=801AD050 word=3D608034 op=addis */
        cpu->pc = 0x801AD050u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_11 = v0;
    }
    n_801AD054: {
        /* @nimbus pc=801AD054 word=C3A91424 op=lfs */
        cpu->pc = 0x801AD054u;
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
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x1424u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_29 = v4;
        cpu->fpr[29] = n_fpr_29;
        n_ps1_29 = v4;
        cpu->ps1[29] = n_ps1_29;
    }
    n_801AD058: {
        /* @nimbus pc=801AD058 word=FF800890 op=fmr */
        cpu->pc = 0x801AD058u;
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
        const f64 v1 = n_fpr_1;
        n_fpr_28 = v1;
        cpu->fpr[28] = n_fpr_28;
    }
    n_801AD05C: {
        /* @nimbus pc=801AD05C word=C01D0004 op=lfs */
        cpu->pc = 0x801AD05Cu;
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
    n_801AD060: {
        /* @nimbus pc=801AD060 word=7FBBEB78 op=or */
        cpu->pc = 0x801AD060u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_27 = v2;
    }
    n_801AD064: {
        /* @nimbus pc=801AD064 word=C15D0008 op=lfs */
        cpu->pc = 0x801AD064u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[27] = n_gpr_27;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801AD068: {
        /* @nimbus pc=801AD068 word=7CBE2B78 op=or */
        cpu->pc = 0x801AD068u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
    }
    n_801AD06C: {
        /* @nimbus pc=801AD06C word=EDAD002A op=fadds */
        cpu->pc = 0x801AD06Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[30] = n_gpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[11] = n_gpr_11;
        cpu->gpr[27] = n_gpr_27;
        cpu->gpr[30] = n_gpr_30;
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0x0u);
    }
    n_801AD070: {
        /* @nimbus pc=801AD070 word=C17F000C op=lfs */
        cpu->pc = 0x801AD070u;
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
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AD074: {
        /* @nimbus pc=801AD074 word=C19C000C op=lfs */
        cpu->pc = 0x801AD074u;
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
    n_801AD078: {
        /* @nimbus pc=801AD078 word=EDAD502A op=fadds */
        cpu->pc = 0x801AD078u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0xAu);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AD07C: {
        /* @nimbus pc=801AD07C word=C14B1428 op=lfs */
        cpu->pc = 0x801AD07Cu;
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
        const u32 v2 = (v1 + 0x1428u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AD080: {
        /* @nimbus pc=801AD080 word=EC2B6B3A op=fmadds */
        cpu->pc = 0x801AD080u;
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
        const f64 v2 = n_fpr_12;
        const f64 v3 = n_fpr_13;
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
    n_801AD084: {
        /* @nimbus pc=801AD084 word=EC01E82A op=fadds */
        cpu->pc = 0x801AD084u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x0u, 0x1u, 0x1Du);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_10 = cpu->fpr[10];
    }
    n_801AD088: {
        /* @nimbus pc=801AD088 word=FC005000 op=fcmpu */
        cpu->pc = 0x801AD088u;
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
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_801AD08C: {
        /* @nimbus pc=801AD08C word=4C620382 op=cror */
        cpu->pc = 0x801AD08Cu;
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
    n_801AD090: {
        /* @nimbus pc=801AD090 word=41830104 op=bc */
        cpu->pc = 0x801AD090u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801AD194;
        }
    }
    n_801AD094: {
        /* @nimbus pc=801AD094 word=EC1D0828 op=fsubs */
        cpu->pc = 0x801AD094u;
        n_downcount -= 4;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x0u, 0x1Du, 0x1u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_10 = cpu->fpr[10];
    }
    n_801AD098: {
        /* @nimbus pc=801AD098 word=FC005000 op=fcmpu */
        cpu->pc = 0x801AD098u;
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
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_1 = cpu->fpr[1];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801AD09C: {
        /* @nimbus pc=801AD09C word=4C620382 op=cror */
        cpu->pc = 0x801AD09Cu;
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
    n_801AD0A0: {
        /* @nimbus pc=801AD0A0 word=4183005C op=bc */
        cpu->pc = 0x801AD0A0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801AD0FC;
        }
    }
    n_801AD0A4: {
        /* @nimbus pc=801AD0A4 word=3D208034 op=addis */
        cpu->pc = 0x801AD0A4u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801AD0A8: {
        /* @nimbus pc=801AD0A8 word=C009142C op=lfs */
        cpu->pc = 0x801AD0A8u;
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
        const u32 v2 = (v1 + 0x142Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AD0AC: {
        /* @nimbus pc=801AD0AC word=FC010000 op=fcmpu */
        cpu->pc = 0x801AD0ACu;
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
        const f64 v1 = n_fpr_1;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_1 = cpu->fpr[1];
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
    n_801AD0B0: {
        /* @nimbus pc=801AD0B0 word=4C620B82 op=cror */
        cpu->pc = 0x801AD0B0u;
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
    n_801AD0B4: {
        /* @nimbus pc=801AD0B4 word=41830008 op=bc */
        cpu->pc = 0x801AD0B4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801AD0BC;
        }
    }
    n_801AD0B8: {
        /* @nimbus pc=801AD0B8 word=FC200090 op=fmr */
        cpu->pc = 0x801AD0B8u;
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
        const f64 v1 = n_fpr_0;
        n_fpr_1 = v1;
    }
    n_801AD0BC: {
        /* @nimbus pc=801AD0BC word=FC01E800 op=fcmpu */
        cpu->pc = 0x801AD0BCu;
        n_downcount -= 3;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[1] = n_fpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_1;
        cpu->fpr[1] = n_fpr_1;
        const f64 v2 = n_fpr_29;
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
    n_801AD0C0: {
        /* @nimbus pc=801AD0C0 word=4C620382 op=cror */
        cpu->pc = 0x801AD0C0u;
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
    n_801AD0C4: {
        /* @nimbus pc=801AD0C4 word=41830008 op=bc */
        cpu->pc = 0x801AD0C4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_801AD0CC;
        }
    }
    n_801AD0C8: {
        /* @nimbus pc=801AD0C8 word=FC20E890 op=fmr */
        cpu->pc = 0x801AD0C8u;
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
        n_fpr_1 = v1;
        cpu->fpr[1] = n_fpr_1;
    }
    n_801AD0CC: {
        /* @nimbus pc=801AD0CC word=4BFB17D9 op=b */
        cpu->pc = 0x801AD0CCu;
        n_downcount -= 1;
        n_lr = 0x801AD0D0u;
        cpu->lr = n_lr;
        cpu->pc = 0x8015E8A4u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801AD0D0: {
        /* @nimbus pc=801AD0D0 word=FFE00890 op=fmr */
        cpu->pc = 0x801AD0D0u;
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
        const f64 v1 = n_fpr_1;
        n_fpr_31 = v1;
        cpu->fpr[31] = n_fpr_31;
    }
    n_801AD0D4: {
        /* @nimbus pc=801AD0D4 word=4BFB2F39 op=b */
        cpu->pc = 0x801AD0D4u;
        n_lr = 0x801AD0D8u;
        cpu->lr = n_lr;
        cpu->pc = 0x8016000Cu;
        cpu->downcount = n_downcount;
        return;
    }
    n_801AD0D8: {
        /* @nimbus pc=801AD0D8 word=FFC00890 op=fmr */
        cpu->pc = 0x801AD0D8u;
        n_downcount -= 4;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_1;
        n_fpr_30 = v1;
        cpu->fpr[30] = n_fpr_30;
    }
    n_801AD0DC: {
        /* @nimbus pc=801AD0DC word=EC3DE028 op=fsubs */
        cpu->pc = 0x801AD0DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x1u, 0x1Du, 0x1Cu);
    }
    n_801AD0E0: {
        /* @nimbus pc=801AD0E0 word=EC2107F2 op=fmuls */
        cpu->pc = 0x801AD0E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0x1Fu);
    }
    n_801AD0E4: {
        /* @nimbus pc=801AD0E4 word=4BFB2F29 op=b */
        cpu->pc = 0x801AD0E4u;
        n_lr = 0x801AD0E8u;
        cpu->lr = n_lr;
        cpu->pc = 0x8016000Cu;
        cpu->downcount = n_downcount;
        return;
    }
    n_801AD0E8: {
        /* @nimbus pc=801AD0E8 word=EFA1F024 op=fdivs */
        cpu->pc = 0x801AD0E8u;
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
        cpu->downcount = n_downcount;
        nimbus_ppc_fdivs(cpu, 0x1Du, 0x1u, 0x1Eu);
    }
    n_801AD0EC: {
        /* @nimbus pc=801AD0EC word=EC3C07F2 op=fmuls */
        cpu->pc = 0x801AD0ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1Cu, 0x1Fu);
    }
    n_801AD0F0: {
        /* @nimbus pc=801AD0F0 word=4BFB2F1D op=b */
        cpu->pc = 0x801AD0F0u;
        n_lr = 0x801AD0F4u;
        cpu->lr = n_lr;
        cpu->pc = 0x8016000Cu;
        cpu->downcount = n_downcount;
        return;
    }
    n_801AD0F4: {
        /* @nimbus pc=801AD0F4 word=EC21F024 op=fdivs */
        cpu->pc = 0x801AD0F4u;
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
        cpu->downcount = n_downcount;
        nimbus_ppc_fdivs(cpu, 0x1u, 0x1u, 0x1Eu);
    }
    n_801AD0F8: {
        /* @nimbus pc=801AD0F8 word=4800000C op=b */
        cpu->pc = 0x801AD0F8u;
        goto n_801AD104;
    }
    n_801AD0FC: {
        /* @nimbus pc=801AD0FC word=EFBDE028 op=fsubs */
        cpu->pc = 0x801AD0FCu;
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
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x1Du, 0x1Du, 0x1Cu);
        n_fpr_28 = cpu->fpr[28];
    }
    n_801AD100: {
        /* @nimbus pc=801AD100 word=FC20E090 op=fmr */
        cpu->pc = 0x801AD100u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_28;
        n_fpr_1 = v1;
        cpu->fpr[1] = n_fpr_1;
    }
    n_801AD104: {
        /* @nimbus pc=801AD104 word=C01F0000 op=lfs */
        cpu->pc = 0x801AD104u;
        n_downcount -= 36;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AD108: {
        /* @nimbus pc=801AD108 word=C1BF0004 op=lfs */
        cpu->pc = 0x801AD108u;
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
    n_801AD10C: {
        /* @nimbus pc=801AD10C word=C19F0008 op=lfs */
        cpu->pc = 0x801AD10Cu;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AD110: {
        /* @nimbus pc=801AD110 word=EC000772 op=fmuls */
        cpu->pc = 0x801AD110u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x1Du);
    }
    n_801AD114: {
        /* @nimbus pc=801AD114 word=C15C0004 op=lfs */
        cpu->pc = 0x801AD114u;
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
    n_801AD118: {
        /* @nimbus pc=801AD118 word=EDAD0772 op=fmuls */
        cpu->pc = 0x801AD118u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x1Du);
    }
    n_801AD11C: {
        /* @nimbus pc=801AD11C word=C13C0008 op=lfs */
        cpu->pc = 0x801AD11Cu;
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
    n_801AD120: {
        /* @nimbus pc=801AD120 word=ED8C0772 op=fmuls */
        cpu->pc = 0x801AD120u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x1Du);
    }
    n_801AD124: {
        /* @nimbus pc=801AD124 word=C17C0000 op=lfs */
        cpu->pc = 0x801AD124u;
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AD128: {
        /* @nimbus pc=801AD128 word=ED4A0072 op=fmuls */
        cpu->pc = 0x801AD128u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x1u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801AD12C: {
        /* @nimbus pc=801AD12C word=D0010018 op=stfs */
        cpu->pc = 0x801AD12Cu;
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD130: {
        /* @nimbus pc=801AD130 word=ED290072 op=fmuls */
        cpu->pc = 0x801AD130u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0x1u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AD134: {
        /* @nimbus pc=801AD134 word=D1A1001C op=stfs */
        cpu->pc = 0x801AD134u;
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD138: {
        /* @nimbus pc=801AD138 word=ED6B0072 op=fmuls */
        cpu->pc = 0x801AD138u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0x1u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801AD13C: {
        /* @nimbus pc=801AD13C word=D1810020 op=stfs */
        cpu->pc = 0x801AD13Cu;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD140: {
        /* @nimbus pc=801AD140 word=EC00582A op=fadds */
        cpu->pc = 0x801AD140u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801AD144: {
        /* @nimbus pc=801AD144 word=EDAD502A op=fadds */
        cpu->pc = 0x801AD144u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0xAu);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801AD148: {
        /* @nimbus pc=801AD148 word=D0010008 op=stfs */
        cpu->pc = 0x801AD148u;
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD14C: {
        /* @nimbus pc=801AD14C word=ED8C482A op=fadds */
        cpu->pc = 0x801AD14Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0x9u);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AD150: {
        /* @nimbus pc=801AD150 word=D1A1000C op=stfs */
        cpu->pc = 0x801AD150u;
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
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD154: {
        /* @nimbus pc=801AD154 word=D1810010 op=stfs */
        cpu->pc = 0x801AD154u;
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
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD158: {
        /* @nimbus pc=801AD158 word=81210008 op=lwz */
        cpu->pc = 0x801AD158u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AD15C: {
        /* @nimbus pc=801AD15C word=817B0008 op=lwz */
        cpu->pc = 0x801AD15Cu;
        const u32 v0 = n_gpr_27;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801AD160: {
        /* @nimbus pc=801AD160 word=801B0004 op=lwz */
        cpu->pc = 0x801AD160u;
        const u32 v0 = n_gpr_27;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AD164: {
        /* @nimbus pc=801AD164 word=917E0008 op=stw */
        cpu->pc = 0x801AD164u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AD168: {
        /* @nimbus pc=801AD168 word=901E0004 op=stw */
        cpu->pc = 0x801AD168u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AD16C: {
        /* @nimbus pc=801AD16C word=D1610028 op=stfs */
        cpu->pc = 0x801AD16Cu;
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
        const u32 v2 = (v1 + 0x28u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD170: {
        /* @nimbus pc=801AD170 word=913E0000 op=stw */
        cpu->pc = 0x801AD170u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AD174: {
        /* @nimbus pc=801AD174 word=C01C000C op=lfs */
        cpu->pc = 0x801AD174u;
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
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AD178: {
        /* @nimbus pc=801AD178 word=C1BF000C op=lfs */
        cpu->pc = 0x801AD178u;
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
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AD17C: {
        /* @nimbus pc=801AD17C word=EC010032 op=fmuls */
        cpu->pc = 0x801AD17Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x1u, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_29 = cpu->fpr[29];
    }
    n_801AD180: {
        /* @nimbus pc=801AD180 word=D141002C op=stfs */
        cpu->pc = 0x801AD180u;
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD184: {
        /* @nimbus pc=801AD184 word=EDBD037A op=fmadds */
        cpu->pc = 0x801AD184u;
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
        const f64 v2 = n_fpr_13;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_9 = cpu->fpr[9];
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AD188: {
        /* @nimbus pc=801AD188 word=D1210030 op=stfs */
        cpu->pc = 0x801AD188u;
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
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD18C: {
        /* @nimbus pc=801AD18C word=D1BE000C op=stfs */
        cpu->pc = 0x801AD18Cu;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD190: {
        /* @nimbus pc=801AD190 word=480000C0 op=b */
        cpu->pc = 0x801AD190u;
        goto n_801AD250;
    }
    n_801AD194: {
        /* @nimbus pc=801AD194 word=FC004850 op=fneg */
        cpu->pc = 0x801AD194u;
        n_downcount -= 14;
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
        n_fpr_0 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AD198: {
        /* @nimbus pc=801AD198 word=3D208034 op=addis */
        cpu->pc = 0x801AD198u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801AD19C: {
        /* @nimbus pc=801AD19C word=D01E0000 op=stfs */
        cpu->pc = 0x801AD19Cu;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD1A0: {
        /* @nimbus pc=801AD1A0 word=EC3DE028 op=fsubs */
        cpu->pc = 0x801AD1A0u;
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
        nimbus_ppc_fsubs(cpu, 0x1u, 0x1Du, 0x1Cu);
    }
    n_801AD1A4: {
        /* @nimbus pc=801AD1A4 word=C3E91430 op=lfs */
        cpu->pc = 0x801AD1A4u;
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
        const u32 v2 = (v1 + 0x1430u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_31 = v4;
        cpu->fpr[31] = n_fpr_31;
        n_ps1_31 = v4;
        cpu->ps1[31] = n_ps1_31;
    }
    n_801AD1A8: {
        /* @nimbus pc=801AD1A8 word=C1BF0000 op=lfs */
        cpu->pc = 0x801AD1A8u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AD1AC: {
        /* @nimbus pc=801AD1AC word=EC2107F2 op=fmuls */
        cpu->pc = 0x801AD1ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0x1Fu);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AD1B0: {
        /* @nimbus pc=801AD1B0 word=D1BE0004 op=stfs */
        cpu->pc = 0x801AD1B0u;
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD1B4: {
        /* @nimbus pc=801AD1B4 word=C01F000C op=lfs */
        cpu->pc = 0x801AD1B4u;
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
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AD1B8: {
        /* @nimbus pc=801AD1B8 word=FC000050 op=fneg */
        cpu->pc = 0x801AD1B8u;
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
        n_fpr_0 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_801AD1BC: {
        /* @nimbus pc=801AD1BC word=D01E0008 op=stfs */
        cpu->pc = 0x801AD1BCu;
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
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD1C0: {
        /* @nimbus pc=801AD1C0 word=C1BF0008 op=lfs */
        cpu->pc = 0x801AD1C0u;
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
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AD1C4: {
        /* @nimbus pc=801AD1C4 word=D1BE000C op=stfs */
        cpu->pc = 0x801AD1C4u;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD1C8: {
        /* @nimbus pc=801AD1C8 word=4BFB2E45 op=b */
        cpu->pc = 0x801AD1C8u;
        n_lr = 0x801AD1CCu;
        cpu->lr = n_lr;
        cpu->pc = 0x8016000Cu;
        cpu->downcount = n_downcount;
        return;
    }
    n_801AD1CC: {
        /* @nimbus pc=801AD1CC word=FFA00890 op=fmr */
        cpu->pc = 0x801AD1CCu;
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
        const f64 v1 = n_fpr_1;
        n_fpr_29 = v1;
        cpu->fpr[29] = n_fpr_29;
    }
    n_801AD1D0: {
        /* @nimbus pc=801AD1D0 word=EC3C07F2 op=fmuls */
        cpu->pc = 0x801AD1D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1u, 0x1Cu, 0x1Fu);
    }
    n_801AD1D4: {
        /* @nimbus pc=801AD1D4 word=4BFB2E39 op=b */
        cpu->pc = 0x801AD1D4u;
        n_lr = 0x801AD1D8u;
        cpu->lr = n_lr;
        cpu->pc = 0x8016000Cu;
        cpu->downcount = n_downcount;
        return;
    }
    n_801AD1D8: {
        /* @nimbus pc=801AD1D8 word=C19F0008 op=lfs */
        cpu->pc = 0x801AD1D8u;
        n_downcount -= 30;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AD1DC: {
        /* @nimbus pc=801AD1DC word=C01F0000 op=lfs */
        cpu->pc = 0x801AD1DCu;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AD1E0: {
        /* @nimbus pc=801AD1E0 word=C1BF0004 op=lfs */
        cpu->pc = 0x801AD1E0u;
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
    n_801AD1E4: {
        /* @nimbus pc=801AD1E4 word=ED8C0772 op=fmuls */
        cpu->pc = 0x801AD1E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x1Du);
    }
    n_801AD1E8: {
        /* @nimbus pc=801AD1E8 word=C15E0004 op=lfs */
        cpu->pc = 0x801AD1E8u;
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AD1EC: {
        /* @nimbus pc=801AD1EC word=EC000772 op=fmuls */
        cpu->pc = 0x801AD1ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x1Du);
    }
    n_801AD1F0: {
        /* @nimbus pc=801AD1F0 word=C17E0008 op=lfs */
        cpu->pc = 0x801AD1F0u;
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AD1F4: {
        /* @nimbus pc=801AD1F4 word=EDAD0772 op=fmuls */
        cpu->pc = 0x801AD1F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x1Du);
    }
    n_801AD1F8: {
        /* @nimbus pc=801AD1F8 word=C13E0000 op=lfs */
        cpu->pc = 0x801AD1F8u;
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
    n_801AD1FC: {
        /* @nimbus pc=801AD1FC word=ED4A0072 op=fmuls */
        cpu->pc = 0x801AD1FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x1u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801AD200: {
        /* @nimbus pc=801AD200 word=D0010018 op=stfs */
        cpu->pc = 0x801AD200u;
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD204: {
        /* @nimbus pc=801AD204 word=ED6B0072 op=fmuls */
        cpu->pc = 0x801AD204u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0x1u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AD208: {
        /* @nimbus pc=801AD208 word=D1A1001C op=stfs */
        cpu->pc = 0x801AD208u;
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD20C: {
        /* @nimbus pc=801AD20C word=ED290072 op=fmuls */
        cpu->pc = 0x801AD20Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0x1u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801AD210: {
        /* @nimbus pc=801AD210 word=D1810020 op=stfs */
        cpu->pc = 0x801AD210u;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD214: {
        /* @nimbus pc=801AD214 word=EC00482A op=fadds */
        cpu->pc = 0x801AD214u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    }
    n_801AD218: {
        /* @nimbus pc=801AD218 word=EDAD502A op=fadds */
        cpu->pc = 0x801AD218u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0xAu);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801AD21C: {
        /* @nimbus pc=801AD21C word=D0010008 op=stfs */
        cpu->pc = 0x801AD21Cu;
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD220: {
        /* @nimbus pc=801AD220 word=ED8C582A op=fadds */
        cpu->pc = 0x801AD220u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_9 = cpu->fpr[9];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AD224: {
        /* @nimbus pc=801AD224 word=D1A1000C op=stfs */
        cpu->pc = 0x801AD224u;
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
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD228: {
        /* @nimbus pc=801AD228 word=D1810010 op=stfs */
        cpu->pc = 0x801AD228u;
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
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD22C: {
        /* @nimbus pc=801AD22C word=D1210038 op=stfs */
        cpu->pc = 0x801AD22Cu;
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
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD230: {
        /* @nimbus pc=801AD230 word=D141003C op=stfs */
        cpu->pc = 0x801AD230u;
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD234: {
        /* @nimbus pc=801AD234 word=D1610040 op=stfs */
        cpu->pc = 0x801AD234u;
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AD238: {
        /* @nimbus pc=801AD238 word=81610008 op=lwz */
        cpu->pc = 0x801AD238u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801AD23C: {
        /* @nimbus pc=801AD23C word=801D0008 op=lwz */
        cpu->pc = 0x801AD23Cu;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AD240: {
        /* @nimbus pc=801AD240 word=813D0004 op=lwz */
        cpu->pc = 0x801AD240u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AD244: {
        /* @nimbus pc=801AD244 word=901E0008 op=stw */
        cpu->pc = 0x801AD244u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AD248: {
        /* @nimbus pc=801AD248 word=917E0000 op=stw */
        cpu->pc = 0x801AD248u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AD24C: {
        /* @nimbus pc=801AD24C word=913E0004 op=stw */
        cpu->pc = 0x801AD24Cu;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AD250: {
        /* @nimbus pc=801AD250 word=80010084 op=lwz */
        cpu->pc = 0x801AD250u;
        n_downcount -= 20;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x84u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AD254: {
        /* @nimbus pc=801AD254 word=7C0803A6 op=mtspr */
        cpu->pc = 0x801AD254u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801AD258: {
        /* @nimbus pc=801AD258 word=BB61004C op=lmw */
        cpu->pc = 0x801AD258u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x4Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_27 = v2;
        cpu->gpr[27] = n_gpr_27;
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_28 = v3;
        cpu->gpr[28] = n_gpr_28;
        u64 n_tx_v4;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        n_gpr_29 = v4;
        cpu->gpr[29] = n_gpr_29;
        u64 n_tx_v5;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, &n_tx_v5)) return;
        const u32 v5 = (u32)n_tx_v5;
        n_gpr_30 = v5;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v6;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x10u), 4u, &n_tx_v6)) return;
        const u32 v6 = (u32)n_tx_v6;
        n_gpr_31 = v6;
        cpu->gpr[31] = n_gpr_31;
    }
    n_801AD25C: {
        /* @nimbus pc=801AD25C word=CB810060 op=lfd */
        cpu->pc = 0x801AD25Cu;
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
        const u32 v2 = (v1 + 0x60u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_28 = nimbus_f64_from_bits(v3);
        cpu->fpr[28] = n_fpr_28;
    }
    n_801AD260: {
        /* @nimbus pc=801AD260 word=CBA10068 op=lfd */
        cpu->pc = 0x801AD260u;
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
        const u32 v2 = (v1 + 0x68u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_29 = nimbus_f64_from_bits(v3);
        cpu->fpr[29] = n_fpr_29;
    }
    n_801AD264: {
        /* @nimbus pc=801AD264 word=CBC10070 op=lfd */
        cpu->pc = 0x801AD264u;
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
        const u32 v2 = (v1 + 0x70u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_30 = nimbus_f64_from_bits(v3);
        cpu->fpr[30] = n_fpr_30;
    }
    n_801AD268: {
        /* @nimbus pc=801AD268 word=CBE10078 op=lfd */
        cpu->pc = 0x801AD268u;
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
        const u32 v2 = (v1 + 0x78u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_31 = nimbus_f64_from_bits(v3);
        cpu->fpr[31] = n_fpr_31;
    }
    n_801AD26C: {
        /* @nimbus pc=801AD26C word=38210080 op=addi */
        cpu->pc = 0x801AD26Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x80u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_801AD270: {
        /* @nimbus pc=801AD270 word=4E800020 op=bclr */
        cpu->pc = 0x801AD270u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x801AD274u;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x801AD0D0u:
            n_fpr_1 = cpu->fpr[1];
            goto n_801AD0D0;
        case 0x801AD0D8u:
            n_fpr_1 = cpu->fpr[1];
            goto n_801AD0D8;
        case 0x801AD0E8u:
            goto n_801AD0E8;
        case 0x801AD0F4u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            goto n_801AD0F4;
        case 0x801AD1CCu:
            n_fpr_1 = cpu->fpr[1];
            goto n_801AD1CC;
        case 0x801AD1D8u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            goto n_801AD1D8;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_801ACFFC(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x801ACFFCu || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801ACFFC_base(cpu);
        return;
    }
    nimbus_hand_br_func_801ACFFC(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801ACFFC_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

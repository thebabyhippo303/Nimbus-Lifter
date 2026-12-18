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

/* Nimbus 0.1.0; options 899210a4828b56d8fb70a9ee0dcd1a152cbc04844ab150b3b98cd96f2e53104b. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_801A9DF8(NimbusCPU *cpu) {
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
    f64 n_ps1_31 = cpu->ps1[31];
    u32 n_lr = cpu->lr;
    s64 n_downcount = cpu->downcount;
    switch (cpu->pc) {
        case 0x801A9DF8u: goto n_801A9DF8;
        case 0x801A9DFCu: goto n_801A9DFC;
        case 0x801A9E00u: goto n_801A9E00;
        case 0x801A9E04u: goto n_801A9E04;
        case 0x801A9E08u: goto n_801A9E08;
        case 0x801A9E0Cu: goto n_801A9E0C;
        case 0x801A9E10u: goto n_801A9E10;
        case 0x801A9E14u: goto n_801A9E14;
        case 0x801A9E18u: goto n_801A9E18;
        case 0x801A9E1Cu: goto n_801A9E1C;
        case 0x801A9E20u: goto n_801A9E20;
        case 0x801A9E24u: goto n_801A9E24;
        case 0x801A9E28u: goto n_801A9E28;
        case 0x801A9E2Cu: goto n_801A9E2C;
        case 0x801A9E30u: goto n_801A9E30;
        case 0x801A9E34u: goto n_801A9E34;
        case 0x801A9E38u: goto n_801A9E38;
        case 0x801A9E3Cu: goto n_801A9E3C;
        case 0x801A9E40u: goto n_801A9E40;
        case 0x801A9E44u: goto n_801A9E44;
        case 0x801A9E48u: goto n_801A9E48;
        case 0x801A9E4Cu: goto n_801A9E4C;
        case 0x801A9E50u: goto n_801A9E50;
        case 0x801A9E54u: goto n_801A9E54;
        case 0x801A9E58u: goto n_801A9E58;
        case 0x801A9E5Cu: goto n_801A9E5C;
        case 0x801A9E60u: goto n_801A9E60;
        case 0x801A9E64u: goto n_801A9E64;
        case 0x801A9E68u: goto n_801A9E68;
        case 0x801A9E6Cu: goto n_801A9E6C;
        case 0x801A9E70u: goto n_801A9E70;
        case 0x801A9E74u: goto n_801A9E74;
        case 0x801A9E78u: goto n_801A9E78;
        case 0x801A9E7Cu: goto n_801A9E7C;
        case 0x801A9E80u: goto n_801A9E80;
        case 0x801A9E84u: goto n_801A9E84;
        case 0x801A9E88u: goto n_801A9E88;
        case 0x801A9E8Cu: goto n_801A9E8C;
        case 0x801A9E90u: goto n_801A9E90;
        case 0x801A9E94u: goto n_801A9E94;
        case 0x801A9E98u: goto n_801A9E98;
        case 0x801A9E9Cu: goto n_801A9E9C;
        case 0x801A9EA0u: goto n_801A9EA0;
        case 0x801A9EA4u: goto n_801A9EA4;
        case 0x801A9EA8u: goto n_801A9EA8;
        case 0x801A9EACu: goto n_801A9EAC;
        case 0x801A9EB0u: goto n_801A9EB0;
        case 0x801A9EB4u: goto n_801A9EB4;
        case 0x801A9EB8u: goto n_801A9EB8;
        case 0x801A9EBCu: goto n_801A9EBC;
        case 0x801A9EC0u: goto n_801A9EC0;
        case 0x801A9EC4u: goto n_801A9EC4;
        case 0x801A9EC8u: goto n_801A9EC8;
        case 0x801A9ECCu: goto n_801A9ECC;
        case 0x801A9ED0u: goto n_801A9ED0;
        case 0x801A9ED4u: goto n_801A9ED4;
        case 0x801A9ED8u: goto n_801A9ED8;
        case 0x801A9EDCu: goto n_801A9EDC;
        case 0x801A9EE0u: goto n_801A9EE0;
        case 0x801A9EE4u: goto n_801A9EE4;
        case 0x801A9EE8u: goto n_801A9EE8;
        case 0x801A9EECu: goto n_801A9EEC;
        case 0x801A9EF0u: goto n_801A9EF0;
        case 0x801A9EF4u: goto n_801A9EF4;
        case 0x801A9EF8u: goto n_801A9EF8;
        case 0x801A9EFCu: goto n_801A9EFC;
        case 0x801A9F00u: goto n_801A9F00;
        case 0x801A9F04u: goto n_801A9F04;
        case 0x801A9F08u: goto n_801A9F08;
        case 0x801A9F0Cu: goto n_801A9F0C;
        case 0x801A9F10u: goto n_801A9F10;
        case 0x801A9F14u: goto n_801A9F14;
        case 0x801A9F18u: goto n_801A9F18;
        case 0x801A9F1Cu: goto n_801A9F1C;
        case 0x801A9F20u: goto n_801A9F20;
        case 0x801A9F24u: goto n_801A9F24;
        case 0x801A9F28u: goto n_801A9F28;
        case 0x801A9F2Cu: goto n_801A9F2C;
        case 0x801A9F30u: goto n_801A9F30;
        case 0x801A9F34u: goto n_801A9F34;
        case 0x801A9F38u: goto n_801A9F38;
        case 0x801A9F3Cu: goto n_801A9F3C;
        case 0x801A9F40u: goto n_801A9F40;
        case 0x801A9F44u: goto n_801A9F44;
        case 0x801A9F48u: goto n_801A9F48;
        case 0x801A9F4Cu: goto n_801A9F4C;
        case 0x801A9F50u: goto n_801A9F50;
        case 0x801A9F54u: goto n_801A9F54;
        case 0x801A9F58u: goto n_801A9F58;
        case 0x801A9F5Cu: goto n_801A9F5C;
        case 0x801A9F60u: goto n_801A9F60;
        case 0x801A9F64u: goto n_801A9F64;
        case 0x801A9F68u: goto n_801A9F68;
        case 0x801A9F6Cu: goto n_801A9F6C;
        case 0x801A9F70u: goto n_801A9F70;
        case 0x801A9F74u: goto n_801A9F74;
        case 0x801A9F78u: goto n_801A9F78;
        case 0x801A9F7Cu: goto n_801A9F7C;
        case 0x801A9F80u: goto n_801A9F80;
        case 0x801A9F84u: goto n_801A9F84;
        case 0x801A9F88u: goto n_801A9F88;
        case 0x801A9F8Cu: goto n_801A9F8C;
        case 0x801A9F90u: goto n_801A9F90;
        case 0x801A9F94u: goto n_801A9F94;
        case 0x801A9F98u: goto n_801A9F98;
        case 0x801A9F9Cu: goto n_801A9F9C;
        case 0x801A9FA0u: goto n_801A9FA0;
        case 0x801A9FA4u: goto n_801A9FA4;
        case 0x801A9FA8u: goto n_801A9FA8;
        case 0x801A9FACu: goto n_801A9FAC;
        case 0x801A9FB0u: goto n_801A9FB0;
        case 0x801A9FB4u: goto n_801A9FB4;
        case 0x801A9FB8u: goto n_801A9FB8;
        case 0x801A9FBCu: goto n_801A9FBC;
        case 0x801A9FC0u: goto n_801A9FC0;
        case 0x801A9FC4u: goto n_801A9FC4;
        case 0x801A9FC8u: goto n_801A9FC8;
        case 0x801A9FCCu: goto n_801A9FCC;
        case 0x801A9FD0u: goto n_801A9FD0;
        case 0x801A9FD4u: goto n_801A9FD4;
        case 0x801A9FD8u: goto n_801A9FD8;
        case 0x801A9FDCu: goto n_801A9FDC;
        case 0x801A9FE0u: goto n_801A9FE0;
        case 0x801A9FE4u: goto n_801A9FE4;
        case 0x801A9FE8u: goto n_801A9FE8;
        case 0x801A9FECu: goto n_801A9FEC;
        case 0x801A9FF0u: goto n_801A9FF0;
        case 0x801A9FF4u: goto n_801A9FF4;
        case 0x801A9FF8u: goto n_801A9FF8;
        case 0x801A9FFCu: goto n_801A9FFC;
        case 0x801AA000u: goto n_801AA000;
        case 0x801AA004u: goto n_801AA004;
        case 0x801AA008u: goto n_801AA008;
        case 0x801AA00Cu: goto n_801AA00C;
        case 0x801AA010u: goto n_801AA010;
        case 0x801AA014u: goto n_801AA014;
        case 0x801AA018u: goto n_801AA018;
        case 0x801AA01Cu: goto n_801AA01C;
        case 0x801AA020u: goto n_801AA020;
        case 0x801AA024u: goto n_801AA024;
        case 0x801AA028u: goto n_801AA028;
        case 0x801AA02Cu: goto n_801AA02C;
        case 0x801AA030u: goto n_801AA030;
        case 0x801AA034u: goto n_801AA034;
        case 0x801AA038u: goto n_801AA038;
        case 0x801AA03Cu: goto n_801AA03C;
        case 0x801AA040u: goto n_801AA040;
        case 0x801AA044u: goto n_801AA044;
        case 0x801AA048u: goto n_801AA048;
        case 0x801AA04Cu: goto n_801AA04C;
        case 0x801AA050u: goto n_801AA050;
        case 0x801AA054u: goto n_801AA054;
        case 0x801AA058u: goto n_801AA058;
        case 0x801AA05Cu: goto n_801AA05C;
        case 0x801AA060u: goto n_801AA060;
        case 0x801AA064u: goto n_801AA064;
        case 0x801AA068u: goto n_801AA068;
        case 0x801AA06Cu: goto n_801AA06C;
        case 0x801AA070u: goto n_801AA070;
        case 0x801AA074u: goto n_801AA074;
        case 0x801AA078u: goto n_801AA078;
        case 0x801AA07Cu: goto n_801AA07C;
        case 0x801AA080u: goto n_801AA080;
        case 0x801AA084u: goto n_801AA084;
        case 0x801AA088u: goto n_801AA088;
        case 0x801AA08Cu: goto n_801AA08C;
        case 0x801AA090u: goto n_801AA090;
        case 0x801AA094u: goto n_801AA094;
        case 0x801AA098u: goto n_801AA098;
        case 0x801AA09Cu: goto n_801AA09C;
        case 0x801AA0A0u: goto n_801AA0A0;
        case 0x801AA0A4u: goto n_801AA0A4;
        case 0x801AA0A8u: goto n_801AA0A8;
        case 0x801AA0ACu: goto n_801AA0AC;
        case 0x801AA0B0u: goto n_801AA0B0;
        case 0x801AA0B4u: goto n_801AA0B4;
        case 0x801AA0B8u: goto n_801AA0B8;
        case 0x801AA0BCu: goto n_801AA0BC;
        case 0x801AA0C0u: goto n_801AA0C0;
        case 0x801AA0C4u: goto n_801AA0C4;
        case 0x801AA0C8u: goto n_801AA0C8;
        case 0x801AA0CCu: goto n_801AA0CC;
        case 0x801AA0D0u: goto n_801AA0D0;
        case 0x801AA0D4u: goto n_801AA0D4;
        case 0x801AA0D8u: goto n_801AA0D8;
        case 0x801AA0DCu: goto n_801AA0DC;
        case 0x801AA0E0u: goto n_801AA0E0;
        case 0x801AA0E4u: goto n_801AA0E4;
        case 0x801AA0E8u: goto n_801AA0E8;
        case 0x801AA0ECu: goto n_801AA0EC;
        case 0x801AA0F0u: goto n_801AA0F0;
        case 0x801AA0F4u: goto n_801AA0F4;
        case 0x801AA0F8u: goto n_801AA0F8;
        case 0x801AA0FCu: goto n_801AA0FC;
        case 0x801AA100u: goto n_801AA100;
        case 0x801AA104u: goto n_801AA104;
        case 0x801AA108u: goto n_801AA108;
        case 0x801AA10Cu: goto n_801AA10C;
        case 0x801AA110u: goto n_801AA110;
        case 0x801AA114u: goto n_801AA114;
        case 0x801AA118u: goto n_801AA118;
        case 0x801AA11Cu: goto n_801AA11C;
        case 0x801AA120u: goto n_801AA120;
        case 0x801AA124u: goto n_801AA124;
        case 0x801AA128u: goto n_801AA128;
        case 0x801AA12Cu: goto n_801AA12C;
        case 0x801AA130u: goto n_801AA130;
        case 0x801AA134u: goto n_801AA134;
        case 0x801AA138u: goto n_801AA138;
        case 0x801AA13Cu: goto n_801AA13C;
        case 0x801AA140u: goto n_801AA140;
        case 0x801AA144u: goto n_801AA144;
        case 0x801AA148u: goto n_801AA148;
        case 0x801AA14Cu: goto n_801AA14C;
        case 0x801AA150u: goto n_801AA150;
        case 0x801AA154u: goto n_801AA154;
        case 0x801AA158u: goto n_801AA158;
        case 0x801AA15Cu: goto n_801AA15C;
        case 0x801AA160u: goto n_801AA160;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_801A9DF8: {
        /* @nimbus pc=801A9DF8 word=9421FF78 op=stwu */
        cpu->pc = 0x801A9DF8u;
        n_downcount -= 53;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFF78u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_801A9DFC: {
        /* @nimbus pc=801A9DFC word=7C0802A6 op=mfspr */
        cpu->pc = 0x801A9DFCu;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_801A9E00: {
        /* @nimbus pc=801A9E00 word=DBE10080 op=stfd */
        cpu->pc = 0x801A9E00u;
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
        const u32 v2 = (v1 + 0x80u);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801A9E04: {
        /* @nimbus pc=801A9E04 word=BF410068 op=stmw */
        cpu->pc = 0x801A9E04u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x68u);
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
    n_801A9E08: {
        /* @nimbus pc=801A9E08 word=9001008C op=stw */
        cpu->pc = 0x801A9E08u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8Cu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9E0C: {
        /* @nimbus pc=801A9E0C word=7C7B1B78 op=or */
        cpu->pc = 0x801A9E0Cu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_27 = v2;
    }
    n_801A9E10: {
        /* @nimbus pc=801A9E10 word=C0040000 op=lfs */
        cpu->pc = 0x801A9E10u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[27] = n_gpr_27;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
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
    n_801A9E14: {
        /* @nimbus pc=801A9E14 word=C19B0000 op=lfs */
        cpu->pc = 0x801A9E14u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[27] = n_gpr_27;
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
    n_801A9E18: {
        /* @nimbus pc=801A9E18 word=3B810038 op=addi */
        cpu->pc = 0x801A9E18u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        n_gpr_28 = v1;
    }
    n_801A9E1C: {
        /* @nimbus pc=801A9E1C word=C1440008 op=lfs */
        cpu->pc = 0x801A9E1Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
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
    n_801A9E20: {
        /* @nimbus pc=801A9E20 word=39410028 op=addi */
        cpu->pc = 0x801A9E20u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_10 = v1;
    }
    n_801A9E24: {
        /* @nimbus pc=801A9E24 word=ED8C0028 op=fsubs */
        cpu->pc = 0x801A9E24u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[27] = n_gpr_27;
        cpu->gpr[28] = n_gpr_28;
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0x0u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801A9E28: {
        /* @nimbus pc=801A9E28 word=C1640004 op=lfs */
        cpu->pc = 0x801A9E28u;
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
    n_801A9E2C: {
        /* @nimbus pc=801A9E2C word=C1BB0004 op=lfs */
        cpu->pc = 0x801A9E2Cu;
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
    n_801A9E30: {
        /* @nimbus pc=801A9E30 word=3B410048 op=addi */
        cpu->pc = 0x801A9E30u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        n_gpr_26 = v1;
    }
    n_801A9E34: {
        /* @nimbus pc=801A9E34 word=C01B0008 op=lfs */
        cpu->pc = 0x801A9E34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[26] = n_gpr_26;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_27;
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
    n_801A9E38: {
        /* @nimbus pc=801A9E38 word=7CDE3378 op=or */
        cpu->pc = 0x801A9E38u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
        cpu->gpr[30] = n_gpr_30;
    }
    n_801A9E3C: {
        /* @nimbus pc=801A9E3C word=D1810038 op=stfs */
        cpu->pc = 0x801A9E3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[26] = n_gpr_26;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801A9E40: {
        /* @nimbus pc=801A9E40 word=EDAD5828 op=fsubs */
        cpu->pc = 0x801A9E40u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[26] = n_gpr_26;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[26] = n_gpr_26;
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xDu, 0xDu, 0xBu);
    }
    n_801A9E44: {
        /* @nimbus pc=801A9E44 word=EC005028 op=fsubs */
        cpu->pc = 0x801A9E44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0xAu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801A9E48: {
        /* @nimbus pc=801A9E48 word=D1A1003C op=stfs */
        cpu->pc = 0x801A9E48u;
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
    n_801A9E4C: {
        /* @nimbus pc=801A9E4C word=D0010040 op=stfs */
        cpu->pc = 0x801A9E4Cu;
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
    n_801A9E50: {
        /* @nimbus pc=801A9E50 word=7CBD2B78 op=or */
        cpu->pc = 0x801A9E50u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_29 = v2;
        cpu->gpr[29] = n_gpr_29;
    }
    n_801A9E54: {
        /* @nimbus pc=801A9E54 word=81210038 op=lwz */
        cpu->pc = 0x801A9E54u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801A9E58: {
        /* @nimbus pc=801A9E58 word=817C0004 op=lwz */
        cpu->pc = 0x801A9E58u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801A9E5C: {
        /* @nimbus pc=801A9E5C word=801C0008 op=lwz */
        cpu->pc = 0x801A9E5Cu;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801A9E60: {
        /* @nimbus pc=801A9E60 word=91210028 op=stw */
        cpu->pc = 0x801A9E60u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9E64: {
        /* @nimbus pc=801A9E64 word=900A0008 op=stw */
        cpu->pc = 0x801A9E64u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9E68: {
        /* @nimbus pc=801A9E68 word=916A0004 op=stw */
        cpu->pc = 0x801A9E68u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9E6C: {
        /* @nimbus pc=801A9E6C word=C0210028 op=lfs */
        cpu->pc = 0x801A9E6Cu;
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
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_801A9E70: {
        /* @nimbus pc=801A9E70 word=C001002C op=lfs */
        cpu->pc = 0x801A9E70u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801A9E74: {
        /* @nimbus pc=801A9E74 word=C1A10030 op=lfs */
        cpu->pc = 0x801A9E74u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801A9E78: {
        /* @nimbus pc=801A9E78 word=EC210072 op=fmuls */
        cpu->pc = 0x801A9E78u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    }
    n_801A9E7C: {
        /* @nimbus pc=801A9E7C word=EC000032 op=fmuls */
        cpu->pc = 0x801A9E7Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_1 = cpu->fpr[1];
    }
    n_801A9E80: {
        /* @nimbus pc=801A9E80 word=D0210048 op=stfs */
        cpu->pc = 0x801A9E80u;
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
    n_801A9E84: {
        /* @nimbus pc=801A9E84 word=EDAD0372 op=fmuls */
        cpu->pc = 0x801A9E84u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_13 = cpu->fpr[13];
    }
    n_801A9E88: {
        /* @nimbus pc=801A9E88 word=D001004C op=stfs */
        cpu->pc = 0x801A9E88u;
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
    n_801A9E8C: {
        /* @nimbus pc=801A9E8C word=D1A10050 op=stfs */
        cpu->pc = 0x801A9E8Cu;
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
    n_801A9E90: {
        /* @nimbus pc=801A9E90 word=C01A0004 op=lfs */
        cpu->pc = 0x801A9E90u;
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
    n_801A9E94: {
        /* @nimbus pc=801A9E94 word=C1BA0008 op=lfs */
        cpu->pc = 0x801A9E94u;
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
    n_801A9E98: {
        /* @nimbus pc=801A9E98 word=EC21002A op=fadds */
        cpu->pc = 0x801A9E98u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801A9E9C: {
        /* @nimbus pc=801A9E9C word=EC21682A op=fadds */
        cpu->pc = 0x801A9E9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801A9EA0: {
        /* @nimbus pc=801A9EA0 word=4BFB5BD9 op=b */
        cpu->pc = 0x801A9EA0u;
        n_lr = 0x801A9EA4u;
        cpu->lr = n_lr;
        cpu->pc = 0x8015FA78u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801A9EA4: {
        /* @nimbus pc=801A9EA4 word=3D208034 op=addis */
        cpu->pc = 0x801A9EA4u;
        n_downcount -= 86;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801A9EA8: {
        /* @nimbus pc=801A9EA8 word=C1810028 op=lfs */
        cpu->pc = 0x801A9EA8u;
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801A9EAC: {
        /* @nimbus pc=801A9EAC word=C3E91300 op=lfs */
        cpu->pc = 0x801A9EACu;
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
        const u32 v2 = (v1 + 0x1300u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_31 = v4;
        cpu->fpr[31] = n_fpr_31;
        n_ps1_31 = v4;
        cpu->ps1[31] = n_ps1_31;
    }
    n_801A9EB0: {
        /* @nimbus pc=801A9EB0 word=39410018 op=addi */
        cpu->pc = 0x801A9EB0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_10 = v1;
    }
    n_801A9EB4: {
        /* @nimbus pc=801A9EB4 word=C1A1002C op=lfs */
        cpu->pc = 0x801A9EB4u;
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
    n_801A9EB8: {
        /* @nimbus pc=801A9EB8 word=EC3F0824 op=fdivs */
        cpu->pc = 0x801A9EB8u;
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
        nimbus_ppc_fdivs(cpu, 0x1u, 0x1Fu, 0x1u);
    }
    n_801A9EBC: {
        /* @nimbus pc=801A9EBC word=C0010030 op=lfs */
        cpu->pc = 0x801A9EBCu;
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
    n_801A9EC0: {
        /* @nimbus pc=801A9EC0 word=C0DD0008 op=lfs */
        cpu->pc = 0x801A9EC0u;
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
        n_fpr_6 = v4;
        cpu->fpr[6] = n_fpr_6;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801A9EC4: {
        /* @nimbus pc=801A9EC4 word=C0FD0004 op=lfs */
        cpu->pc = 0x801A9EC4u;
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
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801A9EC8: {
        /* @nimbus pc=801A9EC8 word=C11D0000 op=lfs */
        cpu->pc = 0x801A9EC8u;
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
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801A9ECC: {
        /* @nimbus pc=801A9ECC word=EC000072 op=fmuls */
        cpu->pc = 0x801A9ECCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801A9ED0: {
        /* @nimbus pc=801A9ED0 word=ED8C0072 op=fmuls */
        cpu->pc = 0x801A9ED0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    }
    n_801A9ED4: {
        /* @nimbus pc=801A9ED4 word=D0010060 op=stfs */
        cpu->pc = 0x801A9ED4u;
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
    n_801A9ED8: {
        /* @nimbus pc=801A9ED8 word=EDAD0072 op=fmuls */
        cpu->pc = 0x801A9ED8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801A9EDC: {
        /* @nimbus pc=801A9EDC word=D1810058 op=stfs */
        cpu->pc = 0x801A9EDCu;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801A9EE0: {
        /* @nimbus pc=801A9EE0 word=D1A1005C op=stfs */
        cpu->pc = 0x801A9EE0u;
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801A9EE4: {
        /* @nimbus pc=801A9EE4 word=80010058 op=lwz */
        cpu->pc = 0x801A9EE4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x58u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801A9EE8: {
        /* @nimbus pc=801A9EE8 word=8121005C op=lwz */
        cpu->pc = 0x801A9EE8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x5Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801A9EEC: {
        /* @nimbus pc=801A9EEC word=81610060 op=lwz */
        cpu->pc = 0x801A9EECu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x60u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801A9EF0: {
        /* @nimbus pc=801A9EF0 word=9121002C op=stw */
        cpu->pc = 0x801A9EF0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x2Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9EF4: {
        /* @nimbus pc=801A9EF4 word=90010028 op=stw */
        cpu->pc = 0x801A9EF4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9EF8: {
        /* @nimbus pc=801A9EF8 word=91610030 op=stw */
        cpu->pc = 0x801A9EF8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9EFC: {
        /* @nimbus pc=801A9EFC word=C1610028 op=lfs */
        cpu->pc = 0x801A9EFCu;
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801A9F00: {
        /* @nimbus pc=801A9F00 word=C141002C op=lfs */
        cpu->pc = 0x801A9F00u;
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801A9F04: {
        /* @nimbus pc=801A9F04 word=C1210030 op=lfs */
        cpu->pc = 0x801A9F04u;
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
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801A9F08: {
        /* @nimbus pc=801A9F08 word=EC0802F2 op=fmuls */
        cpu->pc = 0x801A9F08u;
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
        nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0xBu);
    }
    n_801A9F0C: {
        /* @nimbus pc=801A9F0C word=ED8702B2 op=fmuls */
        cpu->pc = 0x801A9F0Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0x7u, 0xAu);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801A9F10: {
        /* @nimbus pc=801A9F10 word=D0010038 op=stfs */
        cpu->pc = 0x801A9F10u;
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
    n_801A9F14: {
        /* @nimbus pc=801A9F14 word=EDA60272 op=fmuls */
        cpu->pc = 0x801A9F14u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0x6u, 0x9u);
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801A9F18: {
        /* @nimbus pc=801A9F18 word=9121004C op=stw */
        cpu->pc = 0x801A9F18u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x4Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9F1C: {
        /* @nimbus pc=801A9F1C word=90010048 op=stw */
        cpu->pc = 0x801A9F1Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9F20: {
        /* @nimbus pc=801A9F20 word=91610050 op=stw */
        cpu->pc = 0x801A9F20u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x50u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9F24: {
        /* @nimbus pc=801A9F24 word=D181003C op=stfs */
        cpu->pc = 0x801A9F24u;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801A9F28: {
        /* @nimbus pc=801A9F28 word=D1A10040 op=stfs */
        cpu->pc = 0x801A9F28u;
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
    n_801A9F2C: {
        /* @nimbus pc=801A9F2C word=C1BC0004 op=lfs */
        cpu->pc = 0x801A9F2Cu;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801A9F30: {
        /* @nimbus pc=801A9F30 word=C19C0008 op=lfs */
        cpu->pc = 0x801A9F30u;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801A9F34: {
        /* @nimbus pc=801A9F34 word=EC00682A op=fadds */
        cpu->pc = 0x801A9F34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801A9F38: {
        /* @nimbus pc=801A9F38 word=EC00602A op=fadds */
        cpu->pc = 0x801A9F38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    }
    n_801A9F3C: {
        /* @nimbus pc=801A9F3C word=ED6B0032 op=fmuls */
        cpu->pc = 0x801A9F3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801A9F40: {
        /* @nimbus pc=801A9F40 word=ED290032 op=fmuls */
        cpu->pc = 0x801A9F40u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0x0u);
        n_fpr_11 = cpu->fpr[11];
    }
    n_801A9F44: {
        /* @nimbus pc=801A9F44 word=D1610048 op=stfs */
        cpu->pc = 0x801A9F44u;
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
    n_801A9F48: {
        /* @nimbus pc=801A9F48 word=ED4A0032 op=fmuls */
        cpu->pc = 0x801A9F48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_9 = cpu->fpr[9];
    }
    n_801A9F4C: {
        /* @nimbus pc=801A9F4C word=D1210050 op=stfs */
        cpu->pc = 0x801A9F4Cu;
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
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801A9F50: {
        /* @nimbus pc=801A9F50 word=ED085828 op=fsubs */
        cpu->pc = 0x801A9F50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x8u, 0x8u, 0xBu);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_10 = cpu->fpr[10];
    }
    n_801A9F54: {
        /* @nimbus pc=801A9F54 word=D141004C op=stfs */
        cpu->pc = 0x801A9F54u;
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801A9F58: {
        /* @nimbus pc=801A9F58 word=D1010038 op=stfs */
        cpu->pc = 0x801A9F58u;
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
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801A9F5C: {
        /* @nimbus pc=801A9F5C word=ECE75028 op=fsubs */
        cpu->pc = 0x801A9F5Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x7u, 0x7u, 0xAu);
    }
    n_801A9F60: {
        /* @nimbus pc=801A9F60 word=ECC64828 op=fsubs */
        cpu->pc = 0x801A9F60u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x6u, 0x6u, 0x9u);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_7 = cpu->fpr[7];
    }
    n_801A9F64: {
        /* @nimbus pc=801A9F64 word=D0E1003C op=stfs */
        cpu->pc = 0x801A9F64u;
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
        const f64 v3 = n_fpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801A9F68: {
        /* @nimbus pc=801A9F68 word=D0C10040 op=stfs */
        cpu->pc = 0x801A9F68u;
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
        const f64 v3 = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801A9F6C: {
        /* @nimbus pc=801A9F6C word=81210038 op=lwz */
        cpu->pc = 0x801A9F6Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801A9F70: {
        /* @nimbus pc=801A9F70 word=817C0004 op=lwz */
        cpu->pc = 0x801A9F70u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801A9F74: {
        /* @nimbus pc=801A9F74 word=801C0008 op=lwz */
        cpu->pc = 0x801A9F74u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801A9F78: {
        /* @nimbus pc=801A9F78 word=91210018 op=stw */
        cpu->pc = 0x801A9F78u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9F7C: {
        /* @nimbus pc=801A9F7C word=900A0008 op=stw */
        cpu->pc = 0x801A9F7Cu;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9F80: {
        /* @nimbus pc=801A9F80 word=916A0004 op=stw */
        cpu->pc = 0x801A9F80u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801A9F84: {
        /* @nimbus pc=801A9F84 word=C0210018 op=lfs */
        cpu->pc = 0x801A9F84u;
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
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_801A9F88: {
        /* @nimbus pc=801A9F88 word=C001001C op=lfs */
        cpu->pc = 0x801A9F88u;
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
    n_801A9F8C: {
        /* @nimbus pc=801A9F8C word=C1A10020 op=lfs */
        cpu->pc = 0x801A9F8Cu;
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
    n_801A9F90: {
        /* @nimbus pc=801A9F90 word=EC210072 op=fmuls */
        cpu->pc = 0x801A9F90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    }
    n_801A9F94: {
        /* @nimbus pc=801A9F94 word=EC000032 op=fmuls */
        cpu->pc = 0x801A9F94u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_1 = cpu->fpr[1];
    }
    n_801A9F98: {
        /* @nimbus pc=801A9F98 word=D0210038 op=stfs */
        cpu->pc = 0x801A9F98u;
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
    n_801A9F9C: {
        /* @nimbus pc=801A9F9C word=EDAD0372 op=fmuls */
        cpu->pc = 0x801A9F9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_13 = cpu->fpr[13];
    }
    n_801A9FA0: {
        /* @nimbus pc=801A9FA0 word=D001003C op=stfs */
        cpu->pc = 0x801A9FA0u;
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
    n_801A9FA4: {
        /* @nimbus pc=801A9FA4 word=D1A10040 op=stfs */
        cpu->pc = 0x801A9FA4u;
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
    n_801A9FA8: {
        /* @nimbus pc=801A9FA8 word=C01C0004 op=lfs */
        cpu->pc = 0x801A9FA8u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801A9FAC: {
        /* @nimbus pc=801A9FAC word=C1BC0008 op=lfs */
        cpu->pc = 0x801A9FACu;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801A9FB0: {
        /* @nimbus pc=801A9FB0 word=EC21002A op=fadds */
        cpu->pc = 0x801A9FB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801A9FB4: {
        /* @nimbus pc=801A9FB4 word=EC21682A op=fadds */
        cpu->pc = 0x801A9FB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801A9FB8: {
        /* @nimbus pc=801A9FB8 word=4BFB5AC1 op=b */
        cpu->pc = 0x801A9FB8u;
        n_lr = 0x801A9FBCu;
        cpu->lr = n_lr;
        cpu->pc = 0x8015FA78u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801A9FBC: {
        /* @nimbus pc=801A9FBC word=EC3F0824 op=fdivs */
        cpu->pc = 0x801A9FBCu;
        n_downcount -= 133;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801A9FC0: {
        /* @nimbus pc=801A9FC0 word=C0010020 op=lfs */
        cpu->pc = 0x801A9FC0u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801A9FC4: {
        /* @nimbus pc=801A9FC4 word=C1A1001C op=lfs */
        cpu->pc = 0x801A9FC4u;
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
    n_801A9FC8: {
        /* @nimbus pc=801A9FC8 word=39410008 op=addi */
        cpu->pc = 0x801A9FC8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_10 = v1;
    }
    n_801A9FCC: {
        /* @nimbus pc=801A9FCC word=C1810018 op=lfs */
        cpu->pc = 0x801A9FCCu;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801A9FD0: {
        /* @nimbus pc=801A9FD0 word=3D008034 op=addis */
        cpu->pc = 0x801A9FD0u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_8 = v0;
    }
    n_801A9FD4: {
        /* @nimbus pc=801A9FD4 word=C0E1002C op=lfs */
        cpu->pc = 0x801A9FD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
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
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801A9FD8: {
        /* @nimbus pc=801A9FD8 word=C1410028 op=lfs */
        cpu->pc = 0x801A9FD8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801A9FDC: {
        /* @nimbus pc=801A9FDC word=C1610030 op=lfs */
        cpu->pc = 0x801A9FDCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801A9FE0: {
        /* @nimbus pc=801A9FE0 word=EC000072 op=fmuls */
        cpu->pc = 0x801A9FE0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[8] = n_gpr_8;
        cpu->gpr[10] = n_gpr_10;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x1u);
    }
    n_801A9FE4: {
        /* @nimbus pc=801A9FE4 word=EDAD0072 op=fmuls */
        cpu->pc = 0x801A9FE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801A9FE8: {
        /* @nimbus pc=801A9FE8 word=D0010050 op=stfs */
        cpu->pc = 0x801A9FE8u;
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
    n_801A9FEC: {
        /* @nimbus pc=801A9FEC word=D1A1004C op=stfs */
        cpu->pc = 0x801A9FECu;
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
    n_801A9FF0: {
        /* @nimbus pc=801A9FF0 word=ED8C0072 op=fmuls */
        cpu->pc = 0x801A9FF0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_12 = cpu->fpr[12];
    }
    n_801A9FF4: {
        /* @nimbus pc=801A9FF4 word=D1810048 op=stfs */
        cpu->pc = 0x801A9FF4u;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801A9FF8: {
        /* @nimbus pc=801A9FF8 word=81610050 op=lwz */
        cpu->pc = 0x801A9FF8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x50u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801A9FFC: {
        /* @nimbus pc=801A9FFC word=8121004C op=lwz */
        cpu->pc = 0x801A9FFCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x4Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AA000: {
        /* @nimbus pc=801AA000 word=80010048 op=lwz */
        cpu->pc = 0x801AA000u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AA004: {
        /* @nimbus pc=801AA004 word=91610020 op=stw */
        cpu->pc = 0x801AA004u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x20u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AA008: {
        /* @nimbus pc=801AA008 word=9121001C op=stw */
        cpu->pc = 0x801AA008u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AA00C: {
        /* @nimbus pc=801AA00C word=90010018 op=stw */
        cpu->pc = 0x801AA00Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AA010: {
        /* @nimbus pc=801AA010 word=C1010020 op=lfs */
        cpu->pc = 0x801AA010u;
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
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AA014: {
        /* @nimbus pc=801AA014 word=C001001C op=lfs */
        cpu->pc = 0x801AA014u;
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
    n_801AA018: {
        /* @nimbus pc=801AA018 word=C1A10018 op=lfs */
        cpu->pc = 0x801AA018u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AA01C: {
        /* @nimbus pc=801AA01C word=ED870232 op=fmuls */
        cpu->pc = 0x801AA01Cu;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0x7u, 0x8u);
    }
    n_801AA020: {
        /* @nimbus pc=801AA020 word=ED2A0032 op=fmuls */
        cpu->pc = 0x801AA020u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x9u, 0xAu, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
    }
    n_801AA024: {
        /* @nimbus pc=801AA024 word=90010038 op=stw */
        cpu->pc = 0x801AA024u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AA028: {
        /* @nimbus pc=801AA028 word=EC0062F8 op=fmsubs */
        cpu->pc = 0x801AA028u;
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
        const f64 v2 = n_fpr_11;
        const f64 v3 = n_fpr_12;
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
    n_801AA02C: {
        /* @nimbus pc=801AA02C word=9121003C op=stw */
        cpu->pc = 0x801AA02Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AA030: {
        /* @nimbus pc=801AA030 word=ED6D02F2 op=fmuls */
        cpu->pc = 0x801AA030u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xBu, 0xDu, 0xBu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801AA034: {
        /* @nimbus pc=801AA034 word=91610040 op=stw */
        cpu->pc = 0x801AA034u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x40u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AA038: {
        /* @nimbus pc=801AA038 word=D0010048 op=stfs */
        cpu->pc = 0x801AA038u;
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
    n_801AA03C: {
        /* @nimbus pc=801AA03C word=EDAD49F8 op=fmsubs */
        cpu->pc = 0x801AA03Cu;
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
        const f64 v3 = n_fpr_9;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AA040: {
        /* @nimbus pc=801AA040 word=ED4A5A38 op=fmsubs */
        cpu->pc = 0x801AA040u;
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
        const f64 v2 = n_fpr_8;
        const f64 v3 = n_fpr_11;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_10 = v4;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801AA044: {
        /* @nimbus pc=801AA044 word=D1BA0008 op=stfs */
        cpu->pc = 0x801AA044u;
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
        const u32 v1 = n_gpr_26;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA048: {
        /* @nimbus pc=801AA048 word=D15A0004 op=stfs */
        cpu->pc = 0x801AA048u;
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
        const u32 v1 = n_gpr_26;
        const u32 v2 = (v1 + 0x4u);
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA04C: {
        /* @nimbus pc=801AA04C word=81610048 op=lwz */
        cpu->pc = 0x801AA04Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801AA050: {
        /* @nimbus pc=801AA050 word=8001004C op=lwz */
        cpu->pc = 0x801AA050u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x4Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AA054: {
        /* @nimbus pc=801AA054 word=81210050 op=lwz */
        cpu->pc = 0x801AA054u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x50u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AA058: {
        /* @nimbus pc=801AA058 word=9001003C op=stw */
        cpu->pc = 0x801AA058u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AA05C: {
        /* @nimbus pc=801AA05C word=91210040 op=stw */
        cpu->pc = 0x801AA05Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x40u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AA060: {
        /* @nimbus pc=801AA060 word=91610038 op=stw */
        cpu->pc = 0x801AA060u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AA064: {
        /* @nimbus pc=801AA064 word=813C0008 op=lwz */
        cpu->pc = 0x801AA064u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801AA068: {
        /* @nimbus pc=801AA068 word=801C0004 op=lwz */
        cpu->pc = 0x801AA068u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AA06C: {
        /* @nimbus pc=801AA06C word=91610008 op=stw */
        cpu->pc = 0x801AA06Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AA070: {
        /* @nimbus pc=801AA070 word=900A0004 op=stw */
        cpu->pc = 0x801AA070u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AA074: {
        /* @nimbus pc=801AA074 word=912A0008 op=stw */
        cpu->pc = 0x801AA074u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801AA078: {
        /* @nimbus pc=801AA078 word=C10A0004 op=lfs */
        cpu->pc = 0x801AA078u;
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
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AA07C: {
        /* @nimbus pc=801AA07C word=C0EA0008 op=lfs */
        cpu->pc = 0x801AA07Cu;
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
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AA080: {
        /* @nimbus pc=801AA080 word=C0010008 op=lfs */
        cpu->pc = 0x801AA080u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AA084: {
        /* @nimbus pc=801AA084 word=C1810018 op=lfs */
        cpu->pc = 0x801AA084u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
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
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AA088: {
        /* @nimbus pc=801AA088 word=C0C1001C op=lfs */
        cpu->pc = 0x801AA088u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AA08C: {
        /* @nimbus pc=801AA08C word=C0A10020 op=lfs */
        cpu->pc = 0x801AA08Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_801AA090: {
        /* @nimbus pc=801AA090 word=C1610028 op=lfs */
        cpu->pc = 0x801AA090u;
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
            cpu->fpr[12] = n_fpr_12;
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
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AA094: {
        /* @nimbus pc=801AA094 word=C081002C op=lfs */
        cpu->pc = 0x801AA094u;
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
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x2Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_4 = v4;
        n_ps1_4 = v4;
        cpu->ps1[4] = n_ps1_4;
    }
    n_801AA098: {
        /* @nimbus pc=801AA098 word=C0610030 op=lfs */
        cpu->pc = 0x801AA098u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_3 = v4;
        n_ps1_3 = v4;
        cpu->ps1[3] = n_ps1_3;
    }
    n_801AA09C: {
        /* @nimbus pc=801AA09C word=D01E0000 op=stfs */
        cpu->pc = 0x801AA09Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA0A0: {
        /* @nimbus pc=801AA0A0 word=D11E0010 op=stfs */
        cpu->pc = 0x801AA0A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA0A4: {
        /* @nimbus pc=801AA0A4 word=D0FE0020 op=stfs */
        cpu->pc = 0x801AA0A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA0A8: {
        /* @nimbus pc=801AA0A8 word=D19E0004 op=stfs */
        cpu->pc = 0x801AA0A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x4u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA0AC: {
        /* @nimbus pc=801AA0AC word=D0DE0014 op=stfs */
        cpu->pc = 0x801AA0ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x14u);
        const f64 v3 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA0B0: {
        /* @nimbus pc=801AA0B0 word=D0BE0024 op=stfs */
        cpu->pc = 0x801AA0B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x24u);
        const f64 v3 = n_fpr_5;
        cpu->fpr[5] = n_fpr_5;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA0B4: {
        /* @nimbus pc=801AA0B4 word=D17E0008 op=stfs */
        cpu->pc = 0x801AA0B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA0B8: {
        /* @nimbus pc=801AA0B8 word=D09E0018 op=stfs */
        cpu->pc = 0x801AA0B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_4;
        cpu->fpr[4] = n_fpr_4;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA0BC: {
        /* @nimbus pc=801AA0BC word=D07E0028 op=stfs */
        cpu->pc = 0x801AA0BCu;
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
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v1 + 0x28u);
        const f64 v3 = n_fpr_3;
        cpu->fpr[3] = n_fpr_3;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA0C0: {
        /* @nimbus pc=801AA0C0 word=C0481304 op=lfs */
        cpu->pc = 0x801AA0C0u;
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
        const u32 v2 = (v1 + 0x1304u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_2 = v4;
        cpu->fpr[2] = n_fpr_2;
        n_ps1_2 = v4;
        cpu->ps1[2] = n_ps1_2;
    }
    n_801AA0C4: {
        /* @nimbus pc=801AA0C4 word=C1BB0000 op=lfs */
        cpu->pc = 0x801AA0C4u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AA0C8: {
        /* @nimbus pc=801AA0C8 word=C15B0004 op=lfs */
        cpu->pc = 0x801AA0C8u;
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
    n_801AA0CC: {
        /* @nimbus pc=801AA0CC word=C13B0008 op=lfs */
        cpu->pc = 0x801AA0CCu;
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
    n_801AA0D0: {
        /* @nimbus pc=801AA0D0 word=EC000372 op=fmuls */
        cpu->pc = 0x801AA0D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xDu);
    }
    n_801AA0D4: {
        /* @nimbus pc=801AA0D4 word=ED0802B2 op=fmuls */
        cpu->pc = 0x801AA0D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x8u, 0x8u, 0xAu);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801AA0D8: {
        /* @nimbus pc=801AA0D8 word=FC000050 op=fneg */
        cpu->pc = 0x801AA0D8u;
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
        n_fpr_0 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
        cpu->fpr[0] = n_fpr_0;
    }
    n_801AA0DC: {
        /* @nimbus pc=801AA0DC word=EC004028 op=fsubs */
        cpu->pc = 0x801AA0DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x8u);
    }
    n_801AA0E0: {
        /* @nimbus pc=801AA0E0 word=ECE70272 op=fmuls */
        cpu->pc = 0x801AA0E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x7u, 0x7u, 0x9u);
    }
    n_801AA0E4: {
        /* @nimbus pc=801AA0E4 word=EC003828 op=fsubs */
        cpu->pc = 0x801AA0E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x7u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_801AA0E8: {
        /* @nimbus pc=801AA0E8 word=D01E0030 op=stfs */
        cpu->pc = 0x801AA0E8u;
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
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA0EC: {
        /* @nimbus pc=801AA0EC word=C1BB0000 op=lfs */
        cpu->pc = 0x801AA0ECu;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AA0F0: {
        /* @nimbus pc=801AA0F0 word=C01B0004 op=lfs */
        cpu->pc = 0x801AA0F0u;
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
    n_801AA0F4: {
        /* @nimbus pc=801AA0F4 word=C15B0008 op=lfs */
        cpu->pc = 0x801AA0F4u;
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
    n_801AA0F8: {
        /* @nimbus pc=801AA0F8 word=ED8C0372 op=fmuls */
        cpu->pc = 0x801AA0F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xDu);
    }
    n_801AA0FC: {
        /* @nimbus pc=801AA0FC word=ECC60032 op=fmuls */
        cpu->pc = 0x801AA0FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_12 = cpu->fpr[12];
    }
    n_801AA100: {
        /* @nimbus pc=801AA100 word=FD806050 op=fneg */
        cpu->pc = 0x801AA100u;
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
        n_fpr_12 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
        cpu->fpr[12] = n_fpr_12;
    }
    n_801AA104: {
        /* @nimbus pc=801AA104 word=ED8C3028 op=fsubs */
        cpu->pc = 0x801AA104u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0x6u);
    }
    n_801AA108: {
        /* @nimbus pc=801AA108 word=ECA502B2 op=fmuls */
        cpu->pc = 0x801AA108u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x5u, 0x5u, 0xAu);
    }
    n_801AA10C: {
        /* @nimbus pc=801AA10C word=ED8C2828 op=fsubs */
        cpu->pc = 0x801AA10Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0x5u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801AA110: {
        /* @nimbus pc=801AA110 word=D19E0034 op=stfs */
        cpu->pc = 0x801AA110u;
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
        const u32 v2 = (v1 + 0x34u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA114: {
        /* @nimbus pc=801AA114 word=C01B0000 op=lfs */
        cpu->pc = 0x801AA114u;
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AA118: {
        /* @nimbus pc=801AA118 word=C1BB0004 op=lfs */
        cpu->pc = 0x801AA118u;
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
    n_801AA11C: {
        /* @nimbus pc=801AA11C word=C19B0008 op=lfs */
        cpu->pc = 0x801AA11Cu;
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
    n_801AA120: {
        /* @nimbus pc=801AA120 word=ED6B0032 op=fmuls */
        cpu->pc = 0x801AA120u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801AA124: {
        /* @nimbus pc=801AA124 word=EC840372 op=fmuls */
        cpu->pc = 0x801AA124u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x4u, 0x4u, 0xDu);
        n_fpr_2 = cpu->fpr[2];
        n_fpr_11 = cpu->fpr[11];
    }
    n_801AA128: {
        /* @nimbus pc=801AA128 word=D05E000C op=stfs */
        cpu->pc = 0x801AA128u;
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
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_2;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA12C: {
        /* @nimbus pc=801AA12C word=FD605850 op=fneg */
        cpu->pc = 0x801AA12Cu;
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
        n_fpr_11 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
        cpu->fpr[11] = n_fpr_11;
    }
    n_801AA130: {
        /* @nimbus pc=801AA130 word=ED6B2028 op=fsubs */
        cpu->pc = 0x801AA130u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xBu, 0xBu, 0x4u);
    }
    n_801AA134: {
        /* @nimbus pc=801AA134 word=EC630332 op=fmuls */
        cpu->pc = 0x801AA134u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x3u, 0x3u, 0xCu);
    }
    n_801AA138: {
        /* @nimbus pc=801AA138 word=ED6B1828 op=fsubs */
        cpu->pc = 0x801AA138u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xBu, 0xBu, 0x3u);
        n_fpr_2 = cpu->fpr[2];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_31 = cpu->fpr[31];
    }
    n_801AA13C: {
        /* @nimbus pc=801AA13C word=D17E0038 op=stfs */
        cpu->pc = 0x801AA13Cu;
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
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA140: {
        /* @nimbus pc=801AA140 word=D05E001C op=stfs */
        cpu->pc = 0x801AA140u;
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
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_2;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA144: {
        /* @nimbus pc=801AA144 word=D3FE003C op=stfs */
        cpu->pc = 0x801AA144u;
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
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA148: {
        /* @nimbus pc=801AA148 word=D05E002C op=stfs */
        cpu->pc = 0x801AA148u;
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
        const u32 v2 = (v1 + 0x2Cu);
        const f64 v3 = n_fpr_2;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AA14C: {
        /* @nimbus pc=801AA14C word=8001008C op=lwz */
        cpu->pc = 0x801AA14Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801AA150: {
        /* @nimbus pc=801AA150 word=7C0803A6 op=mtspr */
        cpu->pc = 0x801AA150u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801AA154: {
        /* @nimbus pc=801AA154 word=BB410068 op=lmw */
        cpu->pc = 0x801AA154u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x68u);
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
    n_801AA158: {
        /* @nimbus pc=801AA158 word=CBE10080 op=lfd */
        cpu->pc = 0x801AA158u;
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
        const u32 v2 = (v1 + 0x80u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_31 = nimbus_f64_from_bits(v3);
        cpu->fpr[31] = n_fpr_31;
    }
    n_801AA15C: {
        /* @nimbus pc=801AA15C word=38210088 op=addi */
        cpu->pc = 0x801AA15Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x88u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_801AA160: {
        /* @nimbus pc=801AA160 word=4E800020 op=bclr */
        cpu->pc = 0x801AA160u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x801AA164u;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x801A9EA4u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_29 = cpu->gpr[29];
            goto n_801A9EA4;
        case 0x801A9FBCu:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_30 = cpu->gpr[30];
            goto n_801A9FBC;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_801A9DF8(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x801A9DF8u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801A9DF8_base(cpu);
        return;
    }
    nimbus_hand_br_func_801A9DF8(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801A9DF8_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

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

/* Nimbus 0.1.0; options 973451fd4ea1d93e1668272b080ec3f2dcd07c5dff7fdbec8008e18a935faf08. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_800A7D80(NimbusCPU *cpu) {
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
    f64 n_fpr_30 = cpu->fpr[30];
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
    switch (cpu->pc) {
        case 0x800A7D80u: goto n_800A7D80;
        case 0x800A7D84u: goto n_800A7D84;
        case 0x800A7D88u: goto n_800A7D88;
        case 0x800A7D8Cu: goto n_800A7D8C;
        case 0x800A7D90u: goto n_800A7D90;
        case 0x800A7D94u: goto n_800A7D94;
        case 0x800A7D98u: goto n_800A7D98;
        case 0x800A7D9Cu: goto n_800A7D9C;
        case 0x800A7DA0u: goto n_800A7DA0;
        case 0x800A7DA4u: goto n_800A7DA4;
        case 0x800A7DA8u: goto n_800A7DA8;
        case 0x800A7DACu: goto n_800A7DAC;
        case 0x800A7DB0u: goto n_800A7DB0;
        case 0x800A7DB4u: goto n_800A7DB4;
        case 0x800A7DB8u: goto n_800A7DB8;
        case 0x800A7DBCu: goto n_800A7DBC;
        case 0x800A7DC0u: goto n_800A7DC0;
        case 0x800A7DC4u: goto n_800A7DC4;
        case 0x800A7DC8u: goto n_800A7DC8;
        case 0x800A7DCCu: goto n_800A7DCC;
        case 0x800A7DD0u: goto n_800A7DD0;
        case 0x800A7DD4u: goto n_800A7DD4;
        case 0x800A7DD8u: goto n_800A7DD8;
        case 0x800A7DDCu: goto n_800A7DDC;
        case 0x800A7DE0u: goto n_800A7DE0;
        case 0x800A7DE4u: goto n_800A7DE4;
        case 0x800A7DE8u: goto n_800A7DE8;
        case 0x800A7DECu: goto n_800A7DEC;
        case 0x800A7DF0u: goto n_800A7DF0;
        case 0x800A7DF4u: goto n_800A7DF4;
        case 0x800A7DF8u: goto n_800A7DF8;
        case 0x800A7DFCu: goto n_800A7DFC;
        case 0x800A7E00u: goto n_800A7E00;
        case 0x800A7E04u: goto n_800A7E04;
        case 0x800A7E08u: goto n_800A7E08;
        case 0x800A7E0Cu: goto n_800A7E0C;
        case 0x800A7E10u: goto n_800A7E10;
        case 0x800A7E14u: goto n_800A7E14;
        case 0x800A7E18u: goto n_800A7E18;
        case 0x800A7E1Cu: goto n_800A7E1C;
        case 0x800A7E20u: goto n_800A7E20;
        case 0x800A7E24u: goto n_800A7E24;
        case 0x800A7E28u: goto n_800A7E28;
        case 0x800A7E2Cu: goto n_800A7E2C;
        case 0x800A7E30u: goto n_800A7E30;
        case 0x800A7E34u: goto n_800A7E34;
        case 0x800A7E38u: goto n_800A7E38;
        case 0x800A7E3Cu: goto n_800A7E3C;
        case 0x800A7E40u: goto n_800A7E40;
        case 0x800A7E44u: goto n_800A7E44;
        case 0x800A7E48u: goto n_800A7E48;
        case 0x800A7E4Cu: goto n_800A7E4C;
        case 0x800A7E50u: goto n_800A7E50;
        case 0x800A7E54u: goto n_800A7E54;
        case 0x800A7E58u: goto n_800A7E58;
        case 0x800A7E5Cu: goto n_800A7E5C;
        case 0x800A7E60u: goto n_800A7E60;
        case 0x800A7E64u: goto n_800A7E64;
        case 0x800A7E68u: goto n_800A7E68;
        case 0x800A7E6Cu: goto n_800A7E6C;
        case 0x800A7E70u: goto n_800A7E70;
        case 0x800A7E74u: goto n_800A7E74;
        case 0x800A7E78u: goto n_800A7E78;
        case 0x800A7E7Cu: goto n_800A7E7C;
        case 0x800A7E80u: goto n_800A7E80;
        case 0x800A7E84u: goto n_800A7E84;
        case 0x800A7E88u: goto n_800A7E88;
        case 0x800A7E8Cu: goto n_800A7E8C;
        case 0x800A7E90u: goto n_800A7E90;
        case 0x800A7E94u: goto n_800A7E94;
        case 0x800A7E98u: goto n_800A7E98;
        case 0x800A7E9Cu: goto n_800A7E9C;
        case 0x800A7EA0u: goto n_800A7EA0;
        case 0x800A7EA4u: goto n_800A7EA4;
        case 0x800A7EA8u: goto n_800A7EA8;
        case 0x800A7EACu: goto n_800A7EAC;
        case 0x800A7EB0u: goto n_800A7EB0;
        case 0x800A7EB4u: goto n_800A7EB4;
        case 0x800A7EB8u: goto n_800A7EB8;
        case 0x800A7EBCu: goto n_800A7EBC;
        case 0x800A7EC0u: goto n_800A7EC0;
        case 0x800A7EC4u: goto n_800A7EC4;
        case 0x800A7EC8u: goto n_800A7EC8;
        case 0x800A7ECCu: goto n_800A7ECC;
        case 0x800A7ED0u: goto n_800A7ED0;
        case 0x800A7ED4u: goto n_800A7ED4;
        case 0x800A7ED8u: goto n_800A7ED8;
        case 0x800A7EDCu: goto n_800A7EDC;
        case 0x800A7EE0u: goto n_800A7EE0;
        case 0x800A7EE4u: goto n_800A7EE4;
        case 0x800A7EE8u: goto n_800A7EE8;
        case 0x800A7EECu: goto n_800A7EEC;
        case 0x800A7EF0u: goto n_800A7EF0;
        case 0x800A7EF4u: goto n_800A7EF4;
        case 0x800A7EF8u: goto n_800A7EF8;
        case 0x800A7EFCu: goto n_800A7EFC;
        case 0x800A7F00u: goto n_800A7F00;
        case 0x800A7F04u: goto n_800A7F04;
        case 0x800A7F08u: goto n_800A7F08;
        case 0x800A7F0Cu: goto n_800A7F0C;
        case 0x800A7F10u: goto n_800A7F10;
        case 0x800A7F14u: goto n_800A7F14;
        case 0x800A7F18u: goto n_800A7F18;
        case 0x800A7F1Cu: goto n_800A7F1C;
        case 0x800A7F20u: goto n_800A7F20;
        case 0x800A7F24u: goto n_800A7F24;
        case 0x800A7F28u: goto n_800A7F28;
        case 0x800A7F2Cu: goto n_800A7F2C;
        case 0x800A7F30u: goto n_800A7F30;
        case 0x800A7F34u: goto n_800A7F34;
        case 0x800A7F38u: goto n_800A7F38;
        case 0x800A7F3Cu: goto n_800A7F3C;
        case 0x800A7F40u: goto n_800A7F40;
        case 0x800A7F44u: goto n_800A7F44;
        case 0x800A7F48u: goto n_800A7F48;
        case 0x800A7F4Cu: goto n_800A7F4C;
        case 0x800A7F50u: goto n_800A7F50;
        case 0x800A7F54u: goto n_800A7F54;
        case 0x800A7F58u: goto n_800A7F58;
        case 0x800A7F5Cu: goto n_800A7F5C;
        case 0x800A7F60u: goto n_800A7F60;
        case 0x800A7F64u: goto n_800A7F64;
        case 0x800A7F68u: goto n_800A7F68;
        case 0x800A7F6Cu: goto n_800A7F6C;
        case 0x800A7F70u: goto n_800A7F70;
        case 0x800A7F74u: goto n_800A7F74;
        case 0x800A7F78u: goto n_800A7F78;
        case 0x800A7F7Cu: goto n_800A7F7C;
        case 0x800A7F80u: goto n_800A7F80;
        case 0x800A7F84u: goto n_800A7F84;
        case 0x800A7F88u: goto n_800A7F88;
        case 0x800A7F8Cu: goto n_800A7F8C;
        case 0x800A7F90u: goto n_800A7F90;
        case 0x800A7F94u: goto n_800A7F94;
        case 0x800A7F98u: goto n_800A7F98;
        case 0x800A7F9Cu: goto n_800A7F9C;
        case 0x800A7FA0u: goto n_800A7FA0;
        case 0x800A7FA4u: goto n_800A7FA4;
        case 0x800A7FA8u: goto n_800A7FA8;
        case 0x800A7FACu: goto n_800A7FAC;
        case 0x800A7FB0u: goto n_800A7FB0;
        case 0x800A7FB4u: goto n_800A7FB4;
        case 0x800A7FB8u: goto n_800A7FB8;
        case 0x800A7FBCu: goto n_800A7FBC;
        case 0x800A7FC0u: goto n_800A7FC0;
        case 0x800A7FC4u: goto n_800A7FC4;
        case 0x800A7FC8u: goto n_800A7FC8;
        case 0x800A7FCCu: goto n_800A7FCC;
        case 0x800A7FD0u: goto n_800A7FD0;
        case 0x800A7FD4u: goto n_800A7FD4;
        case 0x800A7FD8u: goto n_800A7FD8;
        case 0x800A7FDCu: goto n_800A7FDC;
        case 0x800A7FE0u: goto n_800A7FE0;
        case 0x800A7FE4u: goto n_800A7FE4;
        case 0x800A7FE8u: goto n_800A7FE8;
        case 0x800A7FECu: goto n_800A7FEC;
        case 0x800A7FF0u: goto n_800A7FF0;
        case 0x800A7FF4u: goto n_800A7FF4;
        case 0x800A7FF8u: goto n_800A7FF8;
        case 0x800A7FFCu: goto n_800A7FFC;
        case 0x800A8000u: goto n_800A8000;
        case 0x800A8004u: goto n_800A8004;
        case 0x800A8008u: goto n_800A8008;
        case 0x800A800Cu: goto n_800A800C;
        case 0x800A8010u: goto n_800A8010;
        case 0x800A8014u: goto n_800A8014;
        case 0x800A8018u: goto n_800A8018;
        case 0x800A801Cu: goto n_800A801C;
        case 0x800A8020u: goto n_800A8020;
        case 0x800A8024u: goto n_800A8024;
        case 0x800A8028u: goto n_800A8028;
        case 0x800A802Cu: goto n_800A802C;
        case 0x800A8030u: goto n_800A8030;
        case 0x800A8034u: goto n_800A8034;
        case 0x800A8038u: goto n_800A8038;
        case 0x800A803Cu: goto n_800A803C;
        case 0x800A8040u: goto n_800A8040;
        case 0x800A8044u: goto n_800A8044;
        case 0x800A8048u: goto n_800A8048;
        case 0x800A804Cu: goto n_800A804C;
        case 0x800A8050u: goto n_800A8050;
        case 0x800A8054u: goto n_800A8054;
        case 0x800A8058u: goto n_800A8058;
        case 0x800A805Cu: goto n_800A805C;
        case 0x800A8060u: goto n_800A8060;
        case 0x800A8064u: goto n_800A8064;
        case 0x800A8068u: goto n_800A8068;
        case 0x800A806Cu: goto n_800A806C;
        case 0x800A8070u: goto n_800A8070;
        case 0x800A8074u: goto n_800A8074;
        case 0x800A8078u: goto n_800A8078;
        case 0x800A807Cu: goto n_800A807C;
        case 0x800A8080u: goto n_800A8080;
        case 0x800A8084u: goto n_800A8084;
        case 0x800A8088u: goto n_800A8088;
        case 0x800A808Cu: goto n_800A808C;
        case 0x800A8090u: goto n_800A8090;
        case 0x800A8094u: goto n_800A8094;
        case 0x800A8098u: goto n_800A8098;
        case 0x800A809Cu: goto n_800A809C;
        case 0x800A80A0u: goto n_800A80A0;
        case 0x800A80A4u: goto n_800A80A4;
        case 0x800A80A8u: goto n_800A80A8;
        case 0x800A80ACu: goto n_800A80AC;
        case 0x800A80B0u: goto n_800A80B0;
        case 0x800A80B4u: goto n_800A80B4;
        case 0x800A80B8u: goto n_800A80B8;
        case 0x800A80BCu: goto n_800A80BC;
        case 0x800A80C0u: goto n_800A80C0;
        case 0x800A80C4u: goto n_800A80C4;
        case 0x800A80C8u: goto n_800A80C8;
        case 0x800A80CCu: goto n_800A80CC;
        case 0x800A80D0u: goto n_800A80D0;
        case 0x800A80D4u: goto n_800A80D4;
        case 0x800A80D8u: goto n_800A80D8;
        case 0x800A80DCu: goto n_800A80DC;
        case 0x800A80E0u: goto n_800A80E0;
        case 0x800A80E4u: goto n_800A80E4;
        case 0x800A80E8u: goto n_800A80E8;
        case 0x800A80ECu: goto n_800A80EC;
        case 0x800A80F0u: goto n_800A80F0;
        case 0x800A80F4u: goto n_800A80F4;
        case 0x800A80F8u: goto n_800A80F8;
        case 0x800A80FCu: goto n_800A80FC;
        case 0x800A8100u: goto n_800A8100;
        case 0x800A8104u: goto n_800A8104;
        case 0x800A8108u: goto n_800A8108;
        case 0x800A810Cu: goto n_800A810C;
        case 0x800A8110u: goto n_800A8110;
        case 0x800A8114u: goto n_800A8114;
        case 0x800A8118u: goto n_800A8118;
        case 0x800A811Cu: goto n_800A811C;
        case 0x800A8120u: goto n_800A8120;
        case 0x800A8124u: goto n_800A8124;
        case 0x800A8128u: goto n_800A8128;
        case 0x800A812Cu: goto n_800A812C;
        case 0x800A8130u: goto n_800A8130;
        case 0x800A8134u: goto n_800A8134;
        case 0x800A8138u: goto n_800A8138;
        case 0x800A813Cu: goto n_800A813C;
        case 0x800A8140u: goto n_800A8140;
        case 0x800A8144u: goto n_800A8144;
        case 0x800A8148u: goto n_800A8148;
        case 0x800A814Cu: goto n_800A814C;
        case 0x800A8150u: goto n_800A8150;
        case 0x800A8154u: goto n_800A8154;
        case 0x800A8158u: goto n_800A8158;
        case 0x800A815Cu: goto n_800A815C;
        case 0x800A8160u: goto n_800A8160;
        case 0x800A8164u: goto n_800A8164;
        case 0x800A8168u: goto n_800A8168;
        case 0x800A816Cu: goto n_800A816C;
        case 0x800A8170u: goto n_800A8170;
        case 0x800A8174u: goto n_800A8174;
        case 0x800A8178u: goto n_800A8178;
        case 0x800A817Cu: goto n_800A817C;
        case 0x800A8180u: goto n_800A8180;
        case 0x800A8184u: goto n_800A8184;
        case 0x800A8188u: goto n_800A8188;
        case 0x800A818Cu: goto n_800A818C;
        case 0x800A8190u: goto n_800A8190;
        case 0x800A8194u: goto n_800A8194;
        case 0x800A8198u: goto n_800A8198;
        case 0x800A819Cu: goto n_800A819C;
        case 0x800A81A0u: goto n_800A81A0;
        case 0x800A81A4u: goto n_800A81A4;
        case 0x800A81A8u: goto n_800A81A8;
        case 0x800A81ACu: goto n_800A81AC;
        case 0x800A81B0u: goto n_800A81B0;
        case 0x800A81B4u: goto n_800A81B4;
        case 0x800A81B8u: goto n_800A81B8;
        case 0x800A81BCu: goto n_800A81BC;
        case 0x800A81C0u: goto n_800A81C0;
        case 0x800A81C4u: goto n_800A81C4;
        case 0x800A81C8u: goto n_800A81C8;
        case 0x800A81CCu: goto n_800A81CC;
        case 0x800A81D0u: goto n_800A81D0;
        case 0x800A81D4u: goto n_800A81D4;
        case 0x800A81D8u: goto n_800A81D8;
        case 0x800A81DCu: goto n_800A81DC;
        case 0x800A81E0u: goto n_800A81E0;
        case 0x800A81E4u: goto n_800A81E4;
        case 0x800A81E8u: goto n_800A81E8;
        case 0x800A81ECu: goto n_800A81EC;
        case 0x800A81F0u: goto n_800A81F0;
        case 0x800A81F4u: goto n_800A81F4;
        case 0x800A81F8u: goto n_800A81F8;
        case 0x800A81FCu: goto n_800A81FC;
        case 0x800A8200u: goto n_800A8200;
        case 0x800A8204u: goto n_800A8204;
        case 0x800A8208u: goto n_800A8208;
        case 0x800A820Cu: goto n_800A820C;
        case 0x800A8210u: goto n_800A8210;
        case 0x800A8214u: goto n_800A8214;
        case 0x800A8218u: goto n_800A8218;
        case 0x800A821Cu: goto n_800A821C;
        case 0x800A8220u: goto n_800A8220;
        case 0x800A8224u: goto n_800A8224;
        case 0x800A8228u: goto n_800A8228;
        case 0x800A822Cu: goto n_800A822C;
        case 0x800A8230u: goto n_800A8230;
        case 0x800A8234u: goto n_800A8234;
        case 0x800A8238u: goto n_800A8238;
        case 0x800A823Cu: goto n_800A823C;
        case 0x800A8240u: goto n_800A8240;
        case 0x800A8244u: goto n_800A8244;
        case 0x800A8248u: goto n_800A8248;
        case 0x800A824Cu: goto n_800A824C;
        case 0x800A8250u: goto n_800A8250;
        case 0x800A8254u: goto n_800A8254;
        case 0x800A8258u: goto n_800A8258;
        case 0x800A825Cu: goto n_800A825C;
        case 0x800A8260u: goto n_800A8260;
        case 0x800A8264u: goto n_800A8264;
        case 0x800A8268u: goto n_800A8268;
        case 0x800A826Cu: goto n_800A826C;
        case 0x800A8270u: goto n_800A8270;
        case 0x800A8274u: goto n_800A8274;
        case 0x800A8278u: goto n_800A8278;
        case 0x800A827Cu: goto n_800A827C;
        case 0x800A8280u: goto n_800A8280;
        case 0x800A8284u: goto n_800A8284;
        case 0x800A8288u: goto n_800A8288;
        case 0x800A828Cu: goto n_800A828C;
        case 0x800A8290u: goto n_800A8290;
        case 0x800A8294u: goto n_800A8294;
        case 0x800A8298u: goto n_800A8298;
        case 0x800A829Cu: goto n_800A829C;
        case 0x800A82A0u: goto n_800A82A0;
        case 0x800A82A4u: goto n_800A82A4;
        case 0x800A82A8u: goto n_800A82A8;
        case 0x800A82ACu: goto n_800A82AC;
        case 0x800A82B0u: goto n_800A82B0;
        case 0x800A82B4u: goto n_800A82B4;
        case 0x800A82B8u: goto n_800A82B8;
        case 0x800A82BCu: goto n_800A82BC;
        case 0x800A82C0u: goto n_800A82C0;
        case 0x800A82C4u: goto n_800A82C4;
        case 0x800A82C8u: goto n_800A82C8;
        case 0x800A82CCu: goto n_800A82CC;
        case 0x800A82D0u: goto n_800A82D0;
        case 0x800A82D4u: goto n_800A82D4;
        case 0x800A82D8u: goto n_800A82D8;
        case 0x800A82DCu: goto n_800A82DC;
        case 0x800A82E0u: goto n_800A82E0;
        case 0x800A82E4u: goto n_800A82E4;
        case 0x800A82E8u: goto n_800A82E8;
        case 0x800A82ECu: goto n_800A82EC;
        case 0x800A82F0u: goto n_800A82F0;
        case 0x800A82F4u: goto n_800A82F4;
        case 0x800A82F8u: goto n_800A82F8;
        case 0x800A82FCu: goto n_800A82FC;
        case 0x800A8300u: goto n_800A8300;
        case 0x800A8304u: goto n_800A8304;
        case 0x800A8308u: goto n_800A8308;
        case 0x800A830Cu: goto n_800A830C;
        case 0x800A8310u: goto n_800A8310;
        case 0x800A8314u: goto n_800A8314;
        case 0x800A8318u: goto n_800A8318;
        case 0x800A831Cu: goto n_800A831C;
        case 0x800A8320u: goto n_800A8320;
        case 0x800A8324u: goto n_800A8324;
        case 0x800A8328u: goto n_800A8328;
        case 0x800A832Cu: goto n_800A832C;
        case 0x800A8330u: goto n_800A8330;
        case 0x800A8334u: goto n_800A8334;
        case 0x800A8338u: goto n_800A8338;
        case 0x800A833Cu: goto n_800A833C;
        case 0x800A8340u: goto n_800A8340;
        case 0x800A8344u: goto n_800A8344;
        case 0x800A8348u: goto n_800A8348;
        case 0x800A834Cu: goto n_800A834C;
        case 0x800A8350u: goto n_800A8350;
        case 0x800A8354u: goto n_800A8354;
        case 0x800A8358u: goto n_800A8358;
        case 0x800A835Cu: goto n_800A835C;
        case 0x800A8360u: goto n_800A8360;
        case 0x800A8364u: goto n_800A8364;
        case 0x800A8368u: goto n_800A8368;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_800A7D80: {
        /* @nimbus pc=800A7D80 word=9421FF20 op=stwu */
        cpu->pc = 0x800A7D80u;
        n_downcount -= 47;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFF20u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_800A7D84: {
        /* @nimbus pc=800A7D84 word=7C0802A6 op=mfspr */
        cpu->pc = 0x800A7D84u;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_800A7D88: {
        /* @nimbus pc=800A7D88 word=DBC100D0 op=stfd */
        cpu->pc = 0x800A7D88u;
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
        const u32 v2 = (v1 + 0xD0u);
        const f64 v3 = n_fpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_800A7D8C: {
        /* @nimbus pc=800A7D8C word=DBE100D8 op=stfd */
        cpu->pc = 0x800A7D8Cu;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_800A7D90: {
        /* @nimbus pc=800A7D90 word=BF4100B8 op=stmw */
        cpu->pc = 0x800A7D90u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xB8u);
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
    n_800A7D94: {
        /* @nimbus pc=800A7D94 word=900100E4 op=stw */
        cpu->pc = 0x800A7D94u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xE4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A7D98: {
        /* @nimbus pc=800A7D98 word=7C7F1B78 op=or */
        cpu->pc = 0x800A7D98u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_31 = v2;
    }
    n_800A7D9C: {
        /* @nimbus pc=800A7D9C word=7CBB2B78 op=or */
        cpu->pc = 0x800A7D9Cu;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_27 = v2;
    }
    n_800A7DA0: {
        /* @nimbus pc=800A7DA0 word=C1BF0614 op=lfs */
        cpu->pc = 0x800A7DA0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x614u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800A7DA4: {
        /* @nimbus pc=800A7DA4 word=397F0614 op=addi */
        cpu->pc = 0x800A7DA4u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x614u);
        n_gpr_11 = v1;
    }
    n_800A7DA8: {
        /* @nimbus pc=800A7DA8 word=C15B0000 op=lfs */
        cpu->pc = 0x800A7DA8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_27;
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
    n_800A7DAC: {
        /* @nimbus pc=800A7DAC word=3D208032 op=addis */
        cpu->pc = 0x800A7DACu;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800A7DB0: {
        /* @nimbus pc=800A7DB0 word=C10B0008 op=lfs */
        cpu->pc = 0x800A7DB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[27] = n_gpr_27;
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
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_800A7DB4: {
        /* @nimbus pc=800A7DB4 word=FFC00890 op=fmr */
        cpu->pc = 0x800A7DB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_1;
        n_fpr_30 = v1;
        cpu->fpr[30] = n_fpr_30;
    }
    n_800A7DB8: {
        /* @nimbus pc=800A7DB8 word=C16B0004 op=lfs */
        cpu->pc = 0x800A7DB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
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
    n_800A7DBC: {
        /* @nimbus pc=800A7DBC word=EDAD502A op=fadds */
        cpu->pc = 0x800A7DBCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[27] = n_gpr_27;
        cpu->gpr[31] = n_gpr_31;
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xDu, 0xDu, 0xAu);
    }
    n_800A7DC0: {
        /* @nimbus pc=800A7DC0 word=C19B0004 op=lfs */
        cpu->pc = 0x800A7DC0u;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_800A7DC4: {
        /* @nimbus pc=800A7DC4 word=7C9D2378 op=or */
        cpu->pc = 0x800A7DC4u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v0 | v1);
        n_gpr_29 = v2;
        cpu->gpr[29] = n_gpr_29;
    }
    n_800A7DC8: {
        /* @nimbus pc=800A7DC8 word=C13B0008 op=lfs */
        cpu->pc = 0x800A7DC8u;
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
    n_800A7DCC: {
        /* @nimbus pc=800A7DCC word=7CDE3378 op=or */
        cpu->pc = 0x800A7DCCu;
        const u32 v0 = n_gpr_6;
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
        cpu->gpr[30] = n_gpr_30;
    }
    n_800A7DD0: {
        /* @nimbus pc=800A7DD0 word=C0090BB0 op=lfs */
        cpu->pc = 0x800A7DD0u;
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
        const u32 v2 = (v1 + 0xBB0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A7DD4: {
        /* @nimbus pc=800A7DD4 word=ED6B602A op=fadds */
        cpu->pc = 0x800A7DD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xBu, 0xBu, 0xCu);
    }
    n_800A7DD8: {
        /* @nimbus pc=800A7DD8 word=807F0000 op=lwz */
        cpu->pc = 0x800A7DD8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_800A7DDC: {
        /* @nimbus pc=800A7DDC word=ED08482A op=fadds */
        cpu->pc = 0x800A7DDCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[3] = n_gpr_3;
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x8u, 0x8u, 0x9u);
    }
    n_800A7DE0: {
        /* @nimbus pc=800A7DE0 word=EC1E0032 op=fmuls */
        cpu->pc = 0x800A7DE0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x1Eu, 0x0u);
        n_fpr_13 = cpu->fpr[13];
    }
    n_800A7DE4: {
        /* @nimbus pc=800A7DE4 word=D1A10018 op=stfs */
        cpu->pc = 0x800A7DE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7DE8: {
        /* @nimbus pc=800A7DE8 word=EDAD0032 op=fmuls */
        cpu->pc = 0x800A7DE8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x0u);
    }
    n_800A7DEC: {
        /* @nimbus pc=800A7DEC word=7CFC3B78 op=or */
        cpu->pc = 0x800A7DECu;
        const u32 v0 = n_gpr_7;
        const u32 v1 = n_gpr_7;
        const u32 v2 = (v0 | v1);
        n_gpr_28 = v2;
        cpu->gpr[28] = n_gpr_28;
    }
    n_800A7DF0: {
        /* @nimbus pc=800A7DF0 word=ED880032 op=fmuls */
        cpu->pc = 0x800A7DF0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_13 = cpu->fpr[13];
    }
    n_800A7DF4: {
        /* @nimbus pc=800A7DF4 word=D1A10008 op=stfs */
        cpu->pc = 0x800A7DF4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A7DF8: {
        /* @nimbus pc=800A7DF8 word=EC0B0032 op=fmuls */
        cpu->pc = 0x800A7DF8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0xBu, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
    }
    n_800A7DFC: {
        /* @nimbus pc=800A7DFC word=38630694 op=addi */
        cpu->pc = 0x800A7DFCu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x694u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_800A7E00: {
        /* @nimbus pc=800A7E00 word=D001000C op=stfs */
        cpu->pc = 0x800A7E00u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7E04: {
        /* @nimbus pc=800A7E04 word=D1810010 op=stfs */
        cpu->pc = 0x800A7E04u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A7E08: {
        /* @nimbus pc=800A7E08 word=D161001C op=stfs */
        cpu->pc = 0x800A7E08u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7E0C: {
        /* @nimbus pc=800A7E0C word=D1010020 op=stfs */
        cpu->pc = 0x800A7E0Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7E10: {
        /* @nimbus pc=800A7E10 word=4BFF4AC1 op=b */
        cpu->pc = 0x800A7E10u;
        n_lr = 0x800A7E14u;
        cpu->lr = n_lr;
        cpu->pc = 0x8009C8D0u;
        cpu->downcount = n_downcount;
        return;
    }
    n_800A7E14: {
        /* @nimbus pc=800A7E14 word=3D208032 op=addis */
        cpu->pc = 0x800A7E14u;
        n_downcount -= 16;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800A7E18: {
        /* @nimbus pc=800A7E18 word=39610018 op=addi */
        cpu->pc = 0x800A7E18u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_11 = v1;
    }
    n_800A7E1C: {
        /* @nimbus pc=800A7E1C word=C0090BB4 op=lfs */
        cpu->pc = 0x800A7E1Cu;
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
        const u32 v2 = (v1 + 0xBB4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A7E20: {
        /* @nimbus pc=800A7E20 word=EDBE07B2 op=fmuls */
        cpu->pc = 0x800A7E20u;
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
        nimbus_ppc_fmuls(cpu, 0xDu, 0x1Eu, 0x1Eu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_1 = cpu->fpr[1];
        n_fpr_13 = cpu->fpr[13];
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_800A7E24: {
        /* @nimbus pc=800A7E24 word=D021001C op=stfs */
        cpu->pc = 0x800A7E24u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7E28: {
        /* @nimbus pc=800A7E28 word=3D208032 op=addis */
        cpu->pc = 0x800A7E28u;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800A7E2C: {
        /* @nimbus pc=800A7E2C word=D0010018 op=stfs */
        cpu->pc = 0x800A7E2Cu;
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
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7E30: {
        /* @nimbus pc=800A7E30 word=7D7A5B78 op=or */
        cpu->pc = 0x800A7E30u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v0 | v1);
        n_gpr_26 = v2;
        cpu->gpr[26] = n_gpr_26;
    }
    n_800A7E34: {
        /* @nimbus pc=800A7E34 word=D00B0008 op=stfs */
        cpu->pc = 0x800A7E34u;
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
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7E38: {
        /* @nimbus pc=800A7E38 word=D1A10098 op=stfs */
        cpu->pc = 0x800A7E38u;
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
        const u32 v2 = (v1 + 0x98u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7E3C: {
        /* @nimbus pc=800A7E3C word=C0090BB8 op=lfs */
        cpu->pc = 0x800A7E3Cu;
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
        const u32 v2 = (v1 + 0xBB8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A7E40: {
        /* @nimbus pc=800A7E40 word=80010098 op=lwz */
        cpu->pc = 0x800A7E40u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x98u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A7E44: {
        /* @nimbus pc=800A7E44 word=D001009C op=stfs */
        cpu->pc = 0x800A7E44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x9Cu);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7E48: {
        /* @nimbus pc=800A7E48 word=54094E3E op=rlwinm */
        cpu->pc = 0x800A7E48u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x9u) & 0xFFu);
        n_gpr_9 = v1;
    }
    n_800A7E4C: {
        /* @nimbus pc=800A7E4C word=2C090000 op=cmpi */
        cpu->pc = 0x800A7E4Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_800A7E50: {
        /* @nimbus pc=800A7E50 word=41820020 op=bc */
        cpu->pc = 0x800A7E50u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[9] = n_gpr_9;
            goto n_800A7E70;
        }
    }
    n_800A7E54: {
        /* @nimbus pc=800A7E54 word=8001009C op=lwz */
        cpu->pc = 0x800A7E54u;
        n_downcount -= 7;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x9Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A7E58: {
        /* @nimbus pc=800A7E58 word=3929007F op=addi */
        cpu->pc = 0x800A7E58u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x7Fu);
        n_gpr_9 = v1;
    }
    n_800A7E5C: {
        /* @nimbus pc=800A7E5C word=54004E3E op=rlwinm */
        cpu->pc = 0x800A7E5Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x9u) & 0xFFu);
        n_gpr_0 = v1;
    }
    n_800A7E60: {
        /* @nimbus pc=800A7E60 word=7C090010 op=subfc */
        cpu->pc = 0x800A7E60u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_xer_ca = ((u32)(((u32)((v2 >> 0x20u)))) & 1u);
        n_gpr_0 = v3;
        cpu->gpr[0] = n_gpr_0;
    }
    n_800A7E64: {
        /* @nimbus pc=800A7E64 word=38000000 op=addi */
        cpu->pc = 0x800A7E64u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_800A7E68: {
        /* @nimbus pc=800A7E68 word=7C000114 op=adde */
        cpu->pc = 0x800A7E68u;
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = n_xer_ca;
        cpu->xer = (cpu->xer & 0xDFFFFFFFu) | (((u32)(n_xer_ca) & 1u) << 29);
        const u64 v3 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(v2)));
        const u32 v4 = ((u32)(v3));
        n_xer_ca = ((u32)(((u32)((v3 >> 0x20u)))) & 1u);
        cpu->xer = (cpu->xer & 0xDFFFFFFFu) | (((u32)(n_xer_ca) & 1u) << 29);
        n_gpr_0 = v4;
    }
    n_800A7E6C: {
        /* @nimbus pc=800A7E6C word=48000008 op=b */
        cpu->pc = 0x800A7E6Cu;
        goto n_800A7E74;
    }
    n_800A7E70: {
        /* @nimbus pc=800A7E70 word=38000001 op=addi */
        cpu->pc = 0x800A7E70u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_800A7E74: {
        /* @nimbus pc=800A7E74 word=2C000000 op=cmpi */
        cpu->pc = 0x800A7E74u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_800A7E78: {
        /* @nimbus pc=800A7E78 word=40820110 op=bc */
        cpu->pc = 0x800A7E78u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_800A7F88;
        }
    }
    n_800A7E7C: {
        /* @nimbus pc=800A7E7C word=3D208032 op=addis */
        cpu->pc = 0x800A7E7Cu;
        n_downcount -= 83;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800A7E80: {
        /* @nimbus pc=800A7E80 word=39610008 op=addi */
        cpu->pc = 0x800A7E80u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_11 = v1;
    }
    n_800A7E84: {
        /* @nimbus pc=800A7E84 word=C1090BB8 op=lfs */
        cpu->pc = 0x800A7E84u;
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
        const u32 v2 = (v1 + 0xBB8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_800A7E88: {
        /* @nimbus pc=800A7E88 word=395F05CC op=addi */
        cpu->pc = 0x800A7E88u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x5CCu);
        n_gpr_10 = v1;
    }
    n_800A7E8C: {
        /* @nimbus pc=800A7E8C word=C08B0008 op=lfs */
        cpu->pc = 0x800A7E8Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_4 = v4;
        cpu->fpr[4] = n_fpr_4;
        n_ps1_4 = v4;
        cpu->ps1[4] = n_ps1_4;
    }
    n_800A7E90: {
        /* @nimbus pc=800A7E90 word=ED086824 op=fdivs */
        cpu->pc = 0x800A7E90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fdivs(cpu, 0x8u, 0x8u, 0xDu);
    }
    n_800A7E94: {
        /* @nimbus pc=800A7E94 word=C13E0008 op=lfs */
        cpu->pc = 0x800A7E94u;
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
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_800A7E98: {
        /* @nimbus pc=800A7E98 word=C1AB0004 op=lfs */
        cpu->pc = 0x800A7E98u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800A7E9C: {
        /* @nimbus pc=800A7E9C word=C19E0000 op=lfs */
        cpu->pc = 0x800A7E9Cu;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_800A7EA0: {
        /* @nimbus pc=800A7EA0 word=C17E0004 op=lfs */
        cpu->pc = 0x800A7EA0u;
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
    n_800A7EA4: {
        /* @nimbus pc=800A7EA4 word=C0010008 op=lfs */
        cpu->pc = 0x800A7EA4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A7EA8: {
        /* @nimbus pc=800A7EA8 word=813F0000 op=lwz */
        cpu->pc = 0x800A7EA8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_800A7EAC: {
        /* @nimbus pc=800A7EAC word=C15F05CC op=lfs */
        cpu->pc = 0x800A7EACu;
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
        const u32 v2 = (v1 + 0x5CCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_800A7EB0: {
        /* @nimbus pc=800A7EB0 word=396907A0 op=addi */
        cpu->pc = 0x800A7EB0u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x7A0u);
        n_gpr_11 = v1;
    }
    n_800A7EB4: {
        /* @nimbus pc=800A7EB4 word=C0E10018 op=lfs */
        cpu->pc = 0x800A7EB4u;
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
    n_800A7EB8: {
        /* @nimbus pc=800A7EB8 word=C0C1001C op=lfs */
        cpu->pc = 0x800A7EB8u;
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
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        cpu->fpr[6] = n_fpr_6;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_800A7EBC: {
        /* @nimbus pc=800A7EBC word=C0A10020 op=lfs */
        cpu->pc = 0x800A7EBCu;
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
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        cpu->fpr[5] = n_fpr_5;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_800A7EC0: {
        /* @nimbus pc=800A7EC0 word=ED8C002A op=fadds */
        cpu->pc = 0x800A7EC0u;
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
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0x0u);
    }
    n_800A7EC4: {
        /* @nimbus pc=800A7EC4 word=ED6B682A op=fadds */
        cpu->pc = 0x800A7EC4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_12 = cpu->fpr[12];
    }
    n_800A7EC8: {
        /* @nimbus pc=800A7EC8 word=D1810068 op=stfs */
        cpu->pc = 0x800A7EC8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7ECC: {
        /* @nimbus pc=800A7ECC word=ED29202A op=fadds */
        cpu->pc = 0x800A7ECCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x9u, 0x9u, 0x4u);
        n_fpr_9 = cpu->fpr[9];
        n_fpr_11 = cpu->fpr[11];
    }
    n_800A7ED0: {
        /* @nimbus pc=800A7ED0 word=D161006C op=stfs */
        cpu->pc = 0x800A7ED0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7ED4: {
        /* @nimbus pc=800A7ED4 word=D1210070 op=stfs */
        cpu->pc = 0x800A7ED4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7ED8: {
        /* @nimbus pc=800A7ED8 word=ED8C5028 op=fsubs */
        cpu->pc = 0x800A7ED8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0xAu);
    }
    n_800A7EDC: {
        /* @nimbus pc=800A7EDC word=C00A0008 op=lfs */
        cpu->pc = 0x800A7EDCu;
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
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A7EE0: {
        /* @nimbus pc=800A7EE0 word=C1AA0004 op=lfs */
        cpu->pc = 0x800A7EE0u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800A7EE4: {
        /* @nimbus pc=800A7EE4 word=ED290028 op=fsubs */
        cpu->pc = 0x800A7EE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x9u, 0x9u, 0x0u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_800A7EE8: {
        /* @nimbus pc=800A7EE8 word=D1810058 op=stfs */
        cpu->pc = 0x800A7EE8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A7EEC: {
        /* @nimbus pc=800A7EEC word=ED6B6828 op=fsubs */
        cpu->pc = 0x800A7EECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xBu, 0xBu, 0xDu);
        n_fpr_9 = cpu->fpr[9];
        n_fpr_11 = cpu->fpr[11];
    }
    n_800A7EF0: {
        /* @nimbus pc=800A7EF0 word=D1210060 op=stfs */
        cpu->pc = 0x800A7EF0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7EF4: {
        /* @nimbus pc=800A7EF4 word=D161005C op=stfs */
        cpu->pc = 0x800A7EF4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A7EF8: {
        /* @nimbus pc=800A7EF8 word=C00907A0 op=lfs */
        cpu->pc = 0x800A7EF8u;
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
        const u32 v2 = (v1 + 0x7A0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A7EFC: {
        /* @nimbus pc=800A7EFC word=C14B0008 op=lfs */
        cpu->pc = 0x800A7EFCu;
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
    n_800A7F00: {
        /* @nimbus pc=800A7F00 word=C1AB0004 op=lfs */
        cpu->pc = 0x800A7F00u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800A7F04: {
        /* @nimbus pc=800A7F04 word=EC0007B2 op=fmuls */
        cpu->pc = 0x800A7F04u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x1Eu);
    }
    n_800A7F08: {
        /* @nimbus pc=800A7F08 word=ED8C0028 op=fsubs */
        cpu->pc = 0x800A7F08u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0x0u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_800A7F0C: {
        /* @nimbus pc=800A7F0C word=D0010078 op=stfs */
        cpu->pc = 0x800A7F0Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7F10: {
        /* @nimbus pc=800A7F10 word=EDAD07B2 op=fmuls */
        cpu->pc = 0x800A7F10u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x1Eu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_800A7F14: {
        /* @nimbus pc=800A7F14 word=D1810048 op=stfs */
        cpu->pc = 0x800A7F14u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A7F18: {
        /* @nimbus pc=800A7F18 word=ED4A07B2 op=fmuls */
        cpu->pc = 0x800A7F18u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x1Eu);
        n_fpr_13 = cpu->fpr[13];
    }
    n_800A7F1C: {
        /* @nimbus pc=800A7F1C word=D1A1007C op=stfs */
        cpu->pc = 0x800A7F1Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7F20: {
        /* @nimbus pc=800A7F20 word=ED6B6828 op=fsubs */
        cpu->pc = 0x800A7F20u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xBu, 0xBu, 0xDu);
        n_fpr_10 = cpu->fpr[10];
    }
    n_800A7F24: {
        /* @nimbus pc=800A7F24 word=D1410080 op=stfs */
        cpu->pc = 0x800A7F24u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7F28: {
        /* @nimbus pc=800A7F28 word=ED295028 op=fsubs */
        cpu->pc = 0x800A7F28u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_11 = cpu->fpr[11];
    }
    n_800A7F2C: {
        /* @nimbus pc=800A7F2C word=D161004C op=stfs */
        cpu->pc = 0x800A7F2Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A7F30: {
        /* @nimbus pc=800A7F30 word=ED8C0232 op=fmuls */
        cpu->pc = 0x800A7F30u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x8u);
        n_fpr_9 = cpu->fpr[9];
    }
    n_800A7F34: {
        /* @nimbus pc=800A7F34 word=D1210050 op=stfs */
        cpu->pc = 0x800A7F34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A7F38: {
        /* @nimbus pc=800A7F38 word=ED290232 op=fmuls */
        cpu->pc = 0x800A7F38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0x8u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_800A7F3C: {
        /* @nimbus pc=800A7F3C word=D1810038 op=stfs */
        cpu->pc = 0x800A7F3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A7F40: {
        /* @nimbus pc=800A7F40 word=ED6B0232 op=fmuls */
        cpu->pc = 0x800A7F40u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_9 = cpu->fpr[9];
    }
    n_800A7F44: {
        /* @nimbus pc=800A7F44 word=D1210040 op=stfs */
        cpu->pc = 0x800A7F44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7F48: {
        /* @nimbus pc=800A7F48 word=ECE7602A op=fadds */
        cpu->pc = 0x800A7F48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x7u, 0x7u, 0xCu);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_11 = cpu->fpr[11];
    }
    n_800A7F4C: {
        /* @nimbus pc=800A7F4C word=D161003C op=stfs */
        cpu->pc = 0x800A7F4Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7F50: {
        /* @nimbus pc=800A7F50 word=D0E10088 op=stfs */
        cpu->pc = 0x800A7F50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7F54: {
        /* @nimbus pc=800A7F54 word=ECC6582A op=fadds */
        cpu->pc = 0x800A7F54u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x6u, 0x6u, 0xBu);
        n_fpr_6 = cpu->fpr[6];
    }
    n_800A7F58: {
        /* @nimbus pc=800A7F58 word=D0C1008C op=stfs */
        cpu->pc = 0x800A7F58u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7F5C: {
        /* @nimbus pc=800A7F5C word=ECA5482A op=fadds */
        cpu->pc = 0x800A7F5Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x5u, 0x5u, 0x9u);
        n_fpr_5 = cpu->fpr[5];
    }
    n_800A7F60: {
        /* @nimbus pc=800A7F60 word=D0A10090 op=stfs */
        cpu->pc = 0x800A7F60u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_5;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7F64: {
        /* @nimbus pc=800A7F64 word=80010088 op=lwz */
        cpu->pc = 0x800A7F64u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x88u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A7F68: {
        /* @nimbus pc=800A7F68 word=8121008C op=lwz */
        cpu->pc = 0x800A7F68u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_800A7F6C: {
        /* @nimbus pc=800A7F6C word=81610090 op=lwz */
        cpu->pc = 0x800A7F6Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x90u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_800A7F70: {
        /* @nimbus pc=800A7F70 word=90010028 op=stw */
        cpu->pc = 0x800A7F70u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A7F74: {
        /* @nimbus pc=800A7F74 word=9121002C op=stw */
        cpu->pc = 0x800A7F74u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x2Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A7F78: {
        /* @nimbus pc=800A7F78 word=91610030 op=stw */
        cpu->pc = 0x800A7F78u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A7F7C: {
        /* @nimbus pc=800A7F7C word=90010018 op=stw */
        cpu->pc = 0x800A7F7Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A7F80: {
        /* @nimbus pc=800A7F80 word=9121001C op=stw */
        cpu->pc = 0x800A7F80u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A7F84: {
        /* @nimbus pc=800A7F84 word=91610020 op=stw */
        cpu->pc = 0x800A7F84u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x20u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A7F88: {
        /* @nimbus pc=800A7F88 word=C17D0000 op=lfs */
        cpu->pc = 0x800A7F88u;
        n_downcount -= 21;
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
    n_800A7F8C: {
        /* @nimbus pc=800A7F8C word=39210028 op=addi */
        cpu->pc = 0x800A7F8Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        n_gpr_9 = v1;
    }
    n_800A7F90: {
        /* @nimbus pc=800A7F90 word=C1810018 op=lfs */
        cpu->pc = 0x800A7F90u;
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
    n_800A7F94: {
        /* @nimbus pc=800A7F94 word=3D608032 op=addis */
        cpu->pc = 0x800A7F94u;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_11 = v0;
    }
    n_800A7F98: {
        /* @nimbus pc=800A7F98 word=C15D0004 op=lfs */
        cpu->pc = 0x800A7F98u;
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
        const u32 v1 = n_gpr_29;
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
    n_800A7F9C: {
        /* @nimbus pc=800A7F9C word=ED8C02F2 op=fmuls */
        cpu->pc = 0x800A7F9Cu;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xBu);
    }
    n_800A7FA0: {
        /* @nimbus pc=800A7FA0 word=C001001C op=lfs */
        cpu->pc = 0x800A7FA0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A7FA4: {
        /* @nimbus pc=800A7FA4 word=C17D0008 op=lfs */
        cpu->pc = 0x800A7FA4u;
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
    n_800A7FA8: {
        /* @nimbus pc=800A7FA8 word=C1A10020 op=lfs */
        cpu->pc = 0x800A7FA8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A7FAC: {
        /* @nimbus pc=800A7FAC word=EC0002B2 op=fmuls */
        cpu->pc = 0x800A7FACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_12 = cpu->fpr[12];
    }
    n_800A7FB0: {
        /* @nimbus pc=800A7FB0 word=D1810028 op=stfs */
        cpu->pc = 0x800A7FB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7FB4: {
        /* @nimbus pc=800A7FB4 word=EDAD02F2 op=fmuls */
        cpu->pc = 0x800A7FB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_800A7FB8: {
        /* @nimbus pc=800A7FB8 word=D001002C op=stfs */
        cpu->pc = 0x800A7FB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7FBC: {
        /* @nimbus pc=800A7FBC word=D1A10030 op=stfs */
        cpu->pc = 0x800A7FBCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7FC0: {
        /* @nimbus pc=800A7FC0 word=C16B0BB4 op=lfs */
        cpu->pc = 0x800A7FC0u;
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
        const u32 v2 = (v1 + 0xBB4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_800A7FC4: {
        /* @nimbus pc=800A7FC4 word=C0090004 op=lfs */
        cpu->pc = 0x800A7FC4u;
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
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A7FC8: {
        /* @nimbus pc=800A7FC8 word=C1A90008 op=lfs */
        cpu->pc = 0x800A7FC8u;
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800A7FCC: {
        /* @nimbus pc=800A7FCC word=ED8C002A op=fadds */
        cpu->pc = 0x800A7FCCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A7FD0: {
        /* @nimbus pc=800A7FD0 word=EFEC682A op=fadds */
        cpu->pc = 0x800A7FD0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x1Fu, 0xCu, 0xDu);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_31 = cpu->fpr[31];
    }
    n_800A7FD4: {
        /* @nimbus pc=800A7FD4 word=FC1F5800 op=fcmpu */
        cpu->pc = 0x800A7FD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_31;
        const f64 v2 = n_fpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_800A7FD8: {
        /* @nimbus pc=800A7FD8 word=41810014 op=bc */
        cpu->pc = 0x800A7FD8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_800A7FEC;
        }
    }
    n_800A7FDC: {
        /* @nimbus pc=800A7FDC word=D1610020 op=stfs */
        cpu->pc = 0x800A7FDCu;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7FE0: {
        /* @nimbus pc=800A7FE0 word=D1610018 op=stfs */
        cpu->pc = 0x800A7FE0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7FE4: {
        /* @nimbus pc=800A7FE4 word=D161001C op=stfs */
        cpu->pc = 0x800A7FE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A7FE8: {
        /* @nimbus pc=800A7FE8 word=48000180 op=b */
        cpu->pc = 0x800A7FE8u;
        goto n_800A8168;
    }
    n_800A7FEC: {
        /* @nimbus pc=800A7FEC word=809F05C4 op=lwz */
        cpu->pc = 0x800A7FECu;
        n_downcount -= 5;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x5C4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_800A7FF0: {
        /* @nimbus pc=800A7FF0 word=387F0068 op=addi */
        cpu->pc = 0x800A7FF0u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x68u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_800A7FF4: {
        /* @nimbus pc=800A7FF4 word=38A100A0 op=addi */
        cpu->pc = 0x800A7FF4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xA0u);
        n_gpr_5 = v1;
        cpu->gpr[5] = n_gpr_5;
    }
    n_800A7FF8: {
        /* @nimbus pc=800A7FF8 word=38C100A4 op=addi */
        cpu->pc = 0x800A7FF8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xA4u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_800A7FFC: {
        /* @nimbus pc=800A7FFC word=4800EA5D op=b */
        cpu->pc = 0x800A7FFCu;
        n_lr = 0x800A8000u;
        cpu->lr = n_lr;
        cpu->pc = 0x800B6A58u;
        cpu->downcount = n_downcount;
        return;
    }
    n_800A8000: {
        /* @nimbus pc=800A8000 word=C11D0008 op=lfs */
        cpu->pc = 0x800A8000u;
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
        const u32 v1 = n_gpr_29;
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
    n_800A8004: {
        /* @nimbus pc=800A8004 word=3BC10048 op=addi */
        cpu->pc = 0x800A8004u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        n_gpr_30 = v1;
    }
    n_800A8008: {
        /* @nimbus pc=800A8008 word=C01D0000 op=lfs */
        cpu->pc = 0x800A8008u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[30] = n_gpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_800A800C: {
        /* @nimbus pc=800A800C word=C19D0004 op=lfs */
        cpu->pc = 0x800A800Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[30] = n_gpr_30;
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
    n_800A8010: {
        /* @nimbus pc=800A8010 word=ED0807F2 op=fmuls */
        cpu->pc = 0x800A8010u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[30] = n_gpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[30] = n_gpr_30;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x8u, 0x8u, 0x1Fu);
    }
    n_800A8014: {
        /* @nimbus pc=800A8014 word=C1A10018 op=lfs */
        cpu->pc = 0x800A8014u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800A8018: {
        /* @nimbus pc=800A8018 word=EC0007F2 op=fmuls */
        cpu->pc = 0x800A8018u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x1Fu);
    }
    n_800A801C: {
        /* @nimbus pc=800A801C word=C141001C op=lfs */
        cpu->pc = 0x800A801Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_800A8020: {
        /* @nimbus pc=800A8020 word=ED8C07F2 op=fmuls */
        cpu->pc = 0x800A8020u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    }
    n_800A8024: {
        /* @nimbus pc=800A8024 word=C1610020 op=lfs */
        cpu->pc = 0x800A8024u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_800A8028: {
        /* @nimbus pc=800A8028 word=EDAD0028 op=fsubs */
        cpu->pc = 0x800A8028u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xDu, 0xDu, 0x0u);
        n_fpr_0 = cpu->fpr[0];
    }
    n_800A802C: {
        /* @nimbus pc=800A802C word=D0010028 op=stfs */
        cpu->pc = 0x800A802Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A8030: {
        /* @nimbus pc=800A8030 word=ED4A6028 op=fsubs */
        cpu->pc = 0x800A8030u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xAu, 0xAu, 0xCu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_800A8034: {
        /* @nimbus pc=800A8034 word=D181002C op=stfs */
        cpu->pc = 0x800A8034u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A8038: {
        /* @nimbus pc=800A8038 word=ED6B4028 op=fsubs */
        cpu->pc = 0x800A8038u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xBu, 0xBu, 0x8u);
    }
    n_800A803C: {
        /* @nimbus pc=800A803C word=ED2D0372 op=fmuls */
        cpu->pc = 0x800A803Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x9u, 0xDu, 0xDu);
        n_fpr_8 = cpu->fpr[8];
    }
    n_800A8040: {
        /* @nimbus pc=800A8040 word=D1010030 op=stfs */
        cpu->pc = 0x800A8040u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A8044: {
        /* @nimbus pc=800A8044 word=EC0B02F2 op=fmuls */
        cpu->pc = 0x800A8044u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0xBu, 0xBu);
        n_fpr_9 = cpu->fpr[9];
    }
    n_800A8048: {
        /* @nimbus pc=800A8048 word=D1210048 op=stfs */
        cpu->pc = 0x800A8048u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A804C: {
        /* @nimbus pc=800A804C word=ED8A02B2 op=fmuls */
        cpu->pc = 0x800A804Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0xAu, 0xAu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_800A8050: {
        /* @nimbus pc=800A8050 word=D1A10038 op=stfs */
        cpu->pc = 0x800A8050u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A8054: {
        /* @nimbus pc=800A8054 word=D181004C op=stfs */
        cpu->pc = 0x800A8054u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A8058: {
        /* @nimbus pc=800A8058 word=D0010050 op=stfs */
        cpu->pc = 0x800A8058u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A805C: {
        /* @nimbus pc=800A805C word=D141003C op=stfs */
        cpu->pc = 0x800A805Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A8060: {
        /* @nimbus pc=800A8060 word=D1610040 op=stfs */
        cpu->pc = 0x800A8060u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A8064: {
        /* @nimbus pc=800A8064 word=C01E0004 op=lfs */
        cpu->pc = 0x800A8064u;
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
    n_800A8068: {
        /* @nimbus pc=800A8068 word=C03E0008 op=lfs */
        cpu->pc = 0x800A8068u;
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
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_800A806C: {
        /* @nimbus pc=800A806C word=ED29002A op=fadds */
        cpu->pc = 0x800A806Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    }
    n_800A8070: {
        /* @nimbus pc=800A8070 word=EC29082A op=fadds */
        cpu->pc = 0x800A8070u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x1u, 0x9u, 0x1u);
    }
    n_800A8074: {
        /* @nimbus pc=800A8074 word=480B7A05 op=b */
        cpu->pc = 0x800A8074u;
        n_lr = 0x800A8078u;
        cpu->lr = n_lr;
        cpu->pc = 0x8015FA78u;
        cpu->downcount = n_downcount;
        return;
    }
    n_800A8078: {
        /* @nimbus pc=800A8078 word=C00100A0 op=lfs */
        cpu->pc = 0x800A8078u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xA0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A807C: {
        /* @nimbus pc=800A807C word=EC0007F2 op=fmuls */
        cpu->pc = 0x800A807Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x1Fu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_1 = cpu->fpr[1];
    }
    n_800A8080: {
        /* @nimbus pc=800A8080 word=FC010000 op=fcmpu */
        cpu->pc = 0x800A8080u;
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
        const f64 v2 = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_1 = cpu->fpr[1];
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
    n_800A8084: {
        /* @nimbus pc=800A8084 word=4C620382 op=cror */
        cpu->pc = 0x800A8084u;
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
    n_800A8088: {
        /* @nimbus pc=800A8088 word=418300E0 op=bc */
        cpu->pc = 0x800A8088u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800A8168;
        }
    }
    n_800A808C: {
        /* @nimbus pc=800A808C word=D02100A8 op=stfs */
        cpu->pc = 0x800A808Cu;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xA8u);
        const f64 v3 = n_fpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A8090: {
        /* @nimbus pc=800A8090 word=D3E100AC op=stfs */
        cpu->pc = 0x800A8090u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A8094: {
        /* @nimbus pc=800A8094 word=800100A8 op=lwz */
        cpu->pc = 0x800A8094u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xA8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A8098: {
        /* @nimbus pc=800A8098 word=54094E3E op=rlwinm */
        cpu->pc = 0x800A8098u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x9u) & 0xFFu);
        n_gpr_9 = v1;
    }
    n_800A809C: {
        /* @nimbus pc=800A809C word=2C090000 op=cmpi */
        cpu->pc = 0x800A809Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_800A80A0: {
        /* @nimbus pc=800A80A0 word=41820020 op=bc */
        cpu->pc = 0x800A80A0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[9] = n_gpr_9;
            goto n_800A80C0;
        }
    }
    n_800A80A4: {
        /* @nimbus pc=800A80A4 word=800100AC op=lwz */
        cpu->pc = 0x800A80A4u;
        n_downcount -= 7;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xACu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A80A8: {
        /* @nimbus pc=800A80A8 word=3929007F op=addi */
        cpu->pc = 0x800A80A8u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x7Fu);
        n_gpr_9 = v1;
    }
    n_800A80AC: {
        /* @nimbus pc=800A80AC word=54004E3E op=rlwinm */
        cpu->pc = 0x800A80ACu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x9u) & 0xFFu);
        n_gpr_0 = v1;
    }
    n_800A80B0: {
        /* @nimbus pc=800A80B0 word=7C090010 op=subfc */
        cpu->pc = 0x800A80B0u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_xer_ca = ((u32)(((u32)((v2 >> 0x20u)))) & 1u);
        n_gpr_0 = v3;
        cpu->gpr[0] = n_gpr_0;
    }
    n_800A80B4: {
        /* @nimbus pc=800A80B4 word=38000000 op=addi */
        cpu->pc = 0x800A80B4u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_800A80B8: {
        /* @nimbus pc=800A80B8 word=7C000114 op=adde */
        cpu->pc = 0x800A80B8u;
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = n_xer_ca;
        cpu->xer = (cpu->xer & 0xDFFFFFFFu) | (((u32)(n_xer_ca) & 1u) << 29);
        const u64 v3 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(v2)));
        const u32 v4 = ((u32)(v3));
        n_xer_ca = ((u32)(((u32)((v3 >> 0x20u)))) & 1u);
        cpu->xer = (cpu->xer & 0xDFFFFFFFu) | (((u32)(n_xer_ca) & 1u) << 29);
        n_gpr_0 = v4;
    }
    n_800A80BC: {
        /* @nimbus pc=800A80BC word=48000008 op=b */
        cpu->pc = 0x800A80BCu;
        goto n_800A80C4;
    }
    n_800A80C0: {
        /* @nimbus pc=800A80C0 word=38000001 op=addi */
        cpu->pc = 0x800A80C0u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_800A80C4: {
        /* @nimbus pc=800A80C4 word=2C000000 op=cmpi */
        cpu->pc = 0x800A80C4u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_800A80C8: {
        /* @nimbus pc=800A80C8 word=408200A0 op=bc */
        cpu->pc = 0x800A80C8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_800A8168;
        }
    }
    n_800A80CC: {
        /* @nimbus pc=800A80CC word=ECFF0824 op=fdivs */
        cpu->pc = 0x800A80CCu;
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
        cpu->downcount = n_downcount;
        nimbus_ppc_fdivs(cpu, 0x7u, 0x1Fu, 0x1u);
    }
    n_800A80D0: {
        /* @nimbus pc=800A80D0 word=C1A100A4 op=lfs */
        cpu->pc = 0x800A80D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800A80D4: {
        /* @nimbus pc=800A80D4 word=C1810038 op=lfs */
        cpu->pc = 0x800A80D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_800A80D8: {
        /* @nimbus pc=800A80D8 word=C161003C op=lfs */
        cpu->pc = 0x800A80D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A80DC: {
        /* @nimbus pc=800A80DC word=C0010040 op=lfs */
        cpu->pc = 0x800A80DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A80E0: {
        /* @nimbus pc=800A80E0 word=C1410028 op=lfs */
        cpu->pc = 0x800A80E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_800A80E4: {
        /* @nimbus pc=800A80E4 word=C121002C op=lfs */
        cpu->pc = 0x800A80E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_800A80E8: {
        /* @nimbus pc=800A80E8 word=C1010030 op=lfs */
        cpu->pc = 0x800A80E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_800A80EC: {
        /* @nimbus pc=800A80EC word=EDAD01F2 op=fmuls */
        cpu->pc = 0x800A80ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A80F0: {
        /* @nimbus pc=800A80F0 word=EC000372 op=fmuls */
        cpu->pc = 0x800A80F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A80F4: {
        /* @nimbus pc=800A80F4 word=ED8C0372 op=fmuls */
        cpu->pc = 0x800A80F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_0 = cpu->fpr[0];
    }
    n_800A80F8: {
        /* @nimbus pc=800A80F8 word=D0010060 op=stfs */
        cpu->pc = 0x800A80F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A80FC: {
        /* @nimbus pc=800A80FC word=ED6B0372 op=fmuls */
        cpu->pc = 0x800A80FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
    }
    n_800A8100: {
        /* @nimbus pc=800A8100 word=D1810058 op=stfs */
        cpu->pc = 0x800A8100u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A8104: {
        /* @nimbus pc=800A8104 word=D161005C op=stfs */
        cpu->pc = 0x800A8104u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A8108: {
        /* @nimbus pc=800A8108 word=80010058 op=lwz */
        cpu->pc = 0x800A8108u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x58u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A810C: {
        /* @nimbus pc=800A810C word=8121005C op=lwz */
        cpu->pc = 0x800A810Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x5Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_800A8110: {
        /* @nimbus pc=800A8110 word=81610060 op=lwz */
        cpu->pc = 0x800A8110u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x60u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_800A8114: {
        /* @nimbus pc=800A8114 word=90010038 op=stw */
        cpu->pc = 0x800A8114u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A8118: {
        /* @nimbus pc=800A8118 word=91610040 op=stw */
        cpu->pc = 0x800A8118u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x40u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A811C: {
        /* @nimbus pc=800A811C word=9121003C op=stw */
        cpu->pc = 0x800A811Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A8120: {
        /* @nimbus pc=800A8120 word=C0010038 op=lfs */
        cpu->pc = 0x800A8120u;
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
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A8124: {
        /* @nimbus pc=800A8124 word=C1A1003C op=lfs */
        cpu->pc = 0x800A8124u;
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
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800A8128: {
        /* @nimbus pc=800A8128 word=C1810040 op=lfs */
        cpu->pc = 0x800A8128u;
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
        const u32 v2 = (v1 + 0x40u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_800A812C: {
        /* @nimbus pc=800A812C word=ED4A002A op=fadds */
        cpu->pc = 0x800A812Cu;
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
        nimbus_ppc_fadds(cpu, 0xAu, 0xAu, 0x0u);
    }
    n_800A8130: {
        /* @nimbus pc=800A8130 word=90010048 op=stw */
        cpu->pc = 0x800A8130u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A8134: {
        /* @nimbus pc=800A8134 word=ED29682A op=fadds */
        cpu->pc = 0x800A8134u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    }
    n_800A8138: {
        /* @nimbus pc=800A8138 word=91610050 op=stw */
        cpu->pc = 0x800A8138u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x50u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A813C: {
        /* @nimbus pc=800A813C word=ED08602A op=fadds */
        cpu->pc = 0x800A813Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x8u, 0x8u, 0xCu);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_10 = cpu->fpr[10];
    }
    n_800A8140: {
        /* @nimbus pc=800A8140 word=9121004C op=stw */
        cpu->pc = 0x800A8140u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x4Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A8144: {
        /* @nimbus pc=800A8144 word=D1410048 op=stfs */
        cpu->pc = 0x800A8144u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A8148: {
        /* @nimbus pc=800A8148 word=D121004C op=stfs */
        cpu->pc = 0x800A8148u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A814C: {
        /* @nimbus pc=800A814C word=D1010050 op=stfs */
        cpu->pc = 0x800A814Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A8150: {
        /* @nimbus pc=800A8150 word=81610048 op=lwz */
        cpu->pc = 0x800A8150u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_800A8154: {
        /* @nimbus pc=800A8154 word=801E0008 op=lwz */
        cpu->pc = 0x800A8154u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A8158: {
        /* @nimbus pc=800A8158 word=813E0004 op=lwz */
        cpu->pc = 0x800A8158u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_800A815C: {
        /* @nimbus pc=800A815C word=901A0008 op=stw */
        cpu->pc = 0x800A815Cu;
        const u32 v0 = n_gpr_26;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A8160: {
        /* @nimbus pc=800A8160 word=91610018 op=stw */
        cpu->pc = 0x800A8160u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A8164: {
        /* @nimbus pc=800A8164 word=913A0004 op=stw */
        cpu->pc = 0x800A8164u;
        const u32 v0 = n_gpr_26;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A8168: {
        /* @nimbus pc=800A8168 word=3D208032 op=addis */
        cpu->pc = 0x800A8168u;
        n_downcount -= 6;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800A816C: {
        /* @nimbus pc=800A816C word=C3E1001C op=lfs */
        cpu->pc = 0x800A816Cu;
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
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_31 = v4;
        n_ps1_31 = v4;
        cpu->ps1[31] = n_ps1_31;
    }
    n_800A8170: {
        /* @nimbus pc=800A8170 word=C0090BB4 op=lfs */
        cpu->pc = 0x800A8170u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0xBB4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A8174: {
        /* @nimbus pc=800A8174 word=FC1F0000 op=fcmpu */
        cpu->pc = 0x800A8174u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_31;
        cpu->fpr[31] = n_fpr_31;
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
    n_800A8178: {
        /* @nimbus pc=800A8178 word=4C620382 op=cror */
        cpu->pc = 0x800A8178u;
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
    n_800A817C: {
        /* @nimbus pc=800A817C word=41830018 op=bc */
        cpu->pc = 0x800A817Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800A8194;
        }
    }
    n_800A8180: {
        /* @nimbus pc=800A8180 word=807F0000 op=lwz */
        cpu->pc = 0x800A8180u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_800A8184: {
        /* @nimbus pc=800A8184 word=38630694 op=addi */
        cpu->pc = 0x800A8184u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0x694u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_800A8188: {
        /* @nimbus pc=800A8188 word=4BFF4749 op=b */
        cpu->pc = 0x800A8188u;
        n_lr = 0x800A818Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x8009C8D0u;
        cpu->downcount = n_downcount;
        return;
    }
    n_800A818C: {
        /* @nimbus pc=800A818C word=FC200850 op=fneg */
        cpu->pc = 0x800A818Cu;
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
        n_fpr_1 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
    }
    n_800A8190: {
        /* @nimbus pc=800A8190 word=48000014 op=b */
        cpu->pc = 0x800A8190u;
        goto n_800A81A4;
    }
    n_800A8194: {
        /* @nimbus pc=800A8194 word=807F0000 op=lwz */
        cpu->pc = 0x800A8194u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_800A8198: {
        /* @nimbus pc=800A8198 word=38630694 op=addi */
        cpu->pc = 0x800A8198u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0x694u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_800A819C: {
        /* @nimbus pc=800A819C word=4BFF4735 op=b */
        cpu->pc = 0x800A819Cu;
        n_lr = 0x800A81A0u;
        cpu->lr = n_lr;
        cpu->pc = 0x8009C8D0u;
        cpu->downcount = n_downcount;
        return;
    }
    n_800A81A0: {
        /* @nimbus pc=800A81A0 word=EC3F0828 op=fsubs */
        cpu->pc = 0x800A81A0u;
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
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0x1u, 0x1Fu, 0x1u);
        n_fpr_1 = cpu->fpr[1];
    }
    n_800A81A4: {
        /* @nimbus pc=800A81A4 word=D021001C op=stfs */
        cpu->pc = 0x800A81A4u;
        n_downcount -= 39;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_1;
        cpu->fpr[1] = n_fpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A81A8: {
        /* @nimbus pc=800A81A8 word=3D208032 op=addis */
        cpu->pc = 0x800A81A8u;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800A81AC: {
        /* @nimbus pc=800A81AC word=C1810018 op=lfs */
        cpu->pc = 0x800A81ACu;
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
    n_800A81B0: {
        /* @nimbus pc=800A81B0 word=C0090BB0 op=lfs */
        cpu->pc = 0x800A81B0u;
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
        const u32 v2 = (v1 + 0xBB0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A81B4: {
        /* @nimbus pc=800A81B4 word=C161001C op=lfs */
        cpu->pc = 0x800A81B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_800A81B8: {
        /* @nimbus pc=800A81B8 word=C1A10020 op=lfs */
        cpu->pc = 0x800A81B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A81BC: {
        /* @nimbus pc=800A81BC word=EC1E0032 op=fmuls */
        cpu->pc = 0x800A81BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x1Eu, 0x0u);
    }
    n_800A81C0: {
        /* @nimbus pc=800A81C0 word=811F0000 op=lwz */
        cpu->pc = 0x800A81C0u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_8 = v2;
    }
    n_800A81C4: {
        /* @nimbus pc=800A81C4 word=ED8C0032 op=fmuls */
        cpu->pc = 0x800A81C4u;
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
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x0u);
    }
    n_800A81C8: {
        /* @nimbus pc=800A81C8 word=EDAD0032 op=fmuls */
        cpu->pc = 0x800A81C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x0u);
        n_fpr_12 = cpu->fpr[12];
    }
    n_800A81CC: {
        /* @nimbus pc=800A81CC word=D1810038 op=stfs */
        cpu->pc = 0x800A81CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A81D0: {
        /* @nimbus pc=800A81D0 word=ED6B0032 op=fmuls */
        cpu->pc = 0x800A81D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_11 = cpu->fpr[11];
        n_fpr_13 = cpu->fpr[13];
    }
    n_800A81D4: {
        /* @nimbus pc=800A81D4 word=D1A10040 op=stfs */
        cpu->pc = 0x800A81D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A81D8: {
        /* @nimbus pc=800A81D8 word=D161003C op=stfs */
        cpu->pc = 0x800A81D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A81DC: {
        /* @nimbus pc=800A81DC word=394807A0 op=addi */
        cpu->pc = 0x800A81DCu;
        const u32 v0 = n_gpr_8;
        const u32 v1 = (v0 + 0x7A0u);
        n_gpr_10 = v1;
    }
    n_800A81E0: {
        /* @nimbus pc=800A81E0 word=80010038 op=lwz */
        cpu->pc = 0x800A81E0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A81E4: {
        /* @nimbus pc=800A81E4 word=8121003C op=lwz */
        cpu->pc = 0x800A81E4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_800A81E8: {
        /* @nimbus pc=800A81E8 word=81610040 op=lwz */
        cpu->pc = 0x800A81E8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x40u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_800A81EC: {
        /* @nimbus pc=800A81EC word=90010028 op=stw */
        cpu->pc = 0x800A81ECu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A81F0: {
        /* @nimbus pc=800A81F0 word=9121002C op=stw */
        cpu->pc = 0x800A81F0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x2Cu);
        const u32 v2 = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A81F4: {
        /* @nimbus pc=800A81F4 word=91610030 op=stw */
        cpu->pc = 0x800A81F4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A81F8: {
        /* @nimbus pc=800A81F8 word=90010018 op=stw */
        cpu->pc = 0x800A81F8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A81FC: {
        /* @nimbus pc=800A81FC word=9121001C op=stw */
        cpu->pc = 0x800A81FCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A8200: {
        /* @nimbus pc=800A8200 word=91610020 op=stw */
        cpu->pc = 0x800A8200u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x20u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A8204: {
        /* @nimbus pc=800A8204 word=C1210018 op=lfs */
        cpu->pc = 0x800A8204u;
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
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_800A8208: {
        /* @nimbus pc=800A8208 word=C1A807A0 op=lfs */
        cpu->pc = 0x800A8208u;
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
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x7A0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800A820C: {
        /* @nimbus pc=800A820C word=C18A0008 op=lfs */
        cpu->pc = 0x800A820Cu;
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
        const u32 v1 = n_gpr_10;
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
    n_800A8210: {
        /* @nimbus pc=800A8210 word=C16A0004 op=lfs */
        cpu->pc = 0x800A8210u;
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
        const u32 v1 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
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
    n_800A8214: {
        /* @nimbus pc=800A8214 word=EDA9682A op=fadds */
        cpu->pc = 0x800A8214u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xDu, 0x9u, 0xDu);
    }
    n_800A8218: {
        /* @nimbus pc=800A8218 word=C1410020 op=lfs */
        cpu->pc = 0x800A8218u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_800A821C: {
        /* @nimbus pc=800A821C word=C001001C op=lfs */
        cpu->pc = 0x800A821Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A8220: {
        /* @nimbus pc=800A8220 word=801F0578 op=lwz */
        cpu->pc = 0x800A8220u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x578u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A8224: {
        /* @nimbus pc=800A8224 word=ED8A602A op=fadds */
        cpu->pc = 0x800A8224u;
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
        cpu->gpr[0] = n_gpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0xCu, 0xAu, 0xCu);
    }
    n_800A8228: {
        /* @nimbus pc=800A8228 word=EC00582A op=fadds */
        cpu->pc = 0x800A8228u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_0 = cpu->fpr[0];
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
    n_800A822C: {
        /* @nimbus pc=800A822C word=D1A10028 op=stfs */
        cpu->pc = 0x800A822Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A8230: {
        /* @nimbus pc=800A8230 word=D001002C op=stfs */
        cpu->pc = 0x800A8230u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A8234: {
        /* @nimbus pc=800A8234 word=2C000000 op=cmpi */
        cpu->pc = 0x800A8234u;
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_800A8238: {
        /* @nimbus pc=800A8238 word=D1810030 op=stfs */
        cpu->pc = 0x800A8238u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A823C: {
        /* @nimbus pc=800A823C word=4182001C op=bc */
        cpu->pc = 0x800A823Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_800A8258;
        }
    }
    n_800A8240: {
        /* @nimbus pc=800A8240 word=3D208032 op=addis */
        cpu->pc = 0x800A8240u;
        n_downcount -= 6;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800A8244: {
        /* @nimbus pc=800A8244 word=C0090BBC op=lfs */
        cpu->pc = 0x800A8244u;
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
        const u32 v2 = (v1 + 0xBBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A8248: {
        /* @nimbus pc=800A8248 word=EDAA0032 op=fmuls */
        cpu->pc = 0x800A8248u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0x0u);
    }
    n_800A824C: {
        /* @nimbus pc=800A824C word=EC090032 op=fmuls */
        cpu->pc = 0x800A824Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x9u, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_800A8250: {
        /* @nimbus pc=800A8250 word=D1A10020 op=stfs */
        cpu->pc = 0x800A8250u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A8254: {
        /* @nimbus pc=800A8254 word=D0010018 op=stfs */
        cpu->pc = 0x800A8254u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A8258: {
        /* @nimbus pc=800A8258 word=C1610028 op=lfs */
        cpu->pc = 0x800A8258u;
        n_downcount -= 39;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A825C: {
        /* @nimbus pc=800A825C word=38E10038 op=addi */
        cpu->pc = 0x800A825Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        n_gpr_7 = v1;
    }
    n_800A8260: {
        /* @nimbus pc=800A8260 word=C1810018 op=lfs */
        cpu->pc = 0x800A8260u;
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
    n_800A8264: {
        /* @nimbus pc=800A8264 word=C1A1001C op=lfs */
        cpu->pc = 0x800A8264u;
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
    n_800A8268: {
        /* @nimbus pc=800A8268 word=ED8C582A op=fadds */
        cpu->pc = 0x800A8268u;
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
        nimbus_ppc_fadds(cpu, 0xCu, 0xCu, 0xBu);
    }
    n_800A826C: {
        /* @nimbus pc=800A826C word=C141002C op=lfs */
        cpu->pc = 0x800A826Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_800A8270: {
        /* @nimbus pc=800A8270 word=C0010020 op=lfs */
        cpu->pc = 0x800A8270u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A8274: {
        /* @nimbus pc=800A8274 word=C1610030 op=lfs */
        cpu->pc = 0x800A8274u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_800A8278: {
        /* @nimbus pc=800A8278 word=EDAD502A op=fadds */
        cpu->pc = 0x800A8278u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_12 = cpu->fpr[12];
    }
    n_800A827C: {
        /* @nimbus pc=800A827C word=D1810038 op=stfs */
        cpu->pc = 0x800A827Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A8280: {
        /* @nimbus pc=800A8280 word=EC00582A op=fadds */
        cpu->pc = 0x800A8280u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_800A8284: {
        /* @nimbus pc=800A8284 word=D1A1003C op=stfs */
        cpu->pc = 0x800A8284u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A8288: {
        /* @nimbus pc=800A8288 word=D0010040 op=stfs */
        cpu->pc = 0x800A8288u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A828C: {
        /* @nimbus pc=800A828C word=81410038 op=lwz */
        cpu->pc = 0x800A828Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_800A8290: {
        /* @nimbus pc=800A8290 word=817F0000 op=lwz */
        cpu->pc = 0x800A8290u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_800A8294: {
        /* @nimbus pc=800A8294 word=80070008 op=lwz */
        cpu->pc = 0x800A8294u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A8298: {
        /* @nimbus pc=800A8298 word=81070004 op=lwz */
        cpu->pc = 0x800A8298u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_8 = v2;
    }
    n_800A829C: {
        /* @nimbus pc=800A829C word=392B0068 op=addi */
        cpu->pc = 0x800A829Cu;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x68u);
        n_gpr_9 = v1;
    }
    n_800A82A0: {
        /* @nimbus pc=800A82A0 word=914B0068 op=stw */
        cpu->pc = 0x800A82A0u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x68u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A82A4: {
        /* @nimbus pc=800A82A4 word=90090008 op=stw */
        cpu->pc = 0x800A82A4u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A82A8: {
        /* @nimbus pc=800A82A8 word=91090004 op=stw */
        cpu->pc = 0x800A82A8u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A82AC: {
        /* @nimbus pc=800A82AC word=C0010028 op=lfs */
        cpu->pc = 0x800A82ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A82B0: {
        /* @nimbus pc=800A82B0 word=C1A1002C op=lfs */
        cpu->pc = 0x800A82B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A82B4: {
        /* @nimbus pc=800A82B4 word=C1810030 op=lfs */
        cpu->pc = 0x800A82B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_800A82B8: {
        /* @nimbus pc=800A82B8 word=EC0007B2 op=fmuls */
        cpu->pc = 0x800A82B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x1Eu);
    }
    n_800A82BC: {
        /* @nimbus pc=800A82BC word=EDAD07B2 op=fmuls */
        cpu->pc = 0x800A82BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0x1Eu);
        n_fpr_0 = cpu->fpr[0];
    }
    n_800A82C0: {
        /* @nimbus pc=800A82C0 word=D0010038 op=stfs */
        cpu->pc = 0x800A82C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A82C4: {
        /* @nimbus pc=800A82C4 word=ED8C07B2 op=fmuls */
        cpu->pc = 0x800A82C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x1Eu);
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_30 = cpu->fpr[30];
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_800A82C8: {
        /* @nimbus pc=800A82C8 word=D1A1003C op=stfs */
        cpu->pc = 0x800A82C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A82CC: {
        /* @nimbus pc=800A82CC word=D1810040 op=stfs */
        cpu->pc = 0x800A82CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_800A82D0: {
        /* @nimbus pc=800A82D0 word=81210038 op=lwz */
        cpu->pc = 0x800A82D0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_800A82D4: {
        /* @nimbus pc=800A82D4 word=80070004 op=lwz */
        cpu->pc = 0x800A82D4u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A82D8: {
        /* @nimbus pc=800A82D8 word=81670008 op=lwz */
        cpu->pc = 0x800A82D8u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_800A82DC: {
        /* @nimbus pc=800A82DC word=913C0000 op=stw */
        cpu->pc = 0x800A82DCu;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A82E0: {
        /* @nimbus pc=800A82E0 word=901C0004 op=stw */
        cpu->pc = 0x800A82E0u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A82E4: {
        /* @nimbus pc=800A82E4 word=917C0008 op=stw */
        cpu->pc = 0x800A82E4u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800A82E8: {
        /* @nimbus pc=800A82E8 word=801F057C op=lwz */
        cpu->pc = 0x800A82E8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x57Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A82EC: {
        /* @nimbus pc=800A82EC word=2C000000 op=cmpi */
        cpu->pc = 0x800A82ECu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_800A82F0: {
        /* @nimbus pc=800A82F0 word=41820028 op=bc */
        cpu->pc = 0x800A82F0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_800A8318;
        }
    }
    n_800A82F4: {
        /* @nimbus pc=800A82F4 word=3D208032 op=addis */
        cpu->pc = 0x800A82F4u;
        n_downcount -= 7;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800A82F8: {
        /* @nimbus pc=800A82F8 word=FC20F090 op=fmr */
        cpu->pc = 0x800A82F8u;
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
        const f64 v1 = n_fpr_30;
        n_fpr_1 = v1;
        cpu->fpr[1] = n_fpr_1;
    }
    n_800A82FC: {
        /* @nimbus pc=800A82FC word=C0090BB4 op=lfs */
        cpu->pc = 0x800A82FCu;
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
        const u32 v2 = (v1 + 0xBB4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A8300: {
        /* @nimbus pc=800A8300 word=7FE3FB78 op=or */
        cpu->pc = 0x800A8300u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_800A8304: {
        /* @nimbus pc=800A8304 word=388100B0 op=addi */
        cpu->pc = 0x800A8304u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xB0u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_800A8308: {
        /* @nimbus pc=800A8308 word=D01B0004 op=stfs */
        cpu->pc = 0x800A8308u;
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
        const u32 v1 = n_gpr_27;
        const u32 v2 = (v1 + 0x4u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A830C: {
        /* @nimbus pc=800A830C word=4800029D op=b */
        cpu->pc = 0x800A830Cu;
        n_lr = 0x800A8310u;
        cpu->lr = n_lr;
        cpu->pc = 0x800A85A8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_800A8310: {
        /* @nimbus pc=800A8310 word=C00100B0 op=lfs */
        cpu->pc = 0x800A8310u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xB0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A8314: {
        /* @nimbus pc=800A8314 word=D01C0004 op=stfs */
        cpu->pc = 0x800A8314u;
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
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v1 + 0x4u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A8318: {
        /* @nimbus pc=800A8318 word=7FE3FB78 op=or */
        cpu->pc = 0x800A8318u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_800A831C: {
        /* @nimbus pc=800A831C word=38800000 op=addi */
        cpu->pc = 0x800A831Cu;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_4 = v0;
        cpu->gpr[4] = n_gpr_4;
    }
    n_800A8320: {
        /* @nimbus pc=800A8320 word=4800CED5 op=b */
        cpu->pc = 0x800A8320u;
        n_lr = 0x800A8324u;
        cpu->lr = n_lr;
        cpu->pc = 0x800B51F4u;
        cpu->downcount = n_downcount;
        return;
    }
    n_800A8324: {
        /* @nimbus pc=800A8324 word=2C030000 op=cmpi */
        cpu->pc = 0x800A8324u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_800A8328: {
        /* @nimbus pc=800A8328 word=41820028 op=bc */
        cpu->pc = 0x800A8328u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_800A8350;
        }
    }
    n_800A832C: {
        /* @nimbus pc=800A832C word=813F0000 op=lwz */
        cpu->pc = 0x800A832Cu;
        n_downcount -= 8;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_800A8330: {
        /* @nimbus pc=800A8330 word=3D608032 op=addis */
        cpu->pc = 0x800A8330u;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_11 = v0;
    }
    n_800A8334: {
        /* @nimbus pc=800A8334 word=C1AB0BB4 op=lfs */
        cpu->pc = 0x800A8334u;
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
        const u32 v2 = (v1 + 0xBB4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800A8338: {
        /* @nimbus pc=800A8338 word=38690068 op=addi */
        cpu->pc = 0x800A8338u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x68u);
        n_gpr_3 = v1;
    }
    n_800A833C: {
        /* @nimbus pc=800A833C word=C0030004 op=lfs */
        cpu->pc = 0x800A833Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800A8340: {
        /* @nimbus pc=800A8340 word=FC006800 op=fcmpu */
        cpu->pc = 0x800A8340u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[3] = n_gpr_3;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        cpu->gpr[3] = n_gpr_3;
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
    n_800A8344: {
        /* @nimbus pc=800A8344 word=4C620B82 op=cror */
        cpu->pc = 0x800A8344u;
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
    n_800A8348: {
        /* @nimbus pc=800A8348 word=41830008 op=bc */
        cpu->pc = 0x800A8348u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800A8350;
        }
    }
    n_800A834C: {
        /* @nimbus pc=800A834C word=D1A30004 op=stfs */
        cpu->pc = 0x800A834Cu;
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
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x4u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800A8350: {
        /* @nimbus pc=800A8350 word=800100E4 op=lwz */
        cpu->pc = 0x800A8350u;
        n_downcount -= 18;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xE4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800A8354: {
        /* @nimbus pc=800A8354 word=7C0803A6 op=mtspr */
        cpu->pc = 0x800A8354u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_800A8358: {
        /* @nimbus pc=800A8358 word=BB4100B8 op=lmw */
        cpu->pc = 0x800A8358u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xB8u);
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
    n_800A835C: {
        /* @nimbus pc=800A835C word=CBC100D0 op=lfd */
        cpu->pc = 0x800A835Cu;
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
        const u32 v2 = (v1 + 0xD0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_30 = nimbus_f64_from_bits(v3);
        cpu->fpr[30] = n_fpr_30;
    }
    n_800A8360: {
        /* @nimbus pc=800A8360 word=CBE100D8 op=lfd */
        cpu->pc = 0x800A8360u;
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
        const u32 v2 = (v1 + 0xD8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_31 = nimbus_f64_from_bits(v3);
        cpu->fpr[31] = n_fpr_31;
    }
    n_800A8364: {
        /* @nimbus pc=800A8364 word=382100E0 op=addi */
        cpu->pc = 0x800A8364u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xE0u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_800A8368: {
        /* @nimbus pc=800A8368 word=4E800020 op=bclr */
        cpu->pc = 0x800A8368u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x800A836Cu;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x800A7E14u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_800A7E14;
        case 0x800A8000u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_29 = cpu->gpr[29];
            goto n_800A8000;
        case 0x800A8078u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_800A8078;
        case 0x800A818Cu:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_31 = cpu->gpr[31];
            n_fpr_1 = cpu->fpr[1];
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_800A818C;
        case 0x800A81A0u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_31 = cpu->gpr[31];
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_800A81A0;
        case 0x800A8310u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_31 = cpu->gpr[31];
            goto n_800A8310;
        case 0x800A8324u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
            n_gpr_31 = cpu->gpr[31];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_800A8324;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_800A7D80(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x800A7D80u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_800A7D80_base(cpu);
        return;
    }
    nimbus_hand_br_func_800A7D80(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_800A7D80_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

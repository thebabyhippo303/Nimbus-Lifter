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

/* Nimbus 0.1.0; options 127af2b08ed194cab7edecb118e05f3ec9d7cb12632a072e3298cf4927fe5515. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_800E7DC4(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_7 = cpu->gpr[7];
    u32 n_gpr_8 = cpu->gpr[8];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_10 = cpu->gpr[10];
    u32 n_gpr_11 = cpu->gpr[11];
    u32 n_gpr_13 = cpu->gpr[13];
    u32 n_gpr_28 = cpu->gpr[28];
    u32 n_gpr_29 = cpu->gpr[29];
    u32 n_gpr_30 = cpu->gpr[30];
    u32 n_gpr_31 = cpu->gpr[31];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_1 = cpu->fpr[1];
    f64 n_fpr_2 = cpu->fpr[2];
    f64 n_fpr_12 = cpu->fpr[12];
    f64 n_fpr_13 = cpu->fpr[13];
    f64 n_fpr_29 = cpu->fpr[29];
    f64 n_fpr_30 = cpu->fpr[30];
    f64 n_fpr_31 = cpu->fpr[31];
    f64 n_ps1_0 = cpu->ps1[0];
    f64 n_ps1_1 = cpu->ps1[1];
    f64 n_ps1_2 = cpu->ps1[2];
    f64 n_ps1_12 = cpu->ps1[12];
    f64 n_ps1_13 = cpu->ps1[13];
    f64 n_ps1_29 = cpu->ps1[29];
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
        case 0x800E7DC4u: goto n_800E7DC4;
        case 0x800E7DC8u: goto n_800E7DC8;
        case 0x800E7DCCu: goto n_800E7DCC;
        case 0x800E7DD0u: goto n_800E7DD0;
        case 0x800E7DD4u: goto n_800E7DD4;
        case 0x800E7DD8u: goto n_800E7DD8;
        case 0x800E7DDCu: goto n_800E7DDC;
        case 0x800E7DE0u: goto n_800E7DE0;
        case 0x800E7DE4u: goto n_800E7DE4;
        case 0x800E7DE8u: goto n_800E7DE8;
        case 0x800E7DECu: goto n_800E7DEC;
        case 0x800E7DF0u: goto n_800E7DF0;
        case 0x800E7DF4u: goto n_800E7DF4;
        case 0x800E7DF8u: goto n_800E7DF8;
        case 0x800E7DFCu: goto n_800E7DFC;
        case 0x800E7E00u: goto n_800E7E00;
        case 0x800E7E04u: goto n_800E7E04;
        case 0x800E7E08u: goto n_800E7E08;
        case 0x800E7E0Cu: goto n_800E7E0C;
        case 0x800E7E10u: goto n_800E7E10;
        case 0x800E7E14u: goto n_800E7E14;
        case 0x800E7E18u: goto n_800E7E18;
        case 0x800E7E1Cu: goto n_800E7E1C;
        case 0x800E7E20u: goto n_800E7E20;
        case 0x800E7E24u: goto n_800E7E24;
        case 0x800E7E28u: goto n_800E7E28;
        case 0x800E7E2Cu: goto n_800E7E2C;
        case 0x800E7E30u: goto n_800E7E30;
        case 0x800E7E34u: goto n_800E7E34;
        case 0x800E7E38u: goto n_800E7E38;
        case 0x800E7E3Cu: goto n_800E7E3C;
        case 0x800E7E40u: goto n_800E7E40;
        case 0x800E7E44u: goto n_800E7E44;
        case 0x800E7E48u: goto n_800E7E48;
        case 0x800E7E4Cu: goto n_800E7E4C;
        case 0x800E7E50u: goto n_800E7E50;
        case 0x800E7E54u: goto n_800E7E54;
        case 0x800E7E58u: goto n_800E7E58;
        case 0x800E7E5Cu: goto n_800E7E5C;
        case 0x800E7E60u: goto n_800E7E60;
        case 0x800E7E64u: goto n_800E7E64;
        case 0x800E7E68u: goto n_800E7E68;
        case 0x800E7E6Cu: goto n_800E7E6C;
        case 0x800E7E70u: goto n_800E7E70;
        case 0x800E7E74u: goto n_800E7E74;
        case 0x800E7E78u: goto n_800E7E78;
        case 0x800E7E7Cu: goto n_800E7E7C;
        case 0x800E7E80u: goto n_800E7E80;
        case 0x800E7E84u: goto n_800E7E84;
        case 0x800E7E88u: goto n_800E7E88;
        case 0x800E7E8Cu: goto n_800E7E8C;
        case 0x800E7E90u: goto n_800E7E90;
        case 0x800E7E94u: goto n_800E7E94;
        case 0x800E7E98u: goto n_800E7E98;
        case 0x800E7E9Cu: goto n_800E7E9C;
        case 0x800E7EA0u: goto n_800E7EA0;
        case 0x800E7EA4u: goto n_800E7EA4;
        case 0x800E7EA8u: goto n_800E7EA8;
        case 0x800E7EACu: goto n_800E7EAC;
        case 0x800E7EB0u: goto n_800E7EB0;
        case 0x800E7EB4u: goto n_800E7EB4;
        case 0x800E7EB8u: goto n_800E7EB8;
        case 0x800E7EBCu: goto n_800E7EBC;
        case 0x800E7EC0u: goto n_800E7EC0;
        case 0x800E7EC4u: goto n_800E7EC4;
        case 0x800E7EC8u: goto n_800E7EC8;
        case 0x800E7ECCu: goto n_800E7ECC;
        case 0x800E7ED0u: goto n_800E7ED0;
        case 0x800E7ED4u: goto n_800E7ED4;
        case 0x800E7ED8u: goto n_800E7ED8;
        case 0x800E7EDCu: goto n_800E7EDC;
        case 0x800E7EE0u: goto n_800E7EE0;
        case 0x800E7EE4u: goto n_800E7EE4;
        case 0x800E7EE8u: goto n_800E7EE8;
        case 0x800E7EECu: goto n_800E7EEC;
        case 0x800E7EF0u: goto n_800E7EF0;
        case 0x800E7EF4u: goto n_800E7EF4;
        case 0x800E7EF8u: goto n_800E7EF8;
        case 0x800E7EFCu: goto n_800E7EFC;
        case 0x800E7F00u: goto n_800E7F00;
        case 0x800E7F04u: goto n_800E7F04;
        case 0x800E7F08u: goto n_800E7F08;
        case 0x800E7F0Cu: goto n_800E7F0C;
        case 0x800E7F10u: goto n_800E7F10;
        case 0x800E7F14u: goto n_800E7F14;
        case 0x800E7F18u: goto n_800E7F18;
        case 0x800E7F1Cu: goto n_800E7F1C;
        case 0x800E7F20u: goto n_800E7F20;
        case 0x800E7F24u: goto n_800E7F24;
        case 0x800E7F28u: goto n_800E7F28;
        case 0x800E7F2Cu: goto n_800E7F2C;
        case 0x800E7F30u: goto n_800E7F30;
        case 0x800E7F34u: goto n_800E7F34;
        case 0x800E7F38u: goto n_800E7F38;
        case 0x800E7F3Cu: goto n_800E7F3C;
        case 0x800E7F40u: goto n_800E7F40;
        case 0x800E7F44u: goto n_800E7F44;
        case 0x800E7F48u: goto n_800E7F48;
        case 0x800E7F4Cu: goto n_800E7F4C;
        case 0x800E7F50u: goto n_800E7F50;
        case 0x800E7F54u: goto n_800E7F54;
        case 0x800E7F58u: goto n_800E7F58;
        case 0x800E7F5Cu: goto n_800E7F5C;
        case 0x800E7F60u: goto n_800E7F60;
        case 0x800E7F64u: goto n_800E7F64;
        case 0x800E7F68u: goto n_800E7F68;
        case 0x800E7F6Cu: goto n_800E7F6C;
        case 0x800E7F70u: goto n_800E7F70;
        case 0x800E7F74u: goto n_800E7F74;
        case 0x800E7F78u: goto n_800E7F78;
        case 0x800E7F7Cu: goto n_800E7F7C;
        case 0x800E7F80u: goto n_800E7F80;
        case 0x800E7F84u: goto n_800E7F84;
        case 0x800E7F88u: goto n_800E7F88;
        case 0x800E7F8Cu: goto n_800E7F8C;
        case 0x800E7F90u: goto n_800E7F90;
        case 0x800E7F94u: goto n_800E7F94;
        case 0x800E7F98u: goto n_800E7F98;
        case 0x800E7F9Cu: goto n_800E7F9C;
        case 0x800E7FA0u: goto n_800E7FA0;
        case 0x800E7FA4u: goto n_800E7FA4;
        case 0x800E7FA8u: goto n_800E7FA8;
        case 0x800E7FACu: goto n_800E7FAC;
        case 0x800E7FB0u: goto n_800E7FB0;
        case 0x800E7FB4u: goto n_800E7FB4;
        case 0x800E7FB8u: goto n_800E7FB8;
        case 0x800E7FBCu: goto n_800E7FBC;
        case 0x800E7FC0u: goto n_800E7FC0;
        case 0x800E7FC4u: goto n_800E7FC4;
        case 0x800E7FC8u: goto n_800E7FC8;
        case 0x800E7FCCu: goto n_800E7FCC;
        case 0x800E7FD0u: goto n_800E7FD0;
        case 0x800E7FD4u: goto n_800E7FD4;
        case 0x800E7FD8u: goto n_800E7FD8;
        case 0x800E7FDCu: goto n_800E7FDC;
        case 0x800E7FE0u: goto n_800E7FE0;
        case 0x800E7FE4u: goto n_800E7FE4;
        case 0x800E7FE8u: goto n_800E7FE8;
        case 0x800E7FECu: goto n_800E7FEC;
        case 0x800E7FF0u: goto n_800E7FF0;
        case 0x800E7FF4u: goto n_800E7FF4;
        case 0x800E7FF8u: goto n_800E7FF8;
        case 0x800E7FFCu: goto n_800E7FFC;
        case 0x800E8000u: goto n_800E8000;
        case 0x800E8004u: goto n_800E8004;
        case 0x800E8008u: goto n_800E8008;
        case 0x800E800Cu: goto n_800E800C;
        case 0x800E8010u: goto n_800E8010;
        case 0x800E8014u: goto n_800E8014;
        case 0x800E8018u: goto n_800E8018;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_800E7DC4: {
        /* @nimbus pc=800E7DC4 word=9421FFC0 op=stwu */
        cpu->pc = 0x800E7DC4u;
        n_downcount -= 32;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFFC0u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_800E7DC8: {
        /* @nimbus pc=800E7DC8 word=7C0802A6 op=mfspr */
        cpu->pc = 0x800E7DC8u;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_800E7DCC: {
        /* @nimbus pc=800E7DCC word=DBA10028 op=stfd */
        cpu->pc = 0x800E7DCCu;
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
        const u32 v2 = (v1 + 0x28u);
        const f64 v3 = n_fpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_800E7DD0: {
        /* @nimbus pc=800E7DD0 word=DBC10030 op=stfd */
        cpu->pc = 0x800E7DD0u;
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
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_800E7DD4: {
        /* @nimbus pc=800E7DD4 word=DBE10038 op=stfd */
        cpu->pc = 0x800E7DD4u;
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
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_800E7DD8: {
        /* @nimbus pc=800E7DD8 word=BF810018 op=stmw */
        cpu->pc = 0x800E7DD8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        const u32 v2 = n_gpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
        const u32 v5 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, (u64)(v5))) return;
    }
    n_800E7DDC: {
        /* @nimbus pc=800E7DDC word=90010044 op=stw */
        cpu->pc = 0x800E7DDCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x44u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800E7DE0: {
        /* @nimbus pc=800E7DE0 word=3D20803A op=addis */
        cpu->pc = 0x800E7DE0u;
        const u32 v0 = (0x0u + 0x803A0000u);
        n_gpr_9 = v0;
    }
    n_800E7DE4: {
        /* @nimbus pc=800E7DE4 word=81040000 op=lwz */
        cpu->pc = 0x800E7DE4u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_8 = v2;
    }
    n_800E7DE8: {
        /* @nimbus pc=800E7DE8 word=392935A0 op=addi */
        cpu->pc = 0x800E7DE8u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x35A0u);
        n_gpr_9 = v1;
    }
    n_800E7DEC: {
        /* @nimbus pc=800E7DEC word=80E40008 op=lwz */
        cpu->pc = 0x800E7DECu;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_7 = v2;
    }
    n_800E7DF0: {
        /* @nimbus pc=800E7DF0 word=8149003C op=lwz */
        cpu->pc = 0x800E7DF0u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x3Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_800E7DF4: {
        /* @nimbus pc=800E7DF4 word=39610008 op=addi */
        cpu->pc = 0x800E7DF4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_11 = v1;
    }
    n_800E7DF8: {
        /* @nimbus pc=800E7DF8 word=C3A9001C op=lfs */
        cpu->pc = 0x800E7DF8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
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
        n_fpr_29 = v4;
        n_ps1_29 = v4;
        cpu->ps1[29] = n_ps1_29;
    }
    n_800E7DFC: {
        /* @nimbus pc=800E7DFC word=7D7C5B78 op=or */
        cpu->pc = 0x800E7DFCu;
        const u32 v0 = n_gpr_11;
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v0 | v1);
        n_gpr_28 = v2;
        cpu->gpr[28] = n_gpr_28;
    }
    n_800E7E00: {
        /* @nimbus pc=800E7E00 word=80040004 op=lwz */
        cpu->pc = 0x800E7E00u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800E7E04: {
        /* @nimbus pc=800E7E04 word=7C7F1B78 op=or */
        cpu->pc = 0x800E7E04u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_31 = v2;
    }
    n_800E7E08: {
        /* @nimbus pc=800E7E08 word=91010008 op=stw */
        cpu->pc = 0x800E7E08u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800E7E0C: {
        /* @nimbus pc=800E7E0C word=2C0A0002 op=cmpi */
        cpu->pc = 0x800E7E0Cu;
        const u32 v0 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x2u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x2u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_800E7E10: {
        /* @nimbus pc=800E7E10 word=900B0004 op=stw */
        cpu->pc = 0x800E7E10u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800E7E14: {
        /* @nimbus pc=800E7E14 word=90EB0008 op=stw */
        cpu->pc = 0x800E7E14u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800E7E18: {
        /* @nimbus pc=800E7E18 word=408101E4 op=bc */
        cpu->pc = 0x800E7E18u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x0u))) {
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[29] = n_fpr_29;
            goto n_800E7FFC;
        }
    }
    n_800E7E1C: {
        /* @nimbus pc=800E7E1C word=801F0814 op=lwz */
        cpu->pc = 0x800E7E1Cu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x814u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800E7E20: {
        /* @nimbus pc=800E7E20 word=2C000000 op=cmpi */
        cpu->pc = 0x800E7E20u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_800E7E24: {
        /* @nimbus pc=800E7E24 word=408201D8 op=bc */
        cpu->pc = 0x800E7E24u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[29] = n_fpr_29;
            goto n_800E7FFC;
        }
    }
    n_800E7E28: {
        /* @nimbus pc=800E7E28 word=801F0764 op=lwz */
        cpu->pc = 0x800E7E28u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x764u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800E7E2C: {
        /* @nimbus pc=800E7E2C word=2C000000 op=cmpi */
        cpu->pc = 0x800E7E2Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_800E7E30: {
        /* @nimbus pc=800E7E30 word=41820198 op=bc */
        cpu->pc = 0x800E7E30u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_800E7FC8;
        }
    }
    n_800E7E34: {
        /* @nimbus pc=800E7E34 word=801F04D4 op=lwz */
        cpu->pc = 0x800E7E34u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x4D4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800E7E38: {
        /* @nimbus pc=800E7E38 word=2C000000 op=cmpi */
        cpu->pc = 0x800E7E38u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_800E7E3C: {
        /* @nimbus pc=800E7E3C word=4082018C op=bc */
        cpu->pc = 0x800E7E3Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_800E7FC8;
        } else {
            cpu->fpr[29] = n_fpr_29;
        }
    }
    n_800E7E40: {
        /* @nimbus pc=800E7E40 word=3D208032 op=addis */
        cpu->pc = 0x800E7E40u;
        n_downcount -= 6;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800E7E44: {
        /* @nimbus pc=800E7E44 word=C01F0804 op=lfs */
        cpu->pc = 0x800E7E44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x804u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800E7E48: {
        /* @nimbus pc=800E7E48 word=C1A93680 op=lfs */
        cpu->pc = 0x800E7E48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x3680u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800E7E4C: {
        /* @nimbus pc=800E7E4C word=FC006800 op=fcmpu */
        cpu->pc = 0x800E7E4Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[31] = n_gpr_31;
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
    n_800E7E50: {
        /* @nimbus pc=800E7E50 word=4C620382 op=cror */
        cpu->pc = 0x800E7E50u;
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
    n_800E7E54: {
        /* @nimbus pc=800E7E54 word=4183001C op=bc */
        cpu->pc = 0x800E7E54u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800E7E70;
        }
    }
    n_800E7E58: {
        /* @nimbus pc=800E7E58 word=EC00E828 op=fsubs */
        cpu->pc = 0x800E7E58u;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0x0u, 0x1Du);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_800E7E5C: {
        /* @nimbus pc=800E7E5C word=FC006800 op=fcmpu */
        cpu->pc = 0x800E7E5Cu;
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
        const f64 v2 = n_fpr_13;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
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
    n_800E7E60: {
        /* @nimbus pc=800E7E60 word=D01F0804 op=stfs */
        cpu->pc = 0x800E7E60u;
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
        const u32 v2 = (v1 + 0x804u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800E7E64: {
        /* @nimbus pc=800E7E64 word=4C620B82 op=cror */
        cpu->pc = 0x800E7E64u;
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
    n_800E7E68: {
        /* @nimbus pc=800E7E68 word=41830028 op=bc */
        cpu->pc = 0x800E7E68u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800E7E90;
        }
    }
    n_800E7E6C: {
        /* @nimbus pc=800E7E6C word=48000020 op=b */
        cpu->pc = 0x800E7E6Cu;
        n_downcount -= 1;
        goto n_800E7E8C;
    }
    n_800E7E70: {
        /* @nimbus pc=800E7E70 word=4C620B82 op=cror */
        cpu->pc = 0x800E7E70u;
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
    n_800E7E74: {
        /* @nimbus pc=800E7E74 word=4183001C op=bc */
        cpu->pc = 0x800E7E74u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800E7E90;
        }
    }
    n_800E7E78: {
        /* @nimbus pc=800E7E78 word=EC00E82A op=fadds */
        cpu->pc = 0x800E7E78u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0x1Du);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
    }
    n_800E7E7C: {
        /* @nimbus pc=800E7E7C word=FC006800 op=fcmpu */
        cpu->pc = 0x800E7E7Cu;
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
        const f64 v2 = n_fpr_13;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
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
    n_800E7E80: {
        /* @nimbus pc=800E7E80 word=D01F0804 op=stfs */
        cpu->pc = 0x800E7E80u;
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
        const u32 v2 = (v1 + 0x804u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800E7E84: {
        /* @nimbus pc=800E7E84 word=4C620382 op=cror */
        cpu->pc = 0x800E7E84u;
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
    n_800E7E88: {
        /* @nimbus pc=800E7E88 word=41830008 op=bc */
        cpu->pc = 0x800E7E88u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800E7E90;
        }
    }
    n_800E7E8C: {
        /* @nimbus pc=800E7E8C word=D1BF0804 op=stfs */
        cpu->pc = 0x800E7E8Cu;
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
        const u32 v2 = (v1 + 0x804u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800E7E90: {
        /* @nimbus pc=800E7E90 word=3D208032 op=addis */
        cpu->pc = 0x800E7E90u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800E7E94: {
        /* @nimbus pc=800E7E94 word=C01F0804 op=lfs */
        cpu->pc = 0x800E7E94u;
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
        const u32 v2 = (v1 + 0x804u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800E7E98: {
        /* @nimbus pc=800E7E98 word=C1893680 op=lfs */
        cpu->pc = 0x800E7E98u;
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
        const u32 v2 = (v1 + 0x3680u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_800E7E9C: {
        /* @nimbus pc=800E7E9C word=FC006000 op=fcmpu */
        cpu->pc = 0x800E7E9Cu;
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
    n_800E7EA0: {
        /* @nimbus pc=800E7EA0 word=41810060 op=bc */
        cpu->pc = 0x800E7EA0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_800E7F00;
        }
    }
    n_800E7EA4: {
        /* @nimbus pc=800E7EA4 word=3D208032 op=addis */
        cpu->pc = 0x800E7EA4u;
        n_downcount -= 7;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800E7EA8: {
        /* @nimbus pc=800E7EA8 word=C1BF0808 op=lfs */
        cpu->pc = 0x800E7EA8u;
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
        const u32 v2 = (v1 + 0x808u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800E7EAC: {
        /* @nimbus pc=800E7EAC word=C0093684 op=lfs */
        cpu->pc = 0x800E7EACu;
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
        const u32 v2 = (v1 + 0x3684u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800E7EB0: {
        /* @nimbus pc=800E7EB0 word=FC0D6000 op=fcmpu */
        cpu->pc = 0x800E7EB0u;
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
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_12;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
    }
    n_800E7EB4: {
        /* @nimbus pc=800E7EB4 word=EC1D0032 op=fmuls */
        cpu->pc = 0x800E7EB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x1Du, 0x0u);
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_800E7EB8: {
        /* @nimbus pc=800E7EB8 word=4C620382 op=cror */
        cpu->pc = 0x800E7EB8u;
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
    n_800E7EBC: {
        /* @nimbus pc=800E7EBC word=4183001C op=bc */
        cpu->pc = 0x800E7EBCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800E7ED8;
        }
    }
    n_800E7EC0: {
        /* @nimbus pc=800E7EC0 word=EC0D0028 op=fsubs */
        cpu->pc = 0x800E7EC0u;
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
        nimbus_ppc_fsubs(cpu, 0x0u, 0xDu, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
    }
    n_800E7EC4: {
        /* @nimbus pc=800E7EC4 word=FC006000 op=fcmpu */
        cpu->pc = 0x800E7EC4u;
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
    n_800E7EC8: {
        /* @nimbus pc=800E7EC8 word=D01F0808 op=stfs */
        cpu->pc = 0x800E7EC8u;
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
        const u32 v2 = (v1 + 0x808u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800E7ECC: {
        /* @nimbus pc=800E7ECC word=4C620B82 op=cror */
        cpu->pc = 0x800E7ECCu;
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
    n_800E7ED0: {
        /* @nimbus pc=800E7ED0 word=41830028 op=bc */
        cpu->pc = 0x800E7ED0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800E7EF8;
        }
    }
    n_800E7ED4: {
        /* @nimbus pc=800E7ED4 word=48000020 op=b */
        cpu->pc = 0x800E7ED4u;
        n_downcount -= 1;
        goto n_800E7EF4;
    }
    n_800E7ED8: {
        /* @nimbus pc=800E7ED8 word=4C620B82 op=cror */
        cpu->pc = 0x800E7ED8u;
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
    n_800E7EDC: {
        /* @nimbus pc=800E7EDC word=4183001C op=bc */
        cpu->pc = 0x800E7EDCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800E7EF8;
        }
    }
    n_800E7EE0: {
        /* @nimbus pc=800E7EE0 word=EC0D002A op=fadds */
        cpu->pc = 0x800E7EE0u;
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
        nimbus_ppc_fadds(cpu, 0x0u, 0xDu, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_12 = cpu->fpr[12];
    }
    n_800E7EE4: {
        /* @nimbus pc=800E7EE4 word=FC006000 op=fcmpu */
        cpu->pc = 0x800E7EE4u;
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
    n_800E7EE8: {
        /* @nimbus pc=800E7EE8 word=D01F0808 op=stfs */
        cpu->pc = 0x800E7EE8u;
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
        const u32 v2 = (v1 + 0x808u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800E7EEC: {
        /* @nimbus pc=800E7EEC word=4C620382 op=cror */
        cpu->pc = 0x800E7EECu;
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
    n_800E7EF0: {
        /* @nimbus pc=800E7EF0 word=41830008 op=bc */
        cpu->pc = 0x800E7EF0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800E7EF8;
        }
    }
    n_800E7EF4: {
        /* @nimbus pc=800E7EF4 word=D19F0808 op=stfs */
        cpu->pc = 0x800E7EF4u;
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
        const u32 v2 = (v1 + 0x808u);
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800E7EF8: {
        /* @nimbus pc=800E7EF8 word=38000000 op=addi */
        cpu->pc = 0x800E7EF8u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_800E7EFC: {
        /* @nimbus pc=800E7EFC word=901F0764 op=stw */
        cpu->pc = 0x800E7EFCu;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x764u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_800E7F00: {
        /* @nimbus pc=800E7F00 word=3D208032 op=addis */
        cpu->pc = 0x800E7F00u;
        n_downcount -= 6;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800E7F04: {
        /* @nimbus pc=800E7F04 word=C01F0808 op=lfs */
        cpu->pc = 0x800E7F04u;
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
        const u32 v2 = (v1 + 0x808u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800E7F08: {
        /* @nimbus pc=800E7F08 word=C1A93680 op=lfs */
        cpu->pc = 0x800E7F08u;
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
        const u32 v2 = (v1 + 0x3680u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800E7F0C: {
        /* @nimbus pc=800E7F0C word=FC006800 op=fcmpu */
        cpu->pc = 0x800E7F0Cu;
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
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_13 = cpu->fpr[13];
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
    n_800E7F10: {
        /* @nimbus pc=800E7F10 word=4C620382 op=cror */
        cpu->pc = 0x800E7F10u;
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
    n_800E7F14: {
        /* @nimbus pc=800E7F14 word=41830018 op=bc */
        cpu->pc = 0x800E7F14u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800E7F2C;
        }
    }
    n_800E7F18: {
        /* @nimbus pc=800E7F18 word=C1BF0810 op=lfs */
        cpu->pc = 0x800E7F18u;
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
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x810u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800E7F1C: {
        /* @nimbus pc=800E7F1C word=C01F080C op=lfs */
        cpu->pc = 0x800E7F1Cu;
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
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x80Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800E7F20: {
        /* @nimbus pc=800E7F20 word=EC006F7A op=fmadds */
        cpu->pc = 0x800E7F20u;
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
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_29;
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        if (v5) {
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_800E7F24: {
        /* @nimbus pc=800E7F24 word=D01F0810 op=stfs */
        cpu->pc = 0x800E7F24u;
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
        const u32 v2 = (v1 + 0x810u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800E7F28: {
        /* @nimbus pc=800E7F28 word=48000008 op=b */
        cpu->pc = 0x800E7F28u;
        goto n_800E7F30;
    }
    n_800E7F2C: {
        /* @nimbus pc=800E7F2C word=D1BF0810 op=stfs */
        cpu->pc = 0x800E7F2Cu;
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
        const u32 v2 = (v1 + 0x810u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800E7F30: {
        /* @nimbus pc=800E7F30 word=3FA08032 op=addis */
        cpu->pc = 0x800E7F30u;
        n_downcount -= 7;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_29 = v0;
    }
    n_800E7F34: {
        /* @nimbus pc=800E7F34 word=3FC08032 op=addis */
        cpu->pc = 0x800E7F34u;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_30 = v0;
    }
    n_800E7F38: {
        /* @nimbus pc=800E7F38 word=C05E368C op=lfs */
        cpu->pc = 0x800E7F38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v2 = (v1 + 0x368Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_2 = v4;
        cpu->fpr[2] = n_fpr_2;
        n_ps1_2 = v4;
        cpu->ps1[2] = n_ps1_2;
    }
    n_800E7F3C: {
        /* @nimbus pc=800E7F3C word=386D92D4 op=addi */
        cpu->pc = 0x800E7F3Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF92D4u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_800E7F40: {
        /* @nimbus pc=800E7F40 word=C03D3688 op=lfs */
        cpu->pc = 0x800E7F40u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[29] = n_gpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
        cpu->gpr[29] = n_gpr_29;
        const u32 v2 = (v1 + 0x3688u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_800E7F44: {
        /* @nimbus pc=800E7F44 word=C3E10008 op=lfs */
        cpu->pc = 0x800E7F44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_31 = v4;
        cpu->fpr[31] = n_fpr_31;
        n_ps1_31 = v4;
        cpu->ps1[31] = n_ps1_31;
    }
    n_800E7F48: {
        /* @nimbus pc=800E7F48 word=4816C895 op=b */
        cpu->pc = 0x800E7F48u;
        n_lr = 0x800E7F4Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x802547DCu;
        cpu->downcount = n_downcount;
        return;
    }
    n_800E7F4C: {
        /* @nimbus pc=800E7F4C word=C01F0810 op=lfs */
        cpu->pc = 0x800E7F4Cu;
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
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x810u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800E7F50: {
        /* @nimbus pc=800E7F50 word=EC20082A op=fadds */
        cpu->pc = 0x800E7F50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x1u, 0x0u, 0x1u);
    }
    n_800E7F54: {
        /* @nimbus pc=800E7F54 word=480780B9 op=b */
        cpu->pc = 0x800E7F54u;
        n_lr = 0x800E7F58u;
        cpu->lr = n_lr;
        cpu->pc = 0x8016000Cu;
        cpu->downcount = n_downcount;
        return;
    }
    n_800E7F58: {
        /* @nimbus pc=800E7F58 word=C01F0808 op=lfs */
        cpu->pc = 0x800E7F58u;
        n_downcount -= 8;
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
        const u32 v2 = (v1 + 0x808u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800E7F5C: {
        /* @nimbus pc=800E7F5C word=386D92D4 op=addi */
        cpu->pc = 0x800E7F5Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF92D4u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_800E7F60: {
        /* @nimbus pc=800E7F60 word=C3DC0008 op=lfs */
        cpu->pc = 0x800E7F60u;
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
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_30 = v4;
        cpu->fpr[30] = n_fpr_30;
        n_ps1_30 = v4;
        cpu->ps1[30] = n_ps1_30;
    }
    n_800E7F64: {
        /* @nimbus pc=800E7F64 word=EC00F87A op=fmadds */
        cpu->pc = 0x800E7F64u;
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
        const f64 v2 = n_fpr_1;
        const f64 v3 = n_fpr_31;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        if (v5) {
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_800E7F68: {
        /* @nimbus pc=800E7F68 word=C05E368C op=lfs */
        cpu->pc = 0x800E7F68u;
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
        const u32 v2 = (v1 + 0x368Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_2 = v4;
        cpu->fpr[2] = n_fpr_2;
        n_ps1_2 = v4;
        cpu->ps1[2] = n_ps1_2;
    }
    n_800E7F6C: {
        /* @nimbus pc=800E7F6C word=C03D3688 op=lfs */
        cpu->pc = 0x800E7F6Cu;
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
        const u32 v2 = (v1 + 0x3688u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_800E7F70: {
        /* @nimbus pc=800E7F70 word=D0010008 op=stfs */
        cpu->pc = 0x800E7F70u;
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
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800E7F74: {
        /* @nimbus pc=800E7F74 word=4816C869 op=b */
        cpu->pc = 0x800E7F74u;
        n_lr = 0x800E7F78u;
        cpu->lr = n_lr;
        cpu->pc = 0x802547DCu;
        cpu->downcount = n_downcount;
        return;
    }
    n_800E7F78: {
        /* @nimbus pc=800E7F78 word=C01F0810 op=lfs */
        cpu->pc = 0x800E7F78u;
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
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v1 + 0x810u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800E7F7C: {
        /* @nimbus pc=800E7F7C word=EC20082A op=fadds */
        cpu->pc = 0x800E7F7Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fadds(cpu, 0x1u, 0x0u, 0x1u);
    }
    n_800E7F80: {
        /* @nimbus pc=800E7F80 word=4807808D op=b */
        cpu->pc = 0x800E7F80u;
        n_lr = 0x800E7F84u;
        cpu->lr = n_lr;
        cpu->pc = 0x8016000Cu;
        cpu->downcount = n_downcount;
        return;
    }
    n_800E7F84: {
        /* @nimbus pc=800E7F84 word=C01F0808 op=lfs */
        cpu->pc = 0x800E7F84u;
        n_downcount -= 8;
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
        const u32 v2 = (v1 + 0x808u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800E7F88: {
        /* @nimbus pc=800E7F88 word=3D208032 op=addis */
        cpu->pc = 0x800E7F88u;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800E7F8C: {
        /* @nimbus pc=800E7F8C word=C1A93680 op=lfs */
        cpu->pc = 0x800E7F8Cu;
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
        const u32 v2 = (v1 + 0x3680u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_800E7F90: {
        /* @nimbus pc=800E7F90 word=EC00F07A op=fmadds */
        cpu->pc = 0x800E7F90u;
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
        const f64 v2 = n_fpr_1;
        const f64 v3 = n_fpr_30;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_29 = cpu->fpr[29];
        if (v5) {
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_800E7F94: {
        /* @nimbus pc=800E7F94 word=D01C0008 op=stfs */
        cpu->pc = 0x800E7F94u;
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
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_800E7F98: {
        /* @nimbus pc=800E7F98 word=FC1D6800 op=fcmpu */
        cpu->pc = 0x800E7F98u;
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
    n_800E7F9C: {
        /* @nimbus pc=800E7F9C word=4C620382 op=cror */
        cpu->pc = 0x800E7F9Cu;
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
    n_800E7FA0: {
        /* @nimbus pc=800E7FA0 word=4183005C op=bc */
        cpu->pc = 0x800E7FA0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800E7FFC;
        }
    }
    n_800E7FA4: {
        /* @nimbus pc=800E7FA4 word=813F0034 op=lwz */
        cpu->pc = 0x800E7FA4u;
        n_downcount -= 9;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x34u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_800E7FA8: {
        /* @nimbus pc=800E7FA8 word=7F84E378 op=or */
        cpu->pc = 0x800E7FA8u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_800E7FAC: {
        /* @nimbus pc=800E7FAC word=FC20E890 op=fmr */
        cpu->pc = 0x800E7FACu;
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
        const f64 v1 = n_fpr_29;
        n_fpr_1 = v1;
        cpu->fpr[1] = n_fpr_1;
    }
    n_800E7FB0: {
        /* @nimbus pc=800E7FB0 word=A86901C8 op=lha */
        cpu->pc = 0x800E7FB0u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x1C8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_800E7FB4: {
        /* @nimbus pc=800E7FB4 word=800901CC op=lwz */
        cpu->pc = 0x800E7FB4u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x1CCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800E7FB8: {
        /* @nimbus pc=800E7FB8 word=7C7F1A14 op=add */
        cpu->pc = 0x800E7FB8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_800E7FBC: {
        /* @nimbus pc=800E7FBC word=7C0803A6 op=mtspr */
        cpu->pc = 0x800E7FBCu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_800E7FC0: {
        /* @nimbus pc=800E7FC0 word=4E800021 op=bclr */
        cpu->pc = 0x800E7FC0u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x800E7FC4u;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_800E7FC4: {
        /* @nimbus pc=800E7FC4 word=48000038 op=b */
        cpu->pc = 0x800E7FC4u;
        n_downcount -= 1;
        goto n_800E7FFC;
    }
    n_800E7FC8: {
        /* @nimbus pc=800E7FC8 word=3D208032 op=addis */
        cpu->pc = 0x800E7FC8u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_9 = v0;
    }
    n_800E7FCC: {
        /* @nimbus pc=800E7FCC word=C0093680 op=lfs */
        cpu->pc = 0x800E7FCCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x3680u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_800E7FD0: {
        /* @nimbus pc=800E7FD0 word=FC1D0000 op=fcmpu */
        cpu->pc = 0x800E7FD0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[31] = n_gpr_31;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_29;
        cpu->fpr[29] = n_fpr_29;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[31] = n_gpr_31;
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
    n_800E7FD4: {
        /* @nimbus pc=800E7FD4 word=4C620382 op=cror */
        cpu->pc = 0x800E7FD4u;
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
    n_800E7FD8: {
        /* @nimbus pc=800E7FD8 word=41830024 op=bc */
        cpu->pc = 0x800E7FD8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_800E7FFC;
        }
    }
    n_800E7FDC: {
        /* @nimbus pc=800E7FDC word=813F0034 op=lwz */
        cpu->pc = 0x800E7FDCu;
        n_downcount -= 9;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x34u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_800E7FE0: {
        /* @nimbus pc=800E7FE0 word=389F0768 op=addi */
        cpu->pc = 0x800E7FE0u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = (v0 + 0x768u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_800E7FE4: {
        /* @nimbus pc=800E7FE4 word=FC20E890 op=fmr */
        cpu->pc = 0x800E7FE4u;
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
        const f64 v1 = n_fpr_29;
        n_fpr_1 = v1;
        cpu->fpr[1] = n_fpr_1;
    }
    n_800E7FE8: {
        /* @nimbus pc=800E7FE8 word=A86901C8 op=lha */
        cpu->pc = 0x800E7FE8u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x1C8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = ((v2 ^ 0x8000u) - 0x8000u);
    }
    n_800E7FEC: {
        /* @nimbus pc=800E7FEC word=800901CC op=lwz */
        cpu->pc = 0x800E7FECu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x1CCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800E7FF0: {
        /* @nimbus pc=800E7FF0 word=7C7F1A14 op=add */
        cpu->pc = 0x800E7FF0u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_800E7FF4: {
        /* @nimbus pc=800E7FF4 word=7C0803A6 op=mtspr */
        cpu->pc = 0x800E7FF4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_800E7FF8: {
        /* @nimbus pc=800E7FF8 word=4E800021 op=bclr */
        cpu->pc = 0x800E7FF8u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            n_lr = 0x800E7FFCu;
            cpu->lr = n_lr;
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            ((NimbusHandTx *)cpu)->failed = true;
            return;
            n_downcount = cpu->downcount;
            goto n_resume;
        }
    }
    n_800E7FFC: {
        /* @nimbus pc=800E7FFC word=80010044 op=lwz */
        cpu->pc = 0x800E7FFCu;
        n_downcount -= 19;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x44u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_800E8000: {
        /* @nimbus pc=800E8000 word=7C0803A6 op=mtspr */
        cpu->pc = 0x800E8000u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_800E8004: {
        /* @nimbus pc=800E8004 word=BB810018 op=lmw */
        cpu->pc = 0x800E8004u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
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
    n_800E8008: {
        /* @nimbus pc=800E8008 word=CBA10028 op=lfd */
        cpu->pc = 0x800E8008u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_29 = nimbus_f64_from_bits(v3);
        cpu->fpr[29] = n_fpr_29;
    }
    n_800E800C: {
        /* @nimbus pc=800E800C word=CBC10030 op=lfd */
        cpu->pc = 0x800E800Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_30 = nimbus_f64_from_bits(v3);
        cpu->fpr[30] = n_fpr_30;
    }
    n_800E8010: {
        /* @nimbus pc=800E8010 word=CBE10038 op=lfd */
        cpu->pc = 0x800E8010u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->lr = n_lr;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_31 = nimbus_f64_from_bits(v3);
        cpu->fpr[31] = n_fpr_31;
    }
    n_800E8014: {
        /* @nimbus pc=800E8014 word=38210040 op=addi */
        cpu->pc = 0x800E8014u;
        const u32 v0 = n_gpr_1;
        cpu->gpr[1] = n_gpr_1;
        const u32 v1 = (v0 + 0x40u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_800E8018: {
        /* @nimbus pc=800E8018 word=4E800020 op=bclr */
        cpu->pc = 0x800E8018u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x800E801Cu;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x800E7F4Cu:
            n_gpr_31 = cpu->gpr[31];
            goto n_800E7F4C;
        case 0x800E7F58u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_30 = cpu->gpr[30];
            n_gpr_31 = cpu->gpr[31];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_31 = cpu->fpr[31];
            goto n_800E7F58;
        case 0x800E7F78u:
            n_gpr_31 = cpu->gpr[31];
            goto n_800E7F78;
        case 0x800E7F84u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_31 = cpu->gpr[31];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_30 = cpu->fpr[30];
            goto n_800E7F84;
        case 0x800E7FC4u:
            n_gpr_1 = cpu->gpr[1];
            goto n_800E7FC4;
        case 0x800E7FFCu:
            n_gpr_1 = cpu->gpr[1];
            goto n_800E7FFC;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_800E7DC4(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x800E7DC4u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_800E7DC4_base(cpu);
        return;
    }
    nimbus_hand_br_func_800E7DC4(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_800E7DC4_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

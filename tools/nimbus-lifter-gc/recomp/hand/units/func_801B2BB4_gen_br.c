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

/* Nimbus 0.1.0; options f9d31733ddd5cbcdaaa77b5518095efce79880e72f03446ff7bc7f665a0b07d0. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_801B2BB4(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_5 = cpu->gpr[5];
    u32 n_gpr_6 = cpu->gpr[6];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_10 = cpu->gpr[10];
    u32 n_gpr_11 = cpu->gpr[11];
    u32 n_gpr_28 = cpu->gpr[28];
    u32 n_gpr_29 = cpu->gpr[29];
    u32 n_gpr_30 = cpu->gpr[30];
    u32 n_gpr_31 = cpu->gpr[31];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_1 = cpu->fpr[1];
    f64 n_fpr_8 = cpu->fpr[8];
    f64 n_fpr_9 = cpu->fpr[9];
    f64 n_fpr_10 = cpu->fpr[10];
    f64 n_fpr_11 = cpu->fpr[11];
    f64 n_fpr_12 = cpu->fpr[12];
    f64 n_fpr_13 = cpu->fpr[13];
    f64 n_ps1_0 = cpu->ps1[0];
    f64 n_ps1_1 = cpu->ps1[1];
    f64 n_ps1_8 = cpu->ps1[8];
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
    s64 n_downcount = cpu->downcount;
    switch (cpu->pc) {
        case 0x801B2BB4u: goto n_801B2BB4;
        case 0x801B2BB8u: goto n_801B2BB8;
        case 0x801B2BBCu: goto n_801B2BBC;
        case 0x801B2BC0u: goto n_801B2BC0;
        case 0x801B2BC4u: goto n_801B2BC4;
        case 0x801B2BC8u: goto n_801B2BC8;
        case 0x801B2BCCu: goto n_801B2BCC;
        case 0x801B2BD0u: goto n_801B2BD0;
        case 0x801B2BD4u: goto n_801B2BD4;
        case 0x801B2BD8u: goto n_801B2BD8;
        case 0x801B2BDCu: goto n_801B2BDC;
        case 0x801B2BE0u: goto n_801B2BE0;
        case 0x801B2BE4u: goto n_801B2BE4;
        case 0x801B2BE8u: goto n_801B2BE8;
        case 0x801B2BECu: goto n_801B2BEC;
        case 0x801B2BF0u: goto n_801B2BF0;
        case 0x801B2BF4u: goto n_801B2BF4;
        case 0x801B2BF8u: goto n_801B2BF8;
        case 0x801B2BFCu: goto n_801B2BFC;
        case 0x801B2C00u: goto n_801B2C00;
        case 0x801B2C04u: goto n_801B2C04;
        case 0x801B2C08u: goto n_801B2C08;
        case 0x801B2C0Cu: goto n_801B2C0C;
        case 0x801B2C10u: goto n_801B2C10;
        case 0x801B2C14u: goto n_801B2C14;
        case 0x801B2C18u: goto n_801B2C18;
        case 0x801B2C1Cu: goto n_801B2C1C;
        case 0x801B2C20u: goto n_801B2C20;
        case 0x801B2C24u: goto n_801B2C24;
        case 0x801B2C28u: goto n_801B2C28;
        case 0x801B2C2Cu: goto n_801B2C2C;
        case 0x801B2C30u: goto n_801B2C30;
        case 0x801B2C34u: goto n_801B2C34;
        case 0x801B2C38u: goto n_801B2C38;
        case 0x801B2C3Cu: goto n_801B2C3C;
        case 0x801B2C40u: goto n_801B2C40;
        case 0x801B2C44u: goto n_801B2C44;
        case 0x801B2C48u: goto n_801B2C48;
        case 0x801B2C4Cu: goto n_801B2C4C;
        case 0x801B2C50u: goto n_801B2C50;
        case 0x801B2C54u: goto n_801B2C54;
        case 0x801B2C58u: goto n_801B2C58;
        case 0x801B2C5Cu: goto n_801B2C5C;
        case 0x801B2C60u: goto n_801B2C60;
        case 0x801B2C64u: goto n_801B2C64;
        case 0x801B2C68u: goto n_801B2C68;
        case 0x801B2C6Cu: goto n_801B2C6C;
        case 0x801B2C70u: goto n_801B2C70;
        case 0x801B2C74u: goto n_801B2C74;
        case 0x801B2C78u: goto n_801B2C78;
        case 0x801B2C7Cu: goto n_801B2C7C;
        case 0x801B2C80u: goto n_801B2C80;
        case 0x801B2C84u: goto n_801B2C84;
        case 0x801B2C88u: goto n_801B2C88;
        case 0x801B2C8Cu: goto n_801B2C8C;
        case 0x801B2C90u: goto n_801B2C90;
        case 0x801B2C94u: goto n_801B2C94;
        case 0x801B2C98u: goto n_801B2C98;
        case 0x801B2C9Cu: goto n_801B2C9C;
        case 0x801B2CA0u: goto n_801B2CA0;
        case 0x801B2CA4u: goto n_801B2CA4;
        case 0x801B2CA8u: goto n_801B2CA8;
        case 0x801B2CACu: goto n_801B2CAC;
        case 0x801B2CB0u: goto n_801B2CB0;
        case 0x801B2CB4u: goto n_801B2CB4;
        case 0x801B2CB8u: goto n_801B2CB8;
        case 0x801B2CBCu: goto n_801B2CBC;
        case 0x801B2CC0u: goto n_801B2CC0;
        case 0x801B2CC4u: goto n_801B2CC4;
        case 0x801B2CC8u: goto n_801B2CC8;
        case 0x801B2CCCu: goto n_801B2CCC;
        case 0x801B2CD0u: goto n_801B2CD0;
        case 0x801B2CD4u: goto n_801B2CD4;
        case 0x801B2CD8u: goto n_801B2CD8;
        case 0x801B2CDCu: goto n_801B2CDC;
        case 0x801B2CE0u: goto n_801B2CE0;
        case 0x801B2CE4u: goto n_801B2CE4;
        case 0x801B2CE8u: goto n_801B2CE8;
        case 0x801B2CECu: goto n_801B2CEC;
        case 0x801B2CF0u: goto n_801B2CF0;
        case 0x801B2CF4u: goto n_801B2CF4;
        case 0x801B2CF8u: goto n_801B2CF8;
        case 0x801B2CFCu: goto n_801B2CFC;
        case 0x801B2D00u: goto n_801B2D00;
        case 0x801B2D04u: goto n_801B2D04;
        case 0x801B2D08u: goto n_801B2D08;
        case 0x801B2D0Cu: goto n_801B2D0C;
        case 0x801B2D10u: goto n_801B2D10;
        case 0x801B2D14u: goto n_801B2D14;
        case 0x801B2D18u: goto n_801B2D18;
        case 0x801B2D1Cu: goto n_801B2D1C;
        case 0x801B2D20u: goto n_801B2D20;
        case 0x801B2D24u: goto n_801B2D24;
        case 0x801B2D28u: goto n_801B2D28;
        case 0x801B2D2Cu: goto n_801B2D2C;
        case 0x801B2D30u: goto n_801B2D30;
        case 0x801B2D34u: goto n_801B2D34;
        case 0x801B2D38u: goto n_801B2D38;
        case 0x801B2D3Cu: goto n_801B2D3C;
        case 0x801B2D40u: goto n_801B2D40;
        case 0x801B2D44u: goto n_801B2D44;
        case 0x801B2D48u: goto n_801B2D48;
        case 0x801B2D4Cu: goto n_801B2D4C;
        case 0x801B2D50u: goto n_801B2D50;
        case 0x801B2D54u: goto n_801B2D54;
        case 0x801B2D58u: goto n_801B2D58;
        case 0x801B2D5Cu: goto n_801B2D5C;
        case 0x801B2D60u: goto n_801B2D60;
        case 0x801B2D64u: goto n_801B2D64;
        case 0x801B2D68u: goto n_801B2D68;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_801B2BB4: {
        /* @nimbus pc=801B2BB4 word=9421FFC8 op=stwu */
        cpu->pc = 0x801B2BB4u;
        n_downcount -= 39;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFFC8u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_801B2BB8: {
        /* @nimbus pc=801B2BB8 word=7C0802A6 op=mfspr */
        cpu->pc = 0x801B2BB8u;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_801B2BBC: {
        /* @nimbus pc=801B2BBC word=BF810028 op=stmw */
        cpu->pc = 0x801B2BBCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
        const u32 v2 = n_gpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
        const u32 v5 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, (u64)(v5))) return;
    }
    n_801B2BC0: {
        /* @nimbus pc=801B2BC0 word=9001003C op=stw */
        cpu->pc = 0x801B2BC0u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801B2BC4: {
        /* @nimbus pc=801B2BC4 word=7C7F1B78 op=or */
        cpu->pc = 0x801B2BC4u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_31 = v2;
    }
    n_801B2BC8: {
        /* @nimbus pc=801B2BC8 word=7C9E2378 op=or */
        cpu->pc = 0x801B2BC8u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
    }
    n_801B2BCC: {
        /* @nimbus pc=801B2BCC word=C17F0000 op=lfs */
        cpu->pc = 0x801B2BCCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[30] = n_gpr_30;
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801B2BD0: {
        /* @nimbus pc=801B2BD0 word=7CBD2B78 op=or */
        cpu->pc = 0x801B2BD0u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_29 = v2;
    }
    n_801B2BD4: {
        /* @nimbus pc=801B2BD4 word=C19E0000 op=lfs */
        cpu->pc = 0x801B2BD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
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
    n_801B2BD8: {
        /* @nimbus pc=801B2BD8 word=38000000 op=addi */
        cpu->pc = 0x801B2BD8u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_801B2BDC: {
        /* @nimbus pc=801B2BDC word=C15F0004 op=lfs */
        cpu->pc = 0x801B2BDCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801B2BE0: {
        /* @nimbus pc=801B2BE0 word=C1BE0004 op=lfs */
        cpu->pc = 0x801B2BE0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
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
    n_801B2BE4: {
        /* @nimbus pc=801B2BE4 word=ED8C5828 op=fsubs */
        cpu->pc = 0x801B2BE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[0] = n_gpr_0;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[29] = n_gpr_29;
        cpu->gpr[30] = n_gpr_30;
        cpu->gpr[31] = n_gpr_31;
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0xBu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801B2BE8: {
        /* @nimbus pc=801B2BE8 word=C01E0008 op=lfs */
        cpu->pc = 0x801B2BE8u;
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
    n_801B2BEC: {
        /* @nimbus pc=801B2BEC word=FD206210 op=fabs */
        cpu->pc = 0x801B2BECu;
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
    n_801B2BF0: {
        /* @nimbus pc=801B2BF0 word=C17F0008 op=lfs */
        cpu->pc = 0x801B2BF0u;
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
    n_801B2BF4: {
        /* @nimbus pc=801B2BF4 word=EDAD5028 op=fsubs */
        cpu->pc = 0x801B2BF4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_13 = cpu->fpr[13];
    }
    n_801B2BF8: {
        /* @nimbus pc=801B2BF8 word=C11F000C op=lfs */
        cpu->pc = 0x801B2BF8u;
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
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801B2BFC: {
        /* @nimbus pc=801B2BFC word=FD406A10 op=fabs */
        cpu->pc = 0x801B2BFCu;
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
        n_fpr_10 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[10] = n_fpr_10;
    }
    n_801B2C00: {
        /* @nimbus pc=801B2C00 word=EC005828 op=fsubs */
        cpu->pc = 0x801B2C00u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_0 = cpu->fpr[0];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801B2C04: {
        /* @nimbus pc=801B2C04 word=D1A1001C op=stfs */
        cpu->pc = 0x801B2C04u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801B2C08: {
        /* @nimbus pc=801B2C08 word=FDA00210 op=fabs */
        cpu->pc = 0x801B2C08u;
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
        n_fpr_13 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[13] = n_fpr_13;
    }
    n_801B2C0C: {
        /* @nimbus pc=801B2C0C word=D1810018 op=stfs */
        cpu->pc = 0x801B2C0Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801B2C10: {
        /* @nimbus pc=801B2C10 word=D0010020 op=stfs */
        cpu->pc = 0x801B2C10u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801B2C14: {
        /* @nimbus pc=801B2C14 word=FC094000 op=fcmpu */
        cpu->pc = 0x801B2C14u;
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
        const f64 v2 = n_fpr_8;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_10 = cpu->fpr[10];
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
    n_801B2C18: {
        /* @nimbus pc=801B2C18 word=D1210008 op=stfs */
        cpu->pc = 0x801B2C18u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801B2C1C: {
        /* @nimbus pc=801B2C1C word=D141000C op=stfs */
        cpu->pc = 0x801B2C1Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801B2C20: {
        /* @nimbus pc=801B2C20 word=D1A10010 op=stfs */
        cpu->pc = 0x801B2C20u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801B2C24: {
        /* @nimbus pc=801B2C24 word=4181001C op=bc */
        cpu->pc = 0x801B2C24u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_801B2C40;
        }
    }
    n_801B2C28: {
        /* @nimbus pc=801B2C28 word=FC0A4000 op=fcmpu */
        cpu->pc = 0x801B2C28u;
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
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_8;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_8 = cpu->fpr[8];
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
    n_801B2C2C: {
        /* @nimbus pc=801B2C2C word=41810014 op=bc */
        cpu->pc = 0x801B2C2Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_801B2C40;
        }
    }
    n_801B2C30: {
        /* @nimbus pc=801B2C30 word=FF8D4000 op=fcmpu */
        cpu->pc = 0x801B2C30u;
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
        const f64 v1 = n_fpr_13;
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
    n_801B2C34: {
        /* @nimbus pc=801B2C34 word=4FFEE382 op=cror */
        cpu->pc = 0x801B2C34u;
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
    n_801B2C38: {
        /* @nimbus pc=801B2C38 word=7C000026 op=mfcr */
        cpu->pc = 0x801B2C38u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        n_gpr_0 = v0;
    }
    n_801B2C3C: {
        /* @nimbus pc=801B2C3C word=540007FE op=rlwinm */
        cpu->pc = 0x801B2C3Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x1u);
        n_gpr_0 = v1;
    }
    n_801B2C40: {
        /* @nimbus pc=801B2C40 word=C17F0000 op=lfs */
        cpu->pc = 0x801B2C40u;
        n_downcount -= 22;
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
    n_801B2C44: {
        /* @nimbus pc=801B2C44 word=3B800000 op=addi */
        cpu->pc = 0x801B2C44u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_28 = v0;
    }
    n_801B2C48: {
        /* @nimbus pc=801B2C48 word=C19D0000 op=lfs */
        cpu->pc = 0x801B2C48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[28] = n_gpr_28;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_29;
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
    n_801B2C4C: {
        /* @nimbus pc=801B2C4C word=C15F0004 op=lfs */
        cpu->pc = 0x801B2C4Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[28] = n_gpr_28;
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
    n_801B2C50: {
        /* @nimbus pc=801B2C50 word=C1BD0004 op=lfs */
        cpu->pc = 0x801B2C50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[28] = n_gpr_28;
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
    n_801B2C54: {
        /* @nimbus pc=801B2C54 word=ED8C5828 op=fsubs */
        cpu->pc = 0x801B2C54u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[28] = n_gpr_28;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[0] = n_gpr_0;
        cpu->gpr[28] = n_gpr_28;
        cpu->downcount = n_downcount;
        nimbus_ppc_fsubs(cpu, 0xCu, 0xCu, 0xBu);
        n_fpr_12 = cpu->fpr[12];
    }
    n_801B2C58: {
        /* @nimbus pc=801B2C58 word=C01D0008 op=lfs */
        cpu->pc = 0x801B2C58u;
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
    n_801B2C5C: {
        /* @nimbus pc=801B2C5C word=FD206210 op=fabs */
        cpu->pc = 0x801B2C5Cu;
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
    n_801B2C60: {
        /* @nimbus pc=801B2C60 word=C17F0008 op=lfs */
        cpu->pc = 0x801B2C60u;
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
    n_801B2C64: {
        /* @nimbus pc=801B2C64 word=EDAD5028 op=fsubs */
        cpu->pc = 0x801B2C64u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_13 = cpu->fpr[13];
    }
    n_801B2C68: {
        /* @nimbus pc=801B2C68 word=C15F000C op=lfs */
        cpu->pc = 0x801B2C68u;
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
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801B2C6C: {
        /* @nimbus pc=801B2C6C word=FD006A10 op=fabs */
        cpu->pc = 0x801B2C6Cu;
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
        n_fpr_8 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[8] = n_fpr_8;
    }
    n_801B2C70: {
        /* @nimbus pc=801B2C70 word=EC005828 op=fsubs */
        cpu->pc = 0x801B2C70u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_0 = cpu->fpr[0];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801B2C74: {
        /* @nimbus pc=801B2C74 word=D1810018 op=stfs */
        cpu->pc = 0x801B2C74u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801B2C78: {
        /* @nimbus pc=801B2C78 word=FD800210 op=fabs */
        cpu->pc = 0x801B2C78u;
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
        n_fpr_12 = nimbus_f64_from_bits((nimbus_f64_bits(v1) & 0x7FFFFFFFFFFFFFFFull));
        cpu->fpr[12] = n_fpr_12;
    }
    n_801B2C7C: {
        /* @nimbus pc=801B2C7C word=D1A1001C op=stfs */
        cpu->pc = 0x801B2C7Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801B2C80: {
        /* @nimbus pc=801B2C80 word=FC095000 op=fcmpu */
        cpu->pc = 0x801B2C80u;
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
        const f64 v2 = n_fpr_10;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_10 = cpu->fpr[10];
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
    n_801B2C84: {
        /* @nimbus pc=801B2C84 word=D0010020 op=stfs */
        cpu->pc = 0x801B2C84u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801B2C88: {
        /* @nimbus pc=801B2C88 word=D1210008 op=stfs */
        cpu->pc = 0x801B2C88u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801B2C8C: {
        /* @nimbus pc=801B2C8C word=D101000C op=stfs */
        cpu->pc = 0x801B2C8Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801B2C90: {
        /* @nimbus pc=801B2C90 word=D1810010 op=stfs */
        cpu->pc = 0x801B2C90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_801B2C94: {
        /* @nimbus pc=801B2C94 word=4181001C op=bc */
        cpu->pc = 0x801B2C94u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_801B2CB0;
        }
    }
    n_801B2C98: {
        /* @nimbus pc=801B2C98 word=FC085000 op=fcmpu */
        cpu->pc = 0x801B2C98u;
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
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_10;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_10 = cpu->fpr[10];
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
    n_801B2C9C: {
        /* @nimbus pc=801B2C9C word=41810014 op=bc */
        cpu->pc = 0x801B2C9Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_801B2CB0;
        }
    }
    n_801B2CA0: {
        /* @nimbus pc=801B2CA0 word=FF8C5000 op=fcmpu */
        cpu->pc = 0x801B2CA0u;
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
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_10;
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
    n_801B2CA4: {
        /* @nimbus pc=801B2CA4 word=4FFEE382 op=cror */
        cpu->pc = 0x801B2CA4u;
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
    n_801B2CA8: {
        /* @nimbus pc=801B2CA8 word=7F800026 op=mfcr */
        cpu->pc = 0x801B2CA8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        n_gpr_28 = v0;
    }
    n_801B2CAC: {
        /* @nimbus pc=801B2CAC word=579C07FE op=rlwinm */
        cpu->pc = 0x801B2CACu;
        const u32 v0 = n_gpr_28;
        cpu->gpr[28] = n_gpr_28;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x1u);
        n_gpr_28 = v1;
    }
    n_801B2CB0: {
        /* @nimbus pc=801B2CB0 word=2C000000 op=cmpi */
        cpu->pc = 0x801B2CB0u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801B2CB4: {
        /* @nimbus pc=801B2CB4 word=41820010 op=bc */
        cpu->pc = 0x801B2CB4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[28] = n_gpr_28;
            goto n_801B2CC4;
        }
    }
    n_801B2CB8: {
        /* @nimbus pc=801B2CB8 word=2C1C0000 op=cmpi */
        cpu->pc = 0x801B2CB8u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_28;
        cpu->gpr[28] = n_gpr_28;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801B2CBC: {
        /* @nimbus pc=801B2CBC word=4182004C op=bc */
        cpu->pc = 0x801B2CBCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801B2D08;
        } else {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        }
    }
    n_801B2CC0: {
        /* @nimbus pc=801B2CC0 word=48000094 op=b */
        cpu->pc = 0x801B2CC0u;
        n_downcount -= 1;
        goto n_801B2D54;
    }
    n_801B2CC4: {
        /* @nimbus pc=801B2CC4 word=3D208034 op=addis */
        cpu->pc = 0x801B2CC4u;
        n_downcount -= 7;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801B2CC8: {
        /* @nimbus pc=801B2CC8 word=7FE3FB78 op=or */
        cpu->pc = 0x801B2CC8u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801B2CCC: {
        /* @nimbus pc=801B2CCC word=C02917F0 op=lfs */
        cpu->pc = 0x801B2CCCu;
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
        const u32 v2 = (v1 + 0x17F0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_801B2CD0: {
        /* @nimbus pc=801B2CD0 word=7FC4F378 op=or */
        cpu->pc = 0x801B2CD0u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v0 | v1);
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_801B2CD4: {
        /* @nimbus pc=801B2CD4 word=7FA5EB78 op=or */
        cpu->pc = 0x801B2CD4u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_5 = v2;
        cpu->gpr[5] = n_gpr_5;
    }
    n_801B2CD8: {
        /* @nimbus pc=801B2CD8 word=38C10008 op=addi */
        cpu->pc = 0x801B2CD8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_801B2CDC: {
        /* @nimbus pc=801B2CDC word=48000091 op=b */
        cpu->pc = 0x801B2CDCu;
        n_lr = 0x801B2CE0u;
        cpu->lr = n_lr;
        cpu->pc = 0x801B2D6Cu;
        cpu->downcount = n_downcount;
        return;
    }
    n_801B2CE0: {
        /* @nimbus pc=801B2CE0 word=2C030000 op=cmpi */
        cpu->pc = 0x801B2CE0u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801B2CE4: {
        /* @nimbus pc=801B2CE4 word=4182004C op=bc */
        cpu->pc = 0x801B2CE4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801B2D30;
        }
    }
    n_801B2CE8: {
        /* @nimbus pc=801B2CE8 word=39210008 op=addi */
        cpu->pc = 0x801B2CE8u;
        n_downcount -= 8;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_9 = v1;
    }
    n_801B2CEC: {
        /* @nimbus pc=801B2CEC word=81610008 op=lwz */
        cpu->pc = 0x801B2CECu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801B2CF0: {
        /* @nimbus pc=801B2CF0 word=81490008 op=lwz */
        cpu->pc = 0x801B2CF0u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_801B2CF4: {
        /* @nimbus pc=801B2CF4 word=2C1C0000 op=cmpi */
        cpu->pc = 0x801B2CF4u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801B2CF8: {
        /* @nimbus pc=801B2CF8 word=80090004 op=lwz */
        cpu->pc = 0x801B2CF8u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801B2CFC: {
        /* @nimbus pc=801B2CFC word=917E0000 op=stw */
        cpu->pc = 0x801B2CFCu;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801B2D00: {
        /* @nimbus pc=801B2D00 word=901E0004 op=stw */
        cpu->pc = 0x801B2D00u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801B2D04: {
        /* @nimbus pc=801B2D04 word=915E0008 op=stw */
        cpu->pc = 0x801B2D04u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801B2D08: {
        /* @nimbus pc=801B2D08 word=4082004C op=bc */
        cpu->pc = 0x801B2D08u;
        n_downcount -= 1;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_801B2D54;
        }
    }
    n_801B2D0C: {
        /* @nimbus pc=801B2D0C word=3D208034 op=addis */
        cpu->pc = 0x801B2D0Cu;
        n_downcount -= 7;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801B2D10: {
        /* @nimbus pc=801B2D10 word=7FE3FB78 op=or */
        cpu->pc = 0x801B2D10u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801B2D14: {
        /* @nimbus pc=801B2D14 word=C02917F0 op=lfs */
        cpu->pc = 0x801B2D14u;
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
        const u32 v2 = (v1 + 0x17F0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_801B2D18: {
        /* @nimbus pc=801B2D18 word=7FC4F378 op=or */
        cpu->pc = 0x801B2D18u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v0 | v1);
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_801B2D1C: {
        /* @nimbus pc=801B2D1C word=7FA5EB78 op=or */
        cpu->pc = 0x801B2D1Cu;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_5 = v2;
        cpu->gpr[5] = n_gpr_5;
    }
    n_801B2D20: {
        /* @nimbus pc=801B2D20 word=38C10008 op=addi */
        cpu->pc = 0x801B2D20u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_801B2D24: {
        /* @nimbus pc=801B2D24 word=480003D1 op=b */
        cpu->pc = 0x801B2D24u;
        n_lr = 0x801B2D28u;
        cpu->lr = n_lr;
        cpu->pc = 0x801B30F4u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801B2D28: {
        /* @nimbus pc=801B2D28 word=2C030000 op=cmpi */
        cpu->pc = 0x801B2D28u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801B2D2C: {
        /* @nimbus pc=801B2D2C word=4082000C op=bc */
        cpu->pc = 0x801B2D2Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_801B2D38;
        }
    }
    n_801B2D30: {
        /* @nimbus pc=801B2D30 word=38600000 op=addi */
        cpu->pc = 0x801B2D30u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801B2D34: {
        /* @nimbus pc=801B2D34 word=48000024 op=b */
        cpu->pc = 0x801B2D34u;
        goto n_801B2D58;
    }
    n_801B2D38: {
        /* @nimbus pc=801B2D38 word=39210008 op=addi */
        cpu->pc = 0x801B2D38u;
        n_downcount -= 7;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_9 = v1;
    }
    n_801B2D3C: {
        /* @nimbus pc=801B2D3C word=81410008 op=lwz */
        cpu->pc = 0x801B2D3Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_801B2D40: {
        /* @nimbus pc=801B2D40 word=80090008 op=lwz */
        cpu->pc = 0x801B2D40u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801B2D44: {
        /* @nimbus pc=801B2D44 word=81690004 op=lwz */
        cpu->pc = 0x801B2D44u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801B2D48: {
        /* @nimbus pc=801B2D48 word=901D0008 op=stw */
        cpu->pc = 0x801B2D48u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801B2D4C: {
        /* @nimbus pc=801B2D4C word=915D0000 op=stw */
        cpu->pc = 0x801B2D4Cu;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801B2D50: {
        /* @nimbus pc=801B2D50 word=917D0004 op=stw */
        cpu->pc = 0x801B2D50u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801B2D54: {
        /* @nimbus pc=801B2D54 word=38600001 op=addi */
        cpu->pc = 0x801B2D54u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801B2D58: {
        /* @nimbus pc=801B2D58 word=8001003C op=lwz */
        cpu->pc = 0x801B2D58u;
        n_downcount -= 16;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801B2D5C: {
        /* @nimbus pc=801B2D5C word=7C0803A6 op=mtspr */
        cpu->pc = 0x801B2D5Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_801B2D60: {
        /* @nimbus pc=801B2D60 word=BB810028 op=lmw */
        cpu->pc = 0x801B2D60u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x28u);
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
    n_801B2D64: {
        /* @nimbus pc=801B2D64 word=38210038 op=addi */
        cpu->pc = 0x801B2D64u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x38u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_801B2D68: {
        /* @nimbus pc=801B2D68 word=4E800020 op=bclr */
        cpu->pc = 0x801B2D68u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x801B2D6Cu;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x801B2CE0u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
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
            goto n_801B2CE0;
        case 0x801B2D28u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
            n_gpr_29 = cpu->gpr[29];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_801B2D28;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_801B2BB4(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x801B2BB4u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801B2BB4_base(cpu);
        return;
    }
    nimbus_hand_br_func_801B2BB4(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801B2BB4_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

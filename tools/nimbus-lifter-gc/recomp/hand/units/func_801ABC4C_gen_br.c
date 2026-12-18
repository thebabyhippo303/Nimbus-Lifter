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

/* Nimbus 0.1.0; options f761baa22822268541e73b99c8866686e47e86b534f64a50991b16c919ef3a8f. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_801ABC4C(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_8 = cpu->gpr[8];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_10 = cpu->gpr[10];
    u32 n_gpr_11 = cpu->gpr[11];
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
    f64 n_ps1_14 = cpu->ps1[14];
    f64 n_ps1_15 = cpu->ps1[15];
    f64 n_ps1_19 = cpu->ps1[19];
    f64 n_ps1_21 = cpu->ps1[21];
    f64 n_ps1_22 = cpu->ps1[22];
    f64 n_ps1_23 = cpu->ps1[23];
    f64 n_ps1_26 = cpu->ps1[26];
    f64 n_ps1_27 = cpu->ps1[27];
    f64 n_ps1_28 = cpu->ps1[28];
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
    u32 n_xer_ca = ((cpu->xer >> 29) & 1u);
    u32 n_lr = cpu->lr;
    s64 n_downcount = cpu->downcount;
    switch (cpu->pc) {
        case 0x801ABC4Cu: goto n_801ABC4C;
        case 0x801ABC50u: goto n_801ABC50;
        case 0x801ABC54u: goto n_801ABC54;
        case 0x801ABC58u: goto n_801ABC58;
        case 0x801ABC5Cu: goto n_801ABC5C;
        case 0x801ABC60u: goto n_801ABC60;
        case 0x801ABC64u: goto n_801ABC64;
        case 0x801ABC68u: goto n_801ABC68;
        case 0x801ABC6Cu: goto n_801ABC6C;
        case 0x801ABC70u: goto n_801ABC70;
        case 0x801ABC74u: goto n_801ABC74;
        case 0x801ABC78u: goto n_801ABC78;
        case 0x801ABC7Cu: goto n_801ABC7C;
        case 0x801ABC80u: goto n_801ABC80;
        case 0x801ABC84u: goto n_801ABC84;
        case 0x801ABC88u: goto n_801ABC88;
        case 0x801ABC8Cu: goto n_801ABC8C;
        case 0x801ABC90u: goto n_801ABC90;
        case 0x801ABC94u: goto n_801ABC94;
        case 0x801ABC98u: goto n_801ABC98;
        case 0x801ABC9Cu: goto n_801ABC9C;
        case 0x801ABCA0u: goto n_801ABCA0;
        case 0x801ABCA4u: goto n_801ABCA4;
        case 0x801ABCA8u: goto n_801ABCA8;
        case 0x801ABCACu: goto n_801ABCAC;
        case 0x801ABCB0u: goto n_801ABCB0;
        case 0x801ABCB4u: goto n_801ABCB4;
        case 0x801ABCB8u: goto n_801ABCB8;
        case 0x801ABCBCu: goto n_801ABCBC;
        case 0x801ABCC0u: goto n_801ABCC0;
        case 0x801ABCC4u: goto n_801ABCC4;
        case 0x801ABCC8u: goto n_801ABCC8;
        case 0x801ABCCCu: goto n_801ABCCC;
        case 0x801ABCD0u: goto n_801ABCD0;
        case 0x801ABCD4u: goto n_801ABCD4;
        case 0x801ABCD8u: goto n_801ABCD8;
        case 0x801ABCDCu: goto n_801ABCDC;
        case 0x801ABCE0u: goto n_801ABCE0;
        case 0x801ABCE4u: goto n_801ABCE4;
        case 0x801ABCE8u: goto n_801ABCE8;
        case 0x801ABCECu: goto n_801ABCEC;
        case 0x801ABCF0u: goto n_801ABCF0;
        case 0x801ABCF4u: goto n_801ABCF4;
        case 0x801ABCF8u: goto n_801ABCF8;
        case 0x801ABCFCu: goto n_801ABCFC;
        case 0x801ABD00u: goto n_801ABD00;
        case 0x801ABD04u: goto n_801ABD04;
        case 0x801ABD08u: goto n_801ABD08;
        case 0x801ABD0Cu: goto n_801ABD0C;
        case 0x801ABD10u: goto n_801ABD10;
        case 0x801ABD14u: goto n_801ABD14;
        case 0x801ABD18u: goto n_801ABD18;
        case 0x801ABD1Cu: goto n_801ABD1C;
        case 0x801ABD20u: goto n_801ABD20;
        case 0x801ABD24u: goto n_801ABD24;
        case 0x801ABD28u: goto n_801ABD28;
        case 0x801ABD2Cu: goto n_801ABD2C;
        case 0x801ABD30u: goto n_801ABD30;
        case 0x801ABD34u: goto n_801ABD34;
        case 0x801ABD38u: goto n_801ABD38;
        case 0x801ABD3Cu: goto n_801ABD3C;
        case 0x801ABD40u: goto n_801ABD40;
        case 0x801ABD44u: goto n_801ABD44;
        case 0x801ABD48u: goto n_801ABD48;
        case 0x801ABD4Cu: goto n_801ABD4C;
        case 0x801ABD50u: goto n_801ABD50;
        case 0x801ABD54u: goto n_801ABD54;
        case 0x801ABD58u: goto n_801ABD58;
        case 0x801ABD5Cu: goto n_801ABD5C;
        case 0x801ABD60u: goto n_801ABD60;
        case 0x801ABD64u: goto n_801ABD64;
        case 0x801ABD68u: goto n_801ABD68;
        case 0x801ABD6Cu: goto n_801ABD6C;
        case 0x801ABD70u: goto n_801ABD70;
        case 0x801ABD74u: goto n_801ABD74;
        case 0x801ABD78u: goto n_801ABD78;
        case 0x801ABD7Cu: goto n_801ABD7C;
        case 0x801ABD80u: goto n_801ABD80;
        case 0x801ABD84u: goto n_801ABD84;
        case 0x801ABD88u: goto n_801ABD88;
        case 0x801ABD8Cu: goto n_801ABD8C;
        case 0x801ABD90u: goto n_801ABD90;
        case 0x801ABD94u: goto n_801ABD94;
        case 0x801ABD98u: goto n_801ABD98;
        case 0x801ABD9Cu: goto n_801ABD9C;
        case 0x801ABDA0u: goto n_801ABDA0;
        case 0x801ABDA4u: goto n_801ABDA4;
        case 0x801ABDA8u: goto n_801ABDA8;
        case 0x801ABDACu: goto n_801ABDAC;
        case 0x801ABDB0u: goto n_801ABDB0;
        case 0x801ABDB4u: goto n_801ABDB4;
        case 0x801ABDB8u: goto n_801ABDB8;
        case 0x801ABDBCu: goto n_801ABDBC;
        case 0x801ABDC0u: goto n_801ABDC0;
        case 0x801ABDC4u: goto n_801ABDC4;
        case 0x801ABDC8u: goto n_801ABDC8;
        case 0x801ABDCCu: goto n_801ABDCC;
        case 0x801ABDD0u: goto n_801ABDD0;
        case 0x801ABDD4u: goto n_801ABDD4;
        case 0x801ABDD8u: goto n_801ABDD8;
        case 0x801ABDDCu: goto n_801ABDDC;
        case 0x801ABDE0u: goto n_801ABDE0;
        case 0x801ABDE4u: goto n_801ABDE4;
        case 0x801ABDE8u: goto n_801ABDE8;
        case 0x801ABDECu: goto n_801ABDEC;
        case 0x801ABDF0u: goto n_801ABDF0;
        case 0x801ABDF4u: goto n_801ABDF4;
        case 0x801ABDF8u: goto n_801ABDF8;
        case 0x801ABDFCu: goto n_801ABDFC;
        case 0x801ABE00u: goto n_801ABE00;
        case 0x801ABE04u: goto n_801ABE04;
        case 0x801ABE08u: goto n_801ABE08;
        case 0x801ABE0Cu: goto n_801ABE0C;
        case 0x801ABE10u: goto n_801ABE10;
        case 0x801ABE14u: goto n_801ABE14;
        case 0x801ABE18u: goto n_801ABE18;
        case 0x801ABE1Cu: goto n_801ABE1C;
        case 0x801ABE20u: goto n_801ABE20;
        case 0x801ABE24u: goto n_801ABE24;
        case 0x801ABE28u: goto n_801ABE28;
        case 0x801ABE2Cu: goto n_801ABE2C;
        case 0x801ABE30u: goto n_801ABE30;
        case 0x801ABE34u: goto n_801ABE34;
        case 0x801ABE38u: goto n_801ABE38;
        case 0x801ABE3Cu: goto n_801ABE3C;
        case 0x801ABE40u: goto n_801ABE40;
        case 0x801ABE44u: goto n_801ABE44;
        case 0x801ABE48u: goto n_801ABE48;
        case 0x801ABE4Cu: goto n_801ABE4C;
        case 0x801ABE50u: goto n_801ABE50;
        case 0x801ABE54u: goto n_801ABE54;
        case 0x801ABE58u: goto n_801ABE58;
        case 0x801ABE5Cu: goto n_801ABE5C;
        case 0x801ABE60u: goto n_801ABE60;
        case 0x801ABE64u: goto n_801ABE64;
        case 0x801ABE68u: goto n_801ABE68;
        case 0x801ABE6Cu: goto n_801ABE6C;
        case 0x801ABE70u: goto n_801ABE70;
        case 0x801ABE74u: goto n_801ABE74;
        case 0x801ABE78u: goto n_801ABE78;
        case 0x801ABE7Cu: goto n_801ABE7C;
        case 0x801ABE80u: goto n_801ABE80;
        case 0x801ABE84u: goto n_801ABE84;
        case 0x801ABE88u: goto n_801ABE88;
        case 0x801ABE8Cu: goto n_801ABE8C;
        case 0x801ABE90u: goto n_801ABE90;
        case 0x801ABE94u: goto n_801ABE94;
        case 0x801ABE98u: goto n_801ABE98;
        case 0x801ABE9Cu: goto n_801ABE9C;
        case 0x801ABEA0u: goto n_801ABEA0;
        case 0x801ABEA4u: goto n_801ABEA4;
        case 0x801ABEA8u: goto n_801ABEA8;
        case 0x801ABEACu: goto n_801ABEAC;
        case 0x801ABEB0u: goto n_801ABEB0;
        case 0x801ABEB4u: goto n_801ABEB4;
        case 0x801ABEB8u: goto n_801ABEB8;
        case 0x801ABEBCu: goto n_801ABEBC;
        case 0x801ABEC0u: goto n_801ABEC0;
        case 0x801ABEC4u: goto n_801ABEC4;
        case 0x801ABEC8u: goto n_801ABEC8;
        case 0x801ABECCu: goto n_801ABECC;
        case 0x801ABED0u: goto n_801ABED0;
        case 0x801ABED4u: goto n_801ABED4;
        case 0x801ABED8u: goto n_801ABED8;
        case 0x801ABEDCu: goto n_801ABEDC;
        case 0x801ABEE0u: goto n_801ABEE0;
        case 0x801ABEE4u: goto n_801ABEE4;
        case 0x801ABEE8u: goto n_801ABEE8;
        case 0x801ABEECu: goto n_801ABEEC;
        case 0x801ABEF0u: goto n_801ABEF0;
        case 0x801ABEF4u: goto n_801ABEF4;
        case 0x801ABEF8u: goto n_801ABEF8;
        case 0x801ABEFCu: goto n_801ABEFC;
        case 0x801ABF00u: goto n_801ABF00;
        case 0x801ABF04u: goto n_801ABF04;
        case 0x801ABF08u: goto n_801ABF08;
        case 0x801ABF0Cu: goto n_801ABF0C;
        case 0x801ABF10u: goto n_801ABF10;
        case 0x801ABF14u: goto n_801ABF14;
        case 0x801ABF18u: goto n_801ABF18;
        case 0x801ABF1Cu: goto n_801ABF1C;
        case 0x801ABF20u: goto n_801ABF20;
        case 0x801ABF24u: goto n_801ABF24;
        case 0x801ABF28u: goto n_801ABF28;
        case 0x801ABF2Cu: goto n_801ABF2C;
        case 0x801ABF30u: goto n_801ABF30;
        case 0x801ABF34u: goto n_801ABF34;
        case 0x801ABF38u: goto n_801ABF38;
        case 0x801ABF3Cu: goto n_801ABF3C;
        case 0x801ABF40u: goto n_801ABF40;
        case 0x801ABF44u: goto n_801ABF44;
        case 0x801ABF48u: goto n_801ABF48;
        case 0x801ABF4Cu: goto n_801ABF4C;
        case 0x801ABF50u: goto n_801ABF50;
        case 0x801ABF54u: goto n_801ABF54;
        case 0x801ABF58u: goto n_801ABF58;
        case 0x801ABF5Cu: goto n_801ABF5C;
        case 0x801ABF60u: goto n_801ABF60;
        case 0x801ABF64u: goto n_801ABF64;
        case 0x801ABF68u: goto n_801ABF68;
        case 0x801ABF6Cu: goto n_801ABF6C;
        case 0x801ABF70u: goto n_801ABF70;
        case 0x801ABF74u: goto n_801ABF74;
        case 0x801ABF78u: goto n_801ABF78;
        case 0x801ABF7Cu: goto n_801ABF7C;
        case 0x801ABF80u: goto n_801ABF80;
        case 0x801ABF84u: goto n_801ABF84;
        case 0x801ABF88u: goto n_801ABF88;
        case 0x801ABF8Cu: goto n_801ABF8C;
        case 0x801ABF90u: goto n_801ABF90;
        case 0x801ABF94u: goto n_801ABF94;
        case 0x801ABF98u: goto n_801ABF98;
        case 0x801ABF9Cu: goto n_801ABF9C;
        case 0x801ABFA0u: goto n_801ABFA0;
        case 0x801ABFA4u: goto n_801ABFA4;
        case 0x801ABFA8u: goto n_801ABFA8;
        case 0x801ABFACu: goto n_801ABFAC;
        case 0x801ABFB0u: goto n_801ABFB0;
        case 0x801ABFB4u: goto n_801ABFB4;
        case 0x801ABFB8u: goto n_801ABFB8;
        case 0x801ABFBCu: goto n_801ABFBC;
        case 0x801ABFC0u: goto n_801ABFC0;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_801ABC4C: {
        /* @nimbus pc=801ABC4C word=9421FF00 op=stwu */
        cpu->pc = 0x801ABC4Cu;
        n_downcount -= 59;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFF00u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_801ABC50: {
        /* @nimbus pc=801ABC50 word=D9C10070 op=stfd */
        cpu->pc = 0x801ABC50u;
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
        const u32 v2 = (v1 + 0x70u);
        const f64 v3 = n_fpr_14;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC54: {
        /* @nimbus pc=801ABC54 word=D9E10078 op=stfd */
        cpu->pc = 0x801ABC54u;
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
        const u32 v2 = (v1 + 0x78u);
        const f64 v3 = n_fpr_15;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC58: {
        /* @nimbus pc=801ABC58 word=DA010080 op=stfd */
        cpu->pc = 0x801ABC58u;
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
        const u32 v2 = (v1 + 0x80u);
        const f64 v3 = n_fpr_16;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC5C: {
        /* @nimbus pc=801ABC5C word=DA210088 op=stfd */
        cpu->pc = 0x801ABC5Cu;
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
        const u32 v2 = (v1 + 0x88u);
        const f64 v3 = n_fpr_17;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC60: {
        /* @nimbus pc=801ABC60 word=DA410090 op=stfd */
        cpu->pc = 0x801ABC60u;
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
        const u32 v2 = (v1 + 0x90u);
        const f64 v3 = n_fpr_18;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC64: {
        /* @nimbus pc=801ABC64 word=DA610098 op=stfd */
        cpu->pc = 0x801ABC64u;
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
        const u32 v2 = (v1 + 0x98u);
        const f64 v3 = n_fpr_19;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC68: {
        /* @nimbus pc=801ABC68 word=DA8100A0 op=stfd */
        cpu->pc = 0x801ABC68u;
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
        const u32 v2 = (v1 + 0xA0u);
        const f64 v3 = n_fpr_20;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC6C: {
        /* @nimbus pc=801ABC6C word=DAA100A8 op=stfd */
        cpu->pc = 0x801ABC6Cu;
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
        const u32 v2 = (v1 + 0xA8u);
        const f64 v3 = n_fpr_21;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC70: {
        /* @nimbus pc=801ABC70 word=DAC100B0 op=stfd */
        cpu->pc = 0x801ABC70u;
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
        const u32 v2 = (v1 + 0xB0u);
        const f64 v3 = n_fpr_22;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC74: {
        /* @nimbus pc=801ABC74 word=DAE100B8 op=stfd */
        cpu->pc = 0x801ABC74u;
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
        const u32 v2 = (v1 + 0xB8u);
        const f64 v3 = n_fpr_23;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC78: {
        /* @nimbus pc=801ABC78 word=DB0100C0 op=stfd */
        cpu->pc = 0x801ABC78u;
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
        const u32 v2 = (v1 + 0xC0u);
        const f64 v3 = n_fpr_24;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC7C: {
        /* @nimbus pc=801ABC7C word=DB2100C8 op=stfd */
        cpu->pc = 0x801ABC7Cu;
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
        const u32 v2 = (v1 + 0xC8u);
        const f64 v3 = n_fpr_25;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC80: {
        /* @nimbus pc=801ABC80 word=DB4100D0 op=stfd */
        cpu->pc = 0x801ABC80u;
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
        const u32 v2 = (v1 + 0xD0u);
        const f64 v3 = n_fpr_26;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC84: {
        /* @nimbus pc=801ABC84 word=DB6100D8 op=stfd */
        cpu->pc = 0x801ABC84u;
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
        const u32 v2 = (v1 + 0xD8u);
        const f64 v3 = n_fpr_27;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC88: {
        /* @nimbus pc=801ABC88 word=DB8100E0 op=stfd */
        cpu->pc = 0x801ABC88u;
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
        const u32 v2 = (v1 + 0xE0u);
        const f64 v3 = n_fpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC8C: {
        /* @nimbus pc=801ABC8C word=DBA100E8 op=stfd */
        cpu->pc = 0x801ABC8Cu;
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
        const u32 v2 = (v1 + 0xE8u);
        const f64 v3 = n_fpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC90: {
        /* @nimbus pc=801ABC90 word=DBC100F0 op=stfd */
        cpu->pc = 0x801ABC90u;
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
        const u32 v2 = (v1 + 0xF0u);
        const f64 v3 = n_fpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC94: {
        /* @nimbus pc=801ABC94 word=DBE100F8 op=stfd */
        cpu->pc = 0x801ABC94u;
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
        const u32 v2 = (v1 + 0xF8u);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801ABC98: {
        /* @nimbus pc=801ABC98 word=7C681B78 op=or */
        cpu->pc = 0x801ABC98u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_8 = v2;
    }
    n_801ABC9C: {
        /* @nimbus pc=801ABC9C word=39210008 op=addi */
        cpu->pc = 0x801ABC9Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_9 = v1;
    }
    n_801ABCA0: {
        /* @nimbus pc=801ABCA0 word=C1A80018 op=lfs */
        cpu->pc = 0x801ABCA0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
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
    n_801ABCA4: {
        /* @nimbus pc=801ABCA4 word=3D608034 op=addis */
        cpu->pc = 0x801ABCA4u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_11 = v0;
    }
    n_801ABCA8: {
        /* @nimbus pc=801ABCA8 word=C1680020 op=lfs */
        cpu->pc = 0x801ABCA8u;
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
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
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
    n_801ABCAC: {
        /* @nimbus pc=801ABCAC word=7D2A4B78 op=or */
        cpu->pc = 0x801ABCACu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_801ABCB0: {
        /* @nimbus pc=801ABCB0 word=C0680000 op=lfs */
        cpu->pc = 0x801ABCB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_3 = v4;
        cpu->fpr[3] = n_fpr_3;
        n_ps1_3 = v4;
        cpu->ps1[3] = n_ps1_3;
    }
    n_801ABCB4: {
        /* @nimbus pc=801ABCB4 word=C0C80010 op=lfs */
        cpu->pc = 0x801ABCB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        cpu->fpr[6] = n_fpr_6;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801ABCB8: {
        /* @nimbus pc=801ABCB8 word=EC0B0372 op=fmuls */
        cpu->pc = 0x801ABCB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[8] = n_gpr_8;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0xBu, 0xDu);
    }
    n_801ABCBC: {
        /* @nimbus pc=801ABCBC word=C1080014 op=lfs */
        cpu->pc = 0x801ABCBCu;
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
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801ABCC0: {
        /* @nimbus pc=801ABCC0 word=C1480024 op=lfs */
        cpu->pc = 0x801ABCC0u;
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
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801ABCC4: {
        /* @nimbus pc=801ABCC4 word=C1280028 op=lfs */
        cpu->pc = 0x801ABCC4u;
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
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801ABCC8: {
        /* @nimbus pc=801ABCC8 word=ECAB0232 op=fmuls */
        cpu->pc = 0x801ABCC8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x5u, 0xBu, 0x8u);
    }
    n_801ABCCC: {
        /* @nimbus pc=801ABCCC word=C1880004 op=lfs */
        cpu->pc = 0x801ABCCCu;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801ABCD0: {
        /* @nimbus pc=801ABCD0 word=ECEA0372 op=fmuls */
        cpu->pc = 0x801ABCD0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x7u, 0xAu, 0xDu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_6 = cpu->fpr[6];
        n_fpr_9 = cpu->fpr[9];
    }
    n_801ABCD4: {
        /* @nimbus pc=801ABCD4 word=C0880008 op=lfs */
        cpu->pc = 0x801ABCD4u;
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
        n_fpr_4 = v4;
        cpu->fpr[4] = n_fpr_4;
        n_ps1_4 = v4;
        cpu->ps1[4] = n_ps1_4;
    }
    n_801ABCD8: {
        /* @nimbus pc=801ABCD8 word=EC060278 op=fmsubs */
        cpu->pc = 0x801ABCD8u;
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
        const f64 v2 = n_fpr_9;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_3 = cpu->fpr[3];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
        if (v5) {
            n_fpr_0 = v4;
            cpu->fpr[0] = n_fpr_0;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801ABCDC: {
        /* @nimbus pc=801ABCDC word=D0610008 op=stfs */
        cpu->pc = 0x801ABCDCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_3;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABCE0: {
        /* @nimbus pc=801ABCE0 word=ECE83A78 op=fmsubs */
        cpu->pc = 0x801ABCE0u;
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
        const f64 v2 = n_fpr_9;
        const f64 v3 = n_fpr_7;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_12 = cpu->fpr[12];
        if (v5) {
            n_fpr_7 = v4;
            cpu->fpr[7] = n_fpr_7;
            n_ps1_7 = v4;
            cpu->ps1[7] = n_ps1_7;
        }
    }
    n_801ABCE4: {
        /* @nimbus pc=801ABCE4 word=D1890004 op=stfs */
        cpu->pc = 0x801ABCE4u;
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABCE8: {
        /* @nimbus pc=801ABCE8 word=D0C9000C op=stfs */
        cpu->pc = 0x801ABCE8u;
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
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_6;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABCEC: {
        /* @nimbus pc=801ABCEC word=ED8C0032 op=fmuls */
        cpu->pc = 0x801ABCECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_5 = cpu->fpr[5];
        n_fpr_6 = cpu->fpr[6];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801ABCF0: {
        /* @nimbus pc=801ABCF0 word=D1A90014 op=stfs */
        cpu->pc = 0x801ABCF0u;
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
        const u32 v2 = (v1 + 0x14u);
        const f64 v3 = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABCF4: {
        /* @nimbus pc=801ABCF4 word=ECC62AB8 op=fmsubs */
        cpu->pc = 0x801ABCF4u;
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
        const f64 v2 = n_fpr_10;
        const f64 v3 = n_fpr_5;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_4 = cpu->fpr[4];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        if (v5) {
            n_fpr_6 = v4;
            cpu->fpr[6] = n_fpr_6;
            n_ps1_6 = v4;
            cpu->ps1[6] = n_ps1_6;
        }
    }
    n_801ABCF8: {
        /* @nimbus pc=801ABCF8 word=D0890008 op=stfs */
        cpu->pc = 0x801ABCF8u;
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
        const f64 v3 = n_fpr_4;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABCFC: {
        /* @nimbus pc=801ABCFC word=D1090010 op=stfs */
        cpu->pc = 0x801ABCFCu;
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
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_8;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABD00: {
        /* @nimbus pc=801ABD00 word=D1690018 op=stfs */
        cpu->pc = 0x801ABD00u;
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
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABD04: {
        /* @nimbus pc=801ABD04 word=D149001C op=stfs */
        cpu->pc = 0x801ABD04u;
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
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABD08: {
        /* @nimbus pc=801ABD08 word=D1290020 op=stfs */
        cpu->pc = 0x801ABD08u;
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
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABD0C: {
        /* @nimbus pc=801ABD0C word=C1AB1390 op=lfs */
        cpu->pc = 0x801ABD0Cu;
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
        const u32 v2 = (v1 + 0x1390u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801ABD10: {
        /* @nimbus pc=801ABD10 word=C0010008 op=lfs */
        cpu->pc = 0x801ABD10u;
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
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801ABD14: {
        /* @nimbus pc=801ABD14 word=D1A1006C op=stfs */
        cpu->pc = 0x801ABD14u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x6Cu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABD18: {
        /* @nimbus pc=801ABD18 word=EC0061F8 op=fmsubs */
        cpu->pc = 0x801ABD18u;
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
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_4 = cpu->fpr[4];
        n_fpr_6 = cpu->fpr[6];
        if (v5) {
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801ABD1C: {
        /* @nimbus pc=801ABD1C word=EDC401BA op=fmadds */
        cpu->pc = 0x801ABD1Cu;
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
        const f64 v1 = n_fpr_4;
        const f64 v2 = n_fpr_6;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_14 = cpu->fpr[14];
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
        if (v5) {
            n_fpr_14 = v4;
            n_ps1_14 = v4;
            cpu->ps1[14] = n_ps1_14;
        }
    }
    n_801ABD20: {
        /* @nimbus pc=801ABD20 word=FC007090 op=fmr */
        cpu->pc = 0x801ABD20u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[14] = n_fpr_14;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_14;
        cpu->fpr[14] = n_fpr_14;
        n_fpr_0 = v1;
    }
    n_801ABD24: {
        /* @nimbus pc=801ABD24 word=D0010068 op=stfs */
        cpu->pc = 0x801ABD24u;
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
        const u32 v2 = (v1 + 0x68u);
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABD28: {
        /* @nimbus pc=801ABD28 word=80010068 op=lwz */
        cpu->pc = 0x801ABD28u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x68u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801ABD2C: {
        /* @nimbus pc=801ABD2C word=54094E3E op=rlwinm */
        cpu->pc = 0x801ABD2Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x9u) & 0xFFu);
        n_gpr_9 = v1;
    }
    n_801ABD30: {
        /* @nimbus pc=801ABD30 word=2C090000 op=cmpi */
        cpu->pc = 0x801ABD30u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801ABD34: {
        /* @nimbus pc=801ABD34 word=41820020 op=bc */
        cpu->pc = 0x801ABD34u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[9] = n_gpr_9;
            goto n_801ABD54;
        }
    }
    n_801ABD38: {
        /* @nimbus pc=801ABD38 word=8001006C op=lwz */
        cpu->pc = 0x801ABD38u;
        n_downcount -= 7;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x6Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801ABD3C: {
        /* @nimbus pc=801ABD3C word=3929007F op=addi */
        cpu->pc = 0x801ABD3Cu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x7Fu);
        n_gpr_9 = v1;
    }
    n_801ABD40: {
        /* @nimbus pc=801ABD40 word=54004E3E op=rlwinm */
        cpu->pc = 0x801ABD40u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x9u) & 0xFFu);
        n_gpr_0 = v1;
    }
    n_801ABD44: {
        /* @nimbus pc=801ABD44 word=7C090010 op=subfc */
        cpu->pc = 0x801ABD44u;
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
    n_801ABD48: {
        /* @nimbus pc=801ABD48 word=38000000 op=addi */
        cpu->pc = 0x801ABD48u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_801ABD4C: {
        /* @nimbus pc=801ABD4C word=7C000114 op=adde */
        cpu->pc = 0x801ABD4Cu;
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
    n_801ABD50: {
        /* @nimbus pc=801ABD50 word=48000008 op=b */
        cpu->pc = 0x801ABD50u;
        goto n_801ABD58;
    }
    n_801ABD54: {
        /* @nimbus pc=801ABD54 word=38000001 op=addi */
        cpu->pc = 0x801ABD54u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_801ABD58: {
        /* @nimbus pc=801ABD58 word=2C000000 op=cmpi */
        cpu->pc = 0x801ABD58u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801ABD5C: {
        /* @nimbus pc=801ABD5C word=40820214 op=bc */
        cpu->pc = 0x801ABD5Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_801ABF70;
        }
    }
    n_801ABD60: {
        /* @nimbus pc=801ABD60 word=3D208034 op=addis */
        cpu->pc = 0x801ABD60u;
        n_downcount -= 148;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801ABD64: {
        /* @nimbus pc=801ABD64 word=C1AA001C op=lfs */
        cpu->pc = 0x801ABD64u;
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
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801ABD68: {
        /* @nimbus pc=801ABD68 word=C1E91390 op=lfs */
        cpu->pc = 0x801ABD68u;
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
        const u32 v2 = (v1 + 0x1390u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_15 = v4;
        cpu->fpr[15] = n_fpr_15;
        n_ps1_15 = v4;
        cpu->ps1[15] = n_ps1_15;
    }
    n_801ABD6C: {
        /* @nimbus pc=801ABD6C word=3D608034 op=addis */
        cpu->pc = 0x801ABD6Cu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_11 = v0;
    }
    n_801ABD70: {
        /* @nimbus pc=801ABD70 word=C0CA0014 op=lfs */
        cpu->pc = 0x801ABD70u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        cpu->fpr[6] = n_fpr_6;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801ABD74: {
        /* @nimbus pc=801ABD74 word=FC606890 op=fmr */
        cpu->pc = 0x801ABD74u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        n_fpr_3 = v1;
        cpu->fpr[3] = n_fpr_3;
    }
    n_801ABD78: {
        /* @nimbus pc=801ABD78 word=EDCF0024 op=fdivs */
        cpu->pc = 0x801ABD78u;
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
        nimbus_ppc_fdivs(cpu, 0xEu, 0xFu, 0x0u);
        n_fpr_6 = cpu->fpr[6];
    }
    n_801ABD7C: {
        /* @nimbus pc=801ABD7C word=C18A0020 op=lfs */
        cpu->pc = 0x801ABD7Cu;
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
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801ABD80: {
        /* @nimbus pc=801ABD80 word=C00A0004 op=lfs */
        cpu->pc = 0x801ABD80u;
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
        const u32 v1 = n_gpr_10;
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
    n_801ABD84: {
        /* @nimbus pc=801ABD84 word=38600001 op=addi */
        cpu->pc = 0x801ABD84u;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801ABD88: {
        /* @nimbus pc=801ABD88 word=C38A0010 op=lfs */
        cpu->pc = 0x801ABD88u;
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
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_28 = v4;
        cpu->fpr[28] = n_fpr_28;
        n_ps1_28 = v4;
        cpu->ps1[28] = n_ps1_28;
    }
    n_801ABD8C: {
        /* @nimbus pc=801ABD8C word=C10A0008 op=lfs */
        cpu->pc = 0x801ABD8Cu;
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
        const u32 v1 = n_gpr_10;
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
    n_801ABD90: {
        /* @nimbus pc=801ABD90 word=C12A000C op=lfs */
        cpu->pc = 0x801ABD90u;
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
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801ABD94: {
        /* @nimbus pc=801ABD94 word=C2CA0018 op=lfs */
        cpu->pc = 0x801ABD94u;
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
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_22 = v4;
        cpu->fpr[22] = n_fpr_22;
        n_ps1_22 = v4;
        cpu->ps1[22] = n_ps1_22;
    }
    n_801ABD98: {
        /* @nimbus pc=801ABD98 word=C3E10008 op=lfs */
        cpu->pc = 0x801ABD98u;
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
    n_801ABD9C: {
        /* @nimbus pc=801ABD9C word=FC403090 op=fmr */
        cpu->pc = 0x801ABD9Cu;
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
        const f64 v1 = n_fpr_6;
        n_fpr_2 = v1;
        cpu->fpr[2] = n_fpr_2;
    }
    n_801ABDA0: {
        /* @nimbus pc=801ABDA0 word=FCA06090 op=fmr */
        cpu->pc = 0x801ABDA0u;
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
        const f64 v1 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        n_fpr_5 = v1;
        cpu->fpr[5] = n_fpr_5;
    }
    n_801ABDA4: {
        /* @nimbus pc=801ABDA4 word=EDAD01B2 op=fmuls */
        cpu->pc = 0x801ABDA4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_0 = cpu->fpr[0];
        n_fpr_3 = cpu->fpr[3];
        n_fpr_5 = cpu->fpr[5];
        n_fpr_28 = cpu->fpr[28];
    }
    n_801ABDA8: {
        /* @nimbus pc=801ABDA8 word=FCC00090 op=fmr */
        cpu->pc = 0x801ABDA8u;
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
        n_fpr_6 = v1;
        cpu->fpr[6] = n_fpr_6;
    }
    n_801ABDAC: {
        /* @nimbus pc=801ABDAC word=FD602890 op=fmr */
        cpu->pc = 0x801ABDACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_5;
        n_fpr_11 = v1;
        cpu->fpr[11] = n_fpr_11;
    }
    n_801ABDB0: {
        /* @nimbus pc=801ABDB0 word=FE60E090 op=fmr */
        cpu->pc = 0x801ABDB0u;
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
        n_fpr_19 = v1;
        cpu->fpr[19] = n_fpr_19;
    }
    n_801ABDB4: {
        /* @nimbus pc=801ABDB4 word=FFA01890 op=fmr */
        cpu->pc = 0x801ABDB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_3;
        n_fpr_29 = v1;
        cpu->fpr[29] = n_fpr_29;
    }
    n_801ABDB8: {
        /* @nimbus pc=801ABDB8 word=EC0002F2 op=fmuls */
        cpu->pc = 0x801ABDB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_8 = cpu->fpr[8];
        n_fpr_19 = cpu->fpr[19];
        n_fpr_29 = cpu->fpr[29];
    }
    n_801ABDBC: {
        /* @nimbus pc=801ABDBC word=FCE04090 op=fmr */
        cpu->pc = 0x801ABDBCu;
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
        n_fpr_7 = v1;
        cpu->fpr[7] = n_fpr_7;
    }
    n_801ABDC0: {
        /* @nimbus pc=801ABDC0 word=FC809890 op=fmr */
        cpu->pc = 0x801ABDC0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_19;
        n_fpr_4 = v1;
        cpu->fpr[4] = n_fpr_4;
    }
    n_801ABDC4: {
        /* @nimbus pc=801ABDC4 word=EFBD0238 op=fmsubs */
        cpu->pc = 0x801ABDC4u;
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
        const f64 v2 = n_fpr_8;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_7 = cpu->fpr[7];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_28 = cpu->fpr[28];
        if (v5) {
            n_fpr_29 = v4;
            cpu->fpr[29] = n_fpr_29;
            n_ps1_29 = v4;
            cpu->ps1[29] = n_ps1_29;
        }
    }
    n_801ABDC8: {
        /* @nimbus pc=801ABDC8 word=FD603890 op=fmr */
        cpu->pc = 0x801ABDC8u;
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
        n_fpr_11 = v1;
        cpu->fpr[11] = n_fpr_11;
    }
    n_801ABDCC: {
        /* @nimbus pc=801ABDCC word=EF9C6B38 op=fmsubs */
        cpu->pc = 0x801ABDCCu;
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
        const f64 v2 = n_fpr_12;
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_2 = cpu->fpr[2];
        n_fpr_4 = cpu->fpr[4];
        n_fpr_6 = cpu->fpr[6];
        if (v5) {
            n_fpr_28 = v4;
            cpu->fpr[28] = n_fpr_28;
            n_ps1_28 = v4;
            cpu->ps1[28] = n_ps1_28;
        }
    }
    n_801ABDD0: {
        /* @nimbus pc=801ABDD0 word=FC002090 op=fmr */
        cpu->pc = 0x801ABDD0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_4;
        n_fpr_0 = v1;
        cpu->fpr[0] = n_fpr_0;
    }
    n_801ABDD4: {
        /* @nimbus pc=801ABDD4 word=FDA01090 op=fmr */
        cpu->pc = 0x801ABDD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_2;
        n_fpr_13 = v1;
        cpu->fpr[13] = n_fpr_13;
    }
    n_801ABDD8: {
        /* @nimbus pc=801ABDD8 word=FFC03090 op=fmr */
        cpu->pc = 0x801ABDD8u;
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
        n_fpr_30 = v1;
        cpu->fpr[30] = n_fpr_30;
    }
    n_801ABDDC: {
        /* @nimbus pc=801ABDDC word=EC0002F2 op=fmuls */
        cpu->pc = 0x801ABDDCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_9 = cpu->fpr[9];
        n_fpr_13 = cpu->fpr[13];
        n_fpr_22 = cpu->fpr[22];
        n_fpr_30 = cpu->fpr[30];
    }
    n_801ABDE0: {
        /* @nimbus pc=801ABDE0 word=FEA04890 op=fmr */
        cpu->pc = 0x801ABDE0u;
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
        n_fpr_21 = v1;
        cpu->fpr[21] = n_fpr_21;
    }
    n_801ABDE4: {
        /* @nimbus pc=801ABDE4 word=FD40B090 op=fmr */
        cpu->pc = 0x801ABDE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_22;
        n_fpr_10 = v1;
        cpu->fpr[10] = n_fpr_10;
    }
    n_801ABDE8: {
        /* @nimbus pc=801ABDE8 word=EFDE0378 op=fmsubs */
        cpu->pc = 0x801ABDE8u;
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
        const f64 v2 = n_fpr_13;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_2 = cpu->fpr[2];
        n_fpr_3 = cpu->fpr[3];
        n_fpr_5 = cpu->fpr[5];
        n_fpr_6 = cpu->fpr[6];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_21 = cpu->fpr[21];
        if (v5) {
            n_fpr_30 = v4;
            cpu->fpr[30] = n_fpr_30;
            n_ps1_30 = v4;
            cpu->ps1[30] = n_ps1_30;
        }
    }
    n_801ABDEC: {
        /* @nimbus pc=801ABDEC word=FC003090 op=fmr */
        cpu->pc = 0x801ABDECu;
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
        n_fpr_0 = v1;
        cpu->fpr[0] = n_fpr_0;
    }
    n_801ABDF0: {
        /* @nimbus pc=801ABDF0 word=FE405090 op=fmr */
        cpu->pc = 0x801ABDF0u;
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
        n_fpr_18 = v1;
        cpu->fpr[18] = n_fpr_18;
    }
    n_801ABDF4: {
        /* @nimbus pc=801ABDF4 word=FE002890 op=fmr */
        cpu->pc = 0x801ABDF4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_5;
        n_fpr_16 = v1;
        cpu->fpr[16] = n_fpr_16;
    }
    n_801ABDF8: {
        /* @nimbus pc=801ABDF8 word=FEE05090 op=fmr */
        cpu->pc = 0x801ABDF8u;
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
        n_fpr_23 = v1;
        cpu->fpr[23] = n_fpr_23;
    }
    n_801ABDFC: {
        /* @nimbus pc=801ABDFC word=FD801890 op=fmr */
        cpu->pc = 0x801ABDFCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_3;
        n_fpr_12 = v1;
        cpu->fpr[12] = n_fpr_12;
    }
    n_801ABE00: {
        /* @nimbus pc=801ABE00 word=FE203890 op=fmr */
        cpu->pc = 0x801ABE00u;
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
        n_fpr_17 = v1;
        cpu->fpr[17] = n_fpr_17;
    }
    n_801ABE04: {
        /* @nimbus pc=801ABE04 word=FF40A890 op=fmr */
        cpu->pc = 0x801ABE04u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_21;
        n_fpr_26 = v1;
        cpu->fpr[26] = n_fpr_26;
    }
    n_801ABE08: {
        /* @nimbus pc=801ABE08 word=FF001090 op=fmr */
        cpu->pc = 0x801ABE08u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_2;
        n_fpr_24 = v1;
        cpu->fpr[24] = n_fpr_24;
    }
    n_801ABE0C: {
        /* @nimbus pc=801ABE0C word=FF20A890 op=fmr */
        cpu->pc = 0x801ABE0Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_21;
        n_fpr_25 = v1;
        cpu->fpr[25] = n_fpr_25;
    }
    n_801ABE10: {
        /* @nimbus pc=801ABE10 word=EF9C03B2 op=fmuls */
        cpu->pc = 0x801ABE10u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1Cu, 0x1Cu, 0xEu);
        n_fpr_28 = cpu->fpr[28];
    }
    n_801ABE14: {
        /* @nimbus pc=801ABE14 word=D3810030 op=stfs */
        cpu->pc = 0x801ABE14u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABE18: {
        /* @nimbus pc=801ABE18 word=ED290172 op=fmuls */
        cpu->pc = 0x801ABE18u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0x5u);
    }
    n_801ABE1C: {
        /* @nimbus pc=801ABE1C word=ED4A0132 op=fmuls */
        cpu->pc = 0x801ABE1Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x4u);
        n_fpr_3 = cpu->fpr[3];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_21 = cpu->fpr[21];
    }
    n_801ABE20: {
        /* @nimbus pc=801ABE20 word=C0A80030 op=lfs */
        cpu->pc = 0x801ABE20u;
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
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        cpu->fpr[5] = n_fpr_5;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_801ABE24: {
        /* @nimbus pc=801ABE24 word=C1A80028 op=lfs */
        cpu->pc = 0x801ABE24u;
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
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801ABE28: {
        /* @nimbus pc=801ABE28 word=EEB550F8 op=fmsubs */
        cpu->pc = 0x801ABE28u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_21;
        const f64 v2 = n_fpr_3;
        const f64 v3 = n_fpr_10;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        if (v5) {
            n_fpr_21 = v4;
            cpu->fpr[21] = n_fpr_21;
            n_ps1_21 = v4;
            cpu->ps1[21] = n_ps1_21;
        }
    }
    n_801ABE2C: {
        /* @nimbus pc=801ABE2C word=C0680034 op=lfs */
        cpu->pc = 0x801ABE2Cu;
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
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_3 = v4;
        cpu->fpr[3] = n_fpr_3;
        n_ps1_3 = v4;
        cpu->ps1[3] = n_ps1_3;
    }
    n_801ABE30: {
        /* @nimbus pc=801ABE30 word=ED9F0332 op=fmuls */
        cpu->pc = 0x801ABE30u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0x1Fu, 0xCu);
        n_fpr_2 = cpu->fpr[2];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_22 = cpu->fpr[22];
    }
    n_801ABE34: {
        /* @nimbus pc=801ABE34 word=C3680018 op=lfs */
        cpu->pc = 0x801ABE34u;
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
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_27 = v4;
        cpu->fpr[27] = n_fpr_27;
        n_ps1_27 = v4;
        cpu->ps1[27] = n_ps1_27;
    }
    n_801ABE38: {
        /* @nimbus pc=801ABE38 word=EED648B8 op=fmsubs */
        cpu->pc = 0x801ABE38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_22;
        const f64 v2 = n_fpr_2;
        const f64 v3 = n_fpr_9;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        if (v5) {
            n_fpr_22 = v4;
            cpu->fpr[22] = n_fpr_22;
            n_ps1_22 = v4;
            cpu->ps1[22] = n_ps1_22;
        }
    }
    n_801ABE3C: {
        /* @nimbus pc=801ABE3C word=EF390032 op=fmuls */
        cpu->pc = 0x801ABE3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x19u, 0x19u, 0x0u);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_23 = cpu->fpr[23];
    }
    n_801ABE40: {
        /* @nimbus pc=801ABE40 word=C0480010 op=lfs */
        cpu->pc = 0x801ABE40u;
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
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_2 = v4;
        cpu->fpr[2] = n_fpr_2;
        n_ps1_2 = v4;
        cpu->ps1[2] = n_ps1_2;
    }
    n_801ABE44: {
        /* @nimbus pc=801ABE44 word=C0080038 op=lfs */
        cpu->pc = 0x801ABE44u;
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
    n_801ABE48: {
        /* @nimbus pc=801ABE48 word=EEF761B8 op=fmsubs */
        cpu->pc = 0x801ABE48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_23;
        const f64 v2 = n_fpr_6;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        if (v5) {
            n_fpr_23 = v4;
            cpu->fpr[23] = n_fpr_23;
            n_ps1_23 = v4;
            cpu->ps1[23] = n_ps1_23;
        }
    }
    n_801ABE4C: {
        /* @nimbus pc=801ABE4C word=C0880020 op=lfs */
        cpu->pc = 0x801ABE4Cu;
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
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_4 = v4;
        cpu->fpr[4] = n_fpr_4;
        n_ps1_4 = v4;
        cpu->ps1[4] = n_ps1_4;
    }
    n_801ABE50: {
        /* @nimbus pc=801ABE50 word=ED650372 op=fmuls */
        cpu->pc = 0x801ABE50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xBu, 0x5u, 0xDu);
    }
    n_801ABE54: {
        /* @nimbus pc=801ABE54 word=C0280024 op=lfs */
        cpu->pc = 0x801ABE54u;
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
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        cpu->fpr[1] = n_fpr_1;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_801ABE58: {
        /* @nimbus pc=801ABE58 word=ED0506F2 op=fmuls */
        cpu->pc = 0x801ABE58u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x8u, 0x5u, 0x1Bu);
    }
    n_801ABE5C: {
        /* @nimbus pc=801ABE5C word=C1280014 op=lfs */
        cpu->pc = 0x801ABE5Cu;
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
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801ABE60: {
        /* @nimbus pc=801ABE60 word=EE5201F2 op=fmuls */
        cpu->pc = 0x801ABE60u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x12u, 0x12u, 0x7u);
    }
    n_801ABE64: {
        /* @nimbus pc=801ABE64 word=C1880004 op=lfs */
        cpu->pc = 0x801ABE64u;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801ABE68: {
        /* @nimbus pc=801ABE68 word=EDA30372 op=fmuls */
        cpu->pc = 0x801ABE68u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xDu, 0x3u, 0xDu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_4 = cpu->fpr[4];
        n_fpr_11 = cpu->fpr[11];
    }
    n_801ABE6C: {
        /* @nimbus pc=801ABE6C word=C0E80008 op=lfs */
        cpu->pc = 0x801ABE6Cu;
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
        n_fpr_7 = v4;
        cpu->fpr[7] = n_fpr_7;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801ABE70: {
        /* @nimbus pc=801ABE70 word=ED645838 op=fmsubs */
        cpu->pc = 0x801ABE70u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_4;
        const f64 v2 = n_fpr_0;
        const f64 v3 = n_fpr_11;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_2 = cpu->fpr[2];
        n_fpr_8 = cpu->fpr[8];
        if (v5) {
            n_fpr_11 = v4;
            cpu->fpr[11] = n_fpr_11;
            n_ps1_11 = v4;
            cpu->ps1[11] = n_ps1_11;
        }
    }
    n_801ABE74: {
        /* @nimbus pc=801ABE74 word=C0C80000 op=lfs */
        cpu->pc = 0x801ABE74u;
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
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        cpu->fpr[6] = n_fpr_6;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801ABE78: {
        /* @nimbus pc=801ABE78 word=ED024038 op=fmsubs */
        cpu->pc = 0x801ABE78u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_2;
        const f64 v2 = n_fpr_0;
        const f64 v3 = n_fpr_8;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_1 = cpu->fpr[1];
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_8 = v4;
            cpu->fpr[8] = n_fpr_8;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801ABE7C: {
        /* @nimbus pc=801ABE7C word=EDA16838 op=fmsubs */
        cpu->pc = 0x801ABE7Cu;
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
        const f64 v3 = n_fpr_13;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_28 = cpu->fpr[28];
        if (v5) {
            n_fpr_13 = v4;
            cpu->fpr[13] = n_fpr_13;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801ABE80: {
        /* @nimbus pc=801ABE80 word=D3840000 op=stfs */
        cpu->pc = 0x801ABE80u;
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
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABE84: {
        /* @nimbus pc=801ABE84 word=EFBD03B2 op=fmuls */
        cpu->pc = 0x801ABE84u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1Du, 0x1Du, 0xEu);
    }
    n_801ABE88: {
        /* @nimbus pc=801ABE88 word=EFDE03B2 op=fmuls */
        cpu->pc = 0x801ABE88u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1Eu, 0x1Eu, 0xEu);
        n_fpr_29 = cpu->fpr[29];
    }
    n_801ABE8C: {
        /* @nimbus pc=801ABE8C word=D3A40004 op=stfs */
        cpu->pc = 0x801ABE8Cu;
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
        const f64 v3 = n_fpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABE90: {
        /* @nimbus pc=801ABE90 word=EE8306F2 op=fmuls */
        cpu->pc = 0x801ABE90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x14u, 0x3u, 0x1Bu);
        n_fpr_30 = cpu->fpr[30];
    }
    n_801ABE94: {
        /* @nimbus pc=801ABE94 word=D3C40008 op=stfs */
        cpu->pc = 0x801ABE94u;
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
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABE98: {
        /* @nimbus pc=801ABE98 word=ED450272 op=fmuls */
        cpu->pc = 0x801ABE98u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xAu, 0x5u, 0x9u);
        n_fpr_29 = cpu->fpr[29];
    }
    n_801ABE9C: {
        /* @nimbus pc=801ABE9C word=D3A10034 op=stfs */
        cpu->pc = 0x801ABE9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x34u);
        const f64 v3 = n_fpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABEA0: {
        /* @nimbus pc=801ABEA0 word=ED0C0232 op=fmuls */
        cpu->pc = 0x801ABEA0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x8u, 0xCu, 0x8u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_20 = cpu->fpr[20];
        n_fpr_30 = cpu->fpr[30];
    }
    n_801ABEA4: {
        /* @nimbus pc=801ABEA4 word=D3C10038 op=stfs */
        cpu->pc = 0x801ABEA4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABEA8: {
        /* @nimbus pc=801ABEA8 word=EC09A038 op=fmsubs */
        cpu->pc = 0x801ABEA8u;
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
        const f64 v2 = n_fpr_0;
        const f64 v3 = n_fpr_20;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_6 = cpu->fpr[6];
        n_fpr_8 = cpu->fpr[8];
        if (v5) {
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801ABEAC: {
        /* @nimbus pc=801ABEAC word=EC064038 op=fmsubs */
        cpu->pc = 0x801ABEACu;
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
        const f64 v1 = n_fpr_6;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v3 = n_fpr_8;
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
    n_801ABEB0: {
        /* @nimbus pc=801ABEB0 word=ED8C02F2 op=fmuls */
        cpu->pc = 0x801ABEB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xBu);
    }
    n_801ABEB4: {
        /* @nimbus pc=801ABEB4 word=ED2902F2 op=fmuls */
        cpu->pc = 0x801ABEB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xBu);
        n_fpr_2 = cpu->fpr[2];
        n_fpr_3 = cpu->fpr[3];
        n_fpr_10 = cpu->fpr[10];
    }
    n_801ABEB8: {
        /* @nimbus pc=801ABEB8 word=ED4250F8 op=fmsubs */
        cpu->pc = 0x801ABEB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_2;
        const f64 v2 = n_fpr_3;
        const f64 v3 = n_fpr_10;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801ABEBC: {
        /* @nimbus pc=801ABEBC word=C16B1394 op=lfs */
        cpu->pc = 0x801ABEBCu;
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
        const u32 v2 = (v1 + 0x1394u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801ABEC0: {
        /* @nimbus pc=801ABEC0 word=ECA50072 op=fmuls */
        cpu->pc = 0x801ABEC0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x5u, 0x5u, 0x1u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_10 = cpu->fpr[10];
    }
    n_801ABEC4: {
        /* @nimbus pc=801ABEC4 word=ED4702BA op=fmadds */
        cpu->pc = 0x801ABEC4u;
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
        const f64 v2 = n_fpr_10;
        const f64 v3 = n_fpr_0;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_3 = cpu->fpr[3];
        n_fpr_4 = cpu->fpr[4];
        n_fpr_5 = cpu->fpr[5];
        n_fpr_11 = cpu->fpr[11];
        if (v5) {
            n_fpr_10 = v4;
            cpu->fpr[10] = n_fpr_10;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801ABEC8: {
        /* @nimbus pc=801ABEC8 word=D164000C op=stfs */
        cpu->pc = 0x801ABEC8u;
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
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABECC: {
        /* @nimbus pc=801ABECC word=EC8428F8 op=fmsubs */
        cpu->pc = 0x801ABECCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_4;
        const f64 v2 = n_fpr_3;
        const f64 v3 = n_fpr_5;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_6 = cpu->fpr[6];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        if (v5) {
            n_fpr_4 = v4;
            cpu->fpr[4] = n_fpr_4;
            n_ps1_4 = v4;
            cpu->ps1[4] = n_ps1_4;
        }
    }
    n_801ABED0: {
        /* @nimbus pc=801ABED0 word=D164001C op=stfs */
        cpu->pc = 0x801ABED0u;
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
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABED4: {
        /* @nimbus pc=801ABED4 word=ECC66378 op=fmsubs */
        cpu->pc = 0x801ABED4u;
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
        const f64 v2 = n_fpr_13;
        const f64 v3 = n_fpr_12;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_4 = cpu->fpr[4];
        n_fpr_6 = cpu->fpr[6];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_14 = cpu->fpr[14];
        if (v5) {
            n_fpr_6 = v4;
            n_ps1_6 = v4;
            cpu->ps1[6] = n_ps1_6;
        }
    }
    n_801ABED8: {
        /* @nimbus pc=801ABED8 word=FC007050 op=fneg */
        cpu->pc = 0x801ABED8u;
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
        const f64 v1 = n_fpr_14;
        n_fpr_0 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
        cpu->fpr[0] = n_fpr_0;
    }
    n_801ABEDC: {
        /* @nimbus pc=801ABEDC word=ECE7313A op=fmadds */
        cpu->pc = 0x801ABEDCu;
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
        const f64 v1 = n_fpr_7;
        const f64 v2 = n_fpr_4;
        const f64 v3 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        if (v5) {
            n_fpr_7 = v4;
            cpu->fpr[7] = n_fpr_7;
            n_ps1_7 = v4;
            cpu->ps1[7] = n_ps1_7;
        }
    }
    n_801ABEE0: {
        /* @nimbus pc=801ABEE0 word=ED4002B2 op=fmuls */
        cpu->pc = 0x801ABEE0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0xAu, 0x0u, 0xAu);
    }
    n_801ABEE4: {
        /* @nimbus pc=801ABEE4 word=EF1F0632 op=fmuls */
        cpu->pc = 0x801ABEE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x18u, 0x1Fu, 0x18u);
        n_fpr_10 = cpu->fpr[10];
        n_fpr_19 = cpu->fpr[19];
        n_fpr_25 = cpu->fpr[25];
        n_fpr_31 = cpu->fpr[31];
    }
    n_801ABEE8: {
        /* @nimbus pc=801ABEE8 word=D1410060 op=stfs */
        cpu->pc = 0x801ABEE8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABEEC: {
        /* @nimbus pc=801ABEEC word=EE7FCCF8 op=fmsubs */
        cpu->pc = 0x801ABEECu;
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
        const f64 v2 = n_fpr_19;
        const f64 v3 = n_fpr_25;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        if (v5) {
            n_fpr_19 = v4;
            cpu->fpr[19] = n_fpr_19;
            n_ps1_19 = v4;
            cpu->ps1[19] = n_ps1_19;
        }
    }
    n_801ABEF0: {
        /* @nimbus pc=801ABEF0 word=ECEE01F2 op=fmuls */
        cpu->pc = 0x801ABEF0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x7u, 0xEu, 0x7u);
        n_fpr_7 = cpu->fpr[7];
    }
    n_801ABEF4: {
        /* @nimbus pc=801ABEF4 word=D0E1005C op=stfs */
        cpu->pc = 0x801ABEF4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABEF8: {
        /* @nimbus pc=801ABEF8 word=EED603B2 op=fmuls */
        cpu->pc = 0x801ABEF8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x16u, 0x16u, 0xEu);
        n_fpr_2 = cpu->fpr[2];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_13 = cpu->fpr[13];
    }
    n_801ABEFC: {
        /* @nimbus pc=801ABEFC word=EC424B78 op=fmsubs */
        cpu->pc = 0x801ABEFCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_2;
        const f64 v2 = n_fpr_13;
        const f64 v3 = n_fpr_9;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_17 = cpu->fpr[17];
        n_fpr_22 = cpu->fpr[22];
        n_fpr_24 = cpu->fpr[24];
        n_fpr_26 = cpu->fpr[26];
        if (v5) {
            n_fpr_2 = v4;
            cpu->fpr[2] = n_fpr_2;
            n_ps1_2 = v4;
            cpu->ps1[2] = n_ps1_2;
        }
    }
    n_801ABF00: {
        /* @nimbus pc=801ABF00 word=D2C40010 op=stfs */
        cpu->pc = 0x801ABF00u;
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
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_22;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF04: {
        /* @nimbus pc=801ABF04 word=EF5AC478 op=fmsubs */
        cpu->pc = 0x801ABF04u;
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
        const f64 v2 = n_fpr_17;
        const f64 v3 = n_fpr_24;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        n_fpr_16 = cpu->fpr[16];
        n_fpr_18 = cpu->fpr[18];
        n_fpr_31 = cpu->fpr[31];
        if (v5) {
            n_fpr_26 = v4;
            cpu->fpr[26] = n_fpr_26;
            n_ps1_26 = v4;
            cpu->ps1[26] = n_ps1_26;
        }
    }
    n_801ABF08: {
        /* @nimbus pc=801ABF08 word=EFFF9438 op=fmsubs */
        cpu->pc = 0x801ABF08u;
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
        const f64 v2 = n_fpr_16;
        const f64 v3 = n_fpr_18;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
        if (v5) {
            n_fpr_31 = v4;
            cpu->fpr[31] = n_fpr_31;
            n_ps1_31 = v4;
            cpu->ps1[31] = n_ps1_31;
        }
    }
    n_801ABF0C: {
        /* @nimbus pc=801ABF0C word=EFFF03B2 op=fmuls */
        cpu->pc = 0x801ABF0Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1Fu, 0x1Fu, 0xEu);
    }
    n_801ABF10: {
        /* @nimbus pc=801ABF10 word=EF5A03B2 op=fmuls */
        cpu->pc = 0x801ABF10u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x1Au, 0x1Au, 0xEu);
        n_fpr_31 = cpu->fpr[31];
    }
    n_801ABF14: {
        /* @nimbus pc=801ABF14 word=D3E40014 op=stfs */
        cpu->pc = 0x801ABF14u;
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
        const u32 v2 = (v1 + 0x14u);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF18: {
        /* @nimbus pc=801ABF18 word=EEB503B2 op=fmuls */
        cpu->pc = 0x801ABF18u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x15u, 0x15u, 0xEu);
        n_fpr_2 = cpu->fpr[2];
        n_fpr_4 = cpu->fpr[4];
        n_fpr_26 = cpu->fpr[26];
        n_fpr_27 = cpu->fpr[27];
    }
    n_801ABF1C: {
        /* @nimbus pc=801ABF1C word=D3440018 op=stfs */
        cpu->pc = 0x801ABF1Cu;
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
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_26;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF20: {
        /* @nimbus pc=801ABF20 word=EF7B113A op=fmadds */
        cpu->pc = 0x801ABF20u;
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
        const f64 v2 = n_fpr_4;
        const f64 v3 = n_fpr_2;
        f64 v4;
        cpu->downcount = n_downcount;
        const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
        n_fpr_21 = cpu->fpr[21];
        if (v5) {
            n_fpr_27 = v4;
            cpu->fpr[27] = n_fpr_27;
            n_ps1_27 = v4;
            cpu->ps1[27] = n_ps1_27;
        }
    }
    n_801ABF24: {
        /* @nimbus pc=801ABF24 word=D2A40020 op=stfs */
        cpu->pc = 0x801ABF24u;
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
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_21;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF28: {
        /* @nimbus pc=801ABF28 word=EEF703B2 op=fmuls */
        cpu->pc = 0x801ABF28u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x17u, 0x17u, 0xEu);
        n_fpr_22 = cpu->fpr[22];
    }
    n_801ABF2C: {
        /* @nimbus pc=801ABF2C word=D2C1003C op=stfs */
        cpu->pc = 0x801ABF2Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_22;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF30: {
        /* @nimbus pc=801ABF30 word=EE7303B2 op=fmuls */
        cpu->pc = 0x801ABF30u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x13u, 0x13u, 0xEu);
        n_fpr_31 = cpu->fpr[31];
    }
    n_801ABF34: {
        /* @nimbus pc=801ABF34 word=D3E10040 op=stfs */
        cpu->pc = 0x801ABF34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF38: {
        /* @nimbus pc=801ABF38 word=EC0006F2 op=fmuls */
        cpu->pc = 0x801ABF38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0x1Bu);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_15 = cpu->fpr[15];
        n_fpr_19 = cpu->fpr[19];
        n_fpr_21 = cpu->fpr[21];
        n_fpr_23 = cpu->fpr[23];
        n_fpr_26 = cpu->fpr[26];
    }
    n_801ABF3C: {
        /* @nimbus pc=801ABF3C word=D3410044 op=stfs */
        cpu->pc = 0x801ABF3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x44u);
        const f64 v3 = n_fpr_26;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF40: {
        /* @nimbus pc=801ABF40 word=D2A10048 op=stfs */
        cpu->pc = 0x801ABF40u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_21;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF44: {
        /* @nimbus pc=801ABF44 word=D2E1004C op=stfs */
        cpu->pc = 0x801ABF44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_23;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF48: {
        /* @nimbus pc=801ABF48 word=D2610050 op=stfs */
        cpu->pc = 0x801ABF48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_19;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF4C: {
        /* @nimbus pc=801ABF4C word=D0010058 op=stfs */
        cpu->pc = 0x801ABF4Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF50: {
        /* @nimbus pc=801ABF50 word=D2E40024 op=stfs */
        cpu->pc = 0x801ABF50u;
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
        const u32 v2 = (v1 + 0x24u);
        const f64 v3 = n_fpr_23;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF54: {
        /* @nimbus pc=801ABF54 word=D1E4003C op=stfs */
        cpu->pc = 0x801ABF54u;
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
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_15;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF58: {
        /* @nimbus pc=801ABF58 word=D2640028 op=stfs */
        cpu->pc = 0x801ABF58u;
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
        const u32 v2 = (v1 + 0x28u);
        const f64 v3 = n_fpr_19;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF5C: {
        /* @nimbus pc=801ABF5C word=D164002C op=stfs */
        cpu->pc = 0x801ABF5Cu;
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
        const u32 v2 = (v1 + 0x2Cu);
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF60: {
        /* @nimbus pc=801ABF60 word=D0040030 op=stfs */
        cpu->pc = 0x801ABF60u;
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
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF64: {
        /* @nimbus pc=801ABF64 word=D0E40034 op=stfs */
        cpu->pc = 0x801ABF64u;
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
        const u32 v2 = (v1 + 0x34u);
        const f64 v3 = n_fpr_7;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF68: {
        /* @nimbus pc=801ABF68 word=D1440038 op=stfs */
        cpu->pc = 0x801ABF68u;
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
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABF6C: {
        /* @nimbus pc=801ABF6C word=48000008 op=b */
        cpu->pc = 0x801ABF6Cu;
        goto n_801ABF74;
    }
    n_801ABF70: {
        /* @nimbus pc=801ABF70 word=38600000 op=addi */
        cpu->pc = 0x801ABF70u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801ABF74: {
        /* @nimbus pc=801ABF74 word=C9C10070 op=lfd */
        cpu->pc = 0x801ABF74u;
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
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x70u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_14 = nimbus_f64_from_bits(v3);
        cpu->fpr[14] = n_fpr_14;
    }
    n_801ABF78: {
        /* @nimbus pc=801ABF78 word=C9E10078 op=lfd */
        cpu->pc = 0x801ABF78u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_15 = nimbus_f64_from_bits(v3);
        cpu->fpr[15] = n_fpr_15;
    }
    n_801ABF7C: {
        /* @nimbus pc=801ABF7C word=CA010080 op=lfd */
        cpu->pc = 0x801ABF7Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_16 = nimbus_f64_from_bits(v3);
        cpu->fpr[16] = n_fpr_16;
    }
    n_801ABF80: {
        /* @nimbus pc=801ABF80 word=CA210088 op=lfd */
        cpu->pc = 0x801ABF80u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_17 = nimbus_f64_from_bits(v3);
        cpu->fpr[17] = n_fpr_17;
    }
    n_801ABF84: {
        /* @nimbus pc=801ABF84 word=CA410090 op=lfd */
        cpu->pc = 0x801ABF84u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_18 = nimbus_f64_from_bits(v3);
        cpu->fpr[18] = n_fpr_18;
    }
    n_801ABF88: {
        /* @nimbus pc=801ABF88 word=CA610098 op=lfd */
        cpu->pc = 0x801ABF88u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_19 = nimbus_f64_from_bits(v3);
        cpu->fpr[19] = n_fpr_19;
    }
    n_801ABF8C: {
        /* @nimbus pc=801ABF8C word=CA8100A0 op=lfd */
        cpu->pc = 0x801ABF8Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_20 = nimbus_f64_from_bits(v3);
        cpu->fpr[20] = n_fpr_20;
    }
    n_801ABF90: {
        /* @nimbus pc=801ABF90 word=CAA100A8 op=lfd */
        cpu->pc = 0x801ABF90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_21 = nimbus_f64_from_bits(v3);
        cpu->fpr[21] = n_fpr_21;
    }
    n_801ABF94: {
        /* @nimbus pc=801ABF94 word=CAC100B0 op=lfd */
        cpu->pc = 0x801ABF94u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_22 = nimbus_f64_from_bits(v3);
        cpu->fpr[22] = n_fpr_22;
    }
    n_801ABF98: {
        /* @nimbus pc=801ABF98 word=CAE100B8 op=lfd */
        cpu->pc = 0x801ABF98u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_23 = nimbus_f64_from_bits(v3);
        cpu->fpr[23] = n_fpr_23;
    }
    n_801ABF9C: {
        /* @nimbus pc=801ABF9C word=CB0100C0 op=lfd */
        cpu->pc = 0x801ABF9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_24 = nimbus_f64_from_bits(v3);
        cpu->fpr[24] = n_fpr_24;
    }
    n_801ABFA0: {
        /* @nimbus pc=801ABFA0 word=CB2100C8 op=lfd */
        cpu->pc = 0x801ABFA0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_25 = nimbus_f64_from_bits(v3);
        cpu->fpr[25] = n_fpr_25;
    }
    n_801ABFA4: {
        /* @nimbus pc=801ABFA4 word=CB4100D0 op=lfd */
        cpu->pc = 0x801ABFA4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_26 = nimbus_f64_from_bits(v3);
        cpu->fpr[26] = n_fpr_26;
    }
    n_801ABFA8: {
        /* @nimbus pc=801ABFA8 word=CB6100D8 op=lfd */
        cpu->pc = 0x801ABFA8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_27 = nimbus_f64_from_bits(v3);
        cpu->fpr[27] = n_fpr_27;
    }
    n_801ABFAC: {
        /* @nimbus pc=801ABFAC word=CB8100E0 op=lfd */
        cpu->pc = 0x801ABFACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_28 = nimbus_f64_from_bits(v3);
        cpu->fpr[28] = n_fpr_28;
    }
    n_801ABFB0: {
        /* @nimbus pc=801ABFB0 word=CBA100E8 op=lfd */
        cpu->pc = 0x801ABFB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_29 = nimbus_f64_from_bits(v3);
        cpu->fpr[29] = n_fpr_29;
    }
    n_801ABFB4: {
        /* @nimbus pc=801ABFB4 word=CBC100F0 op=lfd */
        cpu->pc = 0x801ABFB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_30 = nimbus_f64_from_bits(v3);
        cpu->fpr[30] = n_fpr_30;
    }
    n_801ABFB8: {
        /* @nimbus pc=801ABFB8 word=CBE100F8 op=lfd */
        cpu->pc = 0x801ABFB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_31 = nimbus_f64_from_bits(v3);
        cpu->fpr[31] = n_fpr_31;
    }
    n_801ABFBC: {
        /* @nimbus pc=801ABFBC word=38210100 op=addi */
        cpu->pc = 0x801ABFBCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x100u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_801ABFC0: {
        /* @nimbus pc=801ABFC0 word=4E800020 op=bclr */
        cpu->pc = 0x801ABFC0u;
        const u32 v0 = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            return;
        }
    }
    cpu->pc = 0x801ABFC4u;
    cpu->downcount = n_downcount;
    return;
}

void func_801ABC4C(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x801ABC4Cu || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801ABC4C_base(cpu);
        return;
    }
    nimbus_hand_br_func_801ABC4C(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801ABC4C_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

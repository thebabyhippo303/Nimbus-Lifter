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


#ifndef NIMBUS_HAND_PSMTX_VALUES_V1
#define NIMBUS_HAND_PSMTX_VALUES_V1
static inline bool nimbus_hand_psmtx_mode(const NimbusCPU *cpu) {
    const u32 required = NIMBUS_PPC_HID2_PSE | NIMBUS_PPC_HID2_LSQE;
    return (cpu->hid2 & required) == required && cpu->gqr[0] == 0;
}
#define NH_PS_BINARY(name) \
static inline __attribute__((unused)) u32 nimbus_hand_ps_##name(f64 a0,f64 a1,f64 b0,f64 b1,f64 *d0,f64 *d1) { \
    u32 cls; nimbus_fp_ps_##name(a0,a1,b0,b1,d0,d1,&cls); return cls; \
}
NH_PS_BINARY(add)
NH_PS_BINARY(sub)
NH_PS_BINARY(mul)
#undef NH_PS_BINARY
static inline __attribute__((unused)) u32 nimbus_hand_ps_muls0(f64 a0,f64 a1,f64 c0,f64 *d0,f64 *d1) {
    u32 cls; nimbus_fp_ps_muls0(a0,a1,c0,d0,d1,&cls); return cls;
}
static inline __attribute__((unused)) u32 nimbus_hand_ps_madd(u32 fpscr,f64 a0,f64 a1,f64 c0,f64 c1,f64 b0,f64 b1,
                                                           bool subtract,bool negative,f64 *d0,f64 *d1) {
    u32 cls; nimbus_fp_ps_madd(fpscr,a0,a1,c0,c1,b0,b1,subtract,negative,d0,d1,&cls); return cls;
}
#endif

/* Nimbus 0.1.0; options 68f859abb7678289f8fce39c75321e69d9aac35f5bc1a905d7306e9eb84fd366. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_802D0320(NimbusCPU *cpu) {
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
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
        case 0x802D0320u: goto n_802D0320;
        case 0x802D0324u: goto n_802D0324;
        case 0x802D0328u: goto n_802D0328;
        case 0x802D032Cu: goto n_802D032C;
        case 0x802D0330u: goto n_802D0330;
        case 0x802D0334u: goto n_802D0334;
        case 0x802D0338u: goto n_802D0338;
        case 0x802D033Cu: goto n_802D033C;
        case 0x802D0340u: goto n_802D0340;
        case 0x802D0344u: goto n_802D0344;
        case 0x802D0348u: goto n_802D0348;
        case 0x802D034Cu: goto n_802D034C;
        case 0x802D0350u: goto n_802D0350;
        case 0x802D0354u: goto n_802D0354;
        case 0x802D0358u: goto n_802D0358;
        case 0x802D035Cu: goto n_802D035C;
        case 0x802D0360u: goto n_802D0360;
        case 0x802D0364u: goto n_802D0364;
        case 0x802D0368u: goto n_802D0368;
        case 0x802D036Cu: goto n_802D036C;
        case 0x802D0370u: goto n_802D0370;
        case 0x802D0374u: goto n_802D0374;
        case 0x802D0378u: goto n_802D0378;
        case 0x802D037Cu: goto n_802D037C;
        case 0x802D0380u: goto n_802D0380;
        case 0x802D0384u: goto n_802D0384;
        case 0x802D0388u: goto n_802D0388;
        case 0x802D038Cu: goto n_802D038C;
        case 0x802D0390u: goto n_802D0390;
        case 0x802D0394u: goto n_802D0394;
        case 0x802D0398u: goto n_802D0398;
        case 0x802D039Cu: goto n_802D039C;
        case 0x802D03A0u: goto n_802D03A0;
        case 0x802D03A4u: goto n_802D03A4;
        case 0x802D03A8u: goto n_802D03A8;
        case 0x802D03ACu: goto n_802D03AC;
        case 0x802D03B0u: goto n_802D03B0;
        case 0x802D03B4u: goto n_802D03B4;
        case 0x802D03B8u: goto n_802D03B8;
        case 0x802D03BCu: goto n_802D03BC;
        case 0x802D03C0u: goto n_802D03C0;
        case 0x802D03C4u: goto n_802D03C4;
        case 0x802D03C8u: goto n_802D03C8;
        case 0x802D03CCu: goto n_802D03CC;
        case 0x802D03D0u: goto n_802D03D0;
        case 0x802D03D4u: goto n_802D03D4;
        case 0x802D03D8u: goto n_802D03D8;
        case 0x802D03DCu: goto n_802D03DC;
        case 0x802D03E0u: goto n_802D03E0;
        case 0x802D03E4u: goto n_802D03E4;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_802D0320: {
        /* @nimbus pc=802D0320 word=E0038000 op=psq_l */
        cpu->pc = 0x802D0320u;
        n_downcount -= 27;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v4;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        const f64 v5 = nimbus_psq_f32(v4);
        n_fpr_0 = v5;
        n_ps1_0 = 1.0;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->ps1[0] = n_ps1_0;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D0324: {
        /* @nimbus pc=802D0324 word=E0230004 op=psq_l */
        cpu->pc = 0x802D0324u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->ps1[0] = n_ps1_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v4;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        const f64 v5 = nimbus_psq_f32(v4);
        u64 n_tx_v6;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v2 + 0x4u), 4u, &n_tx_v6)) return;
        const u32 v6 = (u32)n_tx_v6;
        const f64 v7 = nimbus_psq_f32(v6);
        n_fpr_1 = v5;
        n_ps1_1 = v7;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D0328: {
        /* @nimbus pc=802D0328 word=E0438010 op=psq_l */
        cpu->pc = 0x802D0328u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v4;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        const f64 v5 = nimbus_psq_f32(v4);
        n_fpr_2 = v5;
        n_ps1_2 = 1.0;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D032C: {
        /* @nimbus pc=802D032C word=10C104A0 op=ps_merge10 */
        cpu->pc = 0x802D032Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_ps1_1;
        const f64 v2 = v1;
        const f64 v3 = n_fpr_0;
        const f64 v4 = v3;
        n_fpr_6 = v2;
        n_ps1_6 = v4;
    }
    n_802D0330: {
        /* @nimbus pc=802D0330 word=E0630014 op=psq_l */
        cpu->pc = 0x802D0330u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[6] = n_fpr_6;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[6] = n_ps1_6;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v4;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        const f64 v5 = nimbus_psq_f32(v4);
        u64 n_tx_v6;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v2 + 0x4u), 4u, &n_tx_v6)) return;
        const u32 v6 = (u32)n_tx_v6;
        const f64 v7 = nimbus_psq_f32(v6);
        n_fpr_3 = v5;
        n_ps1_3 = v7;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[6] = n_fpr_6;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[6] = n_ps1_6;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D0334: {
        /* @nimbus pc=802D0334 word=E0838020 op=psq_l */
        cpu->pc = 0x802D0334u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[6] = n_fpr_6;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[6] = n_ps1_6;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v4;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        const f64 v5 = nimbus_psq_f32(v4);
        n_fpr_4 = v5;
        n_ps1_4 = 1.0;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[6] = n_ps1_6;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D0338: {
        /* @nimbus pc=802D0338 word=10E314A0 op=ps_merge10 */
        cpu->pc = 0x802D0338u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[6] = n_ps1_6;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_ps1_3;
        const f64 v2 = v1;
        const f64 v3 = n_fpr_2;
        const f64 v4 = v3;
        n_fpr_7 = v2;
        n_ps1_7 = v4;
    }
    n_802D033C: {
        /* @nimbus pc=802D033C word=E0A30024 op=psq_l */
        cpu->pc = 0x802D033Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[6] = n_ps1_6;
            cpu->ps1[7] = n_ps1_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v4;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        const f64 v5 = nimbus_psq_f32(v4);
        u64 n_tx_v6;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v2 + 0x4u), 4u, &n_tx_v6)) return;
        const u32 v6 = (u32)n_tx_v6;
        const f64 v7 = nimbus_psq_f32(v6);
        n_fpr_5 = v5;
        n_ps1_5 = v7;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[6] = n_ps1_6;
            cpu->ps1[7] = n_ps1_7;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D0340: {
        /* @nimbus pc=802D0340 word=116301B2 op=ps_mul */
        cpu->pc = 0x802D0340u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[6] = n_ps1_6;
            cpu->ps1[7] = n_ps1_7;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_mul(n_fpr_3, n_ps1_3, n_fpr_6, n_ps1_6, &v1, &v2);
        n_fpr_11 = v1;
        n_ps1_11 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D0344: {
        /* @nimbus pc=802D0344 word=110524A0 op=ps_merge10 */
        cpu->pc = 0x802D0344u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[6] = n_ps1_6;
            cpu->ps1[7] = n_ps1_7;
            cpu->ps1[11] = n_ps1_11;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_ps1_5;
        const f64 v2 = v1;
        const f64 v3 = n_fpr_4;
        const f64 v4 = v3;
        n_fpr_8 = v2;
        n_ps1_8 = v4;
    }
    n_802D0348: {
        /* @nimbus pc=802D0348 word=11A501F2 op=ps_mul */
        cpu->pc = 0x802D0348u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[6] = n_ps1_6;
            cpu->ps1[7] = n_ps1_7;
            cpu->ps1[8] = n_ps1_8;
            cpu->ps1[11] = n_ps1_11;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_mul(n_fpr_5, n_ps1_5, n_fpr_7, n_ps1_7, &v1, &v2);
        n_fpr_13 = v1;
        n_ps1_13 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D034C: {
        /* @nimbus pc=802D034C word=116159F8 op=ps_msub */
        cpu->pc = 0x802D034Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[6] = n_ps1_6;
            cpu->ps1[7] = n_ps1_7;
            cpu->ps1[8] = n_ps1_8;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_madd(cpu->fpscr, n_fpr_1, n_ps1_1, n_fpr_7, n_ps1_7, n_fpr_11, n_ps1_11, 0x1u, 0x0u, &v1, &v2);
        cpu->fpr[7] = n_fpr_7;
        cpu->fpr[11] = n_fpr_11;
        cpu->ps1[7] = n_ps1_7;
        cpu->ps1[11] = n_ps1_11;
        n_fpr_11 = v1;
        n_ps1_11 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D0350: {
        /* @nimbus pc=802D0350 word=11810232 op=ps_mul */
        cpu->pc = 0x802D0350u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[6] = n_ps1_6;
            cpu->ps1[8] = n_ps1_8;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_mul(n_fpr_1, n_ps1_1, n_fpr_8, n_ps1_8, &v1, &v2);
        n_fpr_12 = v1;
        n_ps1_12 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D0354: {
        /* @nimbus pc=802D0354 word=11A36A38 op=ps_msub */
        cpu->pc = 0x802D0354u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[6] = n_ps1_6;
            cpu->ps1[8] = n_ps1_8;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_madd(cpu->fpscr, n_fpr_3, n_ps1_3, n_fpr_8, n_ps1_8, n_fpr_13, n_ps1_13, 0x1u, 0x0u, &v1, &v2);
        cpu->fpr[8] = n_fpr_8;
        cpu->fpr[13] = n_fpr_13;
        cpu->ps1[8] = n_ps1_8;
        cpu->ps1[13] = n_ps1_13;
        n_fpr_13 = v1;
        n_ps1_13 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D0358: {
        /* @nimbus pc=802D0358 word=118561B8 op=ps_msub */
        cpu->pc = 0x802D0358u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[6] = n_ps1_6;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_madd(cpu->fpscr, n_fpr_5, n_ps1_5, n_fpr_6, n_ps1_6, n_fpr_12, n_ps1_12, 0x1u, 0x0u, &v1, &v2);
        cpu->fpr[6] = n_fpr_6;
        cpu->fpr[12] = n_fpr_12;
        cpu->ps1[6] = n_ps1_6;
        cpu->ps1[12] = n_ps1_12;
        n_fpr_12 = v1;
        n_ps1_12 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D035C: {
        /* @nimbus pc=802D035C word=11430132 op=ps_mul */
        cpu->pc = 0x802D035Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_mul(n_fpr_3, n_ps1_3, n_fpr_4, n_ps1_4, &v1, &v2);
        n_fpr_10 = v1;
        n_ps1_10 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D0360: {
        /* @nimbus pc=802D0360 word=11200172 op=ps_mul */
        cpu->pc = 0x802D0360u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[10] = n_ps1_10;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_mul(n_fpr_0, n_ps1_0, n_fpr_5, n_ps1_5, &v1, &v2);
        n_fpr_9 = v1;
        n_ps1_9 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D0364: {
        /* @nimbus pc=802D0364 word=110100B2 op=ps_mul */
        cpu->pc = 0x802D0364u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[9] = n_ps1_9;
            cpu->ps1[10] = n_ps1_10;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_mul(n_fpr_1, n_ps1_1, n_fpr_2, n_ps1_2, &v1, &v2);
        n_fpr_8 = v1;
        n_ps1_8 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D0368: {
        /* @nimbus pc=802D0368 word=11425178 op=ps_msub */
        cpu->pc = 0x802D0368u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[8] = n_ps1_8;
            cpu->ps1[9] = n_ps1_9;
            cpu->ps1[10] = n_ps1_10;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_madd(cpu->fpscr, n_fpr_2, n_ps1_2, n_fpr_5, n_ps1_5, n_fpr_10, n_ps1_10, 0x1u, 0x0u, &v1, &v2);
        cpu->fpr[5] = n_fpr_5;
        cpu->fpr[10] = n_fpr_10;
        cpu->ps1[5] = n_ps1_5;
        cpu->ps1[10] = n_ps1_10;
        n_fpr_10 = v1;
        cpu->fpr[10] = n_fpr_10;
        n_ps1_10 = v2;
        cpu->ps1[10] = n_ps1_10;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D036C: {
        /* @nimbus pc=802D036C word=11214938 op=ps_msub */
        cpu->pc = 0x802D036Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[8] = n_ps1_8;
            cpu->ps1[9] = n_ps1_9;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_madd(cpu->fpscr, n_fpr_1, n_ps1_1, n_fpr_4, n_ps1_4, n_fpr_9, n_ps1_9, 0x1u, 0x0u, &v1, &v2);
        cpu->fpr[9] = n_fpr_9;
        cpu->ps1[9] = n_ps1_9;
        n_fpr_9 = v1;
        cpu->fpr[9] = n_fpr_9;
        n_ps1_9 = v2;
        cpu->ps1[9] = n_ps1_9;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D0370: {
        /* @nimbus pc=802D0370 word=110040F8 op=ps_msub */
        cpu->pc = 0x802D0370u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[3] = n_ps1_3;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[8] = n_ps1_8;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_madd(cpu->fpscr, n_fpr_0, n_ps1_0, n_fpr_3, n_ps1_3, n_fpr_8, n_ps1_8, 0x1u, 0x0u, &v1, &v2);
        cpu->fpr[3] = n_fpr_3;
        cpu->fpr[8] = n_fpr_8;
        cpu->ps1[3] = n_ps1_3;
        cpu->ps1[8] = n_ps1_8;
        n_fpr_8 = v1;
        cpu->fpr[8] = n_fpr_8;
        n_ps1_8 = v2;
        cpu->ps1[8] = n_ps1_8;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D0374: {
        /* @nimbus pc=802D0374 word=10E00372 op=ps_mul */
        cpu->pc = 0x802D0374u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_mul(n_fpr_0, n_ps1_0, n_fpr_13, n_ps1_13, &v1, &v2);
        cpu->fpr[0] = n_fpr_0;
        cpu->fpr[13] = n_fpr_13;
        cpu->ps1[0] = n_ps1_0;
        cpu->ps1[13] = n_ps1_13;
        n_fpr_7 = v1;
        n_ps1_7 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D0378: {
        /* @nimbus pc=802D0378 word=10210828 op=ps_sub */
        cpu->pc = 0x802D0378u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->ps1[1] = n_ps1_1;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[7] = n_ps1_7;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_sub(n_fpr_1, n_ps1_1, n_fpr_1, n_ps1_1, &v1, &v2);
        cpu->fpr[1] = n_fpr_1;
        cpu->ps1[1] = n_ps1_1;
        n_fpr_1 = v1;
        n_ps1_1 = v2;
        cpu->ps1[1] = n_ps1_1;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D037C: {
        /* @nimbus pc=802D037C word=10E23B3A op=ps_madd */
        cpu->pc = 0x802D037Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->ps1[2] = n_ps1_2;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[7] = n_ps1_7;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_madd(cpu->fpscr, n_fpr_2, n_ps1_2, n_fpr_12, n_ps1_12, n_fpr_7, n_ps1_7, 0x0u, 0x0u, &v1, &v2);
        cpu->fpr[2] = n_fpr_2;
        cpu->fpr[7] = n_fpr_7;
        cpu->fpr[12] = n_fpr_12;
        cpu->ps1[2] = n_ps1_2;
        cpu->ps1[7] = n_ps1_7;
        cpu->ps1[12] = n_ps1_12;
        n_fpr_7 = v1;
        n_ps1_7 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D0380: {
        /* @nimbus pc=802D0380 word=10E43AFA op=ps_madd */
        cpu->pc = 0x802D0380u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->ps1[4] = n_ps1_4;
            cpu->ps1[7] = n_ps1_7;
            cpu->ps1[11] = n_ps1_11;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_madd(cpu->fpscr, n_fpr_4, n_ps1_4, n_fpr_11, n_ps1_11, n_fpr_7, n_ps1_7, 0x0u, 0x0u, &v1, &v2);
        cpu->fpr[4] = n_fpr_4;
        cpu->fpr[7] = n_fpr_7;
        cpu->fpr[11] = n_fpr_11;
        cpu->ps1[4] = n_ps1_4;
        cpu->ps1[7] = n_ps1_7;
        cpu->ps1[11] = n_ps1_11;
        n_fpr_7 = v1;
        n_ps1_7 = v2;
        cpu->ps1[7] = n_ps1_7;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D0384: {
        /* @nimbus pc=802D0384 word=10070840 op=ps_cmpo0 */
        cpu->pc = 0x802D0384u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v2 = n_fpr_1;
        cpu->fpr[1] = n_fpr_1;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x1u);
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
    n_802D0388: {
        /* @nimbus pc=802D0388 word=4082000C op=bc */
        cpu->pc = 0x802D0388u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_802D0394;
        }
    }
    n_802D038C: {
        /* @nimbus pc=802D038C word=38600000 op=addi */
        cpu->pc = 0x802D038Cu;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_802D0390: {
        /* @nimbus pc=802D0390 word=4E800020 op=bclr */
        cpu->pc = 0x802D0390u;
        const u32 v0 = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D0394: {
        /* @nimbus pc=802D0394 word=EC003830 op=fres */
        cpu->pc = 0x802D0394u;
        n_downcount -= 21;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        f64 v2;
        cpu->downcount = n_downcount;
        const bool v3 = nimbus_ppc_fres(cpu, v1, &v2);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_1 = cpu->fpr[1];
        n_fpr_7 = cpu->fpr[7];
        n_fpr_8 = cpu->fpr[8];
        n_fpr_9 = cpu->fpr[9];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
        n_fpr_13 = cpu->fpr[13];
        n_ps1_0 = cpu->ps1[0];
        n_ps1_7 = cpu->ps1[7];
        n_ps1_8 = cpu->ps1[8];
        n_ps1_9 = cpu->ps1[9];
        n_ps1_10 = cpu->ps1[10];
        n_ps1_11 = cpu->ps1[11];
        n_ps1_12 = cpu->ps1[12];
        n_ps1_13 = cpu->ps1[13];
        if (v3) {
            n_fpr_0 = v2;
            n_ps1_0 = v2;
        }
    }
    n_802D0398: {
        /* @nimbus pc=802D0398 word=F024800C op=psq_st */
        cpu->pc = 0x802D0398u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->ps1[0] = n_ps1_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0xCu);
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_psq_store_f32(n_fpr_1)))) return;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->ps1[0] = n_ps1_0;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D039C: {
        /* @nimbus pc=802D039C word=10C0002A op=ps_add */
        cpu->pc = 0x802D039Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->ps1[0] = n_ps1_0;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_add(n_fpr_0, n_ps1_0, n_fpr_0, n_ps1_0, &v1, &v2);
        n_fpr_6 = v1;
        n_ps1_6 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D03A0: {
        /* @nimbus pc=802D03A0 word=10A00032 op=ps_mul */
        cpu->pc = 0x802D03A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->ps1[0] = n_ps1_0;
            cpu->ps1[6] = n_ps1_6;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_mul(n_fpr_0, n_ps1_0, n_fpr_0, n_ps1_0, &v1, &v2);
        cpu->fpr[0] = n_fpr_0;
        cpu->ps1[0] = n_ps1_0;
        n_fpr_5 = v1;
        n_ps1_5 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D03A4: {
        /* @nimbus pc=802D03A4 word=F024801C op=psq_st */
        cpu->pc = 0x802D03A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[6] = n_ps1_6;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x1Cu);
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_psq_store_f32(n_fpr_1)))) return;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[6] = n_ps1_6;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D03A8: {
        /* @nimbus pc=802D03A8 word=1007317C op=ps_nmsub */
        cpu->pc = 0x802D03A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->ps1[5] = n_ps1_5;
            cpu->ps1[6] = n_ps1_6;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_madd(cpu->fpscr, n_fpr_7, n_ps1_7, n_fpr_5, n_ps1_5, n_fpr_6, n_ps1_6, 0x1u, 0x1u, &v1, &v2);
        cpu->fpr[5] = n_fpr_5;
        cpu->fpr[6] = n_fpr_6;
        cpu->ps1[5] = n_ps1_5;
        cpu->ps1[6] = n_ps1_6;
        n_fpr_0 = v1;
        n_ps1_0 = v2;
        cpu->ps1[0] = n_ps1_0;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D03AC: {
        /* @nimbus pc=802D03AC word=F024802C op=psq_st */
        cpu->pc = 0x802D03ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x2Cu);
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_psq_store_f32(n_fpr_1)))) return;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D03B0: {
        /* @nimbus pc=802D03B0 word=11AD0018 op=ps_muls0 */
        cpu->pc = 0x802D03B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_muls0(n_fpr_13, n_ps1_13, n_fpr_0, &v1, &v2);
        n_fpr_13 = v1;
        n_ps1_13 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D03B4: {
        /* @nimbus pc=802D03B4 word=118C0018 op=ps_muls0 */
        cpu->pc = 0x802D03B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_muls0(n_fpr_12, n_ps1_12, n_fpr_0, &v1, &v2);
        n_fpr_12 = v1;
        n_ps1_12 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D03B8: {
        /* @nimbus pc=802D03B8 word=116B0018 op=ps_muls0 */
        cpu->pc = 0x802D03B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[12] = n_ps1_12;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_muls0(n_fpr_11, n_ps1_11, n_fpr_0, &v1, &v2);
        n_fpr_11 = v1;
        n_ps1_11 = v2;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D03BC: {
        /* @nimbus pc=802D03BC word=F1A40000 op=psq_st */
        cpu->pc = 0x802D03BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->ps1[13] = n_ps1_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_psq_store_f32(n_fpr_13)))) return;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v2 + 0x4u), 4u, (u64)(nimbus_psq_store_f32(n_ps1_13)))) return;
        cpu->ps1[13] = n_ps1_13;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D03C0: {
        /* @nimbus pc=802D03C0 word=F1840010 op=psq_st */
        cpu->pc = 0x802D03C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->ps1[11] = n_ps1_11;
            cpu->ps1[12] = n_ps1_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x10u);
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_psq_store_f32(n_fpr_12)))) return;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v2 + 0x4u), 4u, (u64)(nimbus_psq_store_f32(n_ps1_12)))) return;
        cpu->ps1[12] = n_ps1_12;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->ps1[11] = n_ps1_11;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D03C4: {
        /* @nimbus pc=802D03C4 word=114A0018 op=ps_muls0 */
        cpu->pc = 0x802D03C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->ps1[11] = n_ps1_11;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_muls0(n_fpr_10, n_ps1_10, n_fpr_0, &v1, &v2);
        n_fpr_10 = v1;
        n_ps1_10 = v2;
        cpu->ps1[10] = n_ps1_10;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D03C8: {
        /* @nimbus pc=802D03C8 word=11290018 op=ps_muls0 */
        cpu->pc = 0x802D03C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ps1[11] = n_ps1_11;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_muls0(n_fpr_9, n_ps1_9, n_fpr_0, &v1, &v2);
        n_fpr_9 = v1;
        n_ps1_9 = v2;
        cpu->ps1[9] = n_ps1_9;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D03CC: {
        /* @nimbus pc=802D03CC word=F1640020 op=psq_st */
        cpu->pc = 0x802D03CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->ps1[11] = n_ps1_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x20u);
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_psq_store_f32(n_fpr_11)))) return;
        cpu->fpr[11] = n_fpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v2 + 0x4u), 4u, (u64)(nimbus_psq_store_f32(n_ps1_11)))) return;
        cpu->ps1[11] = n_ps1_11;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D03D0: {
        /* @nimbus pc=802D03D0 word=F1448008 op=psq_st */
        cpu->pc = 0x802D03D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_psq_store_f32(n_fpr_10)))) return;
        cpu->fpr[10] = n_fpr_10;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D03D4: {
        /* @nimbus pc=802D03D4 word=11080018 op=ps_muls0 */
        cpu->pc = 0x802D03D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        f64 v1;
        f64 v2;
        const u32 v3 = nimbus_hand_ps_muls0(n_fpr_8, n_ps1_8, n_fpr_0, &v1, &v2);
        cpu->fpr[0] = n_fpr_0;
        n_fpr_8 = v1;
        n_ps1_8 = v2;
        cpu->ps1[8] = n_ps1_8;
        cpu->fpscr = nimbus_fp_set_fprf(cpu->fpscr, v3);
    }
    n_802D03D8: {
        /* @nimbus pc=802D03D8 word=38600001 op=addi */
        cpu->pc = 0x802D03D8u;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_802D03DC: {
        /* @nimbus pc=802D03DC word=F1248018 op=psq_st */
        cpu->pc = 0x802D03DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x18u);
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_psq_store_f32(n_fpr_9)))) return;
        cpu->fpr[9] = n_fpr_9;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D03E0: {
        /* @nimbus pc=802D03E0 word=F1048028 op=psq_st */
        cpu->pc = 0x802D03E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x28u);
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_psq_store_f32(n_fpr_8)))) return;
        cpu->fpr[8] = n_fpr_8;
        const u32 v3 = cpu->exception;
        if ((v3 != 0x0u)) {
            cpu->downcount = n_downcount;
            return;
        }
    }
    n_802D03E4: {
        /* @nimbus pc=802D03E4 word=4E800020 op=bclr */
        cpu->pc = 0x802D03E4u;
        const u32 v0 = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            return;
        }
    }
    cpu->pc = 0x802D03E8u;
    cpu->downcount = n_downcount;
    return;
}

void func_802D0320(NimbusCPU *cpu) {
    NimbusHandTx2 frame;
    if (cpu->pc != 0x802D0320u || !nimbus_hand_psmtx_mode(cpu) || !nimbus_hand_tx2_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_802D0320_base(cpu);
        return;
    }
    nimbus_hand_br_func_802D0320(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx2_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_802D0320_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx2_commit(cpu, &frame);
    if (frame.indirect) NIMBUS_TEST_INDIRECT(frame.indirect_target, frame.indirect_return);
}

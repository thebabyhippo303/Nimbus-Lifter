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

/* Nimbus 0.1.0; options 974db517f9ce0986f4655aec52b334c7bfefc770e8a2091b35248faf16f82095. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_8025E078(NimbusCPU *cpu) {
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
    u32 n_gpr_29 = cpu->gpr[29];
    u32 n_gpr_30 = cpu->gpr[30];
    u32 n_gpr_31 = cpu->gpr[31];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_9 = cpu->fpr[9];
    f64 n_fpr_10 = cpu->fpr[10];
    f64 n_fpr_11 = cpu->fpr[11];
    f64 n_fpr_12 = cpu->fpr[12];
    f64 n_fpr_13 = cpu->fpr[13];
    f64 n_ps1_0 = cpu->ps1[0];
    f64 n_ps1_9 = cpu->ps1[9];
    f64 n_ps1_10 = cpu->ps1[10];
    f64 n_ps1_11 = cpu->ps1[11];
    f64 n_ps1_12 = cpu->ps1[12];
    f64 n_ps1_13 = cpu->ps1[13];
    u32 n_lr = cpu->lr;
    s64 n_downcount = cpu->downcount;
    switch (cpu->pc) {
        case 0x8025E078u: goto n_8025E078;
        case 0x8025E07Cu: goto n_8025E07C;
        case 0x8025E080u: goto n_8025E080;
        case 0x8025E084u: goto n_8025E084;
        case 0x8025E088u: goto n_8025E088;
        case 0x8025E08Cu: goto n_8025E08C;
        case 0x8025E090u: goto n_8025E090;
        case 0x8025E094u: goto n_8025E094;
        case 0x8025E098u: goto n_8025E098;
        case 0x8025E09Cu: goto n_8025E09C;
        case 0x8025E0A0u: goto n_8025E0A0;
        case 0x8025E0A4u: goto n_8025E0A4;
        case 0x8025E0A8u: goto n_8025E0A8;
        case 0x8025E0ACu: goto n_8025E0AC;
        case 0x8025E0B0u: goto n_8025E0B0;
        case 0x8025E0B4u: goto n_8025E0B4;
        case 0x8025E0B8u: goto n_8025E0B8;
        case 0x8025E0BCu: goto n_8025E0BC;
        case 0x8025E0C0u: goto n_8025E0C0;
        case 0x8025E0C4u: goto n_8025E0C4;
        case 0x8025E0C8u: goto n_8025E0C8;
        case 0x8025E0CCu: goto n_8025E0CC;
        case 0x8025E0D0u: goto n_8025E0D0;
        case 0x8025E0D4u: goto n_8025E0D4;
        case 0x8025E0D8u: goto n_8025E0D8;
        case 0x8025E0DCu: goto n_8025E0DC;
        case 0x8025E0E0u: goto n_8025E0E0;
        case 0x8025E0E4u: goto n_8025E0E4;
        case 0x8025E0E8u: goto n_8025E0E8;
        case 0x8025E0ECu: goto n_8025E0EC;
        case 0x8025E0F0u: goto n_8025E0F0;
        case 0x8025E0F4u: goto n_8025E0F4;
        case 0x8025E0F8u: goto n_8025E0F8;
        case 0x8025E0FCu: goto n_8025E0FC;
        case 0x8025E100u: goto n_8025E100;
        case 0x8025E104u: goto n_8025E104;
        case 0x8025E108u: goto n_8025E108;
        case 0x8025E10Cu: goto n_8025E10C;
        case 0x8025E110u: goto n_8025E110;
        case 0x8025E114u: goto n_8025E114;
        case 0x8025E118u: goto n_8025E118;
        case 0x8025E11Cu: goto n_8025E11C;
        case 0x8025E120u: goto n_8025E120;
        case 0x8025E124u: goto n_8025E124;
        case 0x8025E128u: goto n_8025E128;
        case 0x8025E12Cu: goto n_8025E12C;
        case 0x8025E130u: goto n_8025E130;
        case 0x8025E134u: goto n_8025E134;
        case 0x8025E138u: goto n_8025E138;
        case 0x8025E13Cu: goto n_8025E13C;
        case 0x8025E140u: goto n_8025E140;
        case 0x8025E144u: goto n_8025E144;
        case 0x8025E148u: goto n_8025E148;
        case 0x8025E14Cu: goto n_8025E14C;
        case 0x8025E150u: goto n_8025E150;
        case 0x8025E154u: goto n_8025E154;
        case 0x8025E158u: goto n_8025E158;
        case 0x8025E15Cu: goto n_8025E15C;
        case 0x8025E160u: goto n_8025E160;
        case 0x8025E164u: goto n_8025E164;
        case 0x8025E168u: goto n_8025E168;
        case 0x8025E16Cu: goto n_8025E16C;
        case 0x8025E170u: goto n_8025E170;
        case 0x8025E174u: goto n_8025E174;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_8025E078: {
        /* @nimbus pc=8025E078 word=9421FFB8 op=stwu */
        cpu->pc = 0x8025E078u;
        n_downcount -= 84;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFFB8u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_8025E07C: {
        /* @nimbus pc=8025E07C word=BFA1003C op=stmw */
        cpu->pc = 0x8025E07Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        const u32 v2 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
    }
    n_8025E080: {
        /* @nimbus pc=8025E080 word=3BC00001 op=addi */
        cpu->pc = 0x8025E080u;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_30 = v0;
    }
    n_8025E084: {
        /* @nimbus pc=8025E084 word=7C6A1B78 op=or */
        cpu->pc = 0x8025E084u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_10 = v2;
    }
    n_8025E088: {
        /* @nimbus pc=8025E088 word=93C40000 op=stw */
        cpu->pc = 0x8025E088u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8025E08C: {
        /* @nimbus pc=8025E08C word=390A00F0 op=addi */
        cpu->pc = 0x8025E08Cu;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0xF0u);
        n_gpr_8 = v1;
    }
    n_8025E090: {
        /* @nimbus pc=8025E090 word=38CA00E0 op=addi */
        cpu->pc = 0x8025E090u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0xE0u);
        n_gpr_6 = v1;
    }
    n_8025E094: {
        /* @nimbus pc=8025E094 word=392A00E4 op=addi */
        cpu->pc = 0x8025E094u;
        const u32 v0 = n_gpr_10;
        const u32 v1 = (v0 + 0xE4u);
        n_gpr_9 = v1;
    }
    n_8025E098: {
        /* @nimbus pc=8025E098 word=C0060020 op=lfs */
        cpu->pc = 0x8025E098u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[30] = n_gpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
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
    n_8025E09C: {
        /* @nimbus pc=8025E09C word=38E10008 op=addi */
        cpu->pc = 0x8025E09Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_7 = v1;
    }
    n_8025E0A0: {
        /* @nimbus pc=8025E0A0 word=C1280004 op=lfs */
        cpu->pc = 0x8025E0A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[30] = n_gpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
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
    n_8025E0A4: {
        /* @nimbus pc=8025E0A4 word=38A40014 op=addi */
        cpu->pc = 0x8025E0A4u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x14u);
        n_gpr_5 = v1;
    }
    n_8025E0A8: {
        /* @nimbus pc=8025E0A8 word=C1480008 op=lfs */
        cpu->pc = 0x8025E0A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[30] = n_gpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_8;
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
    n_8025E0AC: {
        /* @nimbus pc=8025E0AC word=3BA40020 op=addi */
        cpu->pc = 0x8025E0ACu;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x20u);
        n_gpr_29 = v1;
    }
    n_8025E0B0: {
        /* @nimbus pc=8025E0B0 word=C16A00F0 op=lfs */
        cpu->pc = 0x8025E0B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_10;
        const u32 v2 = (v1 + 0xF0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_8025E0B4: {
        /* @nimbus pc=8025E0B4 word=ED290032 op=fmuls */
        cpu->pc = 0x8025E0B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[5] = n_gpr_5;
            cpu->gpr[6] = n_gpr_6;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[5] = n_gpr_5;
        cpu->gpr[6] = n_gpr_6;
        cpu->gpr[7] = n_gpr_7;
        cpu->gpr[8] = n_gpr_8;
        cpu->gpr[9] = n_gpr_9;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[29] = n_gpr_29;
        cpu->gpr[30] = n_gpr_30;
        cpu->downcount = n_downcount;
        nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0x0u);
    }
    n_8025E0B8: {
        /* @nimbus pc=8025E0B8 word=ED4A0032 op=fmuls */
        cpu->pc = 0x8025E0B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_8025E0BC: {
        /* @nimbus pc=8025E0BC word=D121002C op=stfs */
        cpu->pc = 0x8025E0BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8025E0C0: {
        /* @nimbus pc=8025E0C0 word=ED6B0032 op=fmuls */
        cpu->pc = 0x8025E0C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_10 = cpu->fpr[10];
        n_fpr_11 = cpu->fpr[11];
    }
    n_8025E0C4: {
        /* @nimbus pc=8025E0C4 word=D1410030 op=stfs */
        cpu->pc = 0x8025E0C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_10;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8025E0C8: {
        /* @nimbus pc=8025E0C8 word=D1610028 op=stfs */
        cpu->pc = 0x8025E0C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8025E0CC: {
        /* @nimbus pc=8025E0CC word=38600001 op=addi */
        cpu->pc = 0x8025E0CCu;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8025E0D0: {
        /* @nimbus pc=8025E0D0 word=C1A90008 op=lfs */
        cpu->pc = 0x8025E0D0u;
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
    n_8025E0D4: {
        /* @nimbus pc=8025E0D4 word=C1890004 op=lfs */
        cpu->pc = 0x8025E0D4u;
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
    n_8025E0D8: {
        /* @nimbus pc=8025E0D8 word=C00A00E4 op=lfs */
        cpu->pc = 0x8025E0D8u;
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
        const u32 v2 = (v1 + 0xE4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_8025E0DC: {
        /* @nimbus pc=8025E0DC word=EDAD502A op=fadds */
        cpu->pc = 0x8025E0DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    }
    n_8025E0E0: {
        /* @nimbus pc=8025E0E0 word=ED8C482A op=fadds */
        cpu->pc = 0x8025E0E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_13 = cpu->fpr[13];
    }
    n_8025E0E4: {
        /* @nimbus pc=8025E0E4 word=D1A10020 op=stfs */
        cpu->pc = 0x8025E0E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_8025E0E8: {
        /* @nimbus pc=8025E0E8 word=EC00582A op=fadds */
        cpu->pc = 0x8025E0E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    }
    n_8025E0EC: {
        /* @nimbus pc=8025E0EC word=D181001C op=stfs */
        cpu->pc = 0x8025E0ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_12;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8025E0F0: {
        /* @nimbus pc=8025E0F0 word=D0010018 op=stfs */
        cpu->pc = 0x8025E0F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_8025E0F4: {
        /* @nimbus pc=8025E0F4 word=8001001C op=lwz */
        cpu->pc = 0x8025E0F4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8025E0F8: {
        /* @nimbus pc=8025E0F8 word=81610018 op=lwz */
        cpu->pc = 0x8025E0F8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_8025E0FC: {
        /* @nimbus pc=8025E0FC word=81210020 op=lwz */
        cpu->pc = 0x8025E0FCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x20u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8025E100: {
        /* @nimbus pc=8025E100 word=91610008 op=stw */
        cpu->pc = 0x8025E100u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8025E104: {
        /* @nimbus pc=8025E104 word=9001000C op=stw */
        cpu->pc = 0x8025E104u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xCu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8025E108: {
        /* @nimbus pc=8025E108 word=91210010 op=stw */
        cpu->pc = 0x8025E108u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x10u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8025E10C: {
        /* @nimbus pc=8025E10C word=91640014 op=stw */
        cpu->pc = 0x8025E10Cu;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x14u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8025E110: {
        /* @nimbus pc=8025E110 word=80070004 op=lwz */
        cpu->pc = 0x8025E110u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8025E114: {
        /* @nimbus pc=8025E114 word=81270008 op=lwz */
        cpu->pc = 0x8025E114u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8025E118: {
        /* @nimbus pc=8025E118 word=90050004 op=stw */
        cpu->pc = 0x8025E118u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8025E11C: {
        /* @nimbus pc=8025E11C word=91250008 op=stw */
        cpu->pc = 0x8025E11Cu;
        const u32 v0 = n_gpr_5;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8025E120: {
        /* @nimbus pc=8025E120 word=93C40000 op=stw */
        cpu->pc = 0x8025E120u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8025E124: {
        /* @nimbus pc=8025E124 word=C1460020 op=lfs */
        cpu->pc = 0x8025E124u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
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
    n_8025E128: {
        /* @nimbus pc=8025E128 word=C0060024 op=lfs */
        cpu->pc = 0x8025E128u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_8025E12C: {
        /* @nimbus pc=8025E12C word=C1AA00F0 op=lfs */
        cpu->pc = 0x8025E12Cu;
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
        const u32 v2 = (v1 + 0xF0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        cpu->fpr[13] = n_fpr_13;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_8025E130: {
        /* @nimbus pc=8025E130 word=C1680004 op=lfs */
        cpu->pc = 0x8025E130u;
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
        n_fpr_11 = v4;
        cpu->fpr[11] = n_fpr_11;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_8025E134: {
        /* @nimbus pc=8025E134 word=EC005028 op=fsubs */
        cpu->pc = 0x8025E134u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    }
    n_8025E138: {
        /* @nimbus pc=8025E138 word=C1880008 op=lfs */
        cpu->pc = 0x8025E138u;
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
        n_fpr_12 = v4;
        cpu->fpr[12] = n_fpr_12;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_8025E13C: {
        /* @nimbus pc=8025E13C word=EDAD0032 op=fmuls */
        cpu->pc = 0x8025E13Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_8025E140: {
        /* @nimbus pc=8025E140 word=ED6B0032 op=fmuls */
        cpu->pc = 0x8025E140u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_13 = cpu->fpr[13];
    }
    n_8025E144: {
        /* @nimbus pc=8025E144 word=D1A10008 op=stfs */
        cpu->pc = 0x8025E144u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_8025E148: {
        /* @nimbus pc=8025E148 word=ED8C0032 op=fmuls */
        cpu->pc = 0x8025E148u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        n_fpr_11 = cpu->fpr[11];
        n_fpr_12 = cpu->fpr[12];
    }
    n_8025E14C: {
        /* @nimbus pc=8025E14C word=D161000C op=stfs */
        cpu->pc = 0x8025E14Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
        const f64 v3 = n_fpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_8025E150: {
        /* @nimbus pc=8025E150 word=D1810010 op=stfs */
        cpu->pc = 0x8025E150u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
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
    n_8025E154: {
        /* @nimbus pc=8025E154 word=80010008 op=lwz */
        cpu->pc = 0x8025E154u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8025E158: {
        /* @nimbus pc=8025E158 word=81270008 op=lwz */
        cpu->pc = 0x8025E158u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8025E15C: {
        /* @nimbus pc=8025E15C word=81670004 op=lwz */
        cpu->pc = 0x8025E15Cu;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_8025E160: {
        /* @nimbus pc=8025E160 word=90040020 op=stw */
        cpu->pc = 0x8025E160u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = (v0 + 0x20u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8025E164: {
        /* @nimbus pc=8025E164 word=913D0008 op=stw */
        cpu->pc = 0x8025E164u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8025E168: {
        /* @nimbus pc=8025E168 word=917D0004 op=stw */
        cpu->pc = 0x8025E168u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x4u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8025E16C: {
        /* @nimbus pc=8025E16C word=BBA1003C op=lmw */
        cpu->pc = 0x8025E16Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x3Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_29 = v2;
        cpu->gpr[29] = n_gpr_29;
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_30 = v3;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v4;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        n_gpr_31 = v4;
        cpu->gpr[31] = n_gpr_31;
    }
    n_8025E170: {
        /* @nimbus pc=8025E170 word=38210048 op=addi */
        cpu->pc = 0x8025E170u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x48u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_8025E174: {
        /* @nimbus pc=8025E174 word=4E800020 op=bclr */
        cpu->pc = 0x8025E174u;
        const u32 v0 = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            return;
        }
    }
    cpu->pc = 0x8025E178u;
    cpu->downcount = n_downcount;
    return;
}

void func_8025E078(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x8025E078u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_8025E078_base(cpu);
        return;
    }
    nimbus_hand_br_func_8025E078(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_8025E078_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

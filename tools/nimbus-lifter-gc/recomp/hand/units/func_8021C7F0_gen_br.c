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

/* Nimbus 0.1.0; options 181c365917709bcdbf5f4c3df5619dbdb70940ead06bef9d099130e1be6ce5e6. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_8021C7F0(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_5 = cpu->gpr[5];
    u32 n_gpr_6 = cpu->gpr[6];
    u32 n_gpr_7 = cpu->gpr[7];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_26 = cpu->gpr[26];
    u32 n_gpr_27 = cpu->gpr[27];
    u32 n_gpr_28 = cpu->gpr[28];
    u32 n_gpr_29 = cpu->gpr[29];
    u32 n_gpr_30 = cpu->gpr[30];
    u32 n_gpr_31 = cpu->gpr[31];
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
        case 0x8021C7F0u: goto n_8021C7F0;
        case 0x8021C7F4u: goto n_8021C7F4;
        case 0x8021C7F8u: goto n_8021C7F8;
        case 0x8021C7FCu: goto n_8021C7FC;
        case 0x8021C800u: goto n_8021C800;
        case 0x8021C804u: goto n_8021C804;
        case 0x8021C808u: goto n_8021C808;
        case 0x8021C80Cu: goto n_8021C80C;
        case 0x8021C810u: goto n_8021C810;
        case 0x8021C814u: goto n_8021C814;
        case 0x8021C818u: goto n_8021C818;
        case 0x8021C81Cu: goto n_8021C81C;
        case 0x8021C820u: goto n_8021C820;
        case 0x8021C824u: goto n_8021C824;
        case 0x8021C828u: goto n_8021C828;
        case 0x8021C82Cu: goto n_8021C82C;
        case 0x8021C830u: goto n_8021C830;
        case 0x8021C834u: goto n_8021C834;
        case 0x8021C838u: goto n_8021C838;
        case 0x8021C83Cu: goto n_8021C83C;
        case 0x8021C840u: goto n_8021C840;
        case 0x8021C844u: goto n_8021C844;
        case 0x8021C848u: goto n_8021C848;
        case 0x8021C84Cu: goto n_8021C84C;
        case 0x8021C850u: goto n_8021C850;
        case 0x8021C854u: goto n_8021C854;
        case 0x8021C858u: goto n_8021C858;
        case 0x8021C85Cu: goto n_8021C85C;
        case 0x8021C860u: goto n_8021C860;
        case 0x8021C864u: goto n_8021C864;
        case 0x8021C868u: goto n_8021C868;
        case 0x8021C86Cu: goto n_8021C86C;
        case 0x8021C870u: goto n_8021C870;
        case 0x8021C874u: goto n_8021C874;
        case 0x8021C878u: goto n_8021C878;
        case 0x8021C87Cu: goto n_8021C87C;
        case 0x8021C880u: goto n_8021C880;
        case 0x8021C884u: goto n_8021C884;
        case 0x8021C888u: goto n_8021C888;
        case 0x8021C88Cu: goto n_8021C88C;
        case 0x8021C890u: goto n_8021C890;
        case 0x8021C894u: goto n_8021C894;
        case 0x8021C898u: goto n_8021C898;
        case 0x8021C89Cu: goto n_8021C89C;
        case 0x8021C8A0u: goto n_8021C8A0;
        case 0x8021C8A4u: goto n_8021C8A4;
        case 0x8021C8A8u: goto n_8021C8A8;
        case 0x8021C8ACu: goto n_8021C8AC;
        case 0x8021C8B0u: goto n_8021C8B0;
        case 0x8021C8B4u: goto n_8021C8B4;
        case 0x8021C8B8u: goto n_8021C8B8;
        case 0x8021C8BCu: goto n_8021C8BC;
        case 0x8021C8C0u: goto n_8021C8C0;
        case 0x8021C8C4u: goto n_8021C8C4;
        case 0x8021C8C8u: goto n_8021C8C8;
        case 0x8021C8CCu: goto n_8021C8CC;
        case 0x8021C8D0u: goto n_8021C8D0;
        case 0x8021C8D4u: goto n_8021C8D4;
        case 0x8021C8D8u: goto n_8021C8D8;
        case 0x8021C8DCu: goto n_8021C8DC;
        case 0x8021C8E0u: goto n_8021C8E0;
        case 0x8021C8E4u: goto n_8021C8E4;
        case 0x8021C8E8u: goto n_8021C8E8;
        case 0x8021C8ECu: goto n_8021C8EC;
        case 0x8021C8F0u: goto n_8021C8F0;
        case 0x8021C8F4u: goto n_8021C8F4;
        case 0x8021C8F8u: goto n_8021C8F8;
        case 0x8021C8FCu: goto n_8021C8FC;
        case 0x8021C900u: goto n_8021C900;
        case 0x8021C904u: goto n_8021C904;
        case 0x8021C908u: goto n_8021C908;
        case 0x8021C90Cu: goto n_8021C90C;
        case 0x8021C910u: goto n_8021C910;
        case 0x8021C914u: goto n_8021C914;
        case 0x8021C918u: goto n_8021C918;
        case 0x8021C91Cu: goto n_8021C91C;
        case 0x8021C920u: goto n_8021C920;
        case 0x8021C924u: goto n_8021C924;
        case 0x8021C928u: goto n_8021C928;
        case 0x8021C92Cu: goto n_8021C92C;
        case 0x8021C930u: goto n_8021C930;
        case 0x8021C934u: goto n_8021C934;
        case 0x8021C938u: goto n_8021C938;
        case 0x8021C93Cu: goto n_8021C93C;
        case 0x8021C940u: goto n_8021C940;
        case 0x8021C944u: goto n_8021C944;
        case 0x8021C948u: goto n_8021C948;
        case 0x8021C94Cu: goto n_8021C94C;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_8021C7F0: {
        /* @nimbus pc=8021C7F0 word=9421FFE0 op=stwu */
        cpu->pc = 0x8021C7F0u;
        n_downcount -= 21;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFFE0u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_8021C7F4: {
        /* @nimbus pc=8021C7F4 word=7C0802A6 op=mfspr */
        cpu->pc = 0x8021C7F4u;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_8021C7F8: {
        /* @nimbus pc=8021C7F8 word=BF410008 op=stmw */
        cpu->pc = 0x8021C7F8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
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
    n_8021C7FC: {
        /* @nimbus pc=8021C7FC word=90010024 op=stw */
        cpu->pc = 0x8021C7FCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x24u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8021C800: {
        /* @nimbus pc=8021C800 word=7CDE3378 op=or */
        cpu->pc = 0x8021C800u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
    }
    n_8021C804: {
        /* @nimbus pc=8021C804 word=7C7C1B78 op=or */
        cpu->pc = 0x8021C804u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_28 = v2;
    }
    n_8021C808: {
        /* @nimbus pc=8021C808 word=801E0004 op=lwz */
        cpu->pc = 0x8021C808u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8021C80C: {
        /* @nimbus pc=8021C80C word=7C9B2378 op=or */
        cpu->pc = 0x8021C80Cu;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v0 | v1);
        n_gpr_27 = v2;
    }
    n_8021C810: {
        /* @nimbus pc=8021C810 word=7CBA2B78 op=or */
        cpu->pc = 0x8021C810u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_26 = v2;
    }
    n_8021C814: {
        /* @nimbus pc=8021C814 word=2C000000 op=cmpi */
        cpu->pc = 0x8021C814u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8021C818: {
        /* @nimbus pc=8021C818 word=41820120 op=bc */
        cpu->pc = 0x8021C818u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[30] = n_gpr_30;
            goto n_8021C938;
        }
    }
    n_8021C81C: {
        /* @nimbus pc=8021C81C word=54E90FFE op=rlwinm */
        cpu->pc = 0x8021C81Cu;
        n_downcount -= 6;
        const u32 v0 = n_gpr_7;
        const u32 v1 = (nimbus_rotl32(v0, 0x1u) & 0x1u);
        n_gpr_9 = v1;
    }
    n_8021C820: {
        /* @nimbus pc=8021C820 word=7CFD0E71 op=srawi */
        cpu->pc = 0x8021C820u;
        const u32 v0 = n_gpr_7;
        n_xer_ca = ((u32)(((u32)((((v0 & 0x80000000u) != 0x0u) && ((0x1u >= 0x20u) || ((v0 & ((0x1u << (0x1u & 0x1Fu)) - 0x1u)) != 0x0u)))))) & 1u);
        cpu->xer = (cpu->xer & 0xDFFFFFFFu) | (((u32)(n_xer_ca) & 1u) << 29);
        const u32 v1 = ((0x1u >= 0x20u) ? (((v0 & 0x80000000u) != 0x0u) ? 0xFFFFFFFFu : 0x0u) : ((v0 >> (0x1u & 0x1Fu)) | (((v0 & 0x80000000u) != 0x0u) ? (((0x1u & 0x1Fu) == 0x0u) ? 0x0u : (0xFFFFFFFFu << ((0x20u - (0x1u & 0x1Fu)) & 0x1Fu))) : 0x0u)));
        n_gpr_29 = v1;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_8021C824: {
        /* @nimbus pc=8021C824 word=7D274A14 op=add */
        cpu->pc = 0x8021C824u;
        const u32 v0 = n_gpr_7;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_9 = v3;
    }
    n_8021C828: {
        /* @nimbus pc=8021C828 word=7D290E70 op=srawi */
        cpu->pc = 0x8021C828u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        n_xer_ca = ((u32)(((u32)((((v0 & 0x80000000u) != 0x0u) && ((0x1u >= 0x20u) || ((v0 & ((0x1u << (0x1u & 0x1Fu)) - 0x1u)) != 0x0u)))))) & 1u);
        cpu->xer = (cpu->xer & 0xDFFFFFFFu) | (((u32)(n_xer_ca) & 1u) << 29);
        const u32 v1 = ((0x1u >= 0x20u) ? (((v0 & 0x80000000u) != 0x0u) ? 0xFFFFFFFFu : 0x0u) : ((v0 >> (0x1u & 0x1Fu)) | (((v0 & 0x80000000u) != 0x0u) ? (((0x1u & 0x1Fu) == 0x0u) ? 0x0u : (0xFFFFFFFFu << ((0x20u - (0x1u & 0x1Fu)) & 0x1Fu))) : 0x0u)));
        n_gpr_9 = v1;
    }
    n_8021C82C: {
        /* @nimbus pc=8021C82C word=3BE9FFFF op=addi */
        cpu->pc = 0x8021C82Cu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xFFFFFFFFu);
        n_gpr_31 = v1;
    }
    n_8021C830: {
        /* @nimbus pc=8021C830 word=40810108 op=bc */
        cpu->pc = 0x8021C830u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x0u))) {
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
            goto n_8021C938;
        }
    }
    n_8021C834: {
        /* @nimbus pc=8021C834 word=813E0004 op=lwz */
        cpu->pc = 0x8021C834u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8021C838: {
        /* @nimbus pc=8021C838 word=7C1F4800 op=cmp */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_8021C83C: {
        /* @nimbus pc=8021C83C word=4180000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[29] = n_gpr_29;
            goto n_8021C848;
        } else {
            cpu->gpr[9] = n_gpr_9;
        }
    }
    n_8021C840: {
        /* @nimbus pc=8021C840 word=3860FFFF op=addi */
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0xFFFFFFFFu);
        n_gpr_3 = v0;
    }
    n_8021C844: {
        /* @nimbus pc=8021C844 word=48000044 op=b */
        goto n_8021C888;
    }
    n_8021C848: {
        /* @nimbus pc=8021C848 word=7FE0FB78 op=or */
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_0 = v2;
    }
    n_8021C84C: {
        /* @nimbus pc=8021C84C word=2C1F0000 op=cmpi */
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8021C850: {
        /* @nimbus pc=8021C850 word=40800008 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x0u))) {
            goto n_8021C858;
        } else {
            cpu->gpr[0] = n_gpr_0;
        }
    }
    n_8021C854: {
        /* @nimbus pc=8021C854 word=3809FFFF op=addi */
        n_downcount -= 1;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0xFFFFFFFFu);
        n_gpr_0 = v1;
    }
    n_8021C858: {
        /* @nimbus pc=8021C858 word=7C004800 op=cmp */
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_8021C85C: {
        /* @nimbus pc=8021C85C word=4080000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x0u))) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[30] = n_gpr_30;
            goto n_8021C868;
        }
    }
    n_8021C860: {
        /* @nimbus pc=8021C860 word=2C090000 op=cmpi */
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8021C864: {
        /* @nimbus pc=8021C864 word=4082000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8021C870;
        } else {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[30] = n_gpr_30;
        }
    }
    n_8021C868: {
        /* @nimbus pc=8021C868 word=38800000 op=addi */
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_4 = v0;
    }
    n_8021C86C: {
        /* @nimbus pc=8021C86C word=48000010 op=b */
        goto n_8021C87C;
    }
    n_8021C870: {
        /* @nimbus pc=8021C870 word=813E0000 op=lwz */
        cpu->pc = 0x8021C870u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8021C874: {
        /* @nimbus pc=8021C874 word=54001838 op=rlwinm */
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x3u) & 0xFFFFFFF8u);
        n_gpr_0 = v1;
    }
    n_8021C878: {
        /* @nimbus pc=8021C878 word=7C890214 op=add */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_4 = v3;
    }
    n_8021C87C: {
        /* @nimbus pc=8021C87C word=80840000 op=lwz */
        cpu->pc = 0x8021C87Cu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_8021C880: {
        /* @nimbus pc=8021C880 word=7F83E378 op=or */
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        cpu->gpr[28] = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8021C884: {
        /* @nimbus pc=8021C884 word=4BF46EF5 op=b */
        n_lr = 0x8021C888u;
        cpu->lr = n_lr;
        cpu->pc = 0x80163778u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8021C888: {
        /* @nimbus pc=8021C888 word=2C030000 op=cmpi */
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8021C88C: {
        /* @nimbus pc=8021C88C word=40820090 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8021C91C;
        } else {
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
        }
    }
    n_8021C890: {
        /* @nimbus pc=8021C890 word=7FE0FB78 op=or */
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_0 = v2;
    }
    n_8021C894: {
        /* @nimbus pc=8021C894 word=2F9F0000 op=cmpi */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_7 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8021C898: {
        /* @nimbus pc=8021C898 word=409C000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x3u) & 0x1u) == 0x0u))) {
            goto n_8021C8A4;
        } else {
            cpu->gpr[0] = n_gpr_0;
        }
    }
    n_8021C89C: {
        /* @nimbus pc=8021C89C word=813E0004 op=lwz */
        cpu->pc = 0x8021C89Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8021C8A0: {
        /* @nimbus pc=8021C8A0 word=3809FFFF op=addi */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xFFFFFFFFu);
        n_gpr_0 = v1;
    }
    n_8021C8A4: {
        /* @nimbus pc=8021C8A4 word=813E0004 op=lwz */
        cpu->pc = 0x8021C8A4u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8021C8A8: {
        /* @nimbus pc=8021C8A8 word=7C004800 op=cmp */
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_8021C8AC: {
        /* @nimbus pc=8021C8AC word=4080000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x0u))) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[9] = n_gpr_9;
            goto n_8021C8B8;
        } else {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        }
    }
    n_8021C8B0: {
        /* @nimbus pc=8021C8B0 word=2C090000 op=cmpi */
        n_downcount -= 2;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8021C8B4: {
        /* @nimbus pc=8021C8B4 word=4082000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8021C8C0;
        } else {
            cpu->gpr[0] = n_gpr_0;
        }
    }
    n_8021C8B8: {
        /* @nimbus pc=8021C8B8 word=39200000 op=addi */
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_9 = v0;
    }
    n_8021C8BC: {
        /* @nimbus pc=8021C8BC word=48000010 op=b */
        goto n_8021C8CC;
    }
    n_8021C8C0: {
        /* @nimbus pc=8021C8C0 word=813E0000 op=lwz */
        cpu->pc = 0x8021C8C0u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8021C8C4: {
        /* @nimbus pc=8021C8C4 word=54001838 op=rlwinm */
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x3u) & 0xFFFFFFF8u);
        n_gpr_0 = v1;
    }
    n_8021C8C8: {
        /* @nimbus pc=8021C8C8 word=7D290214 op=add */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_9 = v3;
    }
    n_8021C8CC: {
        /* @nimbus pc=8021C8CC word=A0090004 op=lhz */
        cpu->pc = 0x8021C8CCu;
        n_downcount -= 4;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8021C8D0: {
        /* @nimbus pc=8021C8D0 word=7FE7FB78 op=or */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_7 = v2;
    }
    n_8021C8D4: {
        /* @nimbus pc=8021C8D4 word=901B0000 op=stw */
        cpu->pc = 0x8021C8D4u;
        const u32 v0 = n_gpr_27;
        cpu->gpr[27] = n_gpr_27;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8021C8D8: {
        /* @nimbus pc=8021C8D8 word=409C000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x3u) & 0x1u) == 0x0u))) {
            goto n_8021C8E4;
        } else {
            cpu->gpr[7] = n_gpr_7;
        }
    }
    n_8021C8DC: {
        /* @nimbus pc=8021C8DC word=813E0004 op=lwz */
        cpu->pc = 0x8021C8DCu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8021C8E0: {
        /* @nimbus pc=8021C8E0 word=38E9FFFF op=addi */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xFFFFFFFFu);
        n_gpr_7 = v1;
    }
    n_8021C8E4: {
        /* @nimbus pc=8021C8E4 word=801E0004 op=lwz */
        cpu->pc = 0x8021C8E4u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8021C8E8: {
        /* @nimbus pc=8021C8E8 word=7C070000 op=cmp */
        const u32 v0 = n_gpr_7;
        const u32 v1 = n_gpr_0;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_8021C8EC: {
        /* @nimbus pc=8021C8EC word=4080000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x0u))) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[30] = n_gpr_30;
            cpu->cr = (cpu->cr & 0xFFFFFFF0u) | (((u32)(n_cr_7) & 15u) << 0);
            goto n_8021C8F8;
        }
    }
    n_8021C8F0: {
        /* @nimbus pc=8021C8F0 word=2C000000 op=cmpi */
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8021C8F4: {
        /* @nimbus pc=8021C8F4 word=4082000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        cpu->cr = (cpu->cr & 0xFFFFFFF0u) | (((u32)(n_cr_7) & 15u) << 0);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8021C900;
        } else {
            cpu->gpr[7] = n_gpr_7;
            cpu->gpr[30] = n_gpr_30;
        }
    }
    n_8021C8F8: {
        /* @nimbus pc=8021C8F8 word=38C00000 op=addi */
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_6 = v0;
    }
    n_8021C8FC: {
        /* @nimbus pc=8021C8FC word=48000010 op=b */
        goto n_8021C90C;
    }
    n_8021C900: {
        /* @nimbus pc=8021C900 word=813E0000 op=lwz */
        cpu->pc = 0x8021C900u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8021C904: {
        /* @nimbus pc=8021C904 word=54E01838 op=rlwinm */
        const u32 v0 = n_gpr_7;
        cpu->gpr[7] = n_gpr_7;
        const u32 v1 = (nimbus_rotl32(v0, 0x3u) & 0xFFFFFFF8u);
        n_gpr_0 = v1;
    }
    n_8021C908: {
        /* @nimbus pc=8021C908 word=7CC90214 op=add */
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_6 = v3;
    }
    n_8021C90C: {
        /* @nimbus pc=8021C90C word=A0060006 op=lhz */
        cpu->pc = 0x8021C90Cu;
        n_downcount -= 4;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0x6u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8021C910: {
        /* @nimbus pc=8021C910 word=38600001 op=addi */
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8021C914: {
        /* @nimbus pc=8021C914 word=901A0000 op=stw */
        cpu->pc = 0x8021C914u;
        const u32 v0 = n_gpr_26;
        cpu->gpr[26] = n_gpr_26;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8021C918: {
        /* @nimbus pc=8021C918 word=48000024 op=b */
        goto n_8021C93C;
    }
    n_8021C91C: {
        /* @nimbus pc=8021C91C word=7FBD0E70 op=srawi */
        n_downcount -= 2;
        const u32 v0 = n_gpr_29;
        cpu->gpr[29] = n_gpr_29;
        n_xer_ca = ((u32)(((u32)((((v0 & 0x80000000u) != 0x0u) && ((0x1u >= 0x20u) || ((v0 & ((0x1u << (0x1u & 0x1Fu)) - 0x1u)) != 0x0u)))))) & 1u);
        cpu->xer = (cpu->xer & 0xDFFFFFFFu) | (((u32)(n_xer_ca) & 1u) << 29);
        const u32 v1 = ((0x1u >= 0x20u) ? (((v0 & 0x80000000u) != 0x0u) ? 0xFFFFFFFFu : 0x0u) : ((v0 >> (0x1u & 0x1Fu)) | (((v0 & 0x80000000u) != 0x0u) ? (((0x1u & 0x1Fu) == 0x0u) ? 0x0u : (0xFFFFFFFFu << ((0x20u - (0x1u & 0x1Fu)) & 0x1Fu))) : 0x0u)));
        n_gpr_29 = v1;
    }
    n_8021C920: {
        /* @nimbus pc=8021C920 word=4080000C op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x0u))) {
            goto n_8021C92C;
        }
    }
    n_8021C924: {
        /* @nimbus pc=8021C924 word=7FFDF850 op=subf */
        n_downcount -= 2;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_31 = v3;
    }
    n_8021C928: {
        /* @nimbus pc=8021C928 word=48000008 op=b */
        goto n_8021C930;
    }
    n_8021C92C: {
        /* @nimbus pc=8021C92C word=7FFFEA14 op=add */
        n_downcount -= 1;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = n_gpr_29;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_31 = v3;
    }
    n_8021C930: {
        /* @nimbus pc=8021C930 word=2C1D0000 op=cmpi */
        n_downcount -= 2;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8021C934: {
        /* @nimbus pc=8021C934 word=4181FF00 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[26] = n_gpr_26;
                cpu->gpr[27] = n_gpr_27;
                cpu->gpr[28] = n_gpr_28;
                cpu->gpr[29] = n_gpr_29;
                cpu->gpr[30] = n_gpr_30;
                cpu->gpr[31] = n_gpr_31;
                cpu->pc = 0x8021C834u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_8021C834;
        } else {
            cpu->gpr[26] = n_gpr_26;
            cpu->gpr[27] = n_gpr_27;
            cpu->gpr[28] = n_gpr_28;
            cpu->gpr[29] = n_gpr_29;
            cpu->gpr[30] = n_gpr_30;
            cpu->gpr[31] = n_gpr_31;
        }
    }
    n_8021C938: {
        /* @nimbus pc=8021C938 word=38600000 op=addi */
        cpu->pc = 0x8021C938u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8021C93C: {
        /* @nimbus pc=8021C93C word=80010024 op=lwz */
        cpu->pc = 0x8021C93Cu;
        n_downcount -= 16;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x24u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8021C940: {
        /* @nimbus pc=8021C940 word=7C0803A6 op=mtspr */
        cpu->pc = 0x8021C940u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_8021C944: {
        /* @nimbus pc=8021C944 word=BB410008 op=lmw */
        cpu->pc = 0x8021C944u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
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
    n_8021C948: {
        /* @nimbus pc=8021C948 word=38210020 op=addi */
        cpu->pc = 0x8021C948u;
        const u32 v0 = n_gpr_1;
        cpu->gpr[1] = n_gpr_1;
        const u32 v1 = (v0 + 0x20u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_8021C94C: {
        /* @nimbus pc=8021C94C word=4E800020 op=bclr */
        cpu->pc = 0x8021C94Cu;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x8021C950u;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x8021C888u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_27 = cpu->gpr[27];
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
            goto n_8021C888;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_8021C7F0(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x8021C7F0u || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_8021C7F0_base(cpu);
        return;
    }
    nimbus_hand_br_func_8021C7F0(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_8021C7F0_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

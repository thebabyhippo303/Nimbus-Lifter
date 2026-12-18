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

/* Nimbus 0.1.0; options 94f15fb9d9078d19bffc32c03a9412e8c21e5f7e62f2151792b2b49843c632d6. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_801186EC(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_8 = cpu->gpr[8];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_10 = cpu->gpr[10];
    u32 n_gpr_11 = cpu->gpr[11];
    u32 n_gpr_13 = cpu->gpr[13];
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
    u32 n_lr = cpu->lr;
    s64 n_downcount = cpu->downcount;
    switch (cpu->pc) {
        case 0x801186ECu: goto n_801186EC;
        case 0x801186F0u: goto n_801186F0;
        case 0x801186F4u: goto n_801186F4;
        case 0x801186F8u: goto n_801186F8;
        case 0x801186FCu: goto n_801186FC;
        case 0x80118700u: goto n_80118700;
        case 0x80118704u: goto n_80118704;
        case 0x80118708u: goto n_80118708;
        case 0x8011870Cu: goto n_8011870C;
        case 0x80118710u: goto n_80118710;
        case 0x80118714u: goto n_80118714;
        case 0x80118718u: goto n_80118718;
        case 0x8011871Cu: goto n_8011871C;
        case 0x80118720u: goto n_80118720;
        case 0x80118724u: goto n_80118724;
        case 0x80118728u: goto n_80118728;
        case 0x8011872Cu: goto n_8011872C;
        case 0x80118730u: goto n_80118730;
        case 0x80118734u: goto n_80118734;
        case 0x80118738u: goto n_80118738;
        case 0x8011873Cu: goto n_8011873C;
        case 0x80118740u: goto n_80118740;
        case 0x80118744u: goto n_80118744;
        case 0x80118748u: goto n_80118748;
        case 0x8011874Cu: goto n_8011874C;
        case 0x80118750u: goto n_80118750;
        case 0x80118754u: goto n_80118754;
        case 0x80118758u: goto n_80118758;
        case 0x8011875Cu: goto n_8011875C;
        case 0x80118760u: goto n_80118760;
        case 0x80118764u: goto n_80118764;
        case 0x80118768u: goto n_80118768;
        case 0x8011876Cu: goto n_8011876C;
        case 0x80118770u: goto n_80118770;
        case 0x80118774u: goto n_80118774;
        case 0x80118778u: goto n_80118778;
        case 0x8011877Cu: goto n_8011877C;
        case 0x80118780u: goto n_80118780;
        case 0x80118784u: goto n_80118784;
        case 0x80118788u: goto n_80118788;
        case 0x8011878Cu: goto n_8011878C;
        case 0x80118790u: goto n_80118790;
        case 0x80118794u: goto n_80118794;
        case 0x80118798u: goto n_80118798;
        case 0x8011879Cu: goto n_8011879C;
        case 0x801187A0u: goto n_801187A0;
        case 0x801187A4u: goto n_801187A4;
        case 0x801187A8u: goto n_801187A8;
        case 0x801187ACu: goto n_801187AC;
        case 0x801187B0u: goto n_801187B0;
        case 0x801187B4u: goto n_801187B4;
        case 0x801187B8u: goto n_801187B8;
        case 0x801187BCu: goto n_801187BC;
        case 0x801187C0u: goto n_801187C0;
        case 0x801187C4u: goto n_801187C4;
        case 0x801187C8u: goto n_801187C8;
        case 0x801187CCu: goto n_801187CC;
        case 0x801187D0u: goto n_801187D0;
        case 0x801187D4u: goto n_801187D4;
        case 0x801187D8u: goto n_801187D8;
        case 0x801187DCu: goto n_801187DC;
        case 0x801187E0u: goto n_801187E0;
        case 0x801187E4u: goto n_801187E4;
        case 0x801187E8u: goto n_801187E8;
        case 0x801187ECu: goto n_801187EC;
        case 0x801187F0u: goto n_801187F0;
        case 0x801187F4u: goto n_801187F4;
        case 0x801187F8u: goto n_801187F8;
        case 0x801187FCu: goto n_801187FC;
        case 0x80118800u: goto n_80118800;
        case 0x80118804u: goto n_80118804;
        case 0x80118808u: goto n_80118808;
        case 0x8011880Cu: goto n_8011880C;
        case 0x80118810u: goto n_80118810;
        case 0x80118814u: goto n_80118814;
        case 0x80118818u: goto n_80118818;
        case 0x8011881Cu: goto n_8011881C;
        case 0x80118820u: goto n_80118820;
        case 0x80118824u: goto n_80118824;
        case 0x80118828u: goto n_80118828;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_801186EC: {
        /* @nimbus pc=801186EC word=9421FFF0 op=stwu */
        cpu->pc = 0x801186ECu;
        n_downcount -= 23;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFFF0u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_801186F0: {
        /* @nimbus pc=801186F0 word=7C0802A6 op=mfspr */
        cpu->pc = 0x801186F0u;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_801186F4: {
        /* @nimbus pc=801186F4 word=BFC10008 op=stmw */
        cpu->pc = 0x801186F4u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
    }
    n_801186F8: {
        /* @nimbus pc=801186F8 word=90010014 op=stw */
        cpu->pc = 0x801186F8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x14u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801186FC: {
        /* @nimbus pc=801186FC word=3D608039 op=addis */
        cpu->pc = 0x801186FCu;
        const u32 v0 = (0x0u + 0x80390000u);
        n_gpr_11 = v0;
    }
    n_80118700: {
        /* @nimbus pc=80118700 word=81030000 op=lwz */
        cpu->pc = 0x80118700u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_8 = v2;
    }
    n_80118704: {
        /* @nimbus pc=80118704 word=392B45E4 op=addi */
        cpu->pc = 0x80118704u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x45E4u);
        n_gpr_9 = v1;
    }
    n_80118708: {
        /* @nimbus pc=80118708 word=3BC00000 op=addi */
        cpu->pc = 0x80118708u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_30 = v0;
    }
    n_8011870C: {
        /* @nimbus pc=8011870C word=80090004 op=lwz */
        cpu->pc = 0x8011870Cu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80118710: {
        /* @nimbus pc=80118710 word=812B45E4 op=lwz */
        cpu->pc = 0x80118710u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x45E4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80118714: {
        /* @nimbus pc=80118714 word=7D000038 op=and */
        cpu->pc = 0x80118714u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = (v0 & v1);
        n_gpr_0 = v2;
    }
    n_80118718: {
        /* @nimbus pc=80118718 word=7C004800 op=cmp */
        cpu->pc = 0x80118718u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_8011871C: {
        /* @nimbus pc=8011871C word=4082000C op=bc */
        cpu->pc = 0x8011871Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80118728;
        } else {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[30] = n_gpr_30;
        }
    }
    n_80118720: {
        /* @nimbus pc=80118720 word=3BC00001 op=addi */
        cpu->pc = 0x80118720u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_30 = v0;
    }
    n_80118724: {
        /* @nimbus pc=80118724 word=480000F0 op=b */
        cpu->pc = 0x80118724u;
        goto n_80118814;
    }
    n_80118728: {
        /* @nimbus pc=80118728 word=3D208039 op=addis */
        cpu->pc = 0x80118728u;
        n_downcount -= 7;
        const u32 v0 = (0x0u + 0x80390000u);
        n_gpr_9 = v0;
    }
    n_8011872C: {
        /* @nimbus pc=8011872C word=396946B4 op=addi */
        cpu->pc = 0x8011872Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x46B4u);
        n_gpr_11 = v1;
    }
    n_80118730: {
        /* @nimbus pc=80118730 word=814946B4 op=lwz */
        cpu->pc = 0x80118730u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x46B4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_80118734: {
        /* @nimbus pc=80118734 word=800B0004 op=lwz */
        cpu->pc = 0x80118734u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80118738: {
        /* @nimbus pc=80118738 word=7D000038 op=and */
        cpu->pc = 0x80118738u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = (v0 & v1);
        n_gpr_0 = v2;
    }
    n_8011873C: {
        /* @nimbus pc=8011873C word=7C005000 op=cmp */
        cpu->pc = 0x8011873Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_80118740: {
        /* @nimbus pc=80118740 word=40820030 op=bc */
        cpu->pc = 0x80118740u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80118770;
        } else {
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[30] = n_gpr_30;
        }
    }
    n_80118744: {
        /* @nimbus pc=80118744 word=806305EC op=lwz */
        cpu->pc = 0x80118744u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x5ECu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_3 = v2;
    }
    n_80118748: {
        /* @nimbus pc=80118748 word=2C030001 op=cmpi */
        cpu->pc = 0x80118748u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x1u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8011874C: {
        /* @nimbus pc=8011874C word=41820014 op=bc */
        cpu->pc = 0x8011874Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[3] = n_gpr_3;
            goto n_80118760;
        }
    }
    n_80118750: {
        /* @nimbus pc=80118750 word=2C03000E op=cmpi */
        cpu->pc = 0x80118750u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0xEu))) ? 0x8u : ((((s32)(v0)) > ((s32)(0xEu))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80118754: {
        /* @nimbus pc=80118754 word=4182000C op=bc */
        cpu->pc = 0x80118754u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[3] = n_gpr_3;
            goto n_80118760;
        }
    }
    n_80118758: {
        /* @nimbus pc=80118758 word=2C03000D op=cmpi */
        cpu->pc = 0x80118758u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0xDu))) ? 0x8u : ((((s32)(v0)) > ((s32)(0xDu))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8011875C: {
        /* @nimbus pc=8011875C word=4082000C op=bc */
        cpu->pc = 0x8011875Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80118768;
        }
    }
    n_80118760: {
        /* @nimbus pc=80118760 word=3BC00002 op=addi */
        cpu->pc = 0x80118760u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x2u);
        n_gpr_30 = v0;
    }
    n_80118764: {
        /* @nimbus pc=80118764 word=480000B0 op=b */
        cpu->pc = 0x80118764u;
        goto n_80118814;
    }
    n_80118768: {
        /* @nimbus pc=80118768 word=3BC00003 op=addi */
        cpu->pc = 0x80118768u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x3u);
        n_gpr_30 = v0;
    }
    n_8011876C: {
        /* @nimbus pc=8011876C word=480000A8 op=b */
        cpu->pc = 0x8011876Cu;
        goto n_80118814;
    }
    n_80118770: {
        /* @nimbus pc=80118770 word=3D208039 op=addis */
        cpu->pc = 0x80118770u;
        n_downcount -= 7;
        const u32 v0 = (0x0u + 0x80390000u);
        n_gpr_9 = v0;
    }
    n_80118774: {
        /* @nimbus pc=80118774 word=396945A4 op=addi */
        cpu->pc = 0x80118774u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x45A4u);
        n_gpr_11 = v1;
    }
    n_80118778: {
        /* @nimbus pc=80118778 word=814945A4 op=lwz */
        cpu->pc = 0x80118778u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x45A4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_8011877C: {
        /* @nimbus pc=8011877C word=800B0004 op=lwz */
        cpu->pc = 0x8011877Cu;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80118780: {
        /* @nimbus pc=80118780 word=7D000038 op=and */
        cpu->pc = 0x80118780u;
        const u32 v0 = n_gpr_8;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = (v0 & v1);
        n_gpr_0 = v2;
    }
    n_80118784: {
        /* @nimbus pc=80118784 word=7C005000 op=cmp */
        cpu->pc = 0x80118784u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_80118788: {
        /* @nimbus pc=80118788 word=4082006C op=bc */
        cpu->pc = 0x80118788u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_801187F4;
        } else {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[8] = n_gpr_8;
            cpu->gpr[30] = n_gpr_30;
        }
    }
    n_8011878C: {
        /* @nimbus pc=8011878C word=3BE301C0 op=addi */
        cpu->pc = 0x8011878Cu;
        n_downcount -= 5;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x1C0u);
        n_gpr_31 = v1;
    }
    n_80118790: {
        /* @nimbus pc=80118790 word=3C808032 op=addis */
        cpu->pc = 0x80118790u;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_4 = v0;
    }
    n_80118794: {
        /* @nimbus pc=80118794 word=388468F8 op=addi */
        cpu->pc = 0x80118794u;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0x68F8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80118798: {
        /* @nimbus pc=80118798 word=7FE3FB78 op=or */
        cpu->pc = 0x80118798u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8011879C: {
        /* @nimbus pc=8011879C word=4804AFDD op=b */
        cpu->pc = 0x8011879Cu;
        n_lr = 0x801187A0u;
        cpu->lr = n_lr;
        cpu->pc = 0x80163778u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801187A0: {
        /* @nimbus pc=801187A0 word=2C030000 op=cmpi */
        cpu->pc = 0x801187A0u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801187A4: {
        /* @nimbus pc=801187A4 word=41820048 op=bc */
        cpu->pc = 0x801187A4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801187EC;
        }
    }
    n_801187A8: {
        /* @nimbus pc=801187A8 word=3C808032 op=addis */
        cpu->pc = 0x801187A8u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_4 = v0;
    }
    n_801187AC: {
        /* @nimbus pc=801187AC word=7FE3FB78 op=or */
        cpu->pc = 0x801187ACu;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801187B0: {
        /* @nimbus pc=801187B0 word=38846908 op=addi */
        cpu->pc = 0x801187B0u;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0x6908u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_801187B4: {
        /* @nimbus pc=801187B4 word=4804AFC5 op=b */
        cpu->pc = 0x801187B4u;
        n_lr = 0x801187B8u;
        cpu->lr = n_lr;
        cpu->pc = 0x80163778u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801187B8: {
        /* @nimbus pc=801187B8 word=2C030000 op=cmpi */
        cpu->pc = 0x801187B8u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801187BC: {
        /* @nimbus pc=801187BC word=41820030 op=bc */
        cpu->pc = 0x801187BCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801187EC;
        }
    }
    n_801187C0: {
        /* @nimbus pc=801187C0 word=3C808032 op=addis */
        cpu->pc = 0x801187C0u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x80320000u);
        n_gpr_4 = v0;
    }
    n_801187C4: {
        /* @nimbus pc=801187C4 word=7FE3FB78 op=or */
        cpu->pc = 0x801187C4u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_31;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801187C8: {
        /* @nimbus pc=801187C8 word=3884691C op=addi */
        cpu->pc = 0x801187C8u;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0x691Cu);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_801187CC: {
        /* @nimbus pc=801187CC word=4804AFAD op=b */
        cpu->pc = 0x801187CCu;
        n_lr = 0x801187D0u;
        cpu->lr = n_lr;
        cpu->pc = 0x80163778u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801187D0: {
        /* @nimbus pc=801187D0 word=2C030000 op=cmpi */
        cpu->pc = 0x801187D0u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801187D4: {
        /* @nimbus pc=801187D4 word=40820040 op=bc */
        cpu->pc = 0x801187D4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80118814;
        }
    }
    n_801187D8: {
        /* @nimbus pc=801187D8 word=812D8060 op=lwz */
        cpu->pc = 0x801187D8u;
        n_downcount -= 5;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8060u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_801187DC: {
        /* @nimbus pc=801187DC word=81690238 op=lwz */
        cpu->pc = 0x801187DCu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x238u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_801187E0: {
        /* @nimbus pc=801187E0 word=800B0004 op=lwz */
        cpu->pc = 0x801187E0u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801187E4: {
        /* @nimbus pc=801187E4 word=2C00000E op=cmpi */
        cpu->pc = 0x801187E4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0xEu))) ? 0x8u : ((((s32)(v0)) > ((s32)(0xEu))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801187E8: {
        /* @nimbus pc=801187E8 word=4082002C op=bc */
        cpu->pc = 0x801187E8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80118814;
        }
    }
    n_801187EC: {
        /* @nimbus pc=801187EC word=3BC00004 op=addi */
        cpu->pc = 0x801187ECu;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x4u);
        n_gpr_30 = v0;
    }
    n_801187F0: {
        /* @nimbus pc=801187F0 word=48000024 op=b */
        cpu->pc = 0x801187F0u;
        goto n_80118814;
    }
    n_801187F4: {
        /* @nimbus pc=801187F4 word=3D208039 op=addis */
        cpu->pc = 0x801187F4u;
        n_downcount -= 7;
        const u32 v0 = (0x0u + 0x80390000u);
        n_gpr_9 = v0;
    }
    n_801187F8: {
        /* @nimbus pc=801187F8 word=39694624 op=addi */
        cpu->pc = 0x801187F8u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = (v0 + 0x4624u);
        n_gpr_11 = v1;
    }
    n_801187FC: {
        /* @nimbus pc=801187FC word=81494624 op=lwz */
        cpu->pc = 0x801187FCu;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x4624u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_10 = v2;
    }
    n_80118800: {
        /* @nimbus pc=80118800 word=800B0004 op=lwz */
        cpu->pc = 0x80118800u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80118804: {
        /* @nimbus pc=80118804 word=7D000038 op=and */
        cpu->pc = 0x80118804u;
        const u32 v0 = n_gpr_8;
        cpu->gpr[8] = n_gpr_8;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = (v0 & v1);
        n_gpr_0 = v2;
    }
    n_80118808: {
        /* @nimbus pc=80118808 word=7C005000 op=cmp */
        cpu->pc = 0x80118808u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_8011880C: {
        /* @nimbus pc=8011880C word=40820008 op=bc */
        cpu->pc = 0x8011880Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80118814;
        } else {
            cpu->gpr[30] = n_gpr_30;
        }
    }
    n_80118810: {
        /* @nimbus pc=80118810 word=3BC00005 op=addi */
        cpu->pc = 0x80118810u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x5u);
        n_gpr_30 = v0;
    }
    n_80118814: {
        /* @nimbus pc=80118814 word=7FC3F378 op=or */
        cpu->pc = 0x80118814u;
        n_downcount -= 17;
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80118818: {
        /* @nimbus pc=80118818 word=80010014 op=lwz */
        cpu->pc = 0x80118818u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x14u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8011881C: {
        /* @nimbus pc=8011881C word=7C0803A6 op=mtspr */
        cpu->pc = 0x8011881Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_80118820: {
        /* @nimbus pc=80118820 word=BBC10008 op=lmw */
        cpu->pc = 0x80118820u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_30 = v2;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_31 = v3;
        cpu->gpr[31] = n_gpr_31;
    }
    n_80118824: {
        /* @nimbus pc=80118824 word=38210010 op=addi */
        cpu->pc = 0x80118824u;
        const u32 v0 = n_gpr_1;
        cpu->gpr[1] = n_gpr_1;
        const u32 v1 = (v0 + 0x10u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_80118828: {
        /* @nimbus pc=80118828 word=4E800020 op=bclr */
        cpu->pc = 0x80118828u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x8011882Cu;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x801187A0u:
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
            goto n_801187A0;
        case 0x801187B8u:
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
            goto n_801187B8;
        case 0x801187D0u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_30 = cpu->gpr[30];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_801187D0;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_801186EC(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x801186ECu || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801186EC_base(cpu);
        return;
    }
    nimbus_hand_br_func_801186EC(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801186EC_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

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

/* Nimbus 0.1.0; options da789516865d1d85eebe05dac5027ca568098d75460264e9383b66a319b58a06. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_8024F5F8(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_5 = cpu->gpr[5];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_11 = cpu->gpr[11];
    u32 n_gpr_13 = cpu->gpr[13];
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
    u32 n_lr = cpu->lr;
    s64 n_downcount = cpu->downcount;
    switch (cpu->pc) {
        case 0x8024F5F8u: goto n_8024F5F8;
        case 0x8024F5FCu: goto n_8024F5FC;
        case 0x8024F600u: goto n_8024F600;
        case 0x8024F604u: goto n_8024F604;
        case 0x8024F608u: goto n_8024F608;
        case 0x8024F60Cu: goto n_8024F60C;
        case 0x8024F610u: goto n_8024F610;
        case 0x8024F614u: goto n_8024F614;
        case 0x8024F618u: goto n_8024F618;
        case 0x8024F61Cu: goto n_8024F61C;
        case 0x8024F620u: goto n_8024F620;
        case 0x8024F624u: goto n_8024F624;
        case 0x8024F628u: goto n_8024F628;
        case 0x8024F62Cu: goto n_8024F62C;
        case 0x8024F630u: goto n_8024F630;
        case 0x8024F634u: goto n_8024F634;
        case 0x8024F638u: goto n_8024F638;
        case 0x8024F63Cu: goto n_8024F63C;
        case 0x8024F640u: goto n_8024F640;
        case 0x8024F644u: goto n_8024F644;
        case 0x8024F648u: goto n_8024F648;
        case 0x8024F64Cu: goto n_8024F64C;
        case 0x8024F650u: goto n_8024F650;
        case 0x8024F654u: goto n_8024F654;
        case 0x8024F658u: goto n_8024F658;
        case 0x8024F65Cu: goto n_8024F65C;
        case 0x8024F660u: goto n_8024F660;
        case 0x8024F664u: goto n_8024F664;
        case 0x8024F668u: goto n_8024F668;
        case 0x8024F66Cu: goto n_8024F66C;
        case 0x8024F670u: goto n_8024F670;
        case 0x8024F674u: goto n_8024F674;
        case 0x8024F678u: goto n_8024F678;
        case 0x8024F67Cu: goto n_8024F67C;
        case 0x8024F680u: goto n_8024F680;
        case 0x8024F684u: goto n_8024F684;
        case 0x8024F688u: goto n_8024F688;
        case 0x8024F68Cu: goto n_8024F68C;
        case 0x8024F690u: goto n_8024F690;
        case 0x8024F694u: goto n_8024F694;
        case 0x8024F698u: goto n_8024F698;
        case 0x8024F69Cu: goto n_8024F69C;
        case 0x8024F6A0u: goto n_8024F6A0;
        case 0x8024F6A4u: goto n_8024F6A4;
        case 0x8024F6A8u: goto n_8024F6A8;
        case 0x8024F6ACu: goto n_8024F6AC;
        case 0x8024F6B0u: goto n_8024F6B0;
        case 0x8024F6B4u: goto n_8024F6B4;
        case 0x8024F6B8u: goto n_8024F6B8;
        case 0x8024F6BCu: goto n_8024F6BC;
        case 0x8024F6C0u: goto n_8024F6C0;
        case 0x8024F6C4u: goto n_8024F6C4;
        case 0x8024F6C8u: goto n_8024F6C8;
        case 0x8024F6CCu: goto n_8024F6CC;
        case 0x8024F6D0u: goto n_8024F6D0;
        case 0x8024F6D4u: goto n_8024F6D4;
        case 0x8024F6D8u: goto n_8024F6D8;
        case 0x8024F6DCu: goto n_8024F6DC;
        case 0x8024F6E0u: goto n_8024F6E0;
        case 0x8024F6E4u: goto n_8024F6E4;
        case 0x8024F6E8u: goto n_8024F6E8;
        case 0x8024F6ECu: goto n_8024F6EC;
        case 0x8024F6F0u: goto n_8024F6F0;
        case 0x8024F6F4u: goto n_8024F6F4;
        case 0x8024F6F8u: goto n_8024F6F8;
        case 0x8024F6FCu: goto n_8024F6FC;
        case 0x8024F700u: goto n_8024F700;
        case 0x8024F704u: goto n_8024F704;
        case 0x8024F708u: goto n_8024F708;
        case 0x8024F70Cu: goto n_8024F70C;
        case 0x8024F710u: goto n_8024F710;
        case 0x8024F714u: goto n_8024F714;
        case 0x8024F718u: goto n_8024F718;
        case 0x8024F71Cu: goto n_8024F71C;
        case 0x8024F720u: goto n_8024F720;
        case 0x8024F724u: goto n_8024F724;
        case 0x8024F728u: goto n_8024F728;
        case 0x8024F72Cu: goto n_8024F72C;
        case 0x8024F730u: goto n_8024F730;
        case 0x8024F734u: goto n_8024F734;
        case 0x8024F738u: goto n_8024F738;
        case 0x8024F73Cu: goto n_8024F73C;
        case 0x8024F740u: goto n_8024F740;
        case 0x8024F744u: goto n_8024F744;
        case 0x8024F748u: goto n_8024F748;
        case 0x8024F74Cu: goto n_8024F74C;
        case 0x8024F750u: goto n_8024F750;
        case 0x8024F754u: goto n_8024F754;
        case 0x8024F758u: goto n_8024F758;
        case 0x8024F75Cu: goto n_8024F75C;
        case 0x8024F760u: goto n_8024F760;
        case 0x8024F764u: goto n_8024F764;
        case 0x8024F768u: goto n_8024F768;
        case 0x8024F76Cu: goto n_8024F76C;
        case 0x8024F770u: goto n_8024F770;
        case 0x8024F774u: goto n_8024F774;
        case 0x8024F778u: goto n_8024F778;
        case 0x8024F77Cu: goto n_8024F77C;
        case 0x8024F780u: goto n_8024F780;
        case 0x8024F784u: goto n_8024F784;
        case 0x8024F788u: goto n_8024F788;
        case 0x8024F78Cu: goto n_8024F78C;
        case 0x8024F790u: goto n_8024F790;
        case 0x8024F794u: goto n_8024F794;
        case 0x8024F798u: goto n_8024F798;
        case 0x8024F79Cu: goto n_8024F79C;
        case 0x8024F7A0u: goto n_8024F7A0;
        case 0x8024F7A4u: goto n_8024F7A4;
        case 0x8024F7A8u: goto n_8024F7A8;
        case 0x8024F7ACu: goto n_8024F7AC;
        case 0x8024F7B0u: goto n_8024F7B0;
        case 0x8024F7B4u: goto n_8024F7B4;
        case 0x8024F7B8u: goto n_8024F7B8;
        case 0x8024F7BCu: goto n_8024F7BC;
        case 0x8024F7C0u: goto n_8024F7C0;
        case 0x8024F7C4u: goto n_8024F7C4;
        case 0x8024F7C8u: goto n_8024F7C8;
        case 0x8024F7CCu: goto n_8024F7CC;
        case 0x8024F7D0u: goto n_8024F7D0;
        case 0x8024F7D4u: goto n_8024F7D4;
        case 0x8024F7D8u: goto n_8024F7D8;
        case 0x8024F7DCu: goto n_8024F7DC;
        case 0x8024F7E0u: goto n_8024F7E0;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_8024F5F8: {
        /* @nimbus pc=8024F5F8 word=9421FFE8 op=stwu */
        cpu->pc = 0x8024F5F8u;
        n_downcount -= 19;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFFE8u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_8024F5FC: {
        /* @nimbus pc=8024F5FC word=7C0802A6 op=mfspr */
        cpu->pc = 0x8024F5FCu;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_8024F600: {
        /* @nimbus pc=8024F600 word=BF810008 op=stmw */
        cpu->pc = 0x8024F600u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        const u32 v2 = n_gpr_28;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_29;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_30;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
        const u32 v5 = n_gpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, (v1 + 0xCu), 4u, (u64)(v5))) return;
    }
    n_8024F604: {
        /* @nimbus pc=8024F604 word=9001001C op=stw */
        cpu->pc = 0x8024F604u;
        const u32 v0 = n_gpr_1;
        cpu->gpr[1] = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F608: {
        /* @nimbus pc=8024F608 word=7C9F2378 op=or */
        cpu->pc = 0x8024F608u;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v0 | v1);
        n_gpr_31 = v2;
        cpu->gpr[31] = n_gpr_31;
    }
    n_8024F60C: {
        /* @nimbus pc=8024F60C word=7CBC2B78 op=or */
        cpu->pc = 0x8024F60Cu;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_28 = v2;
        cpu->gpr[28] = n_gpr_28;
    }
    n_8024F610: {
        /* @nimbus pc=8024F610 word=7C7E1B78 op=or */
        cpu->pc = 0x8024F610u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
        cpu->gpr[30] = n_gpr_30;
    }
    n_8024F614: {
        /* @nimbus pc=8024F614 word=83AD8A9C op=lwz */
        cpu->pc = 0x8024F614u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8A9Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_29 = v2;
        cpu->gpr[29] = n_gpr_29;
    }
    n_8024F618: {
        /* @nimbus pc=8024F618 word=4BFF881D op=b */
        cpu->pc = 0x8024F618u;
        n_lr = 0x8024F61Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x80247E34u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8024F61C: {
        /* @nimbus pc=8024F61C word=2C030000 op=cmpi */
        cpu->pc = 0x8024F61Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8024F620: {
        /* @nimbus pc=8024F620 word=4182001C op=bc */
        cpu->pc = 0x8024F620u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8024F63C;
        }
    }
    n_8024F624: {
        /* @nimbus pc=8024F624 word=4BFF87E1 op=b */
        cpu->pc = 0x8024F624u;
        n_downcount -= 1;
        n_lr = 0x8024F628u;
        cpu->lr = n_lr;
        cpu->pc = 0x80247E04u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8024F628: {
        /* @nimbus pc=8024F628 word=4BFF87E9 op=b */
        cpu->pc = 0x8024F628u;
        n_downcount -= 1;
        n_lr = 0x8024F62Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x80247E10u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8024F62C: {
        /* @nimbus pc=8024F62C word=7C1E1800 op=cmp */
        cpu->pc = 0x8024F62Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_gpr_3;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_8024F630: {
        /* @nimbus pc=8024F630 word=4082000C op=bc */
        cpu->pc = 0x8024F630u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8024F63C;
        }
    }
    n_8024F634: {
        /* @nimbus pc=8024F634 word=4BFF87D1 op=b */
        cpu->pc = 0x8024F634u;
        n_downcount -= 1;
        n_lr = 0x8024F638u;
        cpu->lr = n_lr;
        cpu->pc = 0x80247E04u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8024F638: {
        /* @nimbus pc=8024F638 word=7C7E1B78 op=or */
        cpu->pc = 0x8024F638u;
        n_downcount -= 1;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
    }
    n_8024F63C: {
        /* @nimbus pc=8024F63C word=7FA3EB78 op=or */
        cpu->pc = 0x8024F63Cu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8024F640: {
        /* @nimbus pc=8024F640 word=7FC4F378 op=or */
        cpu->pc = 0x8024F640u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v2 = (v0 | v1);
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_8024F644: {
        /* @nimbus pc=8024F644 word=48001651 op=b */
        cpu->pc = 0x8024F644u;
        n_lr = 0x8024F648u;
        cpu->lr = n_lr;
        cpu->pc = 0x80250C94u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8024F648: {
        /* @nimbus pc=8024F648 word=7C631B79 op=or */
        cpu->pc = 0x8024F648u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        const u32 v3 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v2)) < (0)) ? 0x8u : ((v2 == 0x0u) ? 0x2u : 0x4u)) | v3)) & 15u);
    }
    n_8024F64C: {
        /* @nimbus pc=8024F64C word=4082000C op=bc */
        cpu->pc = 0x8024F64Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8024F658;
        } else {
            cpu->gpr[3] = n_gpr_3;
        }
    }
    n_8024F650: {
        /* @nimbus pc=8024F650 word=38600000 op=addi */
        cpu->pc = 0x8024F650u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_3 = v0;
    }
    n_8024F654: {
        /* @nimbus pc=8024F654 word=48000028 op=b */
        cpu->pc = 0x8024F654u;
        goto n_8024F67C;
    }
    n_8024F658: {
        /* @nimbus pc=8024F658 word=81230004 op=lwz */
        cpu->pc = 0x8024F658u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_8024F65C: {
        /* @nimbus pc=8024F65C word=2C090000 op=cmpi */
        cpu->pc = 0x8024F65Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8024F660: {
        /* @nimbus pc=8024F660 word=38000000 op=addi */
        cpu->pc = 0x8024F660u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_8024F664: {
        /* @nimbus pc=8024F664 word=41820014 op=bc */
        cpu->pc = 0x8024F664u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[9] = n_gpr_9;
            goto n_8024F678;
        } else {
            cpu->gpr[0] = n_gpr_0;
        }
    }
    n_8024F668: {
        /* @nimbus pc=8024F668 word=A0030000 op=lhz */
        cpu->pc = 0x8024F668u;
        n_downcount -= 6;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8024F66C: {
        /* @nimbus pc=8024F66C word=7C00F050 op=subf */
        cpu->pc = 0x8024F66Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_30;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_8024F670: {
        /* @nimbus pc=8024F670 word=1C0000A8 op=mulli */
        cpu->pc = 0x8024F670u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = ((u32)((((s64)(((s32)(v0)))) * (168ll))));
        n_gpr_0 = v1;
    }
    n_8024F674: {
        /* @nimbus pc=8024F674 word=7C090214 op=add */
        cpu->pc = 0x8024F674u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_8024F678: {
        /* @nimbus pc=8024F678 word=7C030378 op=or */
        cpu->pc = 0x8024F678u;
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
    }
    n_8024F67C: {
        /* @nimbus pc=8024F67C word=800D92C4 op=lwz */
        cpu->pc = 0x8024F67Cu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF92C4u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8024F680: {
        /* @nimbus pc=8024F680 word=700B0004 op=andi. */
        cpu->pc = 0x8024F680u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (v0 & 0x4u);
        n_gpr_11 = v1;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_8024F684: {
        /* @nimbus pc=8024F684 word=4082014C op=bc */
        cpu->pc = 0x8024F684u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[11] = n_gpr_11;
            goto n_8024F7D0;
        }
    }
    n_8024F688: {
        /* @nimbus pc=8024F688 word=2C1C0000 op=cmpi */
        cpu->pc = 0x8024F688u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8024F68C: {
        /* @nimbus pc=8024F68C word=40820010 op=bc */
        cpu->pc = 0x8024F68Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8024F69C;
        }
    }
    n_8024F690: {
        /* @nimbus pc=8024F690 word=88030026 op=lbz */
        cpu->pc = 0x8024F690u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x26u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 1u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8024F694: {
        /* @nimbus pc=8024F694 word=7C1F0000 op=cmp */
        cpu->pc = 0x8024F694u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_8024F698: {
        /* @nimbus pc=8024F698 word=41820138 op=bc */
        cpu->pc = 0x8024F698u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[11] = n_gpr_11;
            goto n_8024F7D0;
        }
    }
    n_8024F69C: {
        /* @nimbus pc=8024F69C word=A00300A2 op=lhz */
        cpu->pc = 0x8024F69Cu;
        n_downcount -= 7;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xA2u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8024F6A0: {
        /* @nimbus pc=8024F6A0 word=2C1F0002 op=cmpi */
        cpu->pc = 0x8024F6A0u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x2u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x2u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8024F6A4: {
        /* @nimbus pc=8024F6A4 word=9BE30026 op=stb */
        cpu->pc = 0x8024F6A4u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x26u);
        const u32 v2 = n_gpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_8024F6A8: {
        /* @nimbus pc=8024F6A8 word=60000008 op=ori */
        cpu->pc = 0x8024F6A8u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (v0 | 0x8u);
        n_gpr_0 = v1;
    }
    n_8024F6AC: {
        /* @nimbus pc=8024F6AC word=996300A4 op=stb */
        cpu->pc = 0x8024F6ACu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xA4u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_8024F6B0: {
        /* @nimbus pc=8024F6B0 word=B00300A2 op=sth */
        cpu->pc = 0x8024F6B0u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xA2u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 2u, (u64)(v2))) return;
    }
    n_8024F6B4: {
        /* @nimbus pc=8024F6B4 word=41820054 op=bc */
        cpu->pc = 0x8024F6B4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            goto n_8024F708;
        }
    }
    n_8024F6B8: {
        /* @nimbus pc=8024F6B8 word=41810018 op=bc */
        cpu->pc = 0x8024F6B8u;
        n_downcount -= 1;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_8024F6D0;
        }
    }
    n_8024F6BC: {
        /* @nimbus pc=8024F6BC word=2C1F0000 op=cmpi */
        cpu->pc = 0x8024F6BCu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8024F6C0: {
        /* @nimbus pc=8024F6C0 word=41820028 op=bc */
        cpu->pc = 0x8024F6C0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[11] = n_gpr_11;
            goto n_8024F6E8;
        }
    }
    n_8024F6C4: {
        /* @nimbus pc=8024F6C4 word=2C1F0001 op=cmpi */
        cpu->pc = 0x8024F6C4u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x1u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8024F6C8: {
        /* @nimbus pc=8024F6C8 word=41820030 op=bc */
        cpu->pc = 0x8024F6C8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8024F6F8;
        } else {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[11] = n_gpr_11;
        }
    }
    n_8024F6CC: {
        /* @nimbus pc=8024F6CC word=48000104 op=b */
        cpu->pc = 0x8024F6CCu;
        n_downcount -= 1;
        goto n_8024F7D0;
    }
    n_8024F6D0: {
        /* @nimbus pc=8024F6D0 word=2C1F0004 op=cmpi */
        cpu->pc = 0x8024F6D0u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x4u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x4u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8024F6D4: {
        /* @nimbus pc=8024F6D4 word=41820094 op=bc */
        cpu->pc = 0x8024F6D4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
            goto n_8024F768;
        }
    }
    n_8024F6D8: {
        /* @nimbus pc=8024F6D8 word=41800050 op=bc */
        cpu->pc = 0x8024F6D8u;
        n_downcount -= 1;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x1u))) {
            goto n_8024F728;
        }
    }
    n_8024F6DC: {
        /* @nimbus pc=8024F6DC word=2C1F0005 op=cmpi */
        cpu->pc = 0x8024F6DCu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x5u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x5u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8024F6E0: {
        /* @nimbus pc=8024F6E0 word=41820098 op=bc */
        cpu->pc = 0x8024F6E0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8024F778;
        } else {
            cpu->gpr[3] = n_gpr_3;
            cpu->gpr[11] = n_gpr_11;
        }
    }
    n_8024F6E4: {
        /* @nimbus pc=8024F6E4 word=480000EC op=b */
        cpu->pc = 0x8024F6E4u;
        n_downcount -= 1;
        goto n_8024F7D0;
    }
    n_8024F6E8: {
        /* @nimbus pc=8024F6E8 word=93E30038 op=stw */
        cpu->pc = 0x8024F6E8u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F6EC: {
        /* @nimbus pc=8024F6EC word=93E30030 op=stw */
        cpu->pc = 0x8024F6ECu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F6F0: {
        /* @nimbus pc=8024F6F0 word=93E30034 op=stw */
        cpu->pc = 0x8024F6F0u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0x34u);
        const u32 v2 = n_gpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F6F4: {
        /* @nimbus pc=8024F6F4 word=480000DC op=b */
        cpu->pc = 0x8024F6F4u;
        goto n_8024F7D0;
    }
    n_8024F6F8: {
        /* @nimbus pc=8024F6F8 word=91630038 op=stw */
        cpu->pc = 0x8024F6F8u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F6FC: {
        /* @nimbus pc=8024F6FC word=93E30034 op=stw */
        cpu->pc = 0x8024F6FCu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x34u);
        const u32 v2 = n_gpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F700: {
        /* @nimbus pc=8024F700 word=93E30030 op=stw */
        cpu->pc = 0x8024F700u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F704: {
        /* @nimbus pc=8024F704 word=480000CC op=b */
        cpu->pc = 0x8024F704u;
        goto n_8024F7D0;
    }
    n_8024F708: {
        /* @nimbus pc=8024F708 word=88030027 op=lbz */
        cpu->pc = 0x8024F708u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x27u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 1u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8024F70C: {
        /* @nimbus pc=8024F70C word=2C000000 op=cmpi */
        cpu->pc = 0x8024F70Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8024F710: {
        /* @nimbus pc=8024F710 word=41820024 op=bc */
        cpu->pc = 0x8024F710u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8024F734;
        }
    }
    n_8024F714: {
        /* @nimbus pc=8024F714 word=38000001 op=addi */
        cpu->pc = 0x8024F714u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_8024F718: {
        /* @nimbus pc=8024F718 word=91630038 op=stw */
        cpu->pc = 0x8024F718u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F71C: {
        /* @nimbus pc=8024F71C word=93E30030 op=stw */
        cpu->pc = 0x8024F71Cu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F720: {
        /* @nimbus pc=8024F720 word=90030034 op=stw */
        cpu->pc = 0x8024F720u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0x34u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F724: {
        /* @nimbus pc=8024F724 word=480000AC op=b */
        cpu->pc = 0x8024F724u;
        goto n_8024F7D0;
    }
    n_8024F728: {
        /* @nimbus pc=8024F728 word=88030027 op=lbz */
        cpu->pc = 0x8024F728u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x27u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 1u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8024F72C: {
        /* @nimbus pc=8024F72C word=2C000000 op=cmpi */
        cpu->pc = 0x8024F72Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8024F730: {
        /* @nimbus pc=8024F730 word=40820014 op=bc */
        cpu->pc = 0x8024F730u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8024F744;
        }
    }
    n_8024F734: {
        /* @nimbus pc=8024F734 word=91630038 op=stw */
        cpu->pc = 0x8024F734u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F738: {
        /* @nimbus pc=8024F738 word=91630030 op=stw */
        cpu->pc = 0x8024F738u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F73C: {
        /* @nimbus pc=8024F73C word=91630034 op=stw */
        cpu->pc = 0x8024F73Cu;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0x34u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F740: {
        /* @nimbus pc=8024F740 word=48000090 op=b */
        cpu->pc = 0x8024F740u;
        goto n_8024F7D0;
    }
    n_8024F744: {
        /* @nimbus pc=8024F744 word=A00300A0 op=lhz */
        cpu->pc = 0x8024F744u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xA0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8024F748: {
        /* @nimbus pc=8024F748 word=70090002 op=andi. */
        cpu->pc = 0x8024F748u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (v0 & 0x2u);
        n_gpr_9 = v1;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_8024F74C: {
        /* @nimbus pc=8024F74C word=38000004 op=addi */
        cpu->pc = 0x8024F74Cu;
        const u32 v0 = (0x0u + 0x4u);
        n_gpr_0 = v0;
    }
    n_8024F750: {
        /* @nimbus pc=8024F750 word=41820008 op=bc */
        cpu->pc = 0x8024F750u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8024F758;
        } else {
            cpu->gpr[0] = n_gpr_0;
        }
    }
    n_8024F754: {
        /* @nimbus pc=8024F754 word=38000002 op=addi */
        cpu->pc = 0x8024F754u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x2u);
        n_gpr_0 = v0;
    }
    n_8024F758: {
        /* @nimbus pc=8024F758 word=91630038 op=stw */
        cpu->pc = 0x8024F758u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F75C: {
        /* @nimbus pc=8024F75C word=90030030 op=stw */
        cpu->pc = 0x8024F75Cu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F760: {
        /* @nimbus pc=8024F760 word=91630034 op=stw */
        cpu->pc = 0x8024F760u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0x34u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F764: {
        /* @nimbus pc=8024F764 word=4800006C op=b */
        cpu->pc = 0x8024F764u;
        goto n_8024F7D0;
    }
    n_8024F768: {
        /* @nimbus pc=8024F768 word=88030027 op=lbz */
        cpu->pc = 0x8024F768u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x27u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 1u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8024F76C: {
        /* @nimbus pc=8024F76C word=2C000000 op=cmpi */
        cpu->pc = 0x8024F76Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8024F770: {
        /* @nimbus pc=8024F770 word=41820014 op=bc */
        cpu->pc = 0x8024F770u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8024F784;
        }
    }
    n_8024F774: {
        /* @nimbus pc=8024F774 word=48000030 op=b */
        cpu->pc = 0x8024F774u;
        n_downcount -= 1;
        goto n_8024F7A4;
    }
    n_8024F778: {
        /* @nimbus pc=8024F778 word=88030027 op=lbz */
        cpu->pc = 0x8024F778u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x27u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 1u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8024F77C: {
        /* @nimbus pc=8024F77C word=2C000000 op=cmpi */
        cpu->pc = 0x8024F77Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8024F780: {
        /* @nimbus pc=8024F780 word=40820018 op=bc */
        cpu->pc = 0x8024F780u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_8024F798;
        }
    }
    n_8024F784: {
        /* @nimbus pc=8024F784 word=38000001 op=addi */
        cpu->pc = 0x8024F784u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_8024F788: {
        /* @nimbus pc=8024F788 word=91630038 op=stw */
        cpu->pc = 0x8024F788u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F78C: {
        /* @nimbus pc=8024F78C word=90030034 op=stw */
        cpu->pc = 0x8024F78Cu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x34u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F790: {
        /* @nimbus pc=8024F790 word=90030030 op=stw */
        cpu->pc = 0x8024F790u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F794: {
        /* @nimbus pc=8024F794 word=4800003C op=b */
        cpu->pc = 0x8024F794u;
        goto n_8024F7D0;
    }
    n_8024F798: {
        /* @nimbus pc=8024F798 word=A00300A0 op=lhz */
        cpu->pc = 0x8024F798u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xA0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 2u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8024F79C: {
        /* @nimbus pc=8024F79C word=70090002 op=andi. */
        cpu->pc = 0x8024F79Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (v0 & 0x2u);
        n_gpr_9 = v1;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_8024F7A0: {
        /* @nimbus pc=8024F7A0 word=4182001C op=bc */
        cpu->pc = 0x8024F7A0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[11] = n_gpr_11;
            goto n_8024F7BC;
        }
    }
    n_8024F7A4: {
        /* @nimbus pc=8024F7A4 word=38000003 op=addi */
        cpu->pc = 0x8024F7A4u;
        n_downcount -= 6;
        const u32 v0 = (0x0u + 0x3u);
        n_gpr_0 = v0;
    }
    n_8024F7A8: {
        /* @nimbus pc=8024F7A8 word=39200001 op=addi */
        cpu->pc = 0x8024F7A8u;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_9 = v0;
    }
    n_8024F7AC: {
        /* @nimbus pc=8024F7AC word=91630038 op=stw */
        cpu->pc = 0x8024F7ACu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F7B0: {
        /* @nimbus pc=8024F7B0 word=90030030 op=stw */
        cpu->pc = 0x8024F7B0u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F7B4: {
        /* @nimbus pc=8024F7B4 word=91230034 op=stw */
        cpu->pc = 0x8024F7B4u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0x34u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F7B8: {
        /* @nimbus pc=8024F7B8 word=48000018 op=b */
        cpu->pc = 0x8024F7B8u;
        goto n_8024F7D0;
    }
    n_8024F7BC: {
        /* @nimbus pc=8024F7BC word=38000001 op=addi */
        cpu->pc = 0x8024F7BCu;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_8024F7C0: {
        /* @nimbus pc=8024F7C0 word=93E30030 op=stw */
        cpu->pc = 0x8024F7C0u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x30u);
        const u32 v2 = n_gpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F7C4: {
        /* @nimbus pc=8024F7C4 word=980300A4 op=stb */
        cpu->pc = 0x8024F7C4u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xA4u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_8024F7C8: {
        /* @nimbus pc=8024F7C8 word=90030034 op=stw */
        cpu->pc = 0x8024F7C8u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x34u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F7CC: {
        /* @nimbus pc=8024F7CC word=90030038 op=stw */
        cpu->pc = 0x8024F7CCu;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0x38u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8024F7D0: {
        /* @nimbus pc=8024F7D0 word=8001001C op=lwz */
        cpu->pc = 0x8024F7D0u;
        n_downcount -= 16;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x1Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8024F7D4: {
        /* @nimbus pc=8024F7D4 word=7C0803A6 op=mtspr */
        cpu->pc = 0x8024F7D4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_8024F7D8: {
        /* @nimbus pc=8024F7D8 word=BB810008 op=lmw */
        cpu->pc = 0x8024F7D8u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_28 = v2;
        cpu->gpr[28] = n_gpr_28;
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_29 = v3;
        cpu->gpr[29] = n_gpr_29;
        u64 n_tx_v4;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0x8u), 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        n_gpr_30 = v4;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v5;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, (v1 + 0xCu), 4u, &n_tx_v5)) return;
        const u32 v5 = (u32)n_tx_v5;
        n_gpr_31 = v5;
        cpu->gpr[31] = n_gpr_31;
    }
    n_8024F7DC: {
        /* @nimbus pc=8024F7DC word=38210018 op=addi */
        cpu->pc = 0x8024F7DCu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_8024F7E0: {
        /* @nimbus pc=8024F7E0 word=4E800020 op=bclr */
        cpu->pc = 0x8024F7E0u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x8024F7E4u;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x8024F61Cu:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_30 = cpu->gpr[30];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_8024F61C;
        case 0x8024F628u:
            goto n_8024F628;
        case 0x8024F62Cu:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_30 = cpu->gpr[30];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_8024F62C;
        case 0x8024F638u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_29 = cpu->gpr[29];
            goto n_8024F638;
        case 0x8024F648u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_28 = cpu->gpr[28];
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
            goto n_8024F648;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_8024F5F8(NimbusCPU *cpu) {
    NimbusHandTx2 frame;
    if ((cpu->pc != 0x8024F648u) || !nimbus_hand_tx2_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_8024F5F8_base(cpu);
        return;
    }
    nimbus_hand_br_func_8024F5F8(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx2_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_8024F5F8_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx2_commit(cpu, &frame);
    if (frame.indirect) NIMBUS_TEST_INDIRECT(frame.indirect_target, frame.indirect_return);
}

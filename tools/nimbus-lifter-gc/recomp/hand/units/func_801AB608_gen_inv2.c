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


#ifndef NIMBUS_HAND_INV2_VALUES_V1
#define NIMBUS_HAND_INV2_VALUES_V1
extern int sagas_fp_fast;
static inline bool nimbus_hand_inv2_mode(const NimbusCPU *cpu) {
    return sagas_fp_fast != 0 && (cpu->fpscr & 7u) == 4u && fegetround() == FE_TONEAREST;
}
static inline bool nimbus_hand_inv2_binary32(f64 value) {
    const u64 magnitude = nimbus_f64_bits(value) & 0x7fffffffffffffffull;
    return magnitude == 0 || (magnitude >= 0x3810000000000000ull &&
           magnitude <= 0x47efffffe0000000ull && !(magnitude & 0x1fffffffull));
}
static inline bool nimbus_hand_inv2_fma(f64 a, f64 c, f64 b, bool subtract, bool negative, f64 *out) {
    if (!nimbus_hand_inv2_binary32(a) || !nimbus_hand_inv2_binary32(c) || !nimbus_hand_inv2_binary32(b)) return false;
    /* These operands already have at most24 significant bits, so Gekko's
     * multiplier25 operation is the identity. Their product cannot overflow or
     * underflow binary64. A rejected result leaves out and guest state alone. */
    const f64 value = __builtin_fma(a, c, subtract ? -b : b);
    const u64 bits = nimbus_f64_bits(value);
    const u64 magnitude = bits & 0x7fffffffffffffffull;
    if ((bits & 0x1fffffffull) == 0x10000000ull ||
            (magnitude && (magnitude < 0x3810000000000000ull || magnitude > 0x47efffffe0000000ull))) return false;
    const f64 rounded = (f64)(f32)value;
    *out = negative ? nimbus_f64_from_bits(nimbus_f64_bits(rounded) ^ 0x8000000000000000ull) : rounded;
    return true;
}
#endif

/* Nimbus 0.1.0; options 3baefc176079ea763b6b22da0f754d21a3a51403751cad9b85264ddf474fa698. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_801AB608(NimbusCPU *cpu) {
    bool n_temp_0 = 0;
    bool n_temp_1 = 0;
    bool n_temp_2 = 0;
    bool n_temp_3 = 0;
    bool n_temp_4 = 0;
    bool n_temp_5 = 0;
    bool n_temp_6 = 0;
    bool n_temp_7 = 0;
    bool n_temp_8 = 0;
    bool n_temp_9 = 0;
    bool n_temp_10 = 0;
    bool n_temp_11 = 0;
    bool n_temp_12 = 0;
    bool n_temp_13 = 0;
    bool n_temp_14 = 0;
    bool n_temp_15 = 0;
    bool n_temp_16 = 0;
    bool n_temp_17 = 0;
    bool n_temp_18 = 0;
    bool n_temp_19 = 0;
    bool n_temp_20 = 0;
    bool n_temp_21 = 0;
    bool n_temp_22 = 0;
    bool n_temp_23 = 0;
    bool n_temp_24 = 0;
    bool n_temp_25 = 0;
    bool n_temp_26 = 0;
    bool n_temp_27 = 0;
    bool n_temp_28 = 0;
    bool n_temp_29 = 0;
    bool n_temp_30 = 0;
    bool n_temp_31 = 0;
    bool n_temp_32 = 0;
    bool n_temp_33 = 0;
    bool n_temp_34 = 0;
    bool n_temp_35 = 0;
    bool n_temp_36 = 0;
    bool n_temp_37 = 0;
    bool n_temp_38 = 0;
    bool n_temp_39 = 0;
    bool n_temp_40 = 0;
    bool n_temp_41 = 0;
    bool n_temp_42 = 0;
    bool n_temp_43 = 0;
    bool n_temp_44 = 0;
    bool n_temp_45 = 0;
    bool n_temp_46 = 0;
    bool n_temp_47 = 0;
    bool n_temp_48 = 0;
    bool n_temp_49 = 0;
    bool n_temp_50 = 0;
    bool n_temp_51 = 0;
    bool n_temp_52 = 0;
    bool n_temp_53 = 0;
    bool n_temp_54 = 0;
    bool n_temp_55 = 0;
    bool n_temp_56 = 0;
    bool n_temp_57 = 0;
    bool n_temp_58 = 0;
    bool n_temp_59 = 0;
    bool n_temp_60 = 0;
    bool n_temp_61 = 0;
    bool n_temp_62 = 0;
    bool n_temp_63 = 0;
    bool n_temp_64 = 0;
    bool n_temp_65 = 0;
    bool n_temp_66 = 0;
    bool n_temp_67 = 0;
    bool n_temp_68 = 0;
    bool n_temp_69 = 0;
    bool n_temp_70 = 0;
    bool n_temp_71 = 0;
    bool n_temp_72 = 0;
    bool n_temp_73 = 0;
    bool n_temp_74 = 0;
    bool n_temp_75 = 0;
    bool n_temp_76 = 0;
    bool n_temp_77 = 0;
    bool n_temp_78 = 0;
    bool n_temp_79 = 0;
    bool n_temp_80 = 0;
    bool n_temp_81 = 0;
    bool n_temp_82 = 0;
    bool n_temp_83 = 0;
    bool n_temp_84 = 0;
    bool n_temp_85 = 0;
    bool n_temp_86 = 0;
    bool n_temp_87 = 0;
    bool n_temp_88 = 0;
    bool n_temp_89 = 0;
    bool n_temp_90 = 0;
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_9 = cpu->gpr[9];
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
    f64 n_ps1_20 = cpu->ps1[20];
    f64 n_ps1_21 = cpu->ps1[21];
    f64 n_ps1_22 = cpu->ps1[22];
    f64 n_ps1_23 = cpu->ps1[23];
    f64 n_ps1_24 = cpu->ps1[24];
    f64 n_ps1_25 = cpu->ps1[25];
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
    u32 n_lr = cpu->lr;
    s64 n_downcount = cpu->downcount;
    switch (cpu->pc) {
        case 0x801AB608u: goto n_801AB608;
        case 0x801AB60Cu: goto n_801AB60C;
        case 0x801AB610u: goto n_801AB610;
        case 0x801AB614u: goto n_801AB614;
        case 0x801AB618u: goto n_801AB618;
        case 0x801AB61Cu: goto n_801AB61C;
        case 0x801AB620u: goto n_801AB620;
        case 0x801AB624u: goto n_801AB624;
        case 0x801AB628u: goto n_801AB628;
        case 0x801AB62Cu: goto n_801AB62C;
        case 0x801AB630u: goto n_801AB630;
        case 0x801AB634u: goto n_801AB634;
        case 0x801AB638u: goto n_801AB638;
        case 0x801AB63Cu: goto n_801AB63C;
        case 0x801AB640u: goto n_801AB640;
        case 0x801AB644u: goto n_801AB644;
        case 0x801AB648u: goto n_801AB648;
        case 0x801AB64Cu: goto n_801AB64C;
        case 0x801AB650u: goto n_801AB650;
        case 0x801AB654u: goto n_801AB654;
        case 0x801AB658u: goto n_801AB658;
        case 0x801AB65Cu: goto n_801AB65C;
        case 0x801AB660u: goto n_801AB660;
        case 0x801AB664u: goto n_801AB664;
        case 0x801AB668u: goto n_801AB668;
        case 0x801AB66Cu: goto n_801AB66C;
        case 0x801AB670u: goto n_801AB670;
        case 0x801AB674u: goto n_801AB674;
        case 0x801AB678u: goto n_801AB678;
        case 0x801AB67Cu: goto n_801AB67C;
        case 0x801AB680u: goto n_801AB680;
        case 0x801AB684u: goto n_801AB684;
        case 0x801AB688u: goto n_801AB688;
        case 0x801AB68Cu: goto n_801AB68C;
        case 0x801AB690u: goto n_801AB690;
        case 0x801AB694u: goto n_801AB694;
        case 0x801AB698u: goto n_801AB698;
        case 0x801AB69Cu: goto n_801AB69C;
        case 0x801AB6A0u: goto n_801AB6A0;
        case 0x801AB6A4u: goto n_801AB6A4;
        case 0x801AB6A8u: goto n_801AB6A8;
        case 0x801AB6ACu: goto n_801AB6AC;
        case 0x801AB6B0u: goto n_801AB6B0;
        case 0x801AB6B4u: goto n_801AB6B4;
        case 0x801AB6B8u: goto n_801AB6B8;
        case 0x801AB6BCu: goto n_801AB6BC;
        case 0x801AB6C0u: goto n_801AB6C0;
        case 0x801AB6C4u: goto n_801AB6C4;
        case 0x801AB6C8u: goto n_801AB6C8;
        case 0x801AB6CCu: goto n_801AB6CC;
        case 0x801AB6D0u: goto n_801AB6D0;
        case 0x801AB6D4u: goto n_801AB6D4;
        case 0x801AB6D8u: goto n_801AB6D8;
        case 0x801AB6DCu: goto n_801AB6DC;
        case 0x801AB6E0u: goto n_801AB6E0;
        case 0x801AB6E4u: goto n_801AB6E4;
        case 0x801AB6E8u: goto n_801AB6E8;
        case 0x801AB6ECu: goto n_801AB6EC;
        case 0x801AB6F0u: goto n_801AB6F0;
        case 0x801AB6F4u: goto n_801AB6F4;
        case 0x801AB6F8u: goto n_801AB6F8;
        case 0x801AB6FCu: goto n_801AB6FC;
        case 0x801AB700u: goto n_801AB700;
        case 0x801AB704u: goto n_801AB704;
        case 0x801AB708u: goto n_801AB708;
        case 0x801AB70Cu: goto n_801AB70C;
        case 0x801AB710u: goto n_801AB710;
        case 0x801AB714u: goto n_801AB714;
        case 0x801AB718u: goto n_801AB718;
        case 0x801AB71Cu: goto n_801AB71C;
        case 0x801AB720u: goto n_801AB720;
        case 0x801AB724u: goto n_801AB724;
        case 0x801AB728u: goto n_801AB728;
        case 0x801AB72Cu: goto n_801AB72C;
        case 0x801AB730u: goto n_801AB730;
        case 0x801AB734u: goto n_801AB734;
        case 0x801AB738u: goto n_801AB738;
        case 0x801AB73Cu: goto n_801AB73C;
        case 0x801AB740u: goto n_801AB740;
        case 0x801AB744u: goto n_801AB744;
        case 0x801AB748u: goto n_801AB748;
        case 0x801AB74Cu: goto n_801AB74C;
        case 0x801AB750u: goto n_801AB750;
        case 0x801AB754u: goto n_801AB754;
        case 0x801AB758u: goto n_801AB758;
        case 0x801AB75Cu: goto n_801AB75C;
        case 0x801AB760u: goto n_801AB760;
        case 0x801AB764u: goto n_801AB764;
        case 0x801AB768u: goto n_801AB768;
        case 0x801AB76Cu: goto n_801AB76C;
        case 0x801AB770u: goto n_801AB770;
        case 0x801AB774u: goto n_801AB774;
        case 0x801AB778u: goto n_801AB778;
        case 0x801AB77Cu: goto n_801AB77C;
        case 0x801AB780u: goto n_801AB780;
        case 0x801AB784u: goto n_801AB784;
        case 0x801AB788u: goto n_801AB788;
        case 0x801AB78Cu: goto n_801AB78C;
        case 0x801AB790u: goto n_801AB790;
        case 0x801AB794u: goto n_801AB794;
        case 0x801AB798u: goto n_801AB798;
        case 0x801AB79Cu: goto n_801AB79C;
        case 0x801AB7A0u: goto n_801AB7A0;
        case 0x801AB7A4u: goto n_801AB7A4;
        case 0x801AB7A8u: goto n_801AB7A8;
        case 0x801AB7ACu: goto n_801AB7AC;
        case 0x801AB7B0u: goto n_801AB7B0;
        case 0x801AB7B4u: goto n_801AB7B4;
        case 0x801AB7B8u: goto n_801AB7B8;
        case 0x801AB7BCu: goto n_801AB7BC;
        case 0x801AB7C0u: goto n_801AB7C0;
        case 0x801AB7C4u: goto n_801AB7C4;
        case 0x801AB7C8u: goto n_801AB7C8;
        case 0x801AB7CCu: goto n_801AB7CC;
        case 0x801AB7D0u: goto n_801AB7D0;
        case 0x801AB7D4u: goto n_801AB7D4;
        case 0x801AB7D8u: goto n_801AB7D8;
        case 0x801AB7DCu: goto n_801AB7DC;
        case 0x801AB7E0u: goto n_801AB7E0;
        case 0x801AB7E4u: goto n_801AB7E4;
        case 0x801AB7E8u: goto n_801AB7E8;
        case 0x801AB7ECu: goto n_801AB7EC;
        case 0x801AB7F0u: goto n_801AB7F0;
        case 0x801AB7F4u: goto n_801AB7F4;
        case 0x801AB7F8u: goto n_801AB7F8;
        case 0x801AB7FCu: goto n_801AB7FC;
        case 0x801AB800u: goto n_801AB800;
        case 0x801AB804u: goto n_801AB804;
        case 0x801AB808u: goto n_801AB808;
        case 0x801AB80Cu: goto n_801AB80C;
        case 0x801AB810u: goto n_801AB810;
        case 0x801AB814u: goto n_801AB814;
        case 0x801AB818u: goto n_801AB818;
        case 0x801AB81Cu: goto n_801AB81C;
        case 0x801AB820u: goto n_801AB820;
        case 0x801AB824u: goto n_801AB824;
        case 0x801AB828u: goto n_801AB828;
        case 0x801AB82Cu: goto n_801AB82C;
        case 0x801AB830u: goto n_801AB830;
        case 0x801AB834u: goto n_801AB834;
        case 0x801AB838u: goto n_801AB838;
        case 0x801AB83Cu: goto n_801AB83C;
        case 0x801AB840u: goto n_801AB840;
        case 0x801AB844u: goto n_801AB844;
        case 0x801AB848u: goto n_801AB848;
        case 0x801AB84Cu: goto n_801AB84C;
        case 0x801AB850u: goto n_801AB850;
        case 0x801AB854u: goto n_801AB854;
        case 0x801AB858u: goto n_801AB858;
        case 0x801AB85Cu: goto n_801AB85C;
        case 0x801AB860u: goto n_801AB860;
        case 0x801AB864u: goto n_801AB864;
        case 0x801AB868u: goto n_801AB868;
        case 0x801AB86Cu: goto n_801AB86C;
        case 0x801AB870u: goto n_801AB870;
        case 0x801AB874u: goto n_801AB874;
        case 0x801AB878u: goto n_801AB878;
        case 0x801AB87Cu: goto n_801AB87C;
        case 0x801AB880u: goto n_801AB880;
        case 0x801AB884u: goto n_801AB884;
        case 0x801AB888u: goto n_801AB888;
        case 0x801AB88Cu: goto n_801AB88C;
        case 0x801AB890u: goto n_801AB890;
        case 0x801AB894u: goto n_801AB894;
        case 0x801AB898u: goto n_801AB898;
        case 0x801AB89Cu: goto n_801AB89C;
        case 0x801AB8A0u: goto n_801AB8A0;
        case 0x801AB8A4u: goto n_801AB8A4;
        case 0x801AB8A8u: goto n_801AB8A8;
        case 0x801AB8ACu: goto n_801AB8AC;
        case 0x801AB8B0u: goto n_801AB8B0;
        case 0x801AB8B4u: goto n_801AB8B4;
        case 0x801AB8B8u: goto n_801AB8B8;
        case 0x801AB8BCu: goto n_801AB8BC;
        case 0x801AB8C0u: goto n_801AB8C0;
        case 0x801AB8C4u: goto n_801AB8C4;
        case 0x801AB8C8u: goto n_801AB8C8;
        case 0x801AB8CCu: goto n_801AB8CC;
        case 0x801AB8D0u: goto n_801AB8D0;
        case 0x801AB8D4u: goto n_801AB8D4;
        case 0x801AB8D8u: goto n_801AB8D8;
        case 0x801AB8DCu: goto n_801AB8DC;
        case 0x801AB8E0u: goto n_801AB8E0;
        case 0x801AB8E4u: goto n_801AB8E4;
        case 0x801AB8E8u: goto n_801AB8E8;
        case 0x801AB8ECu: goto n_801AB8EC;
        case 0x801AB8F0u: goto n_801AB8F0;
        case 0x801AB8F4u: goto n_801AB8F4;
        case 0x801AB8F8u: goto n_801AB8F8;
        case 0x801AB8FCu: goto n_801AB8FC;
        case 0x801AB900u: goto n_801AB900;
        case 0x801AB904u: goto n_801AB904;
        case 0x801AB908u: goto n_801AB908;
        case 0x801AB90Cu: goto n_801AB90C;
        case 0x801AB910u: goto n_801AB910;
        case 0x801AB914u: goto n_801AB914;
        case 0x801AB918u: goto n_801AB918;
        case 0x801AB91Cu: goto n_801AB91C;
        case 0x801AB920u: goto n_801AB920;
        case 0x801AB924u: goto n_801AB924;
        case 0x801AB928u: goto n_801AB928;
        case 0x801AB92Cu: goto n_801AB92C;
        case 0x801AB930u: goto n_801AB930;
        case 0x801AB934u: goto n_801AB934;
        case 0x801AB938u: goto n_801AB938;
        case 0x801AB93Cu: goto n_801AB93C;
        case 0x801AB940u: goto n_801AB940;
        case 0x801AB944u: goto n_801AB944;
        case 0x801AB948u: goto n_801AB948;
        case 0x801AB94Cu: goto n_801AB94C;
        case 0x801AB950u: goto n_801AB950;
        case 0x801AB954u: goto n_801AB954;
        case 0x801AB958u: goto n_801AB958;
        case 0x801AB95Cu: goto n_801AB95C;
        case 0x801AB960u: goto n_801AB960;
        case 0x801AB964u: goto n_801AB964;
        case 0x801AB968u: goto n_801AB968;
        case 0x801AB96Cu: goto n_801AB96C;
        case 0x801AB970u: goto n_801AB970;
        case 0x801AB974u: goto n_801AB974;
        case 0x801AB978u: goto n_801AB978;
        case 0x801AB97Cu: goto n_801AB97C;
        case 0x801AB980u: goto n_801AB980;
        case 0x801AB984u: goto n_801AB984;
        case 0x801AB988u: goto n_801AB988;
        case 0x801AB98Cu: goto n_801AB98C;
        case 0x801AB990u: goto n_801AB990;
        case 0x801AB994u: goto n_801AB994;
        case 0x801AB998u: goto n_801AB998;
        case 0x801AB99Cu: goto n_801AB99C;
        case 0x801AB9A0u: goto n_801AB9A0;
        case 0x801AB9A4u: goto n_801AB9A4;
        case 0x801AB9A8u: goto n_801AB9A8;
        case 0x801AB9ACu: goto n_801AB9AC;
        case 0x801AB9B0u: goto n_801AB9B0;
        case 0x801AB9B4u: goto n_801AB9B4;
        case 0x801AB9B8u: goto n_801AB9B8;
        case 0x801AB9BCu: goto n_801AB9BC;
        case 0x801AB9C0u: goto n_801AB9C0;
        case 0x801AB9C4u: goto n_801AB9C4;
        case 0x801AB9C8u: goto n_801AB9C8;
        case 0x801AB9CCu: goto n_801AB9CC;
        case 0x801AB9D0u: goto n_801AB9D0;
        case 0x801AB9D4u: goto n_801AB9D4;
        case 0x801AB9D8u: goto n_801AB9D8;
        case 0x801AB9DCu: goto n_801AB9DC;
        case 0x801AB9E0u: goto n_801AB9E0;
        case 0x801AB9E4u: goto n_801AB9E4;
        case 0x801AB9E8u: goto n_801AB9E8;
        case 0x801AB9ECu: goto n_801AB9EC;
        case 0x801AB9F0u: goto n_801AB9F0;
        case 0x801AB9F4u: goto n_801AB9F4;
        case 0x801AB9F8u: goto n_801AB9F8;
        case 0x801AB9FCu: goto n_801AB9FC;
        case 0x801ABA00u: goto n_801ABA00;
        case 0x801ABA04u: goto n_801ABA04;
        case 0x801ABA08u: goto n_801ABA08;
        case 0x801ABA0Cu: goto n_801ABA0C;
        case 0x801ABA10u: goto n_801ABA10;
        case 0x801ABA14u: goto n_801ABA14;
        case 0x801ABA18u: goto n_801ABA18;
        case 0x801ABA1Cu: goto n_801ABA1C;
        case 0x801ABA20u: goto n_801ABA20;
        case 0x801ABA24u: goto n_801ABA24;
        case 0x801ABA28u: goto n_801ABA28;
        case 0x801ABA2Cu: goto n_801ABA2C;
        case 0x801ABA30u: goto n_801ABA30;
        case 0x801ABA34u: goto n_801ABA34;
        case 0x801ABA38u: goto n_801ABA38;
        case 0x801ABA3Cu: goto n_801ABA3C;
        case 0x801ABA40u: goto n_801ABA40;
        case 0x801ABA44u: goto n_801ABA44;
        case 0x801ABA48u: goto n_801ABA48;
        case 0x801ABA4Cu: goto n_801ABA4C;
        case 0x801ABA50u: goto n_801ABA50;
        case 0x801ABA54u: goto n_801ABA54;
        case 0x801ABA58u: goto n_801ABA58;
        case 0x801ABA5Cu: goto n_801ABA5C;
        case 0x801ABA60u: goto n_801ABA60;
        case 0x801ABA64u: goto n_801ABA64;
        case 0x801ABA68u: goto n_801ABA68;
        case 0x801ABA6Cu: goto n_801ABA6C;
        case 0x801ABA70u: goto n_801ABA70;
        case 0x801ABA74u: goto n_801ABA74;
        case 0x801ABA78u: goto n_801ABA78;
        case 0x801ABA7Cu: goto n_801ABA7C;
        case 0x801ABA80u: goto n_801ABA80;
        case 0x801ABA84u: goto n_801ABA84;
        case 0x801ABA88u: goto n_801ABA88;
        case 0x801ABA8Cu: goto n_801ABA8C;
        case 0x801ABA90u: goto n_801ABA90;
        case 0x801ABA94u: goto n_801ABA94;
        case 0x801ABA98u: goto n_801ABA98;
        case 0x801ABA9Cu: goto n_801ABA9C;
        case 0x801ABAA0u: goto n_801ABAA0;
        case 0x801ABAA4u: goto n_801ABAA4;
        case 0x801ABAA8u: goto n_801ABAA8;
        case 0x801ABAACu: goto n_801ABAAC;
        case 0x801ABAB0u: goto n_801ABAB0;
        case 0x801ABAB4u: goto n_801ABAB4;
        case 0x801ABAB8u: goto n_801ABAB8;
        case 0x801ABABCu: goto n_801ABABC;
        case 0x801ABAC0u: goto n_801ABAC0;
        case 0x801ABAC4u: goto n_801ABAC4;
        case 0x801ABAC8u: goto n_801ABAC8;
        case 0x801ABACCu: goto n_801ABACC;
        case 0x801ABAD0u: goto n_801ABAD0;
        case 0x801ABAD4u: goto n_801ABAD4;
        case 0x801ABAD8u: goto n_801ABAD8;
        case 0x801ABADCu: goto n_801ABADC;
        case 0x801ABAE0u: goto n_801ABAE0;
        case 0x801ABAE4u: goto n_801ABAE4;
        case 0x801ABAE8u: goto n_801ABAE8;
        case 0x801ABAECu: goto n_801ABAEC;
        case 0x801ABAF0u: goto n_801ABAF0;
        case 0x801ABAF4u: goto n_801ABAF4;
        case 0x801ABAF8u: goto n_801ABAF8;
        case 0x801ABAFCu: goto n_801ABAFC;
        case 0x801ABB00u: goto n_801ABB00;
        case 0x801ABB04u: goto n_801ABB04;
        case 0x801ABB08u: goto n_801ABB08;
        case 0x801ABB0Cu: goto n_801ABB0C;
        case 0x801ABB10u: goto n_801ABB10;
        case 0x801ABB14u: goto n_801ABB14;
        case 0x801ABB18u: goto n_801ABB18;
        case 0x801ABB1Cu: goto n_801ABB1C;
        case 0x801ABB20u: goto n_801ABB20;
        case 0x801ABB24u: goto n_801ABB24;
        case 0x801ABB28u: goto n_801ABB28;
        case 0x801ABB2Cu: goto n_801ABB2C;
        case 0x801ABB30u: goto n_801ABB30;
        case 0x801ABB34u: goto n_801ABB34;
        case 0x801ABB38u: goto n_801ABB38;
        case 0x801ABB3Cu: goto n_801ABB3C;
        case 0x801ABB40u: goto n_801ABB40;
        case 0x801ABB44u: goto n_801ABB44;
        case 0x801ABB48u: goto n_801ABB48;
        case 0x801ABB4Cu: goto n_801ABB4C;
        case 0x801ABB50u: goto n_801ABB50;
        case 0x801ABB54u: goto n_801ABB54;
        case 0x801ABB58u: goto n_801ABB58;
        case 0x801ABB5Cu: goto n_801ABB5C;
        case 0x801ABB60u: goto n_801ABB60;
        case 0x801ABB64u: goto n_801ABB64;
        case 0x801ABB68u: goto n_801ABB68;
        case 0x801ABB6Cu: goto n_801ABB6C;
        case 0x801ABB70u: goto n_801ABB70;
        case 0x801ABB74u: goto n_801ABB74;
        case 0x801ABB78u: goto n_801ABB78;
        case 0x801ABB7Cu: goto n_801ABB7C;
        case 0x801ABB80u: goto n_801ABB80;
        case 0x801ABB84u: goto n_801ABB84;
        case 0x801ABB88u: goto n_801ABB88;
        case 0x801ABB8Cu: goto n_801ABB8C;
        case 0x801ABB90u: goto n_801ABB90;
        case 0x801ABB94u: goto n_801ABB94;
        case 0x801ABB98u: goto n_801ABB98;
        case 0x801ABB9Cu: goto n_801ABB9C;
        case 0x801ABBA0u: goto n_801ABBA0;
        case 0x801ABBA4u: goto n_801ABBA4;
        case 0x801ABBA8u: goto n_801ABBA8;
        case 0x801ABBACu: goto n_801ABBAC;
        case 0x801ABBB0u: goto n_801ABBB0;
        case 0x801ABBB4u: goto n_801ABBB4;
        case 0x801ABBB8u: goto n_801ABBB8;
        case 0x801ABBBCu: goto n_801ABBBC;
        case 0x801ABBC0u: goto n_801ABBC0;
        case 0x801ABBC4u: goto n_801ABBC4;
        case 0x801ABBC8u: goto n_801ABBC8;
        case 0x801ABBCCu: goto n_801ABBCC;
        case 0x801ABBD0u: goto n_801ABBD0;
        case 0x801ABBD4u: goto n_801ABBD4;
        case 0x801ABBD8u: goto n_801ABBD8;
        case 0x801ABBDCu: goto n_801ABBDC;
        case 0x801ABBE0u: goto n_801ABBE0;
        case 0x801ABBE4u: goto n_801ABBE4;
        case 0x801ABBE8u: goto n_801ABBE8;
        case 0x801ABBECu: goto n_801ABBEC;
        case 0x801ABBF0u: goto n_801ABBF0;
        case 0x801ABBF4u: goto n_801ABBF4;
        case 0x801ABBF8u: goto n_801ABBF8;
        case 0x801ABBFCu: goto n_801ABBFC;
        case 0x801ABC00u: goto n_801ABC00;
        case 0x801ABC04u: goto n_801ABC04;
        case 0x801ABC08u: goto n_801ABC08;
        case 0x801ABC0Cu: goto n_801ABC0C;
        case 0x801ABC10u: goto n_801ABC10;
        case 0x801ABC14u: goto n_801ABC14;
        case 0x801ABC18u: goto n_801ABC18;
        case 0x801ABC1Cu: goto n_801ABC1C;
        case 0x801ABC20u: goto n_801ABC20;
        case 0x801ABC24u: goto n_801ABC24;
        case 0x801ABC28u: goto n_801ABC28;
        case 0x801ABC2Cu: goto n_801ABC2C;
        case 0x801ABC30u: goto n_801ABC30;
        case 0x801ABC34u: goto n_801ABC34;
        case 0x801ABC38u: goto n_801ABC38;
        case 0x801ABC3Cu: goto n_801ABC3C;
        case 0x801ABC40u: goto n_801ABC40;
        case 0x801ABC44u: goto n_801ABC44;
        case 0x801ABC48u: goto n_801ABC48;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_801AB608: {
        /* @nimbus pc=801AB608 word=9421FF98 op=stwu */
        cpu->pc = 0x801AB608u;
        n_downcount -= 63;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFF98u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_801AB60C: {
        /* @nimbus pc=801AB60C word=DA810008 op=stfd */
        cpu->pc = 0x801AB60Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_20;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AB610: {
        /* @nimbus pc=801AB610 word=DAA10010 op=stfd */
        cpu->pc = 0x801AB610u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_21;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AB614: {
        /* @nimbus pc=801AB614 word=DAC10018 op=stfd */
        cpu->pc = 0x801AB614u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_22;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AB618: {
        /* @nimbus pc=801AB618 word=DAE10020 op=stfd */
        cpu->pc = 0x801AB618u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_23;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AB61C: {
        /* @nimbus pc=801AB61C word=DB010028 op=stfd */
        cpu->pc = 0x801AB61Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x28u);
        const f64 v3 = n_fpr_24;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AB620: {
        /* @nimbus pc=801AB620 word=DB210030 op=stfd */
        cpu->pc = 0x801AB620u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_25;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AB624: {
        /* @nimbus pc=801AB624 word=DB410038 op=stfd */
        cpu->pc = 0x801AB624u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_26;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AB628: {
        /* @nimbus pc=801AB628 word=DB610040 op=stfd */
        cpu->pc = 0x801AB628u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x40u);
        const f64 v3 = n_fpr_27;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AB62C: {
        /* @nimbus pc=801AB62C word=DB810048 op=stfd */
        cpu->pc = 0x801AB62Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x48u);
        const f64 v3 = n_fpr_28;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AB630: {
        /* @nimbus pc=801AB630 word=DBA10050 op=stfd */
        cpu->pc = 0x801AB630u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x50u);
        const f64 v3 = n_fpr_29;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AB634: {
        /* @nimbus pc=801AB634 word=DBC10058 op=stfd */
        cpu->pc = 0x801AB634u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x58u);
        const f64 v3 = n_fpr_30;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AB638: {
        /* @nimbus pc=801AB638 word=DBE10060 op=stfd */
        cpu->pc = 0x801AB638u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x60u);
        const f64 v3 = n_fpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 8u, (u64)(nimbus_f64_bits(v3)))) return;
    }
    n_801AB63C: {
        /* @nimbus pc=801AB63C word=7C6B1B78 op=or */
        cpu->pc = 0x801AB63Cu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_11 = v2;
    }
    n_801AB640: {
        /* @nimbus pc=801AB640 word=3D208034 op=addis */
        cpu->pc = 0x801AB640u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801AB644: {
        /* @nimbus pc=801AB644 word=C18B002C op=lfs */
        cpu->pc = 0x801AB644u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x2Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB648: {
        /* @nimbus pc=801AB648 word=C02B0030 op=lfs */
        cpu->pc = 0x801AB648u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_801AB64C: {
        /* @nimbus pc=801AB64C word=C32B0034 op=lfs */
        cpu->pc = 0x801AB64Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_25 = v4;
        n_ps1_25 = v4;
        cpu->ps1[25] = n_ps1_25;
    }
    n_801AB650: {
        /* @nimbus pc=801AB650 word=C04B0020 op=lfs */
        cpu->pc = 0x801AB650u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[25] = n_fpr_25;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_2 = v4;
        n_ps1_2 = v4;
        cpu->ps1[2] = n_ps1_2;
    }
    n_801AB654: {
        /* @nimbus pc=801AB654 word=EFA10332 op=fmuls */
        cpu->pc = 0x801AB654u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[25] = n_fpr_25;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_1);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_29 = v5;
                    n_ps1_29 = v5;
                    cpu->ps1[29] = n_ps1_29;
                } else {
                    cpu->fpr[1] = n_fpr_1;
                    cpu->fpr[2] = n_fpr_2;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[25] = n_fpr_25;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x1Du, 0x1u, 0xCu);
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_21 = cpu->fpr[21];
                    n_fpr_25 = cpu->fpr[25];
                    n_fpr_29 = cpu->fpr[29];
                }
            } else {
                cpu->fpr[1] = n_fpr_1;
                cpu->fpr[2] = n_fpr_2;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[25] = n_fpr_25;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x1Du, 0x1u, 0xCu);
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_21 = cpu->fpr[21];
                n_fpr_25 = cpu->fpr[25];
                n_fpr_29 = cpu->fpr[29];
            }
        } else {
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[25] = n_fpr_25;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x1Du, 0x1u, 0xCu);
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_29 = cpu->fpr[29];
        }
    }
    n_801AB658: {
        /* @nimbus pc=801AB658 word=C36B0038 op=lfs */
        cpu->pc = 0x801AB658u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_27 = v4;
        n_ps1_27 = v4;
        cpu->ps1[27] = n_ps1_27;
    }
    n_801AB65C: {
        /* @nimbus pc=801AB65C word=EF990332 op=fmuls */
        cpu->pc = 0x801AB65Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_25);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_28 = v5;
                    n_ps1_28 = v5;
                    cpu->ps1[28] = n_ps1_28;
                } else {
                    cpu->fpr[1] = n_fpr_1;
                    cpu->fpr[2] = n_fpr_2;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[25] = n_fpr_25;
                    cpu->fpr[27] = n_fpr_27;
                    cpu->fpr[29] = n_fpr_29;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x1Cu, 0x19u, 0xCu);
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_21 = cpu->fpr[21];
                    n_fpr_25 = cpu->fpr[25];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_29 = cpu->fpr[29];
                }
            } else {
                cpu->fpr[1] = n_fpr_1;
                cpu->fpr[2] = n_fpr_2;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[25] = n_fpr_25;
                cpu->fpr[27] = n_fpr_27;
                cpu->fpr[29] = n_fpr_29;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x1Cu, 0x19u, 0xCu);
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_21 = cpu->fpr[21];
                n_fpr_25 = cpu->fpr[25];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_29 = cpu->fpr[29];
            }
        } else {
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[29] = n_fpr_29;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x1Cu, 0x19u, 0xCu);
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
        }
    }
    n_801AB660: {
        /* @nimbus pc=801AB660 word=C00B003C op=lfs */
        cpu->pc = 0x801AB660u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB664: {
        /* @nimbus pc=801AB664 word=C1AB0024 op=lfs */
        cpu->pc = 0x801AB664u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_801AB668: {
        /* @nimbus pc=801AB668 word=ED9B0332 op=fmuls */
        cpu->pc = 0x801AB668u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_27);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[1] = n_fpr_1;
                    cpu->fpr[2] = n_fpr_2;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->fpr[25] = n_fpr_25;
                    cpu->fpr[27] = n_fpr_27;
                    cpu->fpr[28] = n_fpr_28;
                    cpu->fpr[29] = n_fpr_29;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0x1Bu, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                    n_fpr_21 = cpu->fpr[21];
                    n_fpr_25 = cpu->fpr[25];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_29 = cpu->fpr[29];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[1] = n_fpr_1;
                cpu->fpr[2] = n_fpr_2;
                cpu->fpr[13] = n_fpr_13;
                cpu->fpr[25] = n_fpr_25;
                cpu->fpr[27] = n_fpr_27;
                cpu->fpr[28] = n_fpr_28;
                cpu->fpr[29] = n_fpr_29;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0x1Bu, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
                n_fpr_21 = cpu->fpr[21];
                n_fpr_25 = cpu->fpr[25];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_29 = cpu->fpr[29];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0x1Bu, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
        }
    }
    n_801AB66C: {
        /* @nimbus pc=801AB66C word=C16B0028 op=lfs */
        cpu->pc = 0x801AB66Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB670: {
        /* @nimbus pc=801AB670 word=EFA2E838 op=fmsubs */
        cpu->pc = 0x801AB670u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_2;
        const f64 v2 = n_fpr_0;
        const f64 v3 = n_fpr_29;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_0 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_temp_0 = v5;
        }
        if (n_temp_0) {
            cpu->fpr[29] = n_fpr_29;
            n_fpr_29 = v4;
            n_ps1_29 = v4;
            cpu->ps1[29] = n_ps1_29;
        }
    }
    n_801AB674: {
        /* @nimbus pc=801AB674 word=EF8DE038 op=fmsubs */
        cpu->pc = 0x801AB674u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_0;
        const f64 v3 = n_fpr_28;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_1 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_temp_1 = v5;
        }
        if (n_temp_1) {
            cpu->fpr[28] = n_fpr_28;
            n_fpr_28 = v4;
            n_ps1_28 = v4;
            cpu->ps1[28] = n_ps1_28;
        }
    }
    n_801AB678: {
        /* @nimbus pc=801AB678 word=C3EB0018 op=lfs */
        cpu->pc = 0x801AB678u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_31 = v4;
        n_ps1_31 = v4;
        cpu->ps1[31] = n_ps1_31;
    }
    n_801AB67C: {
        /* @nimbus pc=801AB67C word=EC0B6038 op=fmsubs */
        cpu->pc = 0x801AB67Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_11;
        const f64 v2 = n_fpr_0;
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_2 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_31 = cpu->fpr[31];
            n_temp_2 = v5;
        }
        if (n_temp_2) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801AB680: {
        /* @nimbus pc=801AB680 word=C10B0010 op=lfs */
        cpu->pc = 0x801AB680u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB684: {
        /* @nimbus pc=801AB684 word=C14B0014 op=lfs */
        cpu->pc = 0x801AB684u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB688: {
        /* @nimbus pc=801AB688 word=ED8102F2 op=fmuls */
        cpu->pc = 0x801AB688u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_1);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[1] = n_fpr_1;
                    cpu->fpr[2] = n_fpr_2;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->fpr[25] = n_fpr_25;
                    cpu->fpr[27] = n_fpr_27;
                    cpu->fpr[28] = n_fpr_28;
                    cpu->fpr[29] = n_fpr_29;
                    cpu->fpr[31] = n_fpr_31;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0x1u, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                    n_fpr_21 = cpu->fpr[21];
                    n_fpr_25 = cpu->fpr[25];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_29 = cpu->fpr[29];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[1] = n_fpr_1;
                cpu->fpr[2] = n_fpr_2;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[13] = n_fpr_13;
                cpu->fpr[25] = n_fpr_25;
                cpu->fpr[27] = n_fpr_27;
                cpu->fpr[28] = n_fpr_28;
                cpu->fpr[29] = n_fpr_29;
                cpu->fpr[31] = n_fpr_31;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0x1u, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
                n_fpr_21 = cpu->fpr[21];
                n_fpr_25 = cpu->fpr[25];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_29 = cpu->fpr[29];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0x1u, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801AB68C: {
        /* @nimbus pc=801AB68C word=EC9F0772 op=fmuls */
        cpu->pc = 0x801AB68Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_31);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_29);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_4 = v5;
                    n_ps1_4 = v5;
                    cpu->ps1[4] = n_ps1_4;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[1] = n_fpr_1;
                    cpu->fpr[2] = n_fpr_2;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->fpr[25] = n_fpr_25;
                    cpu->fpr[27] = n_fpr_27;
                    cpu->fpr[28] = n_fpr_28;
                    cpu->fpr[29] = n_fpr_29;
                    cpu->fpr[31] = n_fpr_31;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x4u, 0x1Fu, 0x1Du);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_4 = cpu->fpr[4];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                    n_fpr_21 = cpu->fpr[21];
                    n_fpr_25 = cpu->fpr[25];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_29 = cpu->fpr[29];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[1] = n_fpr_1;
                cpu->fpr[2] = n_fpr_2;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->fpr[25] = n_fpr_25;
                cpu->fpr[27] = n_fpr_27;
                cpu->fpr[28] = n_fpr_28;
                cpu->fpr[29] = n_fpr_29;
                cpu->fpr[31] = n_fpr_31;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x4u, 0x1Fu, 0x1Du);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_4 = cpu->fpr[4];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
                n_fpr_21 = cpu->fpr[21];
                n_fpr_25 = cpu->fpr[25];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_29 = cpu->fpr[29];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x4u, 0x1Fu, 0x1Du);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_4 = cpu->fpr[4];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801AB690: {
        /* @nimbus pc=801AB690 word=C12B001C op=lfs */
        cpu->pc = 0x801AB690u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB694: {
        /* @nimbus pc=801AB694 word=EC882038 op=fmsubs */
        cpu->pc = 0x801AB694u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_0;
        const f64 v3 = n_fpr_4;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_3 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_4 = cpu->fpr[4];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_31 = cpu->fpr[31];
            n_temp_3 = v5;
        }
        if (n_temp_3) {
            cpu->fpr[4] = n_fpr_4;
            n_fpr_4 = v4;
            n_ps1_4 = v4;
            cpu->ps1[4] = n_ps1_4;
        }
    }
    n_801AB698: {
        /* @nimbus pc=801AB698 word=C06B0004 op=lfs */
        cpu->pc = 0x801AB698u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_3 = v4;
        n_ps1_3 = v4;
        cpu->ps1[3] = n_ps1_3;
    }
    n_801AB69C: {
        /* @nimbus pc=801AB69C word=EFDF0732 op=fmuls */
        cpu->pc = 0x801AB69Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_31);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_28);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_30 = v5;
                    n_ps1_30 = v5;
                    cpu->ps1[30] = n_ps1_30;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[1] = n_fpr_1;
                    cpu->fpr[2] = n_fpr_2;
                    cpu->fpr[3] = n_fpr_3;
                    cpu->fpr[4] = n_fpr_4;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->fpr[25] = n_fpr_25;
                    cpu->fpr[27] = n_fpr_27;
                    cpu->fpr[28] = n_fpr_28;
                    cpu->fpr[29] = n_fpr_29;
                    cpu->fpr[31] = n_fpr_31;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x1Eu, 0x1Fu, 0x1Cu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_4 = cpu->fpr[4];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                    n_fpr_21 = cpu->fpr[21];
                    n_fpr_25 = cpu->fpr[25];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_29 = cpu->fpr[29];
                    n_fpr_30 = cpu->fpr[30];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[1] = n_fpr_1;
                cpu->fpr[2] = n_fpr_2;
                cpu->fpr[3] = n_fpr_3;
                cpu->fpr[4] = n_fpr_4;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->fpr[25] = n_fpr_25;
                cpu->fpr[27] = n_fpr_27;
                cpu->fpr[28] = n_fpr_28;
                cpu->fpr[29] = n_fpr_29;
                cpu->fpr[31] = n_fpr_31;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x1Eu, 0x1Fu, 0x1Cu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_4 = cpu->fpr[4];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
                n_fpr_21 = cpu->fpr[21];
                n_fpr_25 = cpu->fpr[25];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_29 = cpu->fpr[29];
                n_fpr_30 = cpu->fpr[30];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x1Eu, 0x1Fu, 0x1Cu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_4 = cpu->fpr[4];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801AB6A0: {
        /* @nimbus pc=801AB6A0 word=C0CB0000 op=lfs */
        cpu->pc = 0x801AB6A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AB6A4: {
        /* @nimbus pc=801AB6A4 word=EC210372 op=fmuls */
        cpu->pc = 0x801AB6A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_1);
            cpu->fpr[1] = n_fpr_1;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_1 = v5;
                    n_ps1_1 = v5;
                    cpu->ps1[1] = n_ps1_1;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[2] = n_fpr_2;
                    cpu->fpr[3] = n_fpr_3;
                    cpu->fpr[4] = n_fpr_4;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->fpr[25] = n_fpr_25;
                    cpu->fpr[27] = n_fpr_27;
                    cpu->fpr[28] = n_fpr_28;
                    cpu->fpr[29] = n_fpr_29;
                    cpu->fpr[30] = n_fpr_30;
                    cpu->fpr[31] = n_fpr_31;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_4 = cpu->fpr[4];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                    n_fpr_21 = cpu->fpr[21];
                    n_fpr_25 = cpu->fpr[25];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_29 = cpu->fpr[29];
                    n_fpr_30 = cpu->fpr[30];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[2] = n_fpr_2;
                cpu->fpr[3] = n_fpr_3;
                cpu->fpr[4] = n_fpr_4;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->fpr[25] = n_fpr_25;
                cpu->fpr[27] = n_fpr_27;
                cpu->fpr[28] = n_fpr_28;
                cpu->fpr[29] = n_fpr_29;
                cpu->fpr[30] = n_fpr_30;
                cpu->fpr[31] = n_fpr_31;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_4 = cpu->fpr[4];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
                n_fpr_21 = cpu->fpr[21];
                n_fpr_25 = cpu->fpr[25];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_29 = cpu->fpr[29];
                n_fpr_30 = cpu->fpr[30];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_4 = cpu->fpr[4];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801AB6A8: {
        /* @nimbus pc=801AB6A8 word=C0AB0008 op=lfs */
        cpu->pc = 0x801AB6A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_801AB6AC: {
        /* @nimbus pc=801AB6AC word=ED7902F2 op=fmuls */
        cpu->pc = 0x801AB6ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_25);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[1] = n_fpr_1;
                    cpu->fpr[2] = n_fpr_2;
                    cpu->fpr[3] = n_fpr_3;
                    cpu->fpr[4] = n_fpr_4;
                    cpu->fpr[5] = n_fpr_5;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->fpr[25] = n_fpr_25;
                    cpu->fpr[27] = n_fpr_27;
                    cpu->fpr[28] = n_fpr_28;
                    cpu->fpr[29] = n_fpr_29;
                    cpu->fpr[30] = n_fpr_30;
                    cpu->fpr[31] = n_fpr_31;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0x19u, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_4 = cpu->fpr[4];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                    n_fpr_21 = cpu->fpr[21];
                    n_fpr_25 = cpu->fpr[25];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_29 = cpu->fpr[29];
                    n_fpr_30 = cpu->fpr[30];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[1] = n_fpr_1;
                cpu->fpr[2] = n_fpr_2;
                cpu->fpr[3] = n_fpr_3;
                cpu->fpr[4] = n_fpr_4;
                cpu->fpr[5] = n_fpr_5;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->fpr[25] = n_fpr_25;
                cpu->fpr[27] = n_fpr_27;
                cpu->fpr[28] = n_fpr_28;
                cpu->fpr[29] = n_fpr_29;
                cpu->fpr[30] = n_fpr_30;
                cpu->fpr[31] = n_fpr_31;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0x19u, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_4 = cpu->fpr[4];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
                n_fpr_21 = cpu->fpr[21];
                n_fpr_25 = cpu->fpr[25];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_29 = cpu->fpr[29];
                n_fpr_30 = cpu->fpr[30];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0x19u, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_4 = cpu->fpr[4];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801AB6B0: {
        /* @nimbus pc=801AB6B0 word=C0EB000C op=lfs */
        cpu->pc = 0x801AB6B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB6B4: {
        /* @nimbus pc=801AB6B4 word=ED8266F8 op=fmsubs */
        cpu->pc = 0x801AB6B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_2;
        const f64 v2 = n_fpr_27;
        const f64 v3 = n_fpr_12;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_4 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_4 = cpu->fpr[4];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
            n_temp_4 = v5;
        }
        if (n_temp_4) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB6B8: {
        /* @nimbus pc=801AB6B8 word=C3091388 op=lfs */
        cpu->pc = 0x801AB6B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x1388u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_24 = v4;
        n_ps1_24 = v4;
        cpu->ps1[24] = n_ps1_24;
    }
    n_801AB6BC: {
        /* @nimbus pc=801AB6BC word=EDAD5EF8 op=fmsubs */
        cpu->pc = 0x801AB6BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_27;
        cpu->fpr[27] = n_fpr_27;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_5 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_4 = cpu->fpr[4];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
            n_temp_5 = v5;
        }
        if (n_temp_5) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB6C0: {
        /* @nimbus pc=801AB6C0 word=EC0AF038 op=fmsubs */
        cpu->pc = 0x801AB6C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[30] = n_fpr_30;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_0;
        const f64 v3 = n_fpr_30;
        cpu->fpr[30] = n_fpr_30;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_6 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_4 = cpu->fpr[4];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_31 = cpu->fpr[31];
            n_temp_6 = v5;
        }
        if (n_temp_6) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801AB6C4: {
        /* @nimbus pc=801AB6C4 word=EF4A0332 op=fmuls */
        cpu->pc = 0x801AB6C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_10);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_26 = v5;
                    n_ps1_26 = v5;
                    cpu->ps1[26] = n_ps1_26;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[1] = n_fpr_1;
                    cpu->fpr[2] = n_fpr_2;
                    cpu->fpr[3] = n_fpr_3;
                    cpu->fpr[4] = n_fpr_4;
                    cpu->fpr[5] = n_fpr_5;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->fpr[24] = n_fpr_24;
                    cpu->fpr[25] = n_fpr_25;
                    cpu->fpr[28] = n_fpr_28;
                    cpu->fpr[29] = n_fpr_29;
                    cpu->fpr[31] = n_fpr_31;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x1Au, 0xAu, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_4 = cpu->fpr[4];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                    n_fpr_21 = cpu->fpr[21];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_25 = cpu->fpr[25];
                    n_fpr_26 = cpu->fpr[26];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_29 = cpu->fpr[29];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[1] = n_fpr_1;
                cpu->fpr[2] = n_fpr_2;
                cpu->fpr[3] = n_fpr_3;
                cpu->fpr[4] = n_fpr_4;
                cpu->fpr[5] = n_fpr_5;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->fpr[24] = n_fpr_24;
                cpu->fpr[25] = n_fpr_25;
                cpu->fpr[28] = n_fpr_28;
                cpu->fpr[29] = n_fpr_29;
                cpu->fpr[31] = n_fpr_31;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x1Au, 0xAu, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_4 = cpu->fpr[4];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
                n_fpr_21 = cpu->fpr[21];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_25 = cpu->fpr[25];
                n_fpr_26 = cpu->fpr[26];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_29 = cpu->fpr[29];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x1Au, 0xAu, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_4 = cpu->fpr[4];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801AB6C8: {
        /* @nimbus pc=801AB6C8 word=EEA9037A op=fmadds */
        cpu->pc = 0x801AB6C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[26] = n_fpr_26;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_9;
        const f64 v2 = n_fpr_13;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x0u, &v4);
        if (v6) {
            n_temp_7 = true;
        } else {
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[26] = n_fpr_26;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_4 = cpu->fpr[4];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_31 = cpu->fpr[31];
            n_temp_7 = v5;
        }
        if (n_temp_7) {
            n_fpr_21 = v4;
            n_ps1_21 = v4;
            cpu->ps1[21] = n_ps1_21;
        }
    }
    n_801AB6CC: {
        /* @nimbus pc=801AB6CC word=ED89233A op=fmadds */
        cpu->pc = 0x801AB6CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[26] = n_fpr_26;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_9;
        const f64 v2 = n_fpr_12;
        const f64 v3 = n_fpr_4;
        cpu->fpr[4] = n_fpr_4;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x0u, &v4);
        if (v6) {
            n_temp_8 = true;
        } else {
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[26] = n_fpr_26;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_31 = cpu->fpr[31];
            n_temp_8 = v5;
        }
        if (n_temp_8) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB6D0: {
        /* @nimbus pc=801AB6D0 word=EDA8D378 op=fmsubs */
        cpu->pc = 0x801AB6D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[26] = n_fpr_26;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_13;
        const f64 v3 = n_fpr_26;
        cpu->fpr[26] = n_fpr_26;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_9 = true;
        } else {
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_31 = cpu->fpr[31];
            n_temp_9 = v5;
        }
        if (n_temp_9) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB6D4: {
        /* @nimbus pc=801AB6D4 word=ED4A0772 op=fmuls */
        cpu->pc = 0x801AB6D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_29);
            cpu->fpr[29] = n_fpr_29;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[1] = n_fpr_1;
                    cpu->fpr[2] = n_fpr_2;
                    cpu->fpr[3] = n_fpr_3;
                    cpu->fpr[5] = n_fpr_5;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->fpr[21] = n_fpr_21;
                    cpu->fpr[24] = n_fpr_24;
                    cpu->fpr[25] = n_fpr_25;
                    cpu->fpr[28] = n_fpr_28;
                    cpu->fpr[31] = n_fpr_31;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x1Du);
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                    n_fpr_21 = cpu->fpr[21];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_25 = cpu->fpr[25];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[1] = n_fpr_1;
                cpu->fpr[2] = n_fpr_2;
                cpu->fpr[3] = n_fpr_3;
                cpu->fpr[5] = n_fpr_5;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->fpr[21] = n_fpr_21;
                cpu->fpr[24] = n_fpr_24;
                cpu->fpr[25] = n_fpr_25;
                cpu->fpr[28] = n_fpr_28;
                cpu->fpr[31] = n_fpr_31;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x1Du);
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
                n_fpr_21 = cpu->fpr[21];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_25 = cpu->fpr[25];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[29] = n_fpr_29;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x1Du);
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801AB6D8: {
        /* @nimbus pc=801AB6D8 word=EC420E78 op=fmsubs */
        cpu->pc = 0x801AB6D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[25] = n_fpr_25;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_2;
        const f64 v2 = n_fpr_25;
        cpu->fpr[25] = n_fpr_25;
        const f64 v3 = n_fpr_1;
        cpu->fpr[1] = n_fpr_1;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_10 = true;
        } else {
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_31 = cpu->fpr[31];
            n_temp_10 = v5;
        }
        if (n_temp_10) {
            cpu->fpr[2] = n_fpr_2;
            n_fpr_2 = v4;
            n_ps1_2 = v4;
            cpu->ps1[2] = n_ps1_2;
        }
    }
    n_801AB6DC: {
        /* @nimbus pc=801AB6DC word=ED085738 op=fmsubs */
        cpu->pc = 0x801AB6DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[28] = n_fpr_28;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_28;
        cpu->fpr[28] = n_fpr_28;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_11 = true;
        } else {
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_31 = cpu->fpr[31];
            n_temp_11 = v5;
        }
        if (n_temp_11) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB6E0: {
        /* @nimbus pc=801AB6E0 word=EC630332 op=fmuls */
        cpu->pc = 0x801AB6E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_3);
            cpu->fpr[3] = n_fpr_3;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_3 = v5;
                    n_ps1_3 = v5;
                    cpu->ps1[3] = n_ps1_3;
                } else {
                    cpu->fpr[2] = n_fpr_2;
                    cpu->fpr[5] = n_fpr_5;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->fpr[21] = n_fpr_21;
                    cpu->fpr[24] = n_fpr_24;
                    cpu->fpr[31] = n_fpr_31;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x3u, 0x3u, 0xCu);
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_13 = cpu->fpr[13];
                    n_fpr_21 = cpu->fpr[21];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[2] = n_fpr_2;
                cpu->fpr[5] = n_fpr_5;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->fpr[21] = n_fpr_21;
                cpu->fpr[24] = n_fpr_24;
                cpu->fpr[31] = n_fpr_31;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x3u, 0x3u, 0xCu);
                n_fpr_2 = cpu->fpr[2];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_13 = cpu->fpr[13];
                n_fpr_21 = cpu->fpr[21];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x3u, 0x3u, 0xCu);
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801AB6E4: {
        /* @nimbus pc=801AB6E4 word=EFFF68BA op=fmadds */
        cpu->pc = 0x801AB6E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_31;
        const f64 v2 = n_fpr_2;
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x0u, &v4);
        if (v6) {
            n_temp_12 = true;
        } else {
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_31 = cpu->fpr[31];
            n_temp_12 = v5;
        }
        if (n_temp_12) {
            cpu->fpr[31] = n_fpr_31;
            n_fpr_31 = v4;
            n_ps1_31 = v4;
            cpu->ps1[31] = n_ps1_31;
        }
    }
    n_801AB6E8: {
        /* @nimbus pc=801AB6E8 word=ED2940BA op=fmadds */
        cpu->pc = 0x801AB6E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_9;
        const f64 v2 = n_fpr_2;
        cpu->fpr[2] = n_fpr_2;
        const f64 v3 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x0u, &v4);
        if (v6) {
            n_temp_13 = true;
        } else {
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_21 = cpu->fpr[21];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_31 = cpu->fpr[31];
            n_temp_13 = v5;
        }
        if (n_temp_13) {
            cpu->fpr[9] = n_fpr_9;
            n_fpr_9 = v4;
            n_ps1_9 = v4;
            cpu->ps1[9] = n_ps1_9;
        }
    }
    n_801AB6EC: {
        /* @nimbus pc=801AB6EC word=ECC61D78 op=fmsubs */
        cpu->pc = 0x801AB6ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[21] = n_fpr_21;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_6;
        const f64 v2 = n_fpr_21;
        cpu->fpr[21] = n_fpr_21;
        const f64 v3 = n_fpr_3;
        cpu->fpr[3] = n_fpr_3;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_14 = true;
        } else {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_31 = cpu->fpr[31];
            n_temp_14 = v5;
        }
        if (n_temp_14) {
            cpu->fpr[6] = n_fpr_6;
            n_fpr_6 = v4;
            n_ps1_6 = v4;
            cpu->ps1[6] = n_ps1_6;
        }
    }
    n_801AB6F0: {
        /* @nimbus pc=801AB6F0 word=ECA5327A op=fmadds */
        cpu->pc = 0x801AB6F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_5;
        const f64 v2 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        const f64 v3 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x0u, &v4);
        if (v6) {
            n_temp_15 = true;
        } else {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
            n_fpr_5 = cpu->fpr[5];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_31 = cpu->fpr[31];
            n_temp_15 = v5;
        }
        if (n_temp_15) {
            cpu->fpr[5] = n_fpr_5;
            n_fpr_5 = v4;
            n_ps1_5 = v4;
            cpu->ps1[5] = n_ps1_5;
        }
    }
    n_801AB6F4: {
        /* @nimbus pc=801AB6F4 word=ECE707F2 op=fmuls */
        cpu->pc = 0x801AB6F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_7);
            cpu->fpr[7] = n_fpr_7;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_31);
            cpu->fpr[31] = n_fpr_31;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_7 = v5;
                    n_ps1_7 = v5;
                    cpu->ps1[7] = n_ps1_7;
                } else {
                    cpu->fpr[5] = n_fpr_5;
                    cpu->fpr[24] = n_fpr_24;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x7u, 0x7u, 0x1Fu);
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_24 = cpu->fpr[24];
                }
            } else {
                cpu->fpr[5] = n_fpr_5;
                cpu->fpr[24] = n_fpr_24;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x7u, 0x7u, 0x1Fu);
                n_fpr_5 = cpu->fpr[5];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_24 = cpu->fpr[24];
            }
        } else {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x7u, 0x7u, 0x1Fu);
            n_fpr_5 = cpu->fpr[5];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_24 = cpu->fpr[24];
        }
    }
    n_801AB6F8: {
        /* @nimbus pc=801AB6F8 word=EE853828 op=fsubs */
        cpu->pc = 0x801AB6F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[24] = n_fpr_24;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_5);
            cpu->fpr[5] = n_fpr_5;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_7);
            cpu->fpr[7] = n_fpr_7;
            const f64 v3 = (v1 - v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_20 = v4;
                n_ps1_20 = v4;
                cpu->ps1[20] = n_ps1_20;
            } else {
                cpu->fpr[24] = n_fpr_24;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fsubs(cpu, 0x14u, 0x5u, 0x7u);
                n_fpr_20 = cpu->fpr[20];
                n_fpr_24 = cpu->fpr[24];
            }
        } else {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[24] = n_fpr_24;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fsubs(cpu, 0x14u, 0x5u, 0x7u);
            n_fpr_20 = cpu->fpr[20];
            n_fpr_24 = cpu->fpr[24];
        }
    }
    n_801AB6FC: {
        /* @nimbus pc=801AB6FC word=FC14C000 op=fcmpu */
        cpu->pc = 0x801AB6FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[20] = n_fpr_20;
            cpu->fpr[24] = n_fpr_24;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_20;
        cpu->fpr[20] = n_fpr_20;
        const f64 v2 = n_fpr_24;
        cpu->fpr[24] = n_fpr_24;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_21 = cpu->fpr[21];
        n_cr_0 = ((cpu->cr >> 28) & 15u);
        n_cr_1 = ((cpu->cr >> 24) & 15u);
        n_cr_2 = ((cpu->cr >> 20) & 15u);
        n_cr_3 = ((cpu->cr >> 16) & 15u);
        n_cr_4 = ((cpu->cr >> 12) & 15u);
        n_cr_5 = ((cpu->cr >> 8) & 15u);
        n_cr_6 = ((cpu->cr >> 4) & 15u);
        n_cr_7 = ((cpu->cr >> 0) & 15u);
    }
    n_801AB700: {
        /* @nimbus pc=801AB700 word=41820510 op=bc */
        cpu->pc = 0x801AB700u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801ABC10;
        }
    }
    n_801AB704: {
        /* @nimbus pc=801AB704 word=D2A40000 op=stfs */
        cpu->pc = 0x801AB704u;
        n_downcount -= 339;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_21;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB708: {
        /* @nimbus pc=801AB708 word=3D208034 op=addis */
        cpu->pc = 0x801AB708u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_801AB70C: {
        /* @nimbus pc=801AB70C word=38600001 op=addi */
        cpu->pc = 0x801AB70Cu;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801AB710: {
        /* @nimbus pc=801AB710 word=C14B002C op=lfs */
        cpu->pc = 0x801AB710u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x2Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB714: {
        /* @nimbus pc=801AB714 word=C12B0030 op=lfs */
        cpu->pc = 0x801AB714u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB718: {
        /* @nimbus pc=801AB718 word=C0CB0038 op=lfs */
        cpu->pc = 0x801AB718u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AB71C: {
        /* @nimbus pc=801AB71C word=C0EB003C op=lfs */
        cpu->pc = 0x801AB71Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB720: {
        /* @nimbus pc=801AB720 word=EDA902B2 op=fmuls */
        cpu->pc = 0x801AB720u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB724: {
        /* @nimbus pc=801AB724 word=C10B0020 op=lfs */
        cpu->pc = 0x801AB724u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB728: {
        /* @nimbus pc=801AB728 word=ED4602B2 op=fmuls */
        cpu->pc = 0x801AB728u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB72C: {
        /* @nimbus pc=801AB72C word=C18B0028 op=lfs */
        cpu->pc = 0x801AB72Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB730: {
        /* @nimbus pc=801AB730 word=C16B0018 op=lfs */
        cpu->pc = 0x801AB730u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB734: {
        /* @nimbus pc=801AB734 word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801AB734u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_16 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_16 = v5;
        }
        if (n_temp_16) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB738: {
        /* @nimbus pc=801AB738 word=C00B0010 op=lfs */
        cpu->pc = 0x801AB738u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB73C: {
        /* @nimbus pc=801AB73C word=ED290332 op=fmuls */
        cpu->pc = 0x801AB73Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB740: {
        /* @nimbus pc=801AB740 word=C2CB001C op=lfs */
        cpu->pc = 0x801AB740u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_22 = v4;
        n_ps1_22 = v4;
        cpu->ps1[22] = n_ps1_22;
    }
    n_801AB744: {
        /* @nimbus pc=801AB744 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801AB744u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[22] = n_fpr_22;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_17 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[22] = n_fpr_22;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_22 = cpu->fpr[22];
            n_temp_17 = v5;
        }
        if (n_temp_17) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB748: {
        /* @nimbus pc=801AB748 word=ED6B0372 op=fmuls */
        cpu->pc = 0x801AB748u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[22] = n_fpr_22;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[22] = n_fpr_22;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_22 = cpu->fpr[22];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[22] = n_fpr_22;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_22 = cpu->fpr[22];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[22] = n_fpr_22;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_22 = cpu->fpr[22];
        }
    }
    n_801AB74C: {
        /* @nimbus pc=801AB74C word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801AB74Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[22] = n_fpr_22;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_18 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[22] = n_fpr_22;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_22 = cpu->fpr[22];
            n_temp_18 = v5;
        }
        if (n_temp_18) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB750: {
        /* @nimbus pc=801AB750 word=EC005B38 op=fmsubs */
        cpu->pc = 0x801AB750u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[22] = n_fpr_22;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_19 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[22] = n_fpr_22;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_22 = cpu->fpr[22];
            n_temp_19 = v5;
        }
        if (n_temp_19) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801AB754: {
        /* @nimbus pc=801AB754 word=EED6023E op=fnmadds */
        cpu->pc = 0x801AB754u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[22] = n_fpr_22;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_22;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x1u, &v4);
        if (v6) {
            n_temp_20 = true;
        } else {
            cpu->fpr[22] = n_fpr_22;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x1u, &v4);
            n_fpr_22 = cpu->fpr[22];
            n_temp_20 = v5;
        }
        if (n_temp_20) {
            cpu->fpr[22] = n_fpr_22;
            n_fpr_22 = v4;
            n_ps1_22 = v4;
            cpu->ps1[22] = n_ps1_22;
        }
    }
    n_801AB758: {
        /* @nimbus pc=801AB758 word=D2C40010 op=stfs */
        cpu->pc = 0x801AB758u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[22] = n_fpr_22;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_22;
        cpu->fpr[22] = n_fpr_22;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB75C: {
        /* @nimbus pc=801AB75C word=C14B002C op=lfs */
        cpu->pc = 0x801AB75Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x2Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB760: {
        /* @nimbus pc=801AB760 word=C12B0030 op=lfs */
        cpu->pc = 0x801AB760u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB764: {
        /* @nimbus pc=801AB764 word=C0CB0034 op=lfs */
        cpu->pc = 0x801AB764u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AB768: {
        /* @nimbus pc=801AB768 word=C0EB003C op=lfs */
        cpu->pc = 0x801AB768u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB76C: {
        /* @nimbus pc=801AB76C word=EDA902B2 op=fmuls */
        cpu->pc = 0x801AB76Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB770: {
        /* @nimbus pc=801AB770 word=C10B0020 op=lfs */
        cpu->pc = 0x801AB770u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB774: {
        /* @nimbus pc=801AB774 word=ED4602B2 op=fmuls */
        cpu->pc = 0x801AB774u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB778: {
        /* @nimbus pc=801AB778 word=C18B0024 op=lfs */
        cpu->pc = 0x801AB778u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB77C: {
        /* @nimbus pc=801AB77C word=C16B0014 op=lfs */
        cpu->pc = 0x801AB77Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB780: {
        /* @nimbus pc=801AB780 word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801AB780u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_21 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_21 = v5;
        }
        if (n_temp_21) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB784: {
        /* @nimbus pc=801AB784 word=C00B0010 op=lfs */
        cpu->pc = 0x801AB784u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB788: {
        /* @nimbus pc=801AB788 word=ED290332 op=fmuls */
        cpu->pc = 0x801AB788u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB78C: {
        /* @nimbus pc=801AB78C word=C2EB001C op=lfs */
        cpu->pc = 0x801AB78Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_23 = v4;
        n_ps1_23 = v4;
        cpu->ps1[23] = n_ps1_23;
    }
    n_801AB790: {
        /* @nimbus pc=801AB790 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801AB790u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[23] = n_fpr_23;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_22 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[23] = n_fpr_23;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_23 = cpu->fpr[23];
            n_temp_22 = v5;
        }
        if (n_temp_22) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB794: {
        /* @nimbus pc=801AB794 word=ED6B0372 op=fmuls */
        cpu->pc = 0x801AB794u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[23] = n_fpr_23;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[23] = n_fpr_23;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_23 = cpu->fpr[23];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[23] = n_fpr_23;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_23 = cpu->fpr[23];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[23] = n_fpr_23;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_23 = cpu->fpr[23];
        }
    }
    n_801AB798: {
        /* @nimbus pc=801AB798 word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801AB798u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[23] = n_fpr_23;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_23 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[23] = n_fpr_23;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_23 = cpu->fpr[23];
            n_temp_23 = v5;
        }
        if (n_temp_23) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB79C: {
        /* @nimbus pc=801AB79C word=EC005B38 op=fmsubs */
        cpu->pc = 0x801AB79Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[23] = n_fpr_23;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_24 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[23] = n_fpr_23;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_23 = cpu->fpr[23];
            n_temp_24 = v5;
        }
        if (n_temp_24) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801AB7A0: {
        /* @nimbus pc=801AB7A0 word=EEF7023A op=fmadds */
        cpu->pc = 0x801AB7A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[23] = n_fpr_23;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_23;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x0u, &v4);
        if (v6) {
            n_temp_25 = true;
        } else {
            cpu->fpr[23] = n_fpr_23;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
            n_fpr_23 = cpu->fpr[23];
            n_temp_25 = v5;
        }
        if (n_temp_25) {
            cpu->fpr[23] = n_fpr_23;
            n_fpr_23 = v4;
            n_ps1_23 = v4;
            cpu->ps1[23] = n_ps1_23;
        }
    }
    n_801AB7A4: {
        /* @nimbus pc=801AB7A4 word=D2E40020 op=stfs */
        cpu->pc = 0x801AB7A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[23] = n_fpr_23;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_23;
        cpu->fpr[23] = n_fpr_23;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB7A8: {
        /* @nimbus pc=801AB7A8 word=C14B0028 op=lfs */
        cpu->pc = 0x801AB7A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB7AC: {
        /* @nimbus pc=801AB7AC word=C12B0030 op=lfs */
        cpu->pc = 0x801AB7ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB7B0: {
        /* @nimbus pc=801AB7B0 word=C0CB0034 op=lfs */
        cpu->pc = 0x801AB7B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AB7B4: {
        /* @nimbus pc=801AB7B4 word=C0EB0038 op=lfs */
        cpu->pc = 0x801AB7B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB7B8: {
        /* @nimbus pc=801AB7B8 word=EDA902B2 op=fmuls */
        cpu->pc = 0x801AB7B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB7BC: {
        /* @nimbus pc=801AB7BC word=C10B0020 op=lfs */
        cpu->pc = 0x801AB7BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB7C0: {
        /* @nimbus pc=801AB7C0 word=ED4602B2 op=fmuls */
        cpu->pc = 0x801AB7C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB7C4: {
        /* @nimbus pc=801AB7C4 word=C18B0024 op=lfs */
        cpu->pc = 0x801AB7C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB7C8: {
        /* @nimbus pc=801AB7C8 word=C16B0014 op=lfs */
        cpu->pc = 0x801AB7C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB7CC: {
        /* @nimbus pc=801AB7CC word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801AB7CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_26 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_26 = v5;
        }
        if (n_temp_26) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB7D0: {
        /* @nimbus pc=801AB7D0 word=C00B0010 op=lfs */
        cpu->pc = 0x801AB7D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB7D4: {
        /* @nimbus pc=801AB7D4 word=ED290332 op=fmuls */
        cpu->pc = 0x801AB7D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB7D8: {
        /* @nimbus pc=801AB7D8 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801AB7D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_27 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_27 = v5;
        }
        if (n_temp_27) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB7DC: {
        /* @nimbus pc=801AB7DC word=C30B0018 op=lfs */
        cpu->pc = 0x801AB7DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_24 = v4;
        n_ps1_24 = v4;
        cpu->ps1[24] = n_ps1_24;
    }
    n_801AB7E0: {
        /* @nimbus pc=801AB7E0 word=ED6B0372 op=fmuls */
        cpu->pc = 0x801AB7E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[24] = n_fpr_24;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[24] = n_fpr_24;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_24 = cpu->fpr[24];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[24] = n_fpr_24;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_24 = cpu->fpr[24];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[24] = n_fpr_24;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_24 = cpu->fpr[24];
        }
    }
    n_801AB7E4: {
        /* @nimbus pc=801AB7E4 word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801AB7E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[24] = n_fpr_24;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_28 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[24] = n_fpr_24;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_24 = cpu->fpr[24];
            n_temp_28 = v5;
        }
        if (n_temp_28) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB7E8: {
        /* @nimbus pc=801AB7E8 word=EC005B38 op=fmsubs */
        cpu->pc = 0x801AB7E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[24] = n_fpr_24;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_29 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[24] = n_fpr_24;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_24 = cpu->fpr[24];
            n_temp_29 = v5;
        }
        if (n_temp_29) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801AB7EC: {
        /* @nimbus pc=801AB7EC word=EF18023E op=fnmadds */
        cpu->pc = 0x801AB7ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[24] = n_fpr_24;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_24;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x1u, &v4);
        if (v6) {
            n_temp_30 = true;
        } else {
            cpu->fpr[24] = n_fpr_24;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x1u, &v4);
            n_fpr_24 = cpu->fpr[24];
            n_temp_30 = v5;
        }
        if (n_temp_30) {
            cpu->fpr[24] = n_fpr_24;
            n_fpr_24 = v4;
            n_ps1_24 = v4;
            cpu->ps1[24] = n_ps1_24;
        }
    }
    n_801AB7F0: {
        /* @nimbus pc=801AB7F0 word=D3040030 op=stfs */
        cpu->pc = 0x801AB7F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[24] = n_fpr_24;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_24;
        cpu->fpr[24] = n_fpr_24;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB7F4: {
        /* @nimbus pc=801AB7F4 word=C14B002C op=lfs */
        cpu->pc = 0x801AB7F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x2Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB7F8: {
        /* @nimbus pc=801AB7F8 word=C12B0034 op=lfs */
        cpu->pc = 0x801AB7F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB7FC: {
        /* @nimbus pc=801AB7FC word=C0CB0038 op=lfs */
        cpu->pc = 0x801AB7FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AB800: {
        /* @nimbus pc=801AB800 word=C0EB003C op=lfs */
        cpu->pc = 0x801AB800u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB804: {
        /* @nimbus pc=801AB804 word=EDA902B2 op=fmuls */
        cpu->pc = 0x801AB804u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB808: {
        /* @nimbus pc=801AB808 word=C10B0024 op=lfs */
        cpu->pc = 0x801AB808u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB80C: {
        /* @nimbus pc=801AB80C word=ED4602B2 op=fmuls */
        cpu->pc = 0x801AB80Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB810: {
        /* @nimbus pc=801AB810 word=C18B0028 op=lfs */
        cpu->pc = 0x801AB810u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB814: {
        /* @nimbus pc=801AB814 word=C16B0008 op=lfs */
        cpu->pc = 0x801AB814u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB818: {
        /* @nimbus pc=801AB818 word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801AB818u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_31 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_31 = v5;
        }
        if (n_temp_31) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB81C: {
        /* @nimbus pc=801AB81C word=ED290332 op=fmuls */
        cpu->pc = 0x801AB81Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB820: {
        /* @nimbus pc=801AB820 word=C00B0004 op=lfs */
        cpu->pc = 0x801AB820u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB824: {
        /* @nimbus pc=801AB824 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801AB824u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_32 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_32 = v5;
        }
        if (n_temp_32) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB828: {
        /* @nimbus pc=801AB828 word=C32B000C op=lfs */
        cpu->pc = 0x801AB828u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_25 = v4;
        n_ps1_25 = v4;
        cpu->ps1[25] = n_ps1_25;
    }
    n_801AB82C: {
        /* @nimbus pc=801AB82C word=ED6B0372 op=fmuls */
        cpu->pc = 0x801AB82Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[25] = n_fpr_25;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_25 = cpu->fpr[25];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[25] = n_fpr_25;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_25 = cpu->fpr[25];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_25 = cpu->fpr[25];
        }
    }
    n_801AB830: {
        /* @nimbus pc=801AB830 word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801AB830u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[25] = n_fpr_25;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_33 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[25] = n_fpr_25;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_25 = cpu->fpr[25];
            n_temp_33 = v5;
        }
        if (n_temp_33) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB834: {
        /* @nimbus pc=801AB834 word=EC005B38 op=fmsubs */
        cpu->pc = 0x801AB834u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[25] = n_fpr_25;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_34 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[25] = n_fpr_25;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_25 = cpu->fpr[25];
            n_temp_34 = v5;
        }
        if (n_temp_34) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801AB838: {
        /* @nimbus pc=801AB838 word=EF39023E op=fnmadds */
        cpu->pc = 0x801AB838u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[25] = n_fpr_25;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_25;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x1u, &v4);
        if (v6) {
            n_temp_35 = true;
        } else {
            cpu->fpr[25] = n_fpr_25;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x1u, &v4);
            n_fpr_25 = cpu->fpr[25];
            n_temp_35 = v5;
        }
        if (n_temp_35) {
            cpu->fpr[25] = n_fpr_25;
            n_fpr_25 = v4;
            n_ps1_25 = v4;
            cpu->ps1[25] = n_ps1_25;
        }
    }
    n_801AB83C: {
        /* @nimbus pc=801AB83C word=D3240004 op=stfs */
        cpu->pc = 0x801AB83Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[25] = n_fpr_25;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x4u);
        const f64 v3 = n_fpr_25;
        cpu->fpr[25] = n_fpr_25;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB840: {
        /* @nimbus pc=801AB840 word=C14B002C op=lfs */
        cpu->pc = 0x801AB840u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x2Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB844: {
        /* @nimbus pc=801AB844 word=C12B0030 op=lfs */
        cpu->pc = 0x801AB844u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB848: {
        /* @nimbus pc=801AB848 word=C0CB0038 op=lfs */
        cpu->pc = 0x801AB848u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AB84C: {
        /* @nimbus pc=801AB84C word=C0EB003C op=lfs */
        cpu->pc = 0x801AB84Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB850: {
        /* @nimbus pc=801AB850 word=EDA902B2 op=fmuls */
        cpu->pc = 0x801AB850u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB854: {
        /* @nimbus pc=801AB854 word=C10B0020 op=lfs */
        cpu->pc = 0x801AB854u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB858: {
        /* @nimbus pc=801AB858 word=ED4602B2 op=fmuls */
        cpu->pc = 0x801AB858u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB85C: {
        /* @nimbus pc=801AB85C word=C18B0028 op=lfs */
        cpu->pc = 0x801AB85Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB860: {
        /* @nimbus pc=801AB860 word=C16B0008 op=lfs */
        cpu->pc = 0x801AB860u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB864: {
        /* @nimbus pc=801AB864 word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801AB864u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_36 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_36 = v5;
        }
        if (n_temp_36) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB868: {
        /* @nimbus pc=801AB868 word=C00B0000 op=lfs */
        cpu->pc = 0x801AB868u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB86C: {
        /* @nimbus pc=801AB86C word=ED290332 op=fmuls */
        cpu->pc = 0x801AB86Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB870: {
        /* @nimbus pc=801AB870 word=C34B000C op=lfs */
        cpu->pc = 0x801AB870u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_26 = v4;
        n_ps1_26 = v4;
        cpu->ps1[26] = n_ps1_26;
    }
    n_801AB874: {
        /* @nimbus pc=801AB874 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801AB874u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[26] = n_fpr_26;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_37 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[26] = n_fpr_26;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_26 = cpu->fpr[26];
            n_temp_37 = v5;
        }
        if (n_temp_37) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB878: {
        /* @nimbus pc=801AB878 word=ED6B0372 op=fmuls */
        cpu->pc = 0x801AB878u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[26] = n_fpr_26;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[26] = n_fpr_26;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_26 = cpu->fpr[26];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[26] = n_fpr_26;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_26 = cpu->fpr[26];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[26] = n_fpr_26;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_26 = cpu->fpr[26];
        }
    }
    n_801AB87C: {
        /* @nimbus pc=801AB87C word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801AB87Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[26] = n_fpr_26;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_38 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[26] = n_fpr_26;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_26 = cpu->fpr[26];
            n_temp_38 = v5;
        }
        if (n_temp_38) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB880: {
        /* @nimbus pc=801AB880 word=EC005B38 op=fmsubs */
        cpu->pc = 0x801AB880u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[26] = n_fpr_26;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_39 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[26] = n_fpr_26;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_26 = cpu->fpr[26];
            n_temp_39 = v5;
        }
        if (n_temp_39) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801AB884: {
        /* @nimbus pc=801AB884 word=EF5A023A op=fmadds */
        cpu->pc = 0x801AB884u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[26] = n_fpr_26;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_26;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x0u, &v4);
        if (v6) {
            n_temp_40 = true;
        } else {
            cpu->fpr[26] = n_fpr_26;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
            n_fpr_26 = cpu->fpr[26];
            n_temp_40 = v5;
        }
        if (n_temp_40) {
            cpu->fpr[26] = n_fpr_26;
            n_fpr_26 = v4;
            n_ps1_26 = v4;
            cpu->ps1[26] = n_ps1_26;
        }
    }
    n_801AB888: {
        /* @nimbus pc=801AB888 word=D3440014 op=stfs */
        cpu->pc = 0x801AB888u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[26] = n_fpr_26;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x14u);
        const f64 v3 = n_fpr_26;
        cpu->fpr[26] = n_fpr_26;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB88C: {
        /* @nimbus pc=801AB88C word=C14B002C op=lfs */
        cpu->pc = 0x801AB88Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x2Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB890: {
        /* @nimbus pc=801AB890 word=C12B0030 op=lfs */
        cpu->pc = 0x801AB890u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB894: {
        /* @nimbus pc=801AB894 word=C0CB0034 op=lfs */
        cpu->pc = 0x801AB894u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AB898: {
        /* @nimbus pc=801AB898 word=C0EB003C op=lfs */
        cpu->pc = 0x801AB898u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB89C: {
        /* @nimbus pc=801AB89C word=EDA902B2 op=fmuls */
        cpu->pc = 0x801AB89Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB8A0: {
        /* @nimbus pc=801AB8A0 word=C10B0020 op=lfs */
        cpu->pc = 0x801AB8A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB8A4: {
        /* @nimbus pc=801AB8A4 word=ED4602B2 op=fmuls */
        cpu->pc = 0x801AB8A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB8A8: {
        /* @nimbus pc=801AB8A8 word=C18B0024 op=lfs */
        cpu->pc = 0x801AB8A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB8AC: {
        /* @nimbus pc=801AB8AC word=C16B0004 op=lfs */
        cpu->pc = 0x801AB8ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB8B0: {
        /* @nimbus pc=801AB8B0 word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801AB8B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_41 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_41 = v5;
        }
        if (n_temp_41) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB8B4: {
        /* @nimbus pc=801AB8B4 word=C00B0000 op=lfs */
        cpu->pc = 0x801AB8B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB8B8: {
        /* @nimbus pc=801AB8B8 word=ED290332 op=fmuls */
        cpu->pc = 0x801AB8B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB8BC: {
        /* @nimbus pc=801AB8BC word=C36B000C op=lfs */
        cpu->pc = 0x801AB8BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_27 = v4;
        n_ps1_27 = v4;
        cpu->ps1[27] = n_ps1_27;
    }
    n_801AB8C0: {
        /* @nimbus pc=801AB8C0 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801AB8C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[27] = n_fpr_27;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_42 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[27] = n_fpr_27;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_27 = cpu->fpr[27];
            n_temp_42 = v5;
        }
        if (n_temp_42) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB8C4: {
        /* @nimbus pc=801AB8C4 word=ED6B0372 op=fmuls */
        cpu->pc = 0x801AB8C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[27] = n_fpr_27;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[27] = n_fpr_27;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_27 = cpu->fpr[27];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[27] = n_fpr_27;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_27 = cpu->fpr[27];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[27] = n_fpr_27;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_27 = cpu->fpr[27];
        }
    }
    n_801AB8C8: {
        /* @nimbus pc=801AB8C8 word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801AB8C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[27] = n_fpr_27;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_43 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[27] = n_fpr_27;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_27 = cpu->fpr[27];
            n_temp_43 = v5;
        }
        if (n_temp_43) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB8CC: {
        /* @nimbus pc=801AB8CC word=EC005B38 op=fmsubs */
        cpu->pc = 0x801AB8CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[27] = n_fpr_27;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_44 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[27] = n_fpr_27;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_27 = cpu->fpr[27];
            n_temp_44 = v5;
        }
        if (n_temp_44) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801AB8D0: {
        /* @nimbus pc=801AB8D0 word=EF7B023E op=fnmadds */
        cpu->pc = 0x801AB8D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[27] = n_fpr_27;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_27;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x1u, &v4);
        if (v6) {
            n_temp_45 = true;
        } else {
            cpu->fpr[27] = n_fpr_27;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x1u, &v4);
            n_fpr_27 = cpu->fpr[27];
            n_temp_45 = v5;
        }
        if (n_temp_45) {
            cpu->fpr[27] = n_fpr_27;
            n_fpr_27 = v4;
            n_ps1_27 = v4;
            cpu->ps1[27] = n_ps1_27;
        }
    }
    n_801AB8D4: {
        /* @nimbus pc=801AB8D4 word=D3640024 op=stfs */
        cpu->pc = 0x801AB8D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[27] = n_fpr_27;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x24u);
        const f64 v3 = n_fpr_27;
        cpu->fpr[27] = n_fpr_27;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB8D8: {
        /* @nimbus pc=801AB8D8 word=C14B0028 op=lfs */
        cpu->pc = 0x801AB8D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB8DC: {
        /* @nimbus pc=801AB8DC word=C12B0030 op=lfs */
        cpu->pc = 0x801AB8DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB8E0: {
        /* @nimbus pc=801AB8E0 word=C0CB0034 op=lfs */
        cpu->pc = 0x801AB8E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AB8E4: {
        /* @nimbus pc=801AB8E4 word=C0EB0038 op=lfs */
        cpu->pc = 0x801AB8E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB8E8: {
        /* @nimbus pc=801AB8E8 word=EDA902B2 op=fmuls */
        cpu->pc = 0x801AB8E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB8EC: {
        /* @nimbus pc=801AB8EC word=C10B0020 op=lfs */
        cpu->pc = 0x801AB8ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB8F0: {
        /* @nimbus pc=801AB8F0 word=ED4602B2 op=fmuls */
        cpu->pc = 0x801AB8F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB8F4: {
        /* @nimbus pc=801AB8F4 word=C18B0024 op=lfs */
        cpu->pc = 0x801AB8F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB8F8: {
        /* @nimbus pc=801AB8F8 word=C16B0004 op=lfs */
        cpu->pc = 0x801AB8F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB8FC: {
        /* @nimbus pc=801AB8FC word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801AB8FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_46 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_46 = v5;
        }
        if (n_temp_46) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB900: {
        /* @nimbus pc=801AB900 word=C00B0000 op=lfs */
        cpu->pc = 0x801AB900u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB904: {
        /* @nimbus pc=801AB904 word=ED290332 op=fmuls */
        cpu->pc = 0x801AB904u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB908: {
        /* @nimbus pc=801AB908 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801AB908u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_47 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_47 = v5;
        }
        if (n_temp_47) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB90C: {
        /* @nimbus pc=801AB90C word=C38B0008 op=lfs */
        cpu->pc = 0x801AB90Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_28 = v4;
        n_ps1_28 = v4;
        cpu->ps1[28] = n_ps1_28;
    }
    n_801AB910: {
        /* @nimbus pc=801AB910 word=ED6B0372 op=fmuls */
        cpu->pc = 0x801AB910u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[28] = n_fpr_28;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[28] = n_fpr_28;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_28 = cpu->fpr[28];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[28] = n_fpr_28;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_28 = cpu->fpr[28];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[28] = n_fpr_28;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_28 = cpu->fpr[28];
        }
    }
    n_801AB914: {
        /* @nimbus pc=801AB914 word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801AB914u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[28] = n_fpr_28;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_48 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[28] = n_fpr_28;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_28 = cpu->fpr[28];
            n_temp_48 = v5;
        }
        if (n_temp_48) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB918: {
        /* @nimbus pc=801AB918 word=EC005B38 op=fmsubs */
        cpu->pc = 0x801AB918u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[28] = n_fpr_28;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_49 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[28] = n_fpr_28;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_28 = cpu->fpr[28];
            n_temp_49 = v5;
        }
        if (n_temp_49) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801AB91C: {
        /* @nimbus pc=801AB91C word=EF9C023A op=fmadds */
        cpu->pc = 0x801AB91Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[28] = n_fpr_28;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_28;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x0u, &v4);
        if (v6) {
            n_temp_50 = true;
        } else {
            cpu->fpr[28] = n_fpr_28;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
            n_fpr_28 = cpu->fpr[28];
            n_temp_50 = v5;
        }
        if (n_temp_50) {
            cpu->fpr[28] = n_fpr_28;
            n_fpr_28 = v4;
            n_ps1_28 = v4;
            cpu->ps1[28] = n_ps1_28;
        }
    }
    n_801AB920: {
        /* @nimbus pc=801AB920 word=D3840034 op=stfs */
        cpu->pc = 0x801AB920u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[28] = n_fpr_28;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x34u);
        const f64 v3 = n_fpr_28;
        cpu->fpr[28] = n_fpr_28;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB924: {
        /* @nimbus pc=801AB924 word=C14B001C op=lfs */
        cpu->pc = 0x801AB924u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB928: {
        /* @nimbus pc=801AB928 word=C12B0034 op=lfs */
        cpu->pc = 0x801AB928u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB92C: {
        /* @nimbus pc=801AB92C word=C0CB0038 op=lfs */
        cpu->pc = 0x801AB92Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AB930: {
        /* @nimbus pc=801AB930 word=C0EB003C op=lfs */
        cpu->pc = 0x801AB930u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB934: {
        /* @nimbus pc=801AB934 word=EDA902B2 op=fmuls */
        cpu->pc = 0x801AB934u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB938: {
        /* @nimbus pc=801AB938 word=C10B0014 op=lfs */
        cpu->pc = 0x801AB938u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB93C: {
        /* @nimbus pc=801AB93C word=ED4602B2 op=fmuls */
        cpu->pc = 0x801AB93Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB940: {
        /* @nimbus pc=801AB940 word=C18B0018 op=lfs */
        cpu->pc = 0x801AB940u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB944: {
        /* @nimbus pc=801AB944 word=C16B0008 op=lfs */
        cpu->pc = 0x801AB944u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB948: {
        /* @nimbus pc=801AB948 word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801AB948u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_51 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_51 = v5;
        }
        if (n_temp_51) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB94C: {
        /* @nimbus pc=801AB94C word=ED290332 op=fmuls */
        cpu->pc = 0x801AB94Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB950: {
        /* @nimbus pc=801AB950 word=C00B0004 op=lfs */
        cpu->pc = 0x801AB950u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB954: {
        /* @nimbus pc=801AB954 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801AB954u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_52 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_52 = v5;
        }
        if (n_temp_52) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB958: {
        /* @nimbus pc=801AB958 word=C3AB000C op=lfs */
        cpu->pc = 0x801AB958u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_29 = v4;
        n_ps1_29 = v4;
        cpu->ps1[29] = n_ps1_29;
    }
    n_801AB95C: {
        /* @nimbus pc=801AB95C word=ED6B0372 op=fmuls */
        cpu->pc = 0x801AB95Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[29] = n_fpr_29;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_29 = cpu->fpr[29];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[29] = n_fpr_29;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_29 = cpu->fpr[29];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[29] = n_fpr_29;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_29 = cpu->fpr[29];
        }
    }
    n_801AB960: {
        /* @nimbus pc=801AB960 word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801AB960u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_53 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[29] = n_fpr_29;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_29 = cpu->fpr[29];
            n_temp_53 = v5;
        }
        if (n_temp_53) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB964: {
        /* @nimbus pc=801AB964 word=EC005B38 op=fmsubs */
        cpu->pc = 0x801AB964u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_54 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[29] = n_fpr_29;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_29 = cpu->fpr[29];
            n_temp_54 = v5;
        }
        if (n_temp_54) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801AB968: {
        /* @nimbus pc=801AB968 word=EFBD023A op=fmadds */
        cpu->pc = 0x801AB968u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_29;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x0u, &v4);
        if (v6) {
            n_temp_55 = true;
        } else {
            cpu->fpr[29] = n_fpr_29;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
            n_fpr_29 = cpu->fpr[29];
            n_temp_55 = v5;
        }
        if (n_temp_55) {
            cpu->fpr[29] = n_fpr_29;
            n_fpr_29 = v4;
            n_ps1_29 = v4;
            cpu->ps1[29] = n_ps1_29;
        }
    }
    n_801AB96C: {
        /* @nimbus pc=801AB96C word=D3A40008 op=stfs */
        cpu->pc = 0x801AB96Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_29;
        cpu->fpr[29] = n_fpr_29;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB970: {
        /* @nimbus pc=801AB970 word=C14B001C op=lfs */
        cpu->pc = 0x801AB970u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB974: {
        /* @nimbus pc=801AB974 word=C12B0030 op=lfs */
        cpu->pc = 0x801AB974u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB978: {
        /* @nimbus pc=801AB978 word=C0CB0038 op=lfs */
        cpu->pc = 0x801AB978u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AB97C: {
        /* @nimbus pc=801AB97C word=C0EB003C op=lfs */
        cpu->pc = 0x801AB97Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB980: {
        /* @nimbus pc=801AB980 word=EDA902B2 op=fmuls */
        cpu->pc = 0x801AB980u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB984: {
        /* @nimbus pc=801AB984 word=C10B0010 op=lfs */
        cpu->pc = 0x801AB984u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB988: {
        /* @nimbus pc=801AB988 word=ED4602B2 op=fmuls */
        cpu->pc = 0x801AB988u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB98C: {
        /* @nimbus pc=801AB98C word=C18B0018 op=lfs */
        cpu->pc = 0x801AB98Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB990: {
        /* @nimbus pc=801AB990 word=C16B0008 op=lfs */
        cpu->pc = 0x801AB990u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB994: {
        /* @nimbus pc=801AB994 word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801AB994u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_56 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_56 = v5;
        }
        if (n_temp_56) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB998: {
        /* @nimbus pc=801AB998 word=C00B0000 op=lfs */
        cpu->pc = 0x801AB998u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB99C: {
        /* @nimbus pc=801AB99C word=ED290332 op=fmuls */
        cpu->pc = 0x801AB99Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB9A0: {
        /* @nimbus pc=801AB9A0 word=C3CB000C op=lfs */
        cpu->pc = 0x801AB9A0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_30 = v4;
        n_ps1_30 = v4;
        cpu->ps1[30] = n_ps1_30;
    }
    n_801AB9A4: {
        /* @nimbus pc=801AB9A4 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801AB9A4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[30] = n_fpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_57 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[30] = n_fpr_30;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_30 = cpu->fpr[30];
            n_temp_57 = v5;
        }
        if (n_temp_57) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB9A8: {
        /* @nimbus pc=801AB9A8 word=ED6B0372 op=fmuls */
        cpu->pc = 0x801AB9A8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[30] = n_fpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[30] = n_fpr_30;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_30 = cpu->fpr[30];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[30] = n_fpr_30;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_30 = cpu->fpr[30];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[30] = n_fpr_30;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_30 = cpu->fpr[30];
        }
    }
    n_801AB9AC: {
        /* @nimbus pc=801AB9AC word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801AB9ACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[30] = n_fpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_58 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[30] = n_fpr_30;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_30 = cpu->fpr[30];
            n_temp_58 = v5;
        }
        if (n_temp_58) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB9B0: {
        /* @nimbus pc=801AB9B0 word=EC005B38 op=fmsubs */
        cpu->pc = 0x801AB9B0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[30] = n_fpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_59 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[30] = n_fpr_30;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_30 = cpu->fpr[30];
            n_temp_59 = v5;
        }
        if (n_temp_59) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801AB9B4: {
        /* @nimbus pc=801AB9B4 word=EFDE023E op=fnmadds */
        cpu->pc = 0x801AB9B4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[30] = n_fpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_30;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x1u, &v4);
        if (v6) {
            n_temp_60 = true;
        } else {
            cpu->fpr[30] = n_fpr_30;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x1u, &v4);
            n_fpr_30 = cpu->fpr[30];
            n_temp_60 = v5;
        }
        if (n_temp_60) {
            cpu->fpr[30] = n_fpr_30;
            n_fpr_30 = v4;
            n_ps1_30 = v4;
            cpu->ps1[30] = n_ps1_30;
        }
    }
    n_801AB9B8: {
        /* @nimbus pc=801AB9B8 word=D3C40018 op=stfs */
        cpu->pc = 0x801AB9B8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[30] = n_fpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_30;
        cpu->fpr[30] = n_fpr_30;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801AB9BC: {
        /* @nimbus pc=801AB9BC word=C14B001C op=lfs */
        cpu->pc = 0x801AB9BCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801AB9C0: {
        /* @nimbus pc=801AB9C0 word=C12B0030 op=lfs */
        cpu->pc = 0x801AB9C0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801AB9C4: {
        /* @nimbus pc=801AB9C4 word=C0CB0034 op=lfs */
        cpu->pc = 0x801AB9C4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801AB9C8: {
        /* @nimbus pc=801AB9C8 word=C0EB003C op=lfs */
        cpu->pc = 0x801AB9C8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x3Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801AB9CC: {
        /* @nimbus pc=801AB9CC word=EDA902B2 op=fmuls */
        cpu->pc = 0x801AB9CCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB9D0: {
        /* @nimbus pc=801AB9D0 word=C10B0010 op=lfs */
        cpu->pc = 0x801AB9D0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801AB9D4: {
        /* @nimbus pc=801AB9D4 word=ED4602B2 op=fmuls */
        cpu->pc = 0x801AB9D4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB9D8: {
        /* @nimbus pc=801AB9D8 word=C18B0014 op=lfs */
        cpu->pc = 0x801AB9D8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801AB9DC: {
        /* @nimbus pc=801AB9DC word=C16B0004 op=lfs */
        cpu->pc = 0x801AB9DCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801AB9E0: {
        /* @nimbus pc=801AB9E0 word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801AB9E0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_61 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_61 = v5;
        }
        if (n_temp_61) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801AB9E4: {
        /* @nimbus pc=801AB9E4 word=C00B0000 op=lfs */
        cpu->pc = 0x801AB9E4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801AB9E8: {
        /* @nimbus pc=801AB9E8 word=ED290332 op=fmuls */
        cpu->pc = 0x801AB9E8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801AB9EC: {
        /* @nimbus pc=801AB9EC word=C3EB000C op=lfs */
        cpu->pc = 0x801AB9ECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_31 = v4;
        n_ps1_31 = v4;
        cpu->ps1[31] = n_ps1_31;
    }
    n_801AB9F0: {
        /* @nimbus pc=801AB9F0 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801AB9F0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_62 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_31 = cpu->fpr[31];
            n_temp_62 = v5;
        }
        if (n_temp_62) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801AB9F4: {
        /* @nimbus pc=801AB9F4 word=ED6B0372 op=fmuls */
        cpu->pc = 0x801AB9F4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[31] = n_fpr_31;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[31] = n_fpr_31;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801AB9F8: {
        /* @nimbus pc=801AB9F8 word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801AB9F8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_63 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_31 = cpu->fpr[31];
            n_temp_63 = v5;
        }
        if (n_temp_63) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801AB9FC: {
        /* @nimbus pc=801AB9FC word=EC005B38 op=fmsubs */
        cpu->pc = 0x801AB9FCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_64 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_31 = cpu->fpr[31];
            n_temp_64 = v5;
        }
        if (n_temp_64) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801ABA00: {
        /* @nimbus pc=801ABA00 word=EFFF023A op=fmadds */
        cpu->pc = 0x801ABA00u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_31;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x0u, &v4);
        if (v6) {
            n_temp_65 = true;
        } else {
            cpu->fpr[31] = n_fpr_31;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
            n_fpr_31 = cpu->fpr[31];
            n_temp_65 = v5;
        }
        if (n_temp_65) {
            cpu->fpr[31] = n_fpr_31;
            n_fpr_31 = v4;
            n_ps1_31 = v4;
            cpu->ps1[31] = n_ps1_31;
        }
    }
    n_801ABA04: {
        /* @nimbus pc=801ABA04 word=D3E40028 op=stfs */
        cpu->pc = 0x801ABA04u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x28u);
        const f64 v3 = n_fpr_31;
        cpu->fpr[31] = n_fpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABA08: {
        /* @nimbus pc=801ABA08 word=C14B0018 op=lfs */
        cpu->pc = 0x801ABA08u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801ABA0C: {
        /* @nimbus pc=801ABA0C word=C12B0030 op=lfs */
        cpu->pc = 0x801ABA0Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x30u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801ABA10: {
        /* @nimbus pc=801ABA10 word=C0CB0034 op=lfs */
        cpu->pc = 0x801ABA10u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x34u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801ABA14: {
        /* @nimbus pc=801ABA14 word=C0EB0038 op=lfs */
        cpu->pc = 0x801ABA14u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x38u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801ABA18: {
        /* @nimbus pc=801ABA18 word=EDA902B2 op=fmuls */
        cpu->pc = 0x801ABA18u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABA1C: {
        /* @nimbus pc=801ABA1C word=C10B0010 op=lfs */
        cpu->pc = 0x801ABA1Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801ABA20: {
        /* @nimbus pc=801ABA20 word=ED4602B2 op=fmuls */
        cpu->pc = 0x801ABA20u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABA24: {
        /* @nimbus pc=801ABA24 word=C18B0014 op=lfs */
        cpu->pc = 0x801ABA24u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801ABA28: {
        /* @nimbus pc=801ABA28 word=C16B0004 op=lfs */
        cpu->pc = 0x801ABA28u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801ABA2C: {
        /* @nimbus pc=801ABA2C word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801ABA2Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_66 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_66 = v5;
        }
        if (n_temp_66) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801ABA30: {
        /* @nimbus pc=801ABA30 word=C00B0000 op=lfs */
        cpu->pc = 0x801ABA30u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801ABA34: {
        /* @nimbus pc=801ABA34 word=ED290332 op=fmuls */
        cpu->pc = 0x801ABA34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABA38: {
        /* @nimbus pc=801ABA38 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801ABA38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_67 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_67 = v5;
        }
        if (n_temp_67) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801ABA3C: {
        /* @nimbus pc=801ABA3C word=C02B0008 op=lfs */
        cpu->pc = 0x801ABA3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_1 = v4;
        n_ps1_1 = v4;
        cpu->ps1[1] = n_ps1_1;
    }
    n_801ABA40: {
        /* @nimbus pc=801ABA40 word=ED6B0372 op=fmuls */
        cpu->pc = 0x801ABA40u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[1] = n_fpr_1;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[1] = n_fpr_1;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_801ABA44: {
        /* @nimbus pc=801ABA44 word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801ABA44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_68 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_temp_68 = v5;
        }
        if (n_temp_68) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801ABA48: {
        /* @nimbus pc=801ABA48 word=EC005B38 op=fmsubs */
        cpu->pc = 0x801ABA48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_69 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[8] = n_fpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_8 = cpu->fpr[8];
            n_temp_69 = v5;
        }
        if (n_temp_69) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801ABA4C: {
        /* @nimbus pc=801ABA4C word=EC21023E op=fnmadds */
        cpu->pc = 0x801ABA4Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_1;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x1u, &v4);
        if (v6) {
            n_temp_70 = true;
        } else {
            cpu->fpr[1] = n_fpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x1u, &v4);
            n_fpr_1 = cpu->fpr[1];
            n_temp_70 = v5;
        }
        if (n_temp_70) {
            cpu->fpr[1] = n_fpr_1;
            n_fpr_1 = v4;
            n_ps1_1 = v4;
            cpu->ps1[1] = n_ps1_1;
        }
    }
    n_801ABA50: {
        /* @nimbus pc=801ABA50 word=D0240038 op=stfs */
        cpu->pc = 0x801ABA50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[1] = n_fpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_1;
        cpu->fpr[1] = n_fpr_1;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABA54: {
        /* @nimbus pc=801ABA54 word=C14B001C op=lfs */
        cpu->pc = 0x801ABA54u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801ABA58: {
        /* @nimbus pc=801ABA58 word=C12B0024 op=lfs */
        cpu->pc = 0x801ABA58u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801ABA5C: {
        /* @nimbus pc=801ABA5C word=C0CB0028 op=lfs */
        cpu->pc = 0x801ABA5Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801ABA60: {
        /* @nimbus pc=801ABA60 word=C0EB002C op=lfs */
        cpu->pc = 0x801ABA60u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x2Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801ABA64: {
        /* @nimbus pc=801ABA64 word=EDA902B2 op=fmuls */
        cpu->pc = 0x801ABA64u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABA68: {
        /* @nimbus pc=801ABA68 word=C10B0014 op=lfs */
        cpu->pc = 0x801ABA68u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801ABA6C: {
        /* @nimbus pc=801ABA6C word=ED4602B2 op=fmuls */
        cpu->pc = 0x801ABA6Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABA70: {
        /* @nimbus pc=801ABA70 word=C18B0018 op=lfs */
        cpu->pc = 0x801ABA70u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801ABA74: {
        /* @nimbus pc=801ABA74 word=C16B0008 op=lfs */
        cpu->pc = 0x801ABA74u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801ABA78: {
        /* @nimbus pc=801ABA78 word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801ABA78u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_71 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_71 = v5;
        }
        if (n_temp_71) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801ABA7C: {
        /* @nimbus pc=801ABA7C word=ED290332 op=fmuls */
        cpu->pc = 0x801ABA7Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABA80: {
        /* @nimbus pc=801ABA80 word=C00B0004 op=lfs */
        cpu->pc = 0x801ABA80u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801ABA84: {
        /* @nimbus pc=801ABA84 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801ABA84u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_72 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_72 = v5;
        }
        if (n_temp_72) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801ABA88: {
        /* @nimbus pc=801ABA88 word=C04B000C op=lfs */
        cpu->pc = 0x801ABA88u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_2 = v4;
        n_ps1_2 = v4;
        cpu->ps1[2] = n_ps1_2;
    }
    n_801ABA8C: {
        /* @nimbus pc=801ABA8C word=ED6B0372 op=fmuls */
        cpu->pc = 0x801ABA8Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[2] = n_fpr_2;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[2] = n_fpr_2;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_801ABA90: {
        /* @nimbus pc=801ABA90 word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801ABA90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_73 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_temp_73 = v5;
        }
        if (n_temp_73) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801ABA94: {
        /* @nimbus pc=801ABA94 word=EC005B38 op=fmsubs */
        cpu->pc = 0x801ABA94u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_74 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[8] = n_fpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_8 = cpu->fpr[8];
            n_temp_74 = v5;
        }
        if (n_temp_74) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801ABA98: {
        /* @nimbus pc=801ABA98 word=EC42023E op=fnmadds */
        cpu->pc = 0x801ABA98u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_2;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x1u, &v4);
        if (v6) {
            n_temp_75 = true;
        } else {
            cpu->fpr[2] = n_fpr_2;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x1u, &v4);
            n_fpr_2 = cpu->fpr[2];
            n_temp_75 = v5;
        }
        if (n_temp_75) {
            cpu->fpr[2] = n_fpr_2;
            n_fpr_2 = v4;
            n_ps1_2 = v4;
            cpu->ps1[2] = n_ps1_2;
        }
    }
    n_801ABA9C: {
        /* @nimbus pc=801ABA9C word=D044000C op=stfs */
        cpu->pc = 0x801ABA9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[2] = n_fpr_2;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_2;
        cpu->fpr[2] = n_fpr_2;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABAA0: {
        /* @nimbus pc=801ABAA0 word=C14B001C op=lfs */
        cpu->pc = 0x801ABAA0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801ABAA4: {
        /* @nimbus pc=801ABAA4 word=C12B0020 op=lfs */
        cpu->pc = 0x801ABAA4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801ABAA8: {
        /* @nimbus pc=801ABAA8 word=C0CB0028 op=lfs */
        cpu->pc = 0x801ABAA8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801ABAAC: {
        /* @nimbus pc=801ABAAC word=C0EB002C op=lfs */
        cpu->pc = 0x801ABAACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x2Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801ABAB0: {
        /* @nimbus pc=801ABAB0 word=EDA902B2 op=fmuls */
        cpu->pc = 0x801ABAB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABAB4: {
        /* @nimbus pc=801ABAB4 word=C10B0010 op=lfs */
        cpu->pc = 0x801ABAB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801ABAB8: {
        /* @nimbus pc=801ABAB8 word=ED4602B2 op=fmuls */
        cpu->pc = 0x801ABAB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABABC: {
        /* @nimbus pc=801ABABC word=C18B0018 op=lfs */
        cpu->pc = 0x801ABABCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801ABAC0: {
        /* @nimbus pc=801ABAC0 word=C16B0008 op=lfs */
        cpu->pc = 0x801ABAC0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801ABAC4: {
        /* @nimbus pc=801ABAC4 word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801ABAC4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_76 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_76 = v5;
        }
        if (n_temp_76) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801ABAC8: {
        /* @nimbus pc=801ABAC8 word=C00B0000 op=lfs */
        cpu->pc = 0x801ABAC8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801ABACC: {
        /* @nimbus pc=801ABACC word=ED290332 op=fmuls */
        cpu->pc = 0x801ABACCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABAD0: {
        /* @nimbus pc=801ABAD0 word=C06B000C op=lfs */
        cpu->pc = 0x801ABAD0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_3 = v4;
        n_ps1_3 = v4;
        cpu->ps1[3] = n_ps1_3;
    }
    n_801ABAD4: {
        /* @nimbus pc=801ABAD4 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801ABAD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_77 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_77 = v5;
        }
        if (n_temp_77) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801ABAD8: {
        /* @nimbus pc=801ABAD8 word=ED6B0372 op=fmuls */
        cpu->pc = 0x801ABAD8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[3] = n_fpr_3;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[3] = n_fpr_3;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_801ABADC: {
        /* @nimbus pc=801ABADC word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801ABADCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_78 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_temp_78 = v5;
        }
        if (n_temp_78) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801ABAE0: {
        /* @nimbus pc=801ABAE0 word=EC005B38 op=fmsubs */
        cpu->pc = 0x801ABAE0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_79 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[8] = n_fpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_8 = cpu->fpr[8];
            n_temp_79 = v5;
        }
        if (n_temp_79) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801ABAE4: {
        /* @nimbus pc=801ABAE4 word=EC63023A op=fmadds */
        cpu->pc = 0x801ABAE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_3;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x0u, &v4);
        if (v6) {
            n_temp_80 = true;
        } else {
            cpu->fpr[3] = n_fpr_3;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
            n_fpr_3 = cpu->fpr[3];
            n_temp_80 = v5;
        }
        if (n_temp_80) {
            cpu->fpr[3] = n_fpr_3;
            n_fpr_3 = v4;
            n_ps1_3 = v4;
            cpu->ps1[3] = n_ps1_3;
        }
    }
    n_801ABAE8: {
        /* @nimbus pc=801ABAE8 word=D064001C op=stfs */
        cpu->pc = 0x801ABAE8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[3] = n_fpr_3;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_3;
        cpu->fpr[3] = n_fpr_3;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABAEC: {
        /* @nimbus pc=801ABAEC word=C14B001C op=lfs */
        cpu->pc = 0x801ABAECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x1Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801ABAF0: {
        /* @nimbus pc=801ABAF0 word=C12B0020 op=lfs */
        cpu->pc = 0x801ABAF0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801ABAF4: {
        /* @nimbus pc=801ABAF4 word=C0CB0024 op=lfs */
        cpu->pc = 0x801ABAF4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801ABAF8: {
        /* @nimbus pc=801ABAF8 word=C0EB002C op=lfs */
        cpu->pc = 0x801ABAF8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x2Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801ABAFC: {
        /* @nimbus pc=801ABAFC word=EDA902B2 op=fmuls */
        cpu->pc = 0x801ABAFCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABB00: {
        /* @nimbus pc=801ABB00 word=C10B0010 op=lfs */
        cpu->pc = 0x801ABB00u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801ABB04: {
        /* @nimbus pc=801ABB04 word=ED4602B2 op=fmuls */
        cpu->pc = 0x801ABB04u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0x6u, 0xAu);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABB08: {
        /* @nimbus pc=801ABB08 word=C18B0014 op=lfs */
        cpu->pc = 0x801ABB08u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801ABB0C: {
        /* @nimbus pc=801ABB0C word=C16B0004 op=lfs */
        cpu->pc = 0x801ABB0Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801ABB10: {
        /* @nimbus pc=801ABB10 word=EDA869F8 op=fmsubs */
        cpu->pc = 0x801ABB10u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_7;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_81 = true;
        } else {
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_81 = v5;
        }
        if (n_temp_81) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801ABB14: {
        /* @nimbus pc=801ABB14 word=C00B0000 op=lfs */
        cpu->pc = 0x801ABB14u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801ABB18: {
        /* @nimbus pc=801ABB18 word=ED290332 op=fmuls */
        cpu->pc = 0x801ABB18u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABB1C: {
        /* @nimbus pc=801ABB1C word=C0AB000C op=lfs */
        cpu->pc = 0x801ABB1Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_5 = v4;
        n_ps1_5 = v4;
        cpu->ps1[5] = n_ps1_5;
    }
    n_801ABB20: {
        /* @nimbus pc=801ABB20 word=ED8C51F8 op=fmsubs */
        cpu->pc = 0x801ABB20u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_82 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_82 = v5;
        }
        if (n_temp_82) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801ABB24: {
        /* @nimbus pc=801ABB24 word=ED6B0372 op=fmuls */
        cpu->pc = 0x801ABB24u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[5] = n_fpr_5;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[5] = n_fpr_5;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_801ABB28: {
        /* @nimbus pc=801ABB28 word=ED0849B8 op=fmsubs */
        cpu->pc = 0x801ABB28u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_8;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_83 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_temp_83 = v5;
        }
        if (n_temp_83) {
            cpu->fpr[8] = n_fpr_8;
            n_fpr_8 = v4;
            n_ps1_8 = v4;
            cpu->ps1[8] = n_ps1_8;
        }
    }
    n_801ABB2C: {
        /* @nimbus pc=801ABB2C word=EC005B38 op=fmsubs */
        cpu->pc = 0x801ABB2Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_84 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[8] = n_fpr_8;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_8 = cpu->fpr[8];
            n_temp_84 = v5;
        }
        if (n_temp_84) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801ABB30: {
        /* @nimbus pc=801ABB30 word=ECA5023E op=fnmadds */
        cpu->pc = 0x801ABB30u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[8] = n_fpr_8;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_5;
        const f64 v2 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x1u, &v4);
        if (v6) {
            n_temp_85 = true;
        } else {
            cpu->fpr[5] = n_fpr_5;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x1u, &v4);
            n_fpr_5 = cpu->fpr[5];
            n_temp_85 = v5;
        }
        if (n_temp_85) {
            cpu->fpr[5] = n_fpr_5;
            n_fpr_5 = v4;
            n_ps1_5 = v4;
            cpu->ps1[5] = n_ps1_5;
        }
    }
    n_801ABB34: {
        /* @nimbus pc=801ABB34 word=D0A4002C op=stfs */
        cpu->pc = 0x801ABB34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[5] = n_fpr_5;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x2Cu);
        const f64 v3 = n_fpr_5;
        cpu->fpr[5] = n_fpr_5;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABB38: {
        /* @nimbus pc=801ABB38 word=C12B0018 op=lfs */
        cpu->pc = 0x801ABB38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x18u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_801ABB3C: {
        /* @nimbus pc=801ABB3C word=C10B0020 op=lfs */
        cpu->pc = 0x801ABB3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x20u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_801ABB40: {
        /* @nimbus pc=801ABB40 word=C08B0028 op=lfs */
        cpu->pc = 0x801ABB40u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x28u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_4 = v4;
        n_ps1_4 = v4;
        cpu->ps1[4] = n_ps1_4;
    }
    n_801ABB44: {
        /* @nimbus pc=801ABB44 word=C0EB0010 op=lfs */
        cpu->pc = 0x801ABB44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_801ABB48: {
        /* @nimbus pc=801ABB48 word=EDA80272 op=fmuls */
        cpu->pc = 0x801ABB48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_8);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[4] = n_fpr_4;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x8u, 0x9u);
                    n_fpr_4 = cpu->fpr[4];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[4] = n_fpr_4;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x8u, 0x9u);
                n_fpr_4 = cpu->fpr[4];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x8u, 0x9u);
            n_fpr_4 = cpu->fpr[4];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABB4C: {
        /* @nimbus pc=801ABB4C word=C0CB0024 op=lfs */
        cpu->pc = 0x801ABB4Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x24u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_6 = v4;
        n_ps1_6 = v4;
        cpu->ps1[6] = n_ps1_6;
    }
    n_801ABB50: {
        /* @nimbus pc=801ABB50 word=C18B0014 op=lfs */
        cpu->pc = 0x801ABB50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x14u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_801ABB54: {
        /* @nimbus pc=801ABB54 word=EDA76938 op=fmsubs */
        cpu->pc = 0x801ABB54u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        const f64 v2 = n_fpr_4;
        const f64 v3 = n_fpr_13;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_86 = true;
        } else {
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_4 = cpu->fpr[4];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
            n_temp_86 = v5;
        }
        if (n_temp_86) {
            cpu->fpr[13] = n_fpr_13;
            n_fpr_13 = v4;
            n_ps1_13 = v4;
            cpu->ps1[13] = n_ps1_13;
        }
    }
    n_801ABB58: {
        /* @nimbus pc=801ABB58 word=C16B0004 op=lfs */
        cpu->pc = 0x801ABB58u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_801ABB5C: {
        /* @nimbus pc=801ABB5C word=ED260272 op=fmuls */
        cpu->pc = 0x801ABB5Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_6);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_9 = v5;
                    n_ps1_9 = v5;
                    cpu->ps1[9] = n_ps1_9;
                } else {
                    cpu->fpr[4] = n_fpr_4;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x9u, 0x6u, 0x9u);
                    n_fpr_4 = cpu->fpr[4];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[4] = n_fpr_4;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x9u, 0x6u, 0x9u);
                n_fpr_4 = cpu->fpr[4];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x9u, 0x6u, 0x9u);
            n_fpr_4 = cpu->fpr[4];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABB60: {
        /* @nimbus pc=801ABB60 word=C00B0000 op=lfs */
        cpu->pc = 0x801ABB60u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801ABB64: {
        /* @nimbus pc=801ABB64 word=ED080332 op=fmuls */
        cpu->pc = 0x801ABB64u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_8 = v5;
                    n_ps1_8 = v5;
                    cpu->ps1[8] = n_ps1_8;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[4] = n_fpr_4;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x8u, 0x8u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_4 = cpu->fpr[4];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[4] = n_fpr_4;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x8u, 0x8u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_4 = cpu->fpr[4];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x8u, 0x8u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_4 = cpu->fpr[4];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_801ABB68: {
        /* @nimbus pc=801ABB68 word=C14B0008 op=lfs */
        cpu->pc = 0x801ABB68u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_801ABB6C: {
        /* @nimbus pc=801ABB6C word=ED6B0372 op=fmuls */
        cpu->pc = 0x801ABB6Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_11 = v5;
                    n_ps1_11 = v5;
                    cpu->ps1[11] = n_ps1_11;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[4] = n_fpr_4;
                    cpu->fpr[6] = n_fpr_6;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_4 = cpu->fpr[4];
                    n_fpr_6 = cpu->fpr[6];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[4] = n_fpr_4;
                cpu->fpr[6] = n_fpr_6;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[9] = n_gpr_9;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_4 = cpu->fpr[4];
                n_fpr_6 = cpu->fpr[6];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xBu, 0xBu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_4 = cpu->fpr[4];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_801ABB70: {
        /* @nimbus pc=801ABB70 word=ED8C4938 op=fmsubs */
        cpu->pc = 0x801ABB70u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[4] = n_fpr_4;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_12;
        const f64 v2 = n_fpr_4;
        cpu->fpr[4] = n_fpr_4;
        const f64 v3 = n_fpr_9;
        cpu->fpr[9] = n_fpr_9;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_87 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_temp_87 = v5;
        }
        if (n_temp_87) {
            cpu->fpr[12] = n_fpr_12;
            n_fpr_12 = v4;
            n_ps1_12 = v4;
            cpu->ps1[12] = n_ps1_12;
        }
    }
    n_801ABB74: {
        /* @nimbus pc=801ABB74 word=EC005B38 op=fmsubs */
        cpu->pc = 0x801ABB74u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        const f64 v2 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        const f64 v3 = n_fpr_11;
        cpu->fpr[11] = n_fpr_11;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_88 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_6 = cpu->fpr[6];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_10 = cpu->fpr[10];
            n_temp_88 = v5;
        }
        if (n_temp_88) {
            cpu->fpr[0] = n_fpr_0;
            n_fpr_0 = v4;
            n_ps1_0 = v4;
            cpu->ps1[0] = n_ps1_0;
        }
    }
    n_801ABB78: {
        /* @nimbus pc=801ABB78 word=ECE741B8 op=fmsubs */
        cpu->pc = 0x801ABB78u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[6] = n_fpr_6;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        const f64 v2 = n_fpr_6;
        cpu->fpr[6] = n_fpr_6;
        const f64 v3 = n_fpr_8;
        cpu->fpr[8] = n_fpr_8;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x1u, 0x0u, &v4);
        if (v6) {
            n_temp_89 = true;
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x1u, 0x0u, &v4);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_10 = cpu->fpr[10];
            n_temp_89 = v5;
        }
        if (n_temp_89) {
            cpu->fpr[7] = n_fpr_7;
            n_fpr_7 = v4;
            n_ps1_7 = v4;
            cpu->ps1[7] = n_ps1_7;
        }
    }
    n_801ABB7C: {
        /* @nimbus pc=801ABB7C word=ED4A01FA op=fmadds */
        cpu->pc = 0x801ABB7Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_10;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        const f64 v3 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        f64 v4;
        const bool v6 = nimbus_hand_inv2_fma(v1, v2, v3, 0x0u, 0x0u, &v4);
        if (v6) {
            n_temp_90 = true;
        } else {
            cpu->fpr[10] = n_fpr_10;
            cpu->gpr[9] = n_gpr_9;
            cpu->downcount = n_downcount;
            const bool v5 = nimbus_ppc_fma(cpu, v1, v2, v3, 0x1u, 0x0u, 0x0u, &v4);
            n_fpr_10 = cpu->fpr[10];
            n_temp_90 = v5;
        }
        if (n_temp_90) {
            cpu->fpr[10] = n_fpr_10;
            n_fpr_10 = v4;
            n_ps1_10 = v4;
            cpu->ps1[10] = n_ps1_10;
        }
    }
    n_801ABB80: {
        /* @nimbus pc=801ABB80 word=D144003C op=stfs */
        cpu->pc = 0x801ABB80u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABB84: {
        /* @nimbus pc=801ABB84 word=C009138C op=lfs */
        cpu->pc = 0x801ABB84u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0x138Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        cpu->fpr[0] = n_fpr_0;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_801ABB88: {
        /* @nimbus pc=801ABB88 word=EC00A024 op=fdivs */
        cpu->pc = 0x801ABB88u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        cpu->downcount = n_downcount;
        nimbus_ppc_fdivs(cpu, 0x0u, 0x0u, 0x14u);
        n_fpr_0 = cpu->fpr[0];
        n_fpr_1 = cpu->fpr[1];
        n_fpr_2 = cpu->fpr[2];
        n_fpr_3 = cpu->fpr[3];
        n_fpr_5 = cpu->fpr[5];
        n_fpr_10 = cpu->fpr[10];
        n_fpr_21 = cpu->fpr[21];
        n_fpr_22 = cpu->fpr[22];
        n_fpr_23 = cpu->fpr[23];
        n_fpr_24 = cpu->fpr[24];
        n_fpr_25 = cpu->fpr[25];
        n_fpr_26 = cpu->fpr[26];
        n_fpr_27 = cpu->fpr[27];
        n_fpr_28 = cpu->fpr[28];
        n_fpr_29 = cpu->fpr[29];
        n_fpr_30 = cpu->fpr[30];
        n_fpr_31 = cpu->fpr[31];
    }
    n_801ABB8C: {
        /* @nimbus pc=801ABB8C word=EDB50032 op=fmuls */
        cpu->pc = 0x801ABB8Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_21);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x15u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                    n_fpr_22 = cpu->fpr[22];
                    n_fpr_23 = cpu->fpr[23];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_25 = cpu->fpr[25];
                    n_fpr_26 = cpu->fpr[26];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_29 = cpu->fpr[29];
                    n_fpr_30 = cpu->fpr[30];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x15u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
                n_fpr_22 = cpu->fpr[22];
                n_fpr_23 = cpu->fpr[23];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_25 = cpu->fpr[25];
                n_fpr_26 = cpu->fpr[26];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_29 = cpu->fpr[29];
                n_fpr_30 = cpu->fpr[30];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x15u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_22 = cpu->fpr[22];
            n_fpr_23 = cpu->fpr[23];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABB90: {
        /* @nimbus pc=801ABB90 word=EF390032 op=fmuls */
        cpu->pc = 0x801ABB90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_25);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_25 = v5;
                    n_ps1_25 = v5;
                    cpu->ps1[25] = n_ps1_25;
                } else {
                    cpu->fpr[13] = n_fpr_13;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x19u, 0x19u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_13 = cpu->fpr[13];
                    n_fpr_22 = cpu->fpr[22];
                    n_fpr_23 = cpu->fpr[23];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_25 = cpu->fpr[25];
                    n_fpr_26 = cpu->fpr[26];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_29 = cpu->fpr[29];
                    n_fpr_30 = cpu->fpr[30];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[13] = n_fpr_13;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x19u, 0x19u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_13 = cpu->fpr[13];
                n_fpr_22 = cpu->fpr[22];
                n_fpr_23 = cpu->fpr[23];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_25 = cpu->fpr[25];
                n_fpr_26 = cpu->fpr[26];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_29 = cpu->fpr[29];
                n_fpr_30 = cpu->fpr[30];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x19u, 0x19u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_13 = cpu->fpr[13];
            n_fpr_22 = cpu->fpr[22];
            n_fpr_23 = cpu->fpr[23];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_25 = cpu->fpr[25];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABB94: {
        /* @nimbus pc=801ABB94 word=D1A40000 op=stfs */
        cpu->pc = 0x801ABB94u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[13] = n_fpr_13;
            cpu->fpr[25] = n_fpr_25;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABB98: {
        /* @nimbus pc=801ABB98 word=D3240004 op=stfs */
        cpu->pc = 0x801ABB98u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[25] = n_fpr_25;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x4u);
        const f64 v3 = n_fpr_25;
        cpu->fpr[25] = n_fpr_25;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABB9C: {
        /* @nimbus pc=801ABB9C word=EFBD0032 op=fmuls */
        cpu->pc = 0x801ABB9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_29);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_29 = v5;
                    n_ps1_29 = v5;
                    cpu->ps1[29] = n_ps1_29;
                } else {
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x1Du, 0x1Du, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_22 = cpu->fpr[22];
                    n_fpr_23 = cpu->fpr[23];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_26 = cpu->fpr[26];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_29 = cpu->fpr[29];
                    n_fpr_30 = cpu->fpr[30];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x1Du, 0x1Du, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_22 = cpu->fpr[22];
                n_fpr_23 = cpu->fpr[23];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_26 = cpu->fpr[26];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_29 = cpu->fpr[29];
                n_fpr_30 = cpu->fpr[30];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x1Du, 0x1Du, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_22 = cpu->fpr[22];
            n_fpr_23 = cpu->fpr[23];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_29 = cpu->fpr[29];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABBA0: {
        /* @nimbus pc=801ABBA0 word=D3A40008 op=stfs */
        cpu->pc = 0x801ABBA0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[29] = n_fpr_29;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_29;
        cpu->fpr[29] = n_fpr_29;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABBA4: {
        /* @nimbus pc=801ABBA4 word=ED4A0032 op=fmuls */
        cpu->pc = 0x801ABBA4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_10);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_10 = v5;
                    n_ps1_10 = v5;
                    cpu->ps1[10] = n_ps1_10;
                } else {
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_22 = cpu->fpr[22];
                    n_fpr_23 = cpu->fpr[23];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_26 = cpu->fpr[26];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_30 = cpu->fpr[30];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_22 = cpu->fpr[22];
                n_fpr_23 = cpu->fpr[23];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_26 = cpu->fpr[26];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_30 = cpu->fpr[30];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xAu, 0xAu, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_22 = cpu->fpr[22];
            n_fpr_23 = cpu->fpr[23];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABBA8: {
        /* @nimbus pc=801ABBA8 word=EC420032 op=fmuls */
        cpu->pc = 0x801ABBA8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_2);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_2 = v5;
                    n_ps1_2 = v5;
                    cpu->ps1[2] = n_ps1_2;
                } else {
                    cpu->fpr[10] = n_fpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x2u, 0x2u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_22 = cpu->fpr[22];
                    n_fpr_23 = cpu->fpr[23];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_26 = cpu->fpr[26];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_30 = cpu->fpr[30];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[10] = n_fpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x2u, 0x2u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_22 = cpu->fpr[22];
                n_fpr_23 = cpu->fpr[23];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_26 = cpu->fpr[26];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_30 = cpu->fpr[30];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x2u, 0x2u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_22 = cpu->fpr[22];
            n_fpr_23 = cpu->fpr[23];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABBAC: {
        /* @nimbus pc=801ABBAC word=D144003C op=stfs */
        cpu->pc = 0x801ABBACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[10] = n_fpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x3Cu);
        const f64 v3 = n_fpr_10;
        cpu->fpr[10] = n_fpr_10;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABBB0: {
        /* @nimbus pc=801ABBB0 word=EED60032 op=fmuls */
        cpu->pc = 0x801ABBB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[2] = n_fpr_2;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_22);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_22 = v5;
                    n_ps1_22 = v5;
                    cpu->ps1[22] = n_ps1_22;
                } else {
                    cpu->fpr[2] = n_fpr_2;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x16u, 0x16u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_2 = cpu->fpr[2];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_22 = cpu->fpr[22];
                    n_fpr_23 = cpu->fpr[23];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_26 = cpu->fpr[26];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_30 = cpu->fpr[30];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[2] = n_fpr_2;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x16u, 0x16u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_2 = cpu->fpr[2];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_22 = cpu->fpr[22];
                n_fpr_23 = cpu->fpr[23];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_26 = cpu->fpr[26];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_30 = cpu->fpr[30];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[2] = n_fpr_2;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x16u, 0x16u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_2 = cpu->fpr[2];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_22 = cpu->fpr[22];
            n_fpr_23 = cpu->fpr[23];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABBB4: {
        /* @nimbus pc=801ABBB4 word=D044000C op=stfs */
        cpu->pc = 0x801ABBB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[2] = n_fpr_2;
            cpu->fpr[22] = n_fpr_22;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_2;
        cpu->fpr[2] = n_fpr_2;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABBB8: {
        /* @nimbus pc=801ABBB8 word=EF5A0032 op=fmuls */
        cpu->pc = 0x801ABBB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[22] = n_fpr_22;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_26);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_26 = v5;
                    n_ps1_26 = v5;
                    cpu->ps1[26] = n_ps1_26;
                } else {
                    cpu->fpr[22] = n_fpr_22;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x1Au, 0x1Au, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_22 = cpu->fpr[22];
                    n_fpr_23 = cpu->fpr[23];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_26 = cpu->fpr[26];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_30 = cpu->fpr[30];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[22] = n_fpr_22;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x1Au, 0x1Au, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_22 = cpu->fpr[22];
                n_fpr_23 = cpu->fpr[23];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_26 = cpu->fpr[26];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_30 = cpu->fpr[30];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[22] = n_fpr_22;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x1Au, 0x1Au, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_22 = cpu->fpr[22];
            n_fpr_23 = cpu->fpr[23];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABBBC: {
        /* @nimbus pc=801ABBBC word=D2C40010 op=stfs */
        cpu->pc = 0x801ABBBCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[22] = n_fpr_22;
            cpu->fpr[26] = n_fpr_26;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_22;
        cpu->fpr[22] = n_fpr_22;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABBC0: {
        /* @nimbus pc=801ABBC0 word=EFDE0032 op=fmuls */
        cpu->pc = 0x801ABBC0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[26] = n_fpr_26;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_30);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_30 = v5;
                    n_ps1_30 = v5;
                    cpu->ps1[30] = n_ps1_30;
                } else {
                    cpu->fpr[26] = n_fpr_26;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x1Eu, 0x1Eu, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_23 = cpu->fpr[23];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_26 = cpu->fpr[26];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_30 = cpu->fpr[30];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[26] = n_fpr_26;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x1Eu, 0x1Eu, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_23 = cpu->fpr[23];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_26 = cpu->fpr[26];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_30 = cpu->fpr[30];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[26] = n_fpr_26;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x1Eu, 0x1Eu, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_23 = cpu->fpr[23];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_26 = cpu->fpr[26];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABBC4: {
        /* @nimbus pc=801ABBC4 word=D3440014 op=stfs */
        cpu->pc = 0x801ABBC4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[26] = n_fpr_26;
            cpu->fpr[30] = n_fpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x14u);
        const f64 v3 = n_fpr_26;
        cpu->fpr[26] = n_fpr_26;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABBC8: {
        /* @nimbus pc=801ABBC8 word=EC630032 op=fmuls */
        cpu->pc = 0x801ABBC8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[30] = n_fpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_3);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_3 = v5;
                    n_ps1_3 = v5;
                    cpu->ps1[3] = n_ps1_3;
                } else {
                    cpu->fpr[30] = n_fpr_30;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x3u, 0x3u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_23 = cpu->fpr[23];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_30 = cpu->fpr[30];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[30] = n_fpr_30;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x3u, 0x3u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_23 = cpu->fpr[23];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_30 = cpu->fpr[30];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[30] = n_fpr_30;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x3u, 0x3u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_23 = cpu->fpr[23];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_30 = cpu->fpr[30];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABBCC: {
        /* @nimbus pc=801ABBCC word=D3C40018 op=stfs */
        cpu->pc = 0x801ABBCCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[30] = n_fpr_30;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x18u);
        const f64 v3 = n_fpr_30;
        cpu->fpr[30] = n_fpr_30;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABBD0: {
        /* @nimbus pc=801ABBD0 word=EEF70032 op=fmuls */
        cpu->pc = 0x801ABBD0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[3] = n_fpr_3;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_23);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_23 = v5;
                    n_ps1_23 = v5;
                    cpu->ps1[23] = n_ps1_23;
                } else {
                    cpu->fpr[3] = n_fpr_3;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x17u, 0x17u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_3 = cpu->fpr[3];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_23 = cpu->fpr[23];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[3] = n_fpr_3;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x17u, 0x17u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_3 = cpu->fpr[3];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_23 = cpu->fpr[23];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[3] = n_fpr_3;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x17u, 0x17u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_3 = cpu->fpr[3];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_23 = cpu->fpr[23];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABBD4: {
        /* @nimbus pc=801ABBD4 word=D064001C op=stfs */
        cpu->pc = 0x801ABBD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[3] = n_fpr_3;
            cpu->fpr[23] = n_fpr_23;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x1Cu);
        const f64 v3 = n_fpr_3;
        cpu->fpr[3] = n_fpr_3;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABBD8: {
        /* @nimbus pc=801ABBD8 word=EF7B0032 op=fmuls */
        cpu->pc = 0x801ABBD8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[23] = n_fpr_23;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_27);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_27 = v5;
                    n_ps1_27 = v5;
                    cpu->ps1[27] = n_ps1_27;
                } else {
                    cpu->fpr[23] = n_fpr_23;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x1Bu, 0x1Bu, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_23 = cpu->fpr[23];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[23] = n_fpr_23;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x1Bu, 0x1Bu, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_23 = cpu->fpr[23];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[23] = n_fpr_23;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x1Bu, 0x1Bu, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_23 = cpu->fpr[23];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABBDC: {
        /* @nimbus pc=801ABBDC word=D2E40020 op=stfs */
        cpu->pc = 0x801ABBDCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[23] = n_fpr_23;
            cpu->fpr[27] = n_fpr_27;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x20u);
        const f64 v3 = n_fpr_23;
        cpu->fpr[23] = n_fpr_23;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABBE0: {
        /* @nimbus pc=801ABBE0 word=EFFF0032 op=fmuls */
        cpu->pc = 0x801ABBE0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[27] = n_fpr_27;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_31);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_31 = v5;
                    n_ps1_31 = v5;
                    cpu->ps1[31] = n_ps1_31;
                } else {
                    cpu->fpr[27] = n_fpr_27;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x1Fu, 0x1Fu, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_27 = cpu->fpr[27];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[27] = n_fpr_27;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x1Fu, 0x1Fu, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_27 = cpu->fpr[27];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[27] = n_fpr_27;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x1Fu, 0x1Fu, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_27 = cpu->fpr[27];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABBE4: {
        /* @nimbus pc=801ABBE4 word=D3640024 op=stfs */
        cpu->pc = 0x801ABBE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[27] = n_fpr_27;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x24u);
        const f64 v3 = n_fpr_27;
        cpu->fpr[27] = n_fpr_27;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABBE8: {
        /* @nimbus pc=801ABBE8 word=ECA50032 op=fmuls */
        cpu->pc = 0x801ABBE8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_5);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_5 = v5;
                    n_ps1_5 = v5;
                    cpu->ps1[5] = n_ps1_5;
                } else {
                    cpu->fpr[31] = n_fpr_31;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x5u, 0x5u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_28 = cpu->fpr[28];
                    n_fpr_31 = cpu->fpr[31];
                }
            } else {
                cpu->fpr[31] = n_fpr_31;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x5u, 0x5u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_28 = cpu->fpr[28];
                n_fpr_31 = cpu->fpr[31];
            }
        } else {
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x5u, 0x5u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_28 = cpu->fpr[28];
            n_fpr_31 = cpu->fpr[31];
        }
    }
    n_801ABBEC: {
        /* @nimbus pc=801ABBEC word=D3E40028 op=stfs */
        cpu->pc = 0x801ABBECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[31] = n_fpr_31;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x28u);
        const f64 v3 = n_fpr_31;
        cpu->fpr[31] = n_fpr_31;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABBF0: {
        /* @nimbus pc=801ABBF0 word=EF180032 op=fmuls */
        cpu->pc = 0x801ABBF0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[5] = n_fpr_5;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_24);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_24 = v5;
                    n_ps1_24 = v5;
                    cpu->ps1[24] = n_ps1_24;
                } else {
                    cpu->fpr[5] = n_fpr_5;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x18u, 0x18u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_5 = cpu->fpr[5];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_28 = cpu->fpr[28];
                }
            } else {
                cpu->fpr[5] = n_fpr_5;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x18u, 0x18u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_5 = cpu->fpr[5];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_28 = cpu->fpr[28];
            }
        } else {
            cpu->fpr[5] = n_fpr_5;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x18u, 0x18u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_5 = cpu->fpr[5];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_28 = cpu->fpr[28];
        }
    }
    n_801ABBF4: {
        /* @nimbus pc=801ABBF4 word=D0A4002C op=stfs */
        cpu->pc = 0x801ABBF4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[5] = n_fpr_5;
            cpu->fpr[24] = n_fpr_24;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x2Cu);
        const f64 v3 = n_fpr_5;
        cpu->fpr[5] = n_fpr_5;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABBF8: {
        /* @nimbus pc=801ABBF8 word=EF9C0032 op=fmuls */
        cpu->pc = 0x801ABBF8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[24] = n_fpr_24;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_28);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_28 = v5;
                    n_ps1_28 = v5;
                    cpu->ps1[28] = n_ps1_28;
                } else {
                    cpu->fpr[24] = n_fpr_24;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x1Cu, 0x1Cu, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_24 = cpu->fpr[24];
                    n_fpr_28 = cpu->fpr[28];
                }
            } else {
                cpu->fpr[24] = n_fpr_24;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x1Cu, 0x1Cu, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_1 = cpu->fpr[1];
                n_fpr_24 = cpu->fpr[24];
                n_fpr_28 = cpu->fpr[28];
            }
        } else {
            cpu->fpr[24] = n_fpr_24;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x1Cu, 0x1Cu, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_1 = cpu->fpr[1];
            n_fpr_24 = cpu->fpr[24];
            n_fpr_28 = cpu->fpr[28];
        }
    }
    n_801ABBFC: {
        /* @nimbus pc=801ABBFC word=D3040030 op=stfs */
        cpu->pc = 0x801ABBFCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[24] = n_fpr_24;
            cpu->fpr[28] = n_fpr_28;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x30u);
        const f64 v3 = n_fpr_24;
        cpu->fpr[24] = n_fpr_24;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABC00: {
        /* @nimbus pc=801ABC00 word=EC210032 op=fmuls */
        cpu->pc = 0x801ABC00u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[28] = n_fpr_28;
            cpu->downcount = n_downcount;
            return;
        }
        if (true) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_1);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_1 = v5;
                    n_ps1_1 = v5;
                    cpu->ps1[1] = n_ps1_1;
                } else {
                    cpu->fpr[28] = n_fpr_28;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0x0u);
                    n_fpr_1 = cpu->fpr[1];
                    n_fpr_28 = cpu->fpr[28];
                }
            } else {
                cpu->fpr[28] = n_fpr_28;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0x0u);
                n_fpr_1 = cpu->fpr[1];
                n_fpr_28 = cpu->fpr[28];
            }
        } else {
            cpu->fpr[28] = n_fpr_28;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x1u, 0x1u, 0x0u);
            n_fpr_1 = cpu->fpr[1];
            n_fpr_28 = cpu->fpr[28];
        }
    }
    n_801ABC04: {
        /* @nimbus pc=801ABC04 word=D3840034 op=stfs */
        cpu->pc = 0x801ABC04u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[1] = n_fpr_1;
            cpu->fpr[28] = n_fpr_28;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x34u);
        const f64 v3 = n_fpr_28;
        cpu->fpr[28] = n_fpr_28;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABC08: {
        /* @nimbus pc=801ABC08 word=D0240038 op=stfs */
        cpu->pc = 0x801ABC08u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[1] = n_fpr_1;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x38u);
        const f64 v3 = n_fpr_1;
        cpu->fpr[1] = n_fpr_1;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_801ABC0C: {
        /* @nimbus pc=801ABC0C word=48000008 op=b */
        cpu->pc = 0x801ABC0Cu;
        goto n_801ABC14;
    }
    n_801ABC10: {
        /* @nimbus pc=801ABC10 word=38600000 op=addi */
        cpu->pc = 0x801ABC10u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801ABC14: {
        /* @nimbus pc=801ABC14 word=CA810008 op=lfd */
        cpu->pc = 0x801ABC14u;
        n_downcount -= 14;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_20 = nimbus_f64_from_bits(v3);
        cpu->fpr[20] = n_fpr_20;
    }
    n_801ABC18: {
        /* @nimbus pc=801ABC18 word=CAA10010 op=lfd */
        cpu->pc = 0x801ABC18u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_21 = nimbus_f64_from_bits(v3);
        cpu->fpr[21] = n_fpr_21;
    }
    n_801ABC1C: {
        /* @nimbus pc=801ABC1C word=CAC10018 op=lfd */
        cpu->pc = 0x801ABC1Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_22 = nimbus_f64_from_bits(v3);
        cpu->fpr[22] = n_fpr_22;
    }
    n_801ABC20: {
        /* @nimbus pc=801ABC20 word=CAE10020 op=lfd */
        cpu->pc = 0x801ABC20u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_23 = nimbus_f64_from_bits(v3);
        cpu->fpr[23] = n_fpr_23;
    }
    n_801ABC24: {
        /* @nimbus pc=801ABC24 word=CB010028 op=lfd */
        cpu->pc = 0x801ABC24u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_24 = nimbus_f64_from_bits(v3);
        cpu->fpr[24] = n_fpr_24;
    }
    n_801ABC28: {
        /* @nimbus pc=801ABC28 word=CB210030 op=lfd */
        cpu->pc = 0x801ABC28u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_25 = nimbus_f64_from_bits(v3);
        cpu->fpr[25] = n_fpr_25;
    }
    n_801ABC2C: {
        /* @nimbus pc=801ABC2C word=CB410038 op=lfd */
        cpu->pc = 0x801ABC2Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_26 = nimbus_f64_from_bits(v3);
        cpu->fpr[26] = n_fpr_26;
    }
    n_801ABC30: {
        /* @nimbus pc=801ABC30 word=CB610040 op=lfd */
        cpu->pc = 0x801ABC30u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_27 = nimbus_f64_from_bits(v3);
        cpu->fpr[27] = n_fpr_27;
    }
    n_801ABC34: {
        /* @nimbus pc=801ABC34 word=CB810048 op=lfd */
        cpu->pc = 0x801ABC34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x48u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_28 = nimbus_f64_from_bits(v3);
        cpu->fpr[28] = n_fpr_28;
    }
    n_801ABC38: {
        /* @nimbus pc=801ABC38 word=CBA10050 op=lfd */
        cpu->pc = 0x801ABC38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x50u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_29 = nimbus_f64_from_bits(v3);
        cpu->fpr[29] = n_fpr_29;
    }
    n_801ABC3C: {
        /* @nimbus pc=801ABC3C word=CBC10058 op=lfd */
        cpu->pc = 0x801ABC3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x58u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_30 = nimbus_f64_from_bits(v3);
        cpu->fpr[30] = n_fpr_30;
    }
    n_801ABC40: {
        /* @nimbus pc=801ABC40 word=CBE10060 op=lfd */
        cpu->pc = 0x801ABC40u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x60u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 8u, &n_tx_v3)) return;
        const u64 v3 = (u64)n_tx_v3;
        n_fpr_31 = nimbus_f64_from_bits(v3);
        cpu->fpr[31] = n_fpr_31;
    }
    n_801ABC44: {
        /* @nimbus pc=801ABC44 word=38210068 op=addi */
        cpu->pc = 0x801ABC44u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x68u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_801ABC48: {
        /* @nimbus pc=801ABC48 word=4E800020 op=bclr */
        cpu->pc = 0x801ABC48u;
        const u32 v0 = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            return;
        }
    }
    cpu->pc = 0x801ABC4Cu;
    cpu->downcount = n_downcount;
    return;
}

void func_801AB608(NimbusCPU *cpu) {
    NimbusHandTx2 frame;
    if (cpu->pc != 0x801AB608u || !nimbus_hand_inv2_mode(cpu) || !nimbus_hand_tx2_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801AB608_base(cpu);
        return;
    }
    nimbus_hand_br_func_801AB608(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx2_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_801AB608_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx2_commit(cpu, &frame);
    if (frame.indirect) NIMBUS_TEST_INDIRECT(frame.indirect_target, frame.indirect_return);
}

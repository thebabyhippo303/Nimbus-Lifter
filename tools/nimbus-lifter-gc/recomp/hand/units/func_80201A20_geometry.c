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

/* Nimbus 0.1.0; options 23421f513bcb09cdcaafd107a54586a256ea513a403c79ce17ec77dee8ad65d9. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_80201A20(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_5 = cpu->gpr[5];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_10 = cpu->gpr[10];
    u32 n_gpr_11 = cpu->gpr[11];
    f64 n_fpr_0 = cpu->fpr[0];
    f64 n_fpr_6 = cpu->fpr[6];
    f64 n_fpr_7 = cpu->fpr[7];
    f64 n_fpr_8 = cpu->fpr[8];
    f64 n_fpr_9 = cpu->fpr[9];
    f64 n_fpr_10 = cpu->fpr[10];
    f64 n_fpr_11 = cpu->fpr[11];
    f64 n_fpr_12 = cpu->fpr[12];
    f64 n_fpr_13 = cpu->fpr[13];
    f64 n_ps1_0 = cpu->ps1[0];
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
    u32 n_xer_so = ((cpu->xer >> 31) & 1u);
    u32 n_lr = cpu->lr;
    s64 n_downcount = cpu->downcount;
    switch (cpu->pc) {
        case 0x80201A20u: goto n_80201A20;
        case 0x80201A24u: goto n_80201A24;
        case 0x80201A28u: goto n_80201A28;
        case 0x80201A2Cu: goto n_80201A2C;
        case 0x80201A30u: goto n_80201A30;
        case 0x80201A34u: goto n_80201A34;
        case 0x80201A38u: goto n_80201A38;
        case 0x80201A3Cu: goto n_80201A3C;
        case 0x80201A40u: goto n_80201A40;
        case 0x80201A44u: goto n_80201A44;
        case 0x80201A48u: goto n_80201A48;
        case 0x80201A4Cu: goto n_80201A4C;
        case 0x80201A50u: goto n_80201A50;
        case 0x80201A54u: goto n_80201A54;
        case 0x80201A58u: goto n_80201A58;
        case 0x80201A5Cu: goto n_80201A5C;
        case 0x80201A60u: goto n_80201A60;
        case 0x80201A64u: goto n_80201A64;
        case 0x80201A68u: goto n_80201A68;
        case 0x80201A6Cu: goto n_80201A6C;
        case 0x80201A70u: goto n_80201A70;
        case 0x80201A74u: goto n_80201A74;
        case 0x80201A78u: goto n_80201A78;
        case 0x80201A7Cu: goto n_80201A7C;
        case 0x80201A80u: goto n_80201A80;
        case 0x80201A84u: goto n_80201A84;
        case 0x80201A88u: goto n_80201A88;
        case 0x80201A8Cu: goto n_80201A8C;
        case 0x80201A90u: goto n_80201A90;
        case 0x80201A94u: goto n_80201A94;
        case 0x80201A98u: goto n_80201A98;
        case 0x80201A9Cu: goto n_80201A9C;
        case 0x80201AA0u: goto n_80201AA0;
        case 0x80201AA4u: goto n_80201AA4;
        case 0x80201AA8u: goto n_80201AA8;
        case 0x80201AACu: goto n_80201AAC;
        case 0x80201AB0u: goto n_80201AB0;
        case 0x80201AB4u: goto n_80201AB4;
        case 0x80201AB8u: goto n_80201AB8;
        case 0x80201ABCu: goto n_80201ABC;
        case 0x80201AC0u: goto n_80201AC0;
        case 0x80201AC4u: goto n_80201AC4;
        case 0x80201AC8u: goto n_80201AC8;
        case 0x80201ACCu: goto n_80201ACC;
        case 0x80201AD0u: goto n_80201AD0;
        case 0x80201AD4u: goto n_80201AD4;
        case 0x80201AD8u: goto n_80201AD8;
        case 0x80201ADCu: goto n_80201ADC;
        case 0x80201AE0u: goto n_80201AE0;
        case 0x80201AE4u: goto n_80201AE4;
        case 0x80201AE8u: goto n_80201AE8;
        case 0x80201AECu: goto n_80201AEC;
        case 0x80201AF0u: goto n_80201AF0;
        case 0x80201AF4u: goto n_80201AF4;
        case 0x80201AF8u: goto n_80201AF8;
        case 0x80201AFCu: goto n_80201AFC;
        case 0x80201B00u: goto n_80201B00;
        case 0x80201B04u: goto n_80201B04;
        case 0x80201B08u: goto n_80201B08;
        case 0x80201B0Cu: goto n_80201B0C;
        case 0x80201B10u: goto n_80201B10;
        case 0x80201B14u: goto n_80201B14;
        case 0x80201B18u: goto n_80201B18;
        case 0x80201B1Cu: goto n_80201B1C;
        case 0x80201B20u: goto n_80201B20;
        case 0x80201B24u: goto n_80201B24;
        case 0x80201B28u: goto n_80201B28;
        case 0x80201B2Cu: goto n_80201B2C;
        case 0x80201B30u: goto n_80201B30;
        case 0x80201B34u: goto n_80201B34;
        case 0x80201B38u: goto n_80201B38;
        case 0x80201B3Cu: goto n_80201B3C;
        case 0x80201B40u: goto n_80201B40;
        case 0x80201B44u: goto n_80201B44;
        case 0x80201B48u: goto n_80201B48;
        case 0x80201B4Cu: goto n_80201B4C;
        case 0x80201B50u: goto n_80201B50;
        case 0x80201B54u: goto n_80201B54;
        case 0x80201B58u: goto n_80201B58;
        case 0x80201B5Cu: goto n_80201B5C;
        case 0x80201B60u: goto n_80201B60;
        case 0x80201B64u: goto n_80201B64;
        case 0x80201B68u: goto n_80201B68;
        case 0x80201B6Cu: goto n_80201B6C;
        case 0x80201B70u: goto n_80201B70;
        case 0x80201B74u: goto n_80201B74;
        case 0x80201B78u: goto n_80201B78;
        case 0x80201B7Cu: goto n_80201B7C;
        case 0x80201B80u: goto n_80201B80;
        case 0x80201B84u: goto n_80201B84;
        case 0x80201B88u: goto n_80201B88;
        case 0x80201B8Cu: goto n_80201B8C;
        case 0x80201B90u: goto n_80201B90;
        case 0x80201B94u: goto n_80201B94;
        case 0x80201B98u: goto n_80201B98;
        case 0x80201B9Cu: goto n_80201B9C;
        case 0x80201BA0u: goto n_80201BA0;
        case 0x80201BA4u: goto n_80201BA4;
        case 0x80201BA8u: goto n_80201BA8;
        case 0x80201BACu: goto n_80201BAC;
        case 0x80201BB0u: goto n_80201BB0;
        case 0x80201BB4u: goto n_80201BB4;
        case 0x80201BB8u: goto n_80201BB8;
        case 0x80201BBCu: goto n_80201BBC;
        case 0x80201BC0u: goto n_80201BC0;
        case 0x80201BC4u: goto n_80201BC4;
        case 0x80201BC8u: goto n_80201BC8;
        case 0x80201BCCu: goto n_80201BCC;
        case 0x80201BD0u: goto n_80201BD0;
        case 0x80201BD4u: goto n_80201BD4;
        case 0x80201BD8u: goto n_80201BD8;
        case 0x80201BDCu: goto n_80201BDC;
        case 0x80201BE0u: goto n_80201BE0;
        case 0x80201BE4u: goto n_80201BE4;
        case 0x80201BE8u: goto n_80201BE8;
        case 0x80201BECu: goto n_80201BEC;
        case 0x80201BF0u: goto n_80201BF0;
        case 0x80201BF4u: goto n_80201BF4;
        case 0x80201BF8u: goto n_80201BF8;
        case 0x80201BFCu: goto n_80201BFC;
        case 0x80201C00u: goto n_80201C00;
        case 0x80201C04u: goto n_80201C04;
        case 0x80201C08u: goto n_80201C08;
        case 0x80201C0Cu: goto n_80201C0C;
        case 0x80201C10u: goto n_80201C10;
        case 0x80201C14u: goto n_80201C14;
        case 0x80201C18u: goto n_80201C18;
        case 0x80201C1Cu: goto n_80201C1C;
        case 0x80201C20u: goto n_80201C20;
        case 0x80201C24u: goto n_80201C24;
        case 0x80201C28u: goto n_80201C28;
        case 0x80201C2Cu: goto n_80201C2C;
        case 0x80201C30u: goto n_80201C30;
        case 0x80201C34u: goto n_80201C34;
        case 0x80201C38u: goto n_80201C38;
        case 0x80201C3Cu: goto n_80201C3C;
        case 0x80201C40u: goto n_80201C40;
        case 0x80201C44u: goto n_80201C44;
        case 0x80201C48u: goto n_80201C48;
        case 0x80201C4Cu: goto n_80201C4C;
        case 0x80201C50u: goto n_80201C50;
        case 0x80201C54u: goto n_80201C54;
        case 0x80201C58u: goto n_80201C58;
        case 0x80201C5Cu: goto n_80201C5C;
        case 0x80201C60u: goto n_80201C60;
        case 0x80201C64u: goto n_80201C64;
        case 0x80201C68u: goto n_80201C68;
        case 0x80201C6Cu: goto n_80201C6C;
        case 0x80201C70u: goto n_80201C70;
        case 0x80201C74u: goto n_80201C74;
        case 0x80201C78u: goto n_80201C78;
        case 0x80201C7Cu: goto n_80201C7C;
        case 0x80201C80u: goto n_80201C80;
        case 0x80201C84u: goto n_80201C84;
        case 0x80201C88u: goto n_80201C88;
        case 0x80201C8Cu: goto n_80201C8C;
        case 0x80201C90u: goto n_80201C90;
        case 0x80201C94u: goto n_80201C94;
        case 0x80201C98u: goto n_80201C98;
        case 0x80201C9Cu: goto n_80201C9C;
        case 0x80201CA0u: goto n_80201CA0;
        case 0x80201CA4u: goto n_80201CA4;
        case 0x80201CA8u: goto n_80201CA8;
        case 0x80201CACu: goto n_80201CAC;
        case 0x80201CB0u: goto n_80201CB0;
        case 0x80201CB4u: goto n_80201CB4;
        case 0x80201CB8u: goto n_80201CB8;
        case 0x80201CBCu: goto n_80201CBC;
        case 0x80201CC0u: goto n_80201CC0;
        case 0x80201CC4u: goto n_80201CC4;
        case 0x80201CC8u: goto n_80201CC8;
        case 0x80201CCCu: goto n_80201CCC;
        case 0x80201CD0u: goto n_80201CD0;
        case 0x80201CD4u: goto n_80201CD4;
        case 0x80201CD8u: goto n_80201CD8;
        case 0x80201CDCu: goto n_80201CDC;
        case 0x80201CE0u: goto n_80201CE0;
        case 0x80201CE4u: goto n_80201CE4;
        case 0x80201CE8u: goto n_80201CE8;
        case 0x80201CECu: goto n_80201CEC;
        case 0x80201CF0u: goto n_80201CF0;
        case 0x80201CF4u: goto n_80201CF4;
        case 0x80201CF8u: goto n_80201CF8;
        case 0x80201CFCu: goto n_80201CFC;
        case 0x80201D00u: goto n_80201D00;
        case 0x80201D04u: goto n_80201D04;
        case 0x80201D08u: goto n_80201D08;
        case 0x80201D0Cu: goto n_80201D0C;
        case 0x80201D10u: goto n_80201D10;
        case 0x80201D14u: goto n_80201D14;
        case 0x80201D18u: goto n_80201D18;
        case 0x80201D1Cu: goto n_80201D1C;
        case 0x80201D20u: goto n_80201D20;
        case 0x80201D24u: goto n_80201D24;
        case 0x80201D28u: goto n_80201D28;
        case 0x80201D2Cu: goto n_80201D2C;
        case 0x80201D30u: goto n_80201D30;
        case 0x80201D34u: goto n_80201D34;
        case 0x80201D38u: goto n_80201D38;
        case 0x80201D3Cu: goto n_80201D3C;
        case 0x80201D40u: goto n_80201D40;
        case 0x80201D44u: goto n_80201D44;
        case 0x80201D48u: goto n_80201D48;
        case 0x80201D4Cu: goto n_80201D4C;
        case 0x80201D50u: goto n_80201D50;
        case 0x80201D54u: goto n_80201D54;
        case 0x80201D58u: goto n_80201D58;
        case 0x80201D5Cu: goto n_80201D5C;
        case 0x80201D60u: goto n_80201D60;
        case 0x80201D64u: goto n_80201D64;
        case 0x80201D68u: goto n_80201D68;
        case 0x80201D6Cu: goto n_80201D6C;
        case 0x80201D70u: goto n_80201D70;
        case 0x80201D74u: goto n_80201D74;
        case 0x80201D78u: goto n_80201D78;
        case 0x80201D7Cu: goto n_80201D7C;
        case 0x80201D80u: goto n_80201D80;
        case 0x80201D84u: goto n_80201D84;
        case 0x80201D88u: goto n_80201D88;
        case 0x80201D8Cu: goto n_80201D8C;
        case 0x80201D90u: goto n_80201D90;
        case 0x80201D94u: goto n_80201D94;
        case 0x80201D98u: goto n_80201D98;
        case 0x80201D9Cu: goto n_80201D9C;
        case 0x80201DA0u: goto n_80201DA0;
        case 0x80201DA4u: goto n_80201DA4;
        case 0x80201DA8u: goto n_80201DA8;
        case 0x80201DACu: goto n_80201DAC;
        case 0x80201DB0u: goto n_80201DB0;
        case 0x80201DB4u: goto n_80201DB4;
        case 0x80201DB8u: goto n_80201DB8;
        case 0x80201DBCu: goto n_80201DBC;
        case 0x80201DC0u: goto n_80201DC0;
        case 0x80201DC4u: goto n_80201DC4;
        case 0x80201DC8u: goto n_80201DC8;
        case 0x80201DCCu: goto n_80201DCC;
        case 0x80201DD0u: goto n_80201DD0;
        case 0x80201DD4u: goto n_80201DD4;
        case 0x80201DD8u: goto n_80201DD8;
        case 0x80201DDCu: goto n_80201DDC;
        case 0x80201DE0u: goto n_80201DE0;
        case 0x80201DE4u: goto n_80201DE4;
        case 0x80201DE8u: goto n_80201DE8;
        case 0x80201DECu: goto n_80201DEC;
        case 0x80201DF0u: goto n_80201DF0;
        case 0x80201DF4u: goto n_80201DF4;
        case 0x80201DF8u: goto n_80201DF8;
        case 0x80201DFCu: goto n_80201DFC;
        case 0x80201E00u: goto n_80201E00;
        case 0x80201E04u: goto n_80201E04;
        case 0x80201E08u: goto n_80201E08;
        case 0x80201E0Cu: goto n_80201E0C;
        case 0x80201E10u: goto n_80201E10;
        case 0x80201E14u: goto n_80201E14;
        case 0x80201E18u: goto n_80201E18;
        case 0x80201E1Cu: goto n_80201E1C;
        case 0x80201E20u: goto n_80201E20;
        case 0x80201E24u: goto n_80201E24;
        case 0x80201E28u: goto n_80201E28;
        case 0x80201E2Cu: goto n_80201E2C;
        case 0x80201E30u: goto n_80201E30;
        case 0x80201E34u: goto n_80201E34;
        case 0x80201E38u: goto n_80201E38;
        case 0x80201E3Cu: goto n_80201E3C;
        case 0x80201E40u: goto n_80201E40;
        case 0x80201E44u: goto n_80201E44;
        case 0x80201E48u: goto n_80201E48;
        case 0x80201E4Cu: goto n_80201E4C;
        case 0x80201E50u: goto n_80201E50;
        case 0x80201E54u: goto n_80201E54;
        case 0x80201E58u: goto n_80201E58;
        case 0x80201E5Cu: goto n_80201E5C;
        case 0x80201E60u: goto n_80201E60;
        case 0x80201E64u: goto n_80201E64;
        case 0x80201E68u: goto n_80201E68;
        case 0x80201E6Cu: goto n_80201E6C;
        case 0x80201E70u: goto n_80201E70;
        case 0x80201E74u: goto n_80201E74;
        case 0x80201E78u: goto n_80201E78;
        case 0x80201E7Cu: goto n_80201E7C;
        case 0x80201E80u: goto n_80201E80;
        case 0x80201E84u: goto n_80201E84;
        case 0x80201E88u: goto n_80201E88;
        case 0x80201E8Cu: goto n_80201E8C;
        case 0x80201E90u: goto n_80201E90;
        case 0x80201E94u: goto n_80201E94;
        case 0x80201E98u: goto n_80201E98;
        case 0x80201E9Cu: goto n_80201E9C;
        case 0x80201EA0u: goto n_80201EA0;
        case 0x80201EA4u: goto n_80201EA4;
        case 0x80201EA8u: goto n_80201EA8;
        case 0x80201EACu: goto n_80201EAC;
        case 0x80201EB0u: goto n_80201EB0;
        case 0x80201EB4u: goto n_80201EB4;
        case 0x80201EB8u: goto n_80201EB8;
        case 0x80201EBCu: goto n_80201EBC;
        case 0x80201EC0u: goto n_80201EC0;
        case 0x80201EC4u: goto n_80201EC4;
        case 0x80201EC8u: goto n_80201EC8;
        case 0x80201ECCu: goto n_80201ECC;
        case 0x80201ED0u: goto n_80201ED0;
        case 0x80201ED4u: goto n_80201ED4;
        case 0x80201ED8u: goto n_80201ED8;
        case 0x80201EDCu: goto n_80201EDC;
        case 0x80201EE0u: goto n_80201EE0;
        case 0x80201EE4u: goto n_80201EE4;
        case 0x80201EE8u: goto n_80201EE8;
        case 0x80201EECu: goto n_80201EEC;
        case 0x80201EF0u: goto n_80201EF0;
        case 0x80201EF4u: goto n_80201EF4;
        case 0x80201EF8u: goto n_80201EF8;
        case 0x80201EFCu: goto n_80201EFC;
        case 0x80201F00u: goto n_80201F00;
        case 0x80201F04u: goto n_80201F04;
        case 0x80201F08u: goto n_80201F08;
        case 0x80201F0Cu: goto n_80201F0C;
        case 0x80201F10u: goto n_80201F10;
        case 0x80201F14u: goto n_80201F14;
        case 0x80201F18u: goto n_80201F18;
        case 0x80201F1Cu: goto n_80201F1C;
        case 0x80201F20u: goto n_80201F20;
        case 0x80201F24u: goto n_80201F24;
        case 0x80201F28u: goto n_80201F28;
        case 0x80201F2Cu: goto n_80201F2C;
        case 0x80201F30u: goto n_80201F30;
        case 0x80201F34u: goto n_80201F34;
        case 0x80201F38u: goto n_80201F38;
        case 0x80201F3Cu: goto n_80201F3C;
        case 0x80201F40u: goto n_80201F40;
        case 0x80201F44u: goto n_80201F44;
        case 0x80201F48u: goto n_80201F48;
        case 0x80201F4Cu: goto n_80201F4C;
        case 0x80201F50u: goto n_80201F50;
        case 0x80201F54u: goto n_80201F54;
        case 0x80201F58u: goto n_80201F58;
        case 0x80201F5Cu: goto n_80201F5C;
        case 0x80201F60u: goto n_80201F60;
        case 0x80201F64u: goto n_80201F64;
        case 0x80201F68u: goto n_80201F68;
        case 0x80201F6Cu: goto n_80201F6C;
        case 0x80201F70u: goto n_80201F70;
        case 0x80201F74u: goto n_80201F74;
        case 0x80201F78u: goto n_80201F78;
        case 0x80201F7Cu: goto n_80201F7C;
        case 0x80201F80u: goto n_80201F80;
        case 0x80201F84u: goto n_80201F84;
        case 0x80201F88u: goto n_80201F88;
        case 0x80201F8Cu: goto n_80201F8C;
        case 0x80201F90u: goto n_80201F90;
        case 0x80201F94u: goto n_80201F94;
        case 0x80201F98u: goto n_80201F98;
        case 0x80201F9Cu: goto n_80201F9C;
        case 0x80201FA0u: goto n_80201FA0;
        case 0x80201FA4u: goto n_80201FA4;
        case 0x80201FA8u: goto n_80201FA8;
        case 0x80201FACu: goto n_80201FAC;
        case 0x80201FB0u: goto n_80201FB0;
        case 0x80201FB4u: goto n_80201FB4;
        case 0x80201FB8u: goto n_80201FB8;
        case 0x80201FBCu: goto n_80201FBC;
        case 0x80201FC0u: goto n_80201FC0;
        case 0x80201FC4u: goto n_80201FC4;
        case 0x80201FC8u: goto n_80201FC8;
        case 0x80201FCCu: goto n_80201FCC;
        case 0x80201FD0u: goto n_80201FD0;
        case 0x80201FD4u: goto n_80201FD4;
        case 0x80201FD8u: goto n_80201FD8;
        case 0x80201FDCu: goto n_80201FDC;
        case 0x80201FE0u: goto n_80201FE0;
        case 0x80201FE4u: goto n_80201FE4;
        case 0x80201FE8u: goto n_80201FE8;
        case 0x80201FECu: goto n_80201FEC;
        case 0x80201FF0u: goto n_80201FF0;
        case 0x80201FF4u: goto n_80201FF4;
        case 0x80201FF8u: goto n_80201FF8;
        case 0x80201FFCu: goto n_80201FFC;
        case 0x80202000u: goto n_80202000;
        case 0x80202004u: goto n_80202004;
        case 0x80202008u: goto n_80202008;
        case 0x8020200Cu: goto n_8020200C;
        case 0x80202010u: goto n_80202010;
        case 0x80202014u: goto n_80202014;
        case 0x80202018u: goto n_80202018;
        case 0x8020201Cu: goto n_8020201C;
        case 0x80202020u: goto n_80202020;
        case 0x80202024u: goto n_80202024;
        case 0x80202028u: goto n_80202028;
        case 0x8020202Cu: goto n_8020202C;
        case 0x80202030u: goto n_80202030;
        case 0x80202034u: goto n_80202034;
        case 0x80202038u: goto n_80202038;
        case 0x8020203Cu: goto n_8020203C;
        case 0x80202040u: goto n_80202040;
        case 0x80202044u: goto n_80202044;
        case 0x80202048u: goto n_80202048;
        case 0x8020204Cu: goto n_8020204C;
        case 0x80202050u: goto n_80202050;
        case 0x80202054u: goto n_80202054;
        case 0x80202058u: goto n_80202058;
        case 0x8020205Cu: goto n_8020205C;
        case 0x80202060u: goto n_80202060;
        case 0x80202064u: goto n_80202064;
        case 0x80202068u: goto n_80202068;
        case 0x8020206Cu: goto n_8020206C;
        case 0x80202070u: goto n_80202070;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_80201A20: {
        /* @nimbus pc=80201A20 word=9421FFE8 op=stwu */
        cpu->pc = 0x80201A20u;
        n_downcount -= 7;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFFE8u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_80201A24: {
        /* @nimbus pc=80201A24 word=C0E4000C op=lfs */
        cpu->pc = 0x80201A24u;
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
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0xCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_7 = v4;
        n_ps1_7 = v4;
        cpu->ps1[7] = n_ps1_7;
    }
    n_80201A28: {
        /* @nimbus pc=80201A28 word=39610008 op=addi */
        cpu->pc = 0x80201A28u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x8u);
        n_gpr_11 = v1;
    }
    n_80201A2C: {
        /* @nimbus pc=80201A2C word=800301D0 op=lwz */
        cpu->pc = 0x80201A2Cu;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x1D0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80201A30: {
        /* @nimbus pc=80201A30 word=FCC03850 op=fneg */
        cpu->pc = 0x80201A30u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[0] = n_gpr_0;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_7;
        n_fpr_6 = nimbus_f64_from_bits((nimbus_f64_bits(v1) ^ 0x8000000000000000ull));
        cpu->fpr[6] = n_fpr_6;
    }
    n_80201A34: {
        /* @nimbus pc=80201A34 word=2C000000 op=cmpi */
        cpu->pc = 0x80201A34u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80201A38: {
        /* @nimbus pc=80201A38 word=41820058 op=bc */
        cpu->pc = 0x80201A38u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80201A90;
        }
    }
    n_80201A3C: {
        /* @nimbus pc=80201A3C word=392300E0 op=addi */
        cpu->pc = 0x80201A3Cu;
        n_downcount -= 21;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xE0u);
        n_gpr_9 = v1;
    }
    n_80201A40: {
        /* @nimbus pc=80201A40 word=C16300E0 op=lfs */
        cpu->pc = 0x80201A40u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xE0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201A44: {
        /* @nimbus pc=80201A44 word=C1290008 op=lfs */
        cpu->pc = 0x80201A44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80201A48: {
        /* @nimbus pc=80201A48 word=C1490004 op=lfs */
        cpu->pc = 0x80201A48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80201A4C: {
        /* @nimbus pc=80201A4C word=C1A40004 op=lfs */
        cpu->pc = 0x80201A4Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201A50: {
        /* @nimbus pc=80201A50 word=C1840008 op=lfs */
        cpu->pc = 0x80201A50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201A54: {
        /* @nimbus pc=80201A54 word=C0040000 op=lfs */
        cpu->pc = 0x80201A54u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201A58: {
        /* @nimbus pc=80201A58 word=EDAD02B2 op=fmuls */
        cpu->pc = 0x80201A58u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201A5C: {
        /* @nimbus pc=80201A5C word=ED8C0272 op=fmuls */
        cpu->pc = 0x80201A5Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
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
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201A60: {
        /* @nimbus pc=80201A60 word=D1A1000C op=stfs */
        cpu->pc = 0x80201A60u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201A64: {
        /* @nimbus pc=80201A64 word=EC0002F2 op=fmuls */
        cpu->pc = 0x80201A64u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201A68: {
        /* @nimbus pc=80201A68 word=D1810010 op=stfs */
        cpu->pc = 0x80201A68u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201A6C: {
        /* @nimbus pc=80201A6C word=D0010008 op=stfs */
        cpu->pc = 0x80201A6Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201A70: {
        /* @nimbus pc=80201A70 word=C1AB0004 op=lfs */
        cpu->pc = 0x80201A70u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201A74: {
        /* @nimbus pc=80201A74 word=C18B0008 op=lfs */
        cpu->pc = 0x80201A74u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201A78: {
        /* @nimbus pc=80201A78 word=C16300EC op=lfs */
        cpu->pc = 0x80201A78u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xECu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201A7C: {
        /* @nimbus pc=80201A7C word=EC00682A op=fadds */
        cpu->pc = 0x80201A7Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201A80: {
        /* @nimbus pc=80201A80 word=EC00602A op=fadds */
        cpu->pc = 0x80201A80u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80201A84: {
        /* @nimbus pc=80201A84 word=EC00582A op=fadds */
        cpu->pc = 0x80201A84u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
        }
    }
    n_80201A88: {
        /* @nimbus pc=80201A88 word=FC003800 op=fcmpu */
        cpu->pc = 0x80201A88u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_80201A8C: {
        /* @nimbus pc=80201A8C word=41810594 op=bc */
        cpu->pc = 0x80201A8Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80202020;
        }
    }
    n_80201A90: {
        /* @nimbus pc=80201A90 word=39400001 op=addi */
        cpu->pc = 0x80201A90u;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_10 = v0;
    }
    n_80201A94: {
        /* @nimbus pc=80201A94 word=2C050000 op=cmpi */
        cpu->pc = 0x80201A94u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80201A98: {
        /* @nimbus pc=80201A98 word=41820308 op=bc */
        cpu->pc = 0x80201A98u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80201DA0;
        }
    }
    n_80201A9C: {
        /* @nimbus pc=80201A9C word=880301CC op=lbz */
        cpu->pc = 0x80201A9Cu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x1CCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 1u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80201AA0: {
        /* @nimbus pc=80201AA0 word=2C000000 op=cmpi */
        cpu->pc = 0x80201AA0u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80201AA4: {
        /* @nimbus pc=80201AA4 word=40820088 op=bc */
        cpu->pc = 0x80201AA4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80201B2C;
        }
    }
    n_80201AA8: {
        /* @nimbus pc=80201AA8 word=39230090 op=addi */
        cpu->pc = 0x80201AA8u;
        n_downcount -= 21;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x90u);
        n_gpr_9 = v1;
    }
    n_80201AAC: {
        /* @nimbus pc=80201AAC word=C1630090 op=lfs */
        cpu->pc = 0x80201AACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x90u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201AB0: {
        /* @nimbus pc=80201AB0 word=C1290008 op=lfs */
        cpu->pc = 0x80201AB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80201AB4: {
        /* @nimbus pc=80201AB4 word=C1490004 op=lfs */
        cpu->pc = 0x80201AB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80201AB8: {
        /* @nimbus pc=80201AB8 word=C1A40004 op=lfs */
        cpu->pc = 0x80201AB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201ABC: {
        /* @nimbus pc=80201ABC word=C1840008 op=lfs */
        cpu->pc = 0x80201ABCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201AC0: {
        /* @nimbus pc=80201AC0 word=C0040000 op=lfs */
        cpu->pc = 0x80201AC0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201AC4: {
        /* @nimbus pc=80201AC4 word=EDAD02B2 op=fmuls */
        cpu->pc = 0x80201AC4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201AC8: {
        /* @nimbus pc=80201AC8 word=ED8C0272 op=fmuls */
        cpu->pc = 0x80201AC8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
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
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201ACC: {
        /* @nimbus pc=80201ACC word=D1A1000C op=stfs */
        cpu->pc = 0x80201ACCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201AD0: {
        /* @nimbus pc=80201AD0 word=EC0002F2 op=fmuls */
        cpu->pc = 0x80201AD0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201AD4: {
        /* @nimbus pc=80201AD4 word=D1810010 op=stfs */
        cpu->pc = 0x80201AD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201AD8: {
        /* @nimbus pc=80201AD8 word=D0010008 op=stfs */
        cpu->pc = 0x80201AD8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201ADC: {
        /* @nimbus pc=80201ADC word=C1AB0004 op=lfs */
        cpu->pc = 0x80201ADCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201AE0: {
        /* @nimbus pc=80201AE0 word=C18B0008 op=lfs */
        cpu->pc = 0x80201AE0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201AE4: {
        /* @nimbus pc=80201AE4 word=EC00682A op=fadds */
        cpu->pc = 0x80201AE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201AE8: {
        /* @nimbus pc=80201AE8 word=C163009C op=lfs */
        cpu->pc = 0x80201AE8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x9Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201AEC: {
        /* @nimbus pc=80201AEC word=EC00602A op=fadds */
        cpu->pc = 0x80201AECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80201AF0: {
        /* @nimbus pc=80201AF0 word=EDA0582A op=fadds */
        cpu->pc = 0x80201AF0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201AF4: {
        /* @nimbus pc=80201AF4 word=FC0D3800 op=fcmpu */
        cpu->pc = 0x80201AF4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_6 = cpu->fpr[6];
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
    n_80201AF8: {
        /* @nimbus pc=80201AF8 word=41810528 op=bc */
        cpu->pc = 0x80201AF8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80202020;
        }
    }
    n_80201AFC: {
        /* @nimbus pc=80201AFC word=FC0D3000 op=fcmpu */
        cpu->pc = 0x80201AFCu;
        n_downcount -= 3;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_6;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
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
    n_80201B00: {
        /* @nimbus pc=80201B00 word=4C620382 op=cror */
        cpu->pc = 0x80201B00u;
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
    n_80201B04: {
        /* @nimbus pc=80201B04 word=41830028 op=bc */
        cpu->pc = 0x80201B04u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201B2C;
        }
    }
    n_80201B08: {
        /* @nimbus pc=80201B08 word=3D208034 op=addis */
        cpu->pc = 0x80201B08u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80201B0C: {
        /* @nimbus pc=80201B0C word=C0095BBC op=lfs */
        cpu->pc = 0x80201B0Cu;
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
        const u32 v2 = (v1 + 0x5BBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201B10: {
        /* @nimbus pc=80201B10 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x80201B10u;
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
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_80201B14: {
        /* @nimbus pc=80201B14 word=4C620382 op=cror */
        cpu->pc = 0x80201B14u;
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
    n_80201B18: {
        /* @nimbus pc=80201B18 word=41830008 op=bc */
        cpu->pc = 0x80201B18u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201B20;
        }
    }
    n_80201B1C: {
        /* @nimbus pc=80201B1C word=39400000 op=addi */
        cpu->pc = 0x80201B1Cu;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_80201B20: {
        /* @nimbus pc=80201B20 word=38000002 op=addi */
        cpu->pc = 0x80201B20u;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x2u);
        n_gpr_0 = v0;
    }
    n_80201B24: {
        /* @nimbus pc=80201B24 word=98050000 op=stb */
        cpu->pc = 0x80201B24u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_80201B28: {
        /* @nimbus pc=80201B28 word=480002F0 op=b */
        cpu->pc = 0x80201B28u;
        goto n_80201E18;
    }
    n_80201B2C: {
        /* @nimbus pc=80201B2C word=39230080 op=addi */
        cpu->pc = 0x80201B2Cu;
        n_downcount -= 21;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x80u);
        n_gpr_9 = v1;
    }
    n_80201B30: {
        /* @nimbus pc=80201B30 word=C0030080 op=lfs */
        cpu->pc = 0x80201B30u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x80u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201B34: {
        /* @nimbus pc=80201B34 word=C1890008 op=lfs */
        cpu->pc = 0x80201B34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201B38: {
        /* @nimbus pc=80201B38 word=C1A90004 op=lfs */
        cpu->pc = 0x80201B38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201B3C: {
        /* @nimbus pc=80201B3C word=C1240004 op=lfs */
        cpu->pc = 0x80201B3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80201B40: {
        /* @nimbus pc=80201B40 word=C1440008 op=lfs */
        cpu->pc = 0x80201B40u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80201B44: {
        /* @nimbus pc=80201B44 word=C1040000 op=lfs */
        cpu->pc = 0x80201B44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_8 = v4;
        n_ps1_8 = v4;
        cpu->ps1[8] = n_ps1_8;
    }
    n_80201B48: {
        /* @nimbus pc=80201B48 word=EDA90372 op=fmuls */
        cpu->pc = 0x80201B48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[10] = n_fpr_10;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[10] = n_fpr_10;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0x9u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201B4C: {
        /* @nimbus pc=80201B4C word=ED8A0332 op=fmuls */
        cpu->pc = 0x80201B4Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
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
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[8] = n_fpr_8;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xAu, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_8 = cpu->fpr[8];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[8] = n_fpr_8;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xAu, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_8 = cpu->fpr[8];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xAu, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_8 = cpu->fpr[8];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201B50: {
        /* @nimbus pc=80201B50 word=D1A1000C op=stfs */
        cpu->pc = 0x80201B50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201B54: {
        /* @nimbus pc=80201B54 word=EC080032 op=fmuls */
        cpu->pc = 0x80201B54u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_8);
            cpu->fpr[8] = n_fpr_8;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[8] = n_fpr_8;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201B58: {
        /* @nimbus pc=80201B58 word=D1810010 op=stfs */
        cpu->pc = 0x80201B58u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201B5C: {
        /* @nimbus pc=80201B5C word=D0010008 op=stfs */
        cpu->pc = 0x80201B5Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201B60: {
        /* @nimbus pc=80201B60 word=C1AB0004 op=lfs */
        cpu->pc = 0x80201B60u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201B64: {
        /* @nimbus pc=80201B64 word=C18B0008 op=lfs */
        cpu->pc = 0x80201B64u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201B68: {
        /* @nimbus pc=80201B68 word=EC00682A op=fadds */
        cpu->pc = 0x80201B68u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201B6C: {
        /* @nimbus pc=80201B6C word=C163008C op=lfs */
        cpu->pc = 0x80201B6Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x8Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201B70: {
        /* @nimbus pc=80201B70 word=EC00602A op=fadds */
        cpu->pc = 0x80201B70u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80201B74: {
        /* @nimbus pc=80201B74 word=EDA0582A op=fadds */
        cpu->pc = 0x80201B74u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201B78: {
        /* @nimbus pc=80201B78 word=FC0D3800 op=fcmpu */
        cpu->pc = 0x80201B78u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_6 = cpu->fpr[6];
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
    n_80201B7C: {
        /* @nimbus pc=80201B7C word=418104A4 op=bc */
        cpu->pc = 0x80201B7Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80202020;
        }
    }
    n_80201B80: {
        /* @nimbus pc=80201B80 word=FC0D3000 op=fcmpu */
        cpu->pc = 0x80201B80u;
        n_downcount -= 3;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_6;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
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
    n_80201B84: {
        /* @nimbus pc=80201B84 word=4C620382 op=cror */
        cpu->pc = 0x80201B84u;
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
    n_80201B88: {
        /* @nimbus pc=80201B88 word=41830028 op=bc */
        cpu->pc = 0x80201B88u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201BB0;
        }
    }
    n_80201B8C: {
        /* @nimbus pc=80201B8C word=3D208034 op=addis */
        cpu->pc = 0x80201B8Cu;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80201B90: {
        /* @nimbus pc=80201B90 word=C0095BBC op=lfs */
        cpu->pc = 0x80201B90u;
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
        const u32 v2 = (v1 + 0x5BBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201B94: {
        /* @nimbus pc=80201B94 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x80201B94u;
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
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_80201B98: {
        /* @nimbus pc=80201B98 word=4C620382 op=cror */
        cpu->pc = 0x80201B98u;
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
    n_80201B9C: {
        /* @nimbus pc=80201B9C word=41830008 op=bc */
        cpu->pc = 0x80201B9Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201BA4;
        }
    }
    n_80201BA0: {
        /* @nimbus pc=80201BA0 word=39400000 op=addi */
        cpu->pc = 0x80201BA0u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_80201BA4: {
        /* @nimbus pc=80201BA4 word=38000001 op=addi */
        cpu->pc = 0x80201BA4u;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_80201BA8: {
        /* @nimbus pc=80201BA8 word=98050000 op=stb */
        cpu->pc = 0x80201BA8u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_80201BAC: {
        /* @nimbus pc=80201BAC word=480002D8 op=b */
        cpu->pc = 0x80201BACu;
        goto n_80201E84;
    }
    n_80201BB0: {
        /* @nimbus pc=80201BB0 word=392300A0 op=addi */
        cpu->pc = 0x80201BB0u;
        n_downcount -= 18;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xA0u);
        n_gpr_9 = v1;
    }
    n_80201BB4: {
        /* @nimbus pc=80201BB4 word=C00300A0 op=lfs */
        cpu->pc = 0x80201BB4u;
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
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xA0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201BB8: {
        /* @nimbus pc=80201BB8 word=C1A90008 op=lfs */
        cpu->pc = 0x80201BB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201BBC: {
        /* @nimbus pc=80201BBC word=C1890004 op=lfs */
        cpu->pc = 0x80201BBCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201BC0: {
        /* @nimbus pc=80201BC0 word=EC080032 op=fmuls */
        cpu->pc = 0x80201BC0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_8);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201BC4: {
        /* @nimbus pc=80201BC4 word=EDAA0372 op=fmuls */
        cpu->pc = 0x80201BC4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_10);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[12] = n_fpr_12;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201BC8: {
        /* @nimbus pc=80201BC8 word=D0010008 op=stfs */
        cpu->pc = 0x80201BC8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201BCC: {
        /* @nimbus pc=80201BCC word=ED890332 op=fmuls */
        cpu->pc = 0x80201BCCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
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
                    cpu->fpr[13] = n_fpr_13;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[13] = n_fpr_13;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201BD0: {
        /* @nimbus pc=80201BD0 word=D1A10010 op=stfs */
        cpu->pc = 0x80201BD0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201BD4: {
        /* @nimbus pc=80201BD4 word=D181000C op=stfs */
        cpu->pc = 0x80201BD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201BD8: {
        /* @nimbus pc=80201BD8 word=C1AB0004 op=lfs */
        cpu->pc = 0x80201BD8u;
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
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201BDC: {
        /* @nimbus pc=80201BDC word=C18B0008 op=lfs */
        cpu->pc = 0x80201BDCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201BE0: {
        /* @nimbus pc=80201BE0 word=EC00682A op=fadds */
        cpu->pc = 0x80201BE0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201BE4: {
        /* @nimbus pc=80201BE4 word=C16300AC op=lfs */
        cpu->pc = 0x80201BE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xACu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201BE8: {
        /* @nimbus pc=80201BE8 word=EC00602A op=fadds */
        cpu->pc = 0x80201BE8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[11] = n_fpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80201BEC: {
        /* @nimbus pc=80201BEC word=EDA0582A op=fadds */
        cpu->pc = 0x80201BECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201BF0: {
        /* @nimbus pc=80201BF0 word=FC0D3800 op=fcmpu */
        cpu->pc = 0x80201BF0u;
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
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_6 = cpu->fpr[6];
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
    n_80201BF4: {
        /* @nimbus pc=80201BF4 word=4181042C op=bc */
        cpu->pc = 0x80201BF4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80202020;
        }
    }
    n_80201BF8: {
        /* @nimbus pc=80201BF8 word=FC0D3000 op=fcmpu */
        cpu->pc = 0x80201BF8u;
        n_downcount -= 3;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_6;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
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
    n_80201BFC: {
        /* @nimbus pc=80201BFC word=4C620382 op=cror */
        cpu->pc = 0x80201BFCu;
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
    n_80201C00: {
        /* @nimbus pc=80201C00 word=41830028 op=bc */
        cpu->pc = 0x80201C00u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201C28;
        }
    }
    n_80201C04: {
        /* @nimbus pc=80201C04 word=3D208034 op=addis */
        cpu->pc = 0x80201C04u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80201C08: {
        /* @nimbus pc=80201C08 word=C0095BBC op=lfs */
        cpu->pc = 0x80201C08u;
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
        const u32 v2 = (v1 + 0x5BBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201C0C: {
        /* @nimbus pc=80201C0C word=FC0D0000 op=fcmpu */
        cpu->pc = 0x80201C0Cu;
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
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_80201C10: {
        /* @nimbus pc=80201C10 word=4C620382 op=cror */
        cpu->pc = 0x80201C10u;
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
    n_80201C14: {
        /* @nimbus pc=80201C14 word=41830008 op=bc */
        cpu->pc = 0x80201C14u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201C1C;
        }
    }
    n_80201C18: {
        /* @nimbus pc=80201C18 word=39400000 op=addi */
        cpu->pc = 0x80201C18u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_80201C1C: {
        /* @nimbus pc=80201C1C word=38000003 op=addi */
        cpu->pc = 0x80201C1Cu;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x3u);
        n_gpr_0 = v0;
    }
    n_80201C20: {
        /* @nimbus pc=80201C20 word=98050000 op=stb */
        cpu->pc = 0x80201C20u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_80201C24: {
        /* @nimbus pc=80201C24 word=480002CC op=b */
        cpu->pc = 0x80201C24u;
        goto n_80201EF0;
    }
    n_80201C28: {
        /* @nimbus pc=80201C28 word=392300B0 op=addi */
        cpu->pc = 0x80201C28u;
        n_downcount -= 18;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xB0u);
        n_gpr_9 = v1;
    }
    n_80201C2C: {
        /* @nimbus pc=80201C2C word=C00300B0 op=lfs */
        cpu->pc = 0x80201C2Cu;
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
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xB0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201C30: {
        /* @nimbus pc=80201C30 word=C1A90008 op=lfs */
        cpu->pc = 0x80201C30u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201C34: {
        /* @nimbus pc=80201C34 word=C1890004 op=lfs */
        cpu->pc = 0x80201C34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201C38: {
        /* @nimbus pc=80201C38 word=EC080032 op=fmuls */
        cpu->pc = 0x80201C38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_8);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201C3C: {
        /* @nimbus pc=80201C3C word=EDAA0372 op=fmuls */
        cpu->pc = 0x80201C3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_10);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[12] = n_fpr_12;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201C40: {
        /* @nimbus pc=80201C40 word=D0010008 op=stfs */
        cpu->pc = 0x80201C40u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201C44: {
        /* @nimbus pc=80201C44 word=ED890332 op=fmuls */
        cpu->pc = 0x80201C44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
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
                    cpu->fpr[13] = n_fpr_13;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[13] = n_fpr_13;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201C48: {
        /* @nimbus pc=80201C48 word=D1A10010 op=stfs */
        cpu->pc = 0x80201C48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201C4C: {
        /* @nimbus pc=80201C4C word=D181000C op=stfs */
        cpu->pc = 0x80201C4Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201C50: {
        /* @nimbus pc=80201C50 word=C1AB0004 op=lfs */
        cpu->pc = 0x80201C50u;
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
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201C54: {
        /* @nimbus pc=80201C54 word=C18B0008 op=lfs */
        cpu->pc = 0x80201C54u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201C58: {
        /* @nimbus pc=80201C58 word=EC00682A op=fadds */
        cpu->pc = 0x80201C58u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201C5C: {
        /* @nimbus pc=80201C5C word=C16300BC op=lfs */
        cpu->pc = 0x80201C5Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201C60: {
        /* @nimbus pc=80201C60 word=EC00602A op=fadds */
        cpu->pc = 0x80201C60u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[11] = n_fpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80201C64: {
        /* @nimbus pc=80201C64 word=EDA0582A op=fadds */
        cpu->pc = 0x80201C64u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201C68: {
        /* @nimbus pc=80201C68 word=FC0D3800 op=fcmpu */
        cpu->pc = 0x80201C68u;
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
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_6 = cpu->fpr[6];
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
    n_80201C6C: {
        /* @nimbus pc=80201C6C word=418103B4 op=bc */
        cpu->pc = 0x80201C6Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80202020;
        }
    }
    n_80201C70: {
        /* @nimbus pc=80201C70 word=FC0D3000 op=fcmpu */
        cpu->pc = 0x80201C70u;
        n_downcount -= 3;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_6;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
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
    n_80201C74: {
        /* @nimbus pc=80201C74 word=4C620382 op=cror */
        cpu->pc = 0x80201C74u;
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
    n_80201C78: {
        /* @nimbus pc=80201C78 word=41830028 op=bc */
        cpu->pc = 0x80201C78u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201CA0;
        }
    }
    n_80201C7C: {
        /* @nimbus pc=80201C7C word=3D208034 op=addis */
        cpu->pc = 0x80201C7Cu;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80201C80: {
        /* @nimbus pc=80201C80 word=C0095BBC op=lfs */
        cpu->pc = 0x80201C80u;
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
        const u32 v2 = (v1 + 0x5BBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201C84: {
        /* @nimbus pc=80201C84 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x80201C84u;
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
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_80201C88: {
        /* @nimbus pc=80201C88 word=4C620382 op=cror */
        cpu->pc = 0x80201C88u;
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
    n_80201C8C: {
        /* @nimbus pc=80201C8C word=41830008 op=bc */
        cpu->pc = 0x80201C8Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201C94;
        }
    }
    n_80201C90: {
        /* @nimbus pc=80201C90 word=39400000 op=addi */
        cpu->pc = 0x80201C90u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_80201C94: {
        /* @nimbus pc=80201C94 word=38000004 op=addi */
        cpu->pc = 0x80201C94u;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x4u);
        n_gpr_0 = v0;
    }
    n_80201C98: {
        /* @nimbus pc=80201C98 word=98050000 op=stb */
        cpu->pc = 0x80201C98u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_80201C9C: {
        /* @nimbus pc=80201C9C word=480002C0 op=b */
        cpu->pc = 0x80201C9Cu;
        goto n_80201F5C;
    }
    n_80201CA0: {
        /* @nimbus pc=80201CA0 word=392300C0 op=addi */
        cpu->pc = 0x80201CA0u;
        n_downcount -= 18;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xC0u);
        n_gpr_9 = v1;
    }
    n_80201CA4: {
        /* @nimbus pc=80201CA4 word=C00300C0 op=lfs */
        cpu->pc = 0x80201CA4u;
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
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201CA8: {
        /* @nimbus pc=80201CA8 word=C1A90008 op=lfs */
        cpu->pc = 0x80201CA8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201CAC: {
        /* @nimbus pc=80201CAC word=C1890004 op=lfs */
        cpu->pc = 0x80201CACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201CB0: {
        /* @nimbus pc=80201CB0 word=EC080032 op=fmuls */
        cpu->pc = 0x80201CB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_8);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201CB4: {
        /* @nimbus pc=80201CB4 word=EDAA0372 op=fmuls */
        cpu->pc = 0x80201CB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_10);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[12] = n_fpr_12;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201CB8: {
        /* @nimbus pc=80201CB8 word=D0010008 op=stfs */
        cpu->pc = 0x80201CB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201CBC: {
        /* @nimbus pc=80201CBC word=ED890332 op=fmuls */
        cpu->pc = 0x80201CBCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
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
                    cpu->fpr[13] = n_fpr_13;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[13] = n_fpr_13;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201CC0: {
        /* @nimbus pc=80201CC0 word=D1A10010 op=stfs */
        cpu->pc = 0x80201CC0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201CC4: {
        /* @nimbus pc=80201CC4 word=D181000C op=stfs */
        cpu->pc = 0x80201CC4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201CC8: {
        /* @nimbus pc=80201CC8 word=C1AB0004 op=lfs */
        cpu->pc = 0x80201CC8u;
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
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201CCC: {
        /* @nimbus pc=80201CCC word=C18B0008 op=lfs */
        cpu->pc = 0x80201CCCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201CD0: {
        /* @nimbus pc=80201CD0 word=EC00682A op=fadds */
        cpu->pc = 0x80201CD0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201CD4: {
        /* @nimbus pc=80201CD4 word=C16300CC op=lfs */
        cpu->pc = 0x80201CD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xCCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201CD8: {
        /* @nimbus pc=80201CD8 word=EC00602A op=fadds */
        cpu->pc = 0x80201CD8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[11] = n_fpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80201CDC: {
        /* @nimbus pc=80201CDC word=EDA0582A op=fadds */
        cpu->pc = 0x80201CDCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201CE0: {
        /* @nimbus pc=80201CE0 word=FC0D3800 op=fcmpu */
        cpu->pc = 0x80201CE0u;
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
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_6 = cpu->fpr[6];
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
    n_80201CE4: {
        /* @nimbus pc=80201CE4 word=4181033C op=bc */
        cpu->pc = 0x80201CE4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80202020;
        }
    }
    n_80201CE8: {
        /* @nimbus pc=80201CE8 word=FC0D3000 op=fcmpu */
        cpu->pc = 0x80201CE8u;
        n_downcount -= 3;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_6;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_7 = cpu->fpr[7];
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
    n_80201CEC: {
        /* @nimbus pc=80201CEC word=4C620382 op=cror */
        cpu->pc = 0x80201CECu;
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
    n_80201CF0: {
        /* @nimbus pc=80201CF0 word=41830028 op=bc */
        cpu->pc = 0x80201CF0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201D18;
        }
    }
    n_80201CF4: {
        /* @nimbus pc=80201CF4 word=3D208034 op=addis */
        cpu->pc = 0x80201CF4u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80201CF8: {
        /* @nimbus pc=80201CF8 word=C0095BBC op=lfs */
        cpu->pc = 0x80201CF8u;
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
        const u32 v2 = (v1 + 0x5BBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201CFC: {
        /* @nimbus pc=80201CFC word=FC0D0000 op=fcmpu */
        cpu->pc = 0x80201CFCu;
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
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_80201D00: {
        /* @nimbus pc=80201D00 word=4C620382 op=cror */
        cpu->pc = 0x80201D00u;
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
    n_80201D04: {
        /* @nimbus pc=80201D04 word=41830008 op=bc */
        cpu->pc = 0x80201D04u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201D0C;
        }
    }
    n_80201D08: {
        /* @nimbus pc=80201D08 word=39400000 op=addi */
        cpu->pc = 0x80201D08u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_80201D0C: {
        /* @nimbus pc=80201D0C word=38000005 op=addi */
        cpu->pc = 0x80201D0Cu;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x5u);
        n_gpr_0 = v0;
    }
    n_80201D10: {
        /* @nimbus pc=80201D10 word=98050000 op=stb */
        cpu->pc = 0x80201D10u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_80201D14: {
        /* @nimbus pc=80201D14 word=480002B4 op=b */
        cpu->pc = 0x80201D14u;
        goto n_80201FC8;
    }
    n_80201D18: {
        /* @nimbus pc=80201D18 word=392300D0 op=addi */
        cpu->pc = 0x80201D18u;
        n_downcount -= 18;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xD0u);
        n_gpr_9 = v1;
    }
    n_80201D1C: {
        /* @nimbus pc=80201D1C word=C00300D0 op=lfs */
        cpu->pc = 0x80201D1Cu;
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
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xD0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201D20: {
        /* @nimbus pc=80201D20 word=C1A90008 op=lfs */
        cpu->pc = 0x80201D20u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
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
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201D24: {
        /* @nimbus pc=80201D24 word=C1890004 op=lfs */
        cpu->pc = 0x80201D24u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201D28: {
        /* @nimbus pc=80201D28 word=EC080032 op=fmuls */
        cpu->pc = 0x80201D28u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_8);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[12] = n_fpr_12;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_10 = cpu->fpr[10];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->fpr[13] = n_fpr_13;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_10 = cpu->fpr[10];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x8u, 0x0u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_10 = cpu->fpr[10];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201D2C: {
        /* @nimbus pc=80201D2C word=EDAA0372 op=fmuls */
        cpu->pc = 0x80201D2Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_10);
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0xDu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[12] = n_fpr_12;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xAu, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201D30: {
        /* @nimbus pc=80201D30 word=D0010008 op=stfs */
        cpu->pc = 0x80201D30u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201D34: {
        /* @nimbus pc=80201D34 word=ED890332 op=fmuls */
        cpu->pc = 0x80201D34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_9);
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
                    cpu->fpr[13] = n_fpr_13;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0xCu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[13] = n_fpr_13;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0x9u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201D38: {
        /* @nimbus pc=80201D38 word=D1A10010 op=stfs */
        cpu->pc = 0x80201D38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201D3C: {
        /* @nimbus pc=80201D3C word=D181000C op=stfs */
        cpu->pc = 0x80201D3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201D40: {
        /* @nimbus pc=80201D40 word=C1AB0004 op=lfs */
        cpu->pc = 0x80201D40u;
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
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201D44: {
        /* @nimbus pc=80201D44 word=C18B0008 op=lfs */
        cpu->pc = 0x80201D44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201D48: {
        /* @nimbus pc=80201D48 word=EC00682A op=fadds */
        cpu->pc = 0x80201D48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201D4C: {
        /* @nimbus pc=80201D4C word=C16300DC op=lfs */
        cpu->pc = 0x80201D4Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xDCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201D50: {
        /* @nimbus pc=80201D50 word=EC00602A op=fadds */
        cpu->pc = 0x80201D50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[11] = n_fpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80201D54: {
        /* @nimbus pc=80201D54 word=EDA0582A op=fadds */
        cpu->pc = 0x80201D54u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201D58: {
        /* @nimbus pc=80201D58 word=FC0D3800 op=fcmpu */
        cpu->pc = 0x80201D58u;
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
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
        n_fpr_6 = cpu->fpr[6];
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
    n_80201D5C: {
        /* @nimbus pc=80201D5C word=418102C4 op=bc */
        cpu->pc = 0x80201D5Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80202020;
        }
    }
    n_80201D60: {
        /* @nimbus pc=80201D60 word=FC0D3000 op=fcmpu */
        cpu->pc = 0x80201D60u;
        n_downcount -= 3;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_6;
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
    n_80201D64: {
        /* @nimbus pc=80201D64 word=4C620382 op=cror */
        cpu->pc = 0x80201D64u;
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
    n_80201D68: {
        /* @nimbus pc=80201D68 word=41830028 op=bc */
        cpu->pc = 0x80201D68u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201D90;
        }
    }
    n_80201D6C: {
        /* @nimbus pc=80201D6C word=3D208034 op=addis */
        cpu->pc = 0x80201D6Cu;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80201D70: {
        /* @nimbus pc=80201D70 word=C0095BBC op=lfs */
        cpu->pc = 0x80201D70u;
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
        const u32 v2 = (v1 + 0x5BBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201D74: {
        /* @nimbus pc=80201D74 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x80201D74u;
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
        const f64 v1 = n_fpr_13;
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
    n_80201D78: {
        /* @nimbus pc=80201D78 word=4C620382 op=cror */
        cpu->pc = 0x80201D78u;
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
    n_80201D7C: {
        /* @nimbus pc=80201D7C word=41830008 op=bc */
        cpu->pc = 0x80201D7Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201D84;
        }
    }
    n_80201D80: {
        /* @nimbus pc=80201D80 word=39400000 op=addi */
        cpu->pc = 0x80201D80u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_80201D84: {
        /* @nimbus pc=80201D84 word=38000006 op=addi */
        cpu->pc = 0x80201D84u;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x6u);
        n_gpr_0 = v0;
    }
    n_80201D88: {
        /* @nimbus pc=80201D88 word=98050000 op=stb */
        cpu->pc = 0x80201D88u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_80201D8C: {
        /* @nimbus pc=80201D8C word=480002D0 op=b */
        cpu->pc = 0x80201D8Cu;
        goto n_8020205C;
    }
    n_80201D90: {
        /* @nimbus pc=80201D90 word=38000000 op=addi */
        cpu->pc = 0x80201D90u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_80201D94: {
        /* @nimbus pc=80201D94 word=38600001 op=addi */
        cpu->pc = 0x80201D94u;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80201D98: {
        /* @nimbus pc=80201D98 word=98050000 op=stb */
        cpu->pc = 0x80201D98u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 1u, (u64)(v2))) return;
    }
    n_80201D9C: {
        /* @nimbus pc=80201D9C word=480002D0 op=b */
        cpu->pc = 0x80201D9Cu;
        goto n_8020206C;
    }
    n_80201DA0: {
        /* @nimbus pc=80201DA0 word=880301CC op=lbz */
        cpu->pc = 0x80201DA0u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x1CCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 1u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80201DA4: {
        /* @nimbus pc=80201DA4 word=2C000000 op=cmpi */
        cpu->pc = 0x80201DA4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80201DA8: {
        /* @nimbus pc=80201DA8 word=40820070 op=bc */
        cpu->pc = 0x80201DA8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80201E18;
        }
    }
    n_80201DAC: {
        /* @nimbus pc=80201DAC word=39230090 op=addi */
        cpu->pc = 0x80201DACu;
        n_downcount -= 21;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x90u);
        n_gpr_9 = v1;
    }
    n_80201DB0: {
        /* @nimbus pc=80201DB0 word=C1630090 op=lfs */
        cpu->pc = 0x80201DB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x90u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201DB4: {
        /* @nimbus pc=80201DB4 word=C1290008 op=lfs */
        cpu->pc = 0x80201DB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80201DB8: {
        /* @nimbus pc=80201DB8 word=C1490004 op=lfs */
        cpu->pc = 0x80201DB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80201DBC: {
        /* @nimbus pc=80201DBC word=C1A40004 op=lfs */
        cpu->pc = 0x80201DBCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201DC0: {
        /* @nimbus pc=80201DC0 word=C1840008 op=lfs */
        cpu->pc = 0x80201DC0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201DC4: {
        /* @nimbus pc=80201DC4 word=C0040000 op=lfs */
        cpu->pc = 0x80201DC4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201DC8: {
        /* @nimbus pc=80201DC8 word=EDAD02B2 op=fmuls */
        cpu->pc = 0x80201DC8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201DCC: {
        /* @nimbus pc=80201DCC word=ED8C0272 op=fmuls */
        cpu->pc = 0x80201DCCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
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
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201DD0: {
        /* @nimbus pc=80201DD0 word=D1A1000C op=stfs */
        cpu->pc = 0x80201DD0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201DD4: {
        /* @nimbus pc=80201DD4 word=EC0002F2 op=fmuls */
        cpu->pc = 0x80201DD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201DD8: {
        /* @nimbus pc=80201DD8 word=D1810010 op=stfs */
        cpu->pc = 0x80201DD8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201DDC: {
        /* @nimbus pc=80201DDC word=D0010008 op=stfs */
        cpu->pc = 0x80201DDCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201DE0: {
        /* @nimbus pc=80201DE0 word=C1AB0004 op=lfs */
        cpu->pc = 0x80201DE0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201DE4: {
        /* @nimbus pc=80201DE4 word=C18B0008 op=lfs */
        cpu->pc = 0x80201DE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201DE8: {
        /* @nimbus pc=80201DE8 word=EC00682A op=fadds */
        cpu->pc = 0x80201DE8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201DEC: {
        /* @nimbus pc=80201DEC word=C163009C op=lfs */
        cpu->pc = 0x80201DECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x9Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201DF0: {
        /* @nimbus pc=80201DF0 word=EC00602A op=fadds */
        cpu->pc = 0x80201DF0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80201DF4: {
        /* @nimbus pc=80201DF4 word=EDA0582A op=fadds */
        cpu->pc = 0x80201DF4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201DF8: {
        /* @nimbus pc=80201DF8 word=FC0D3800 op=fcmpu */
        cpu->pc = 0x80201DF8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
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
    n_80201DFC: {
        /* @nimbus pc=80201DFC word=41810224 op=bc */
        cpu->pc = 0x80201DFCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80202020;
        }
    }
    n_80201E00: {
        /* @nimbus pc=80201E00 word=3D208034 op=addis */
        cpu->pc = 0x80201E00u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80201E04: {
        /* @nimbus pc=80201E04 word=C0095BBC op=lfs */
        cpu->pc = 0x80201E04u;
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
        const u32 v2 = (v1 + 0x5BBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201E08: {
        /* @nimbus pc=80201E08 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x80201E08u;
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
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_80201E0C: {
        /* @nimbus pc=80201E0C word=4C620382 op=cror */
        cpu->pc = 0x80201E0Cu;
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
    n_80201E10: {
        /* @nimbus pc=80201E10 word=41830008 op=bc */
        cpu->pc = 0x80201E10u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201E18;
        }
    }
    n_80201E14: {
        /* @nimbus pc=80201E14 word=39400000 op=addi */
        cpu->pc = 0x80201E14u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_80201E18: {
        /* @nimbus pc=80201E18 word=39230080 op=addi */
        cpu->pc = 0x80201E18u;
        n_downcount -= 21;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0x80u);
        n_gpr_9 = v1;
    }
    n_80201E1C: {
        /* @nimbus pc=80201E1C word=C1630080 op=lfs */
        cpu->pc = 0x80201E1Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x80u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201E20: {
        /* @nimbus pc=80201E20 word=C1290008 op=lfs */
        cpu->pc = 0x80201E20u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80201E24: {
        /* @nimbus pc=80201E24 word=C1490004 op=lfs */
        cpu->pc = 0x80201E24u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80201E28: {
        /* @nimbus pc=80201E28 word=C1A40004 op=lfs */
        cpu->pc = 0x80201E28u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201E2C: {
        /* @nimbus pc=80201E2C word=C1840008 op=lfs */
        cpu->pc = 0x80201E2Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201E30: {
        /* @nimbus pc=80201E30 word=C0040000 op=lfs */
        cpu->pc = 0x80201E30u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201E34: {
        /* @nimbus pc=80201E34 word=EDAD02B2 op=fmuls */
        cpu->pc = 0x80201E34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201E38: {
        /* @nimbus pc=80201E38 word=ED8C0272 op=fmuls */
        cpu->pc = 0x80201E38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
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
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201E3C: {
        /* @nimbus pc=80201E3C word=D1A1000C op=stfs */
        cpu->pc = 0x80201E3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201E40: {
        /* @nimbus pc=80201E40 word=EC0002F2 op=fmuls */
        cpu->pc = 0x80201E40u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[7] = n_fpr_7;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[1] = n_gpr_1;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->gpr[11] = n_gpr_11;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201E44: {
        /* @nimbus pc=80201E44 word=D1810010 op=stfs */
        cpu->pc = 0x80201E44u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201E48: {
        /* @nimbus pc=80201E48 word=D0010008 op=stfs */
        cpu->pc = 0x80201E48u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201E4C: {
        /* @nimbus pc=80201E4C word=C1AB0004 op=lfs */
        cpu->pc = 0x80201E4Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201E50: {
        /* @nimbus pc=80201E50 word=C18B0008 op=lfs */
        cpu->pc = 0x80201E50u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201E54: {
        /* @nimbus pc=80201E54 word=EC00682A op=fadds */
        cpu->pc = 0x80201E54u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201E58: {
        /* @nimbus pc=80201E58 word=C163008C op=lfs */
        cpu->pc = 0x80201E58u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0x8Cu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201E5C: {
        /* @nimbus pc=80201E5C word=EC00602A op=fadds */
        cpu->pc = 0x80201E5Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80201E60: {
        /* @nimbus pc=80201E60 word=EDA0582A op=fadds */
        cpu->pc = 0x80201E60u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->fpr[7] = n_fpr_7;
                cpu->gpr[1] = n_gpr_1;
                cpu->gpr[10] = n_gpr_10;
                cpu->gpr[11] = n_gpr_11;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201E64: {
        /* @nimbus pc=80201E64 word=FC0D3800 op=fcmpu */
        cpu->pc = 0x80201E64u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[1] = n_gpr_1;
            cpu->gpr[10] = n_gpr_10;
            cpu->gpr[11] = n_gpr_11;
            cpu->fpr[7] = n_fpr_7;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->fpr[7] = n_fpr_7;
        cpu->gpr[1] = n_gpr_1;
        cpu->gpr[10] = n_gpr_10;
        cpu->gpr[11] = n_gpr_11;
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
    n_80201E68: {
        /* @nimbus pc=80201E68 word=418101B8 op=bc */
        cpu->pc = 0x80201E68u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80202020;
        }
    }
    n_80201E6C: {
        /* @nimbus pc=80201E6C word=3D208034 op=addis */
        cpu->pc = 0x80201E6Cu;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80201E70: {
        /* @nimbus pc=80201E70 word=C0095BBC op=lfs */
        cpu->pc = 0x80201E70u;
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
        const u32 v2 = (v1 + 0x5BBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201E74: {
        /* @nimbus pc=80201E74 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x80201E74u;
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
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_80201E78: {
        /* @nimbus pc=80201E78 word=4C620382 op=cror */
        cpu->pc = 0x80201E78u;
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
    n_80201E7C: {
        /* @nimbus pc=80201E7C word=41830008 op=bc */
        cpu->pc = 0x80201E7Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201E84;
        }
    }
    n_80201E80: {
        /* @nimbus pc=80201E80 word=39400000 op=addi */
        cpu->pc = 0x80201E80u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_80201E84: {
        /* @nimbus pc=80201E84 word=392300A0 op=addi */
        cpu->pc = 0x80201E84u;
        n_downcount -= 21;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xA0u);
        n_gpr_9 = v1;
    }
    n_80201E88: {
        /* @nimbus pc=80201E88 word=C16300A0 op=lfs */
        cpu->pc = 0x80201E88u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xA0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201E8C: {
        /* @nimbus pc=80201E8C word=C1290008 op=lfs */
        cpu->pc = 0x80201E8Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80201E90: {
        /* @nimbus pc=80201E90 word=C1490004 op=lfs */
        cpu->pc = 0x80201E90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80201E94: {
        /* @nimbus pc=80201E94 word=C1A40004 op=lfs */
        cpu->pc = 0x80201E94u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201E98: {
        /* @nimbus pc=80201E98 word=C1840008 op=lfs */
        cpu->pc = 0x80201E98u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201E9C: {
        /* @nimbus pc=80201E9C word=C0040000 op=lfs */
        cpu->pc = 0x80201E9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201EA0: {
        /* @nimbus pc=80201EA0 word=EDAD02B2 op=fmuls */
        cpu->pc = 0x80201EA0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201EA4: {
        /* @nimbus pc=80201EA4 word=ED8C0272 op=fmuls */
        cpu->pc = 0x80201EA4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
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
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201EA8: {
        /* @nimbus pc=80201EA8 word=D1A1000C op=stfs */
        cpu->pc = 0x80201EA8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201EAC: {
        /* @nimbus pc=80201EAC word=EC0002F2 op=fmuls */
        cpu->pc = 0x80201EACu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201EB0: {
        /* @nimbus pc=80201EB0 word=D1810010 op=stfs */
        cpu->pc = 0x80201EB0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201EB4: {
        /* @nimbus pc=80201EB4 word=D0010008 op=stfs */
        cpu->pc = 0x80201EB4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201EB8: {
        /* @nimbus pc=80201EB8 word=C1AB0004 op=lfs */
        cpu->pc = 0x80201EB8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201EBC: {
        /* @nimbus pc=80201EBC word=C18B0008 op=lfs */
        cpu->pc = 0x80201EBCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201EC0: {
        /* @nimbus pc=80201EC0 word=EC00682A op=fadds */
        cpu->pc = 0x80201EC0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201EC4: {
        /* @nimbus pc=80201EC4 word=C16300AC op=lfs */
        cpu->pc = 0x80201EC4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xACu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201EC8: {
        /* @nimbus pc=80201EC8 word=EC00602A op=fadds */
        cpu->pc = 0x80201EC8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80201ECC: {
        /* @nimbus pc=80201ECC word=EDA0582A op=fadds */
        cpu->pc = 0x80201ECCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201ED0: {
        /* @nimbus pc=80201ED0 word=FC0D3800 op=fcmpu */
        cpu->pc = 0x80201ED0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->gpr[10] = n_gpr_10;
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
    n_80201ED4: {
        /* @nimbus pc=80201ED4 word=4181014C op=bc */
        cpu->pc = 0x80201ED4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80202020;
        }
    }
    n_80201ED8: {
        /* @nimbus pc=80201ED8 word=3D208034 op=addis */
        cpu->pc = 0x80201ED8u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80201EDC: {
        /* @nimbus pc=80201EDC word=C0095BBC op=lfs */
        cpu->pc = 0x80201EDCu;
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
        const u32 v2 = (v1 + 0x5BBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201EE0: {
        /* @nimbus pc=80201EE0 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x80201EE0u;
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
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_80201EE4: {
        /* @nimbus pc=80201EE4 word=4C620382 op=cror */
        cpu->pc = 0x80201EE4u;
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
    n_80201EE8: {
        /* @nimbus pc=80201EE8 word=41830008 op=bc */
        cpu->pc = 0x80201EE8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201EF0;
        }
    }
    n_80201EEC: {
        /* @nimbus pc=80201EEC word=39400000 op=addi */
        cpu->pc = 0x80201EECu;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_80201EF0: {
        /* @nimbus pc=80201EF0 word=392300B0 op=addi */
        cpu->pc = 0x80201EF0u;
        n_downcount -= 21;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xB0u);
        n_gpr_9 = v1;
    }
    n_80201EF4: {
        /* @nimbus pc=80201EF4 word=C16300B0 op=lfs */
        cpu->pc = 0x80201EF4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xB0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201EF8: {
        /* @nimbus pc=80201EF8 word=C1290008 op=lfs */
        cpu->pc = 0x80201EF8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80201EFC: {
        /* @nimbus pc=80201EFC word=C1490004 op=lfs */
        cpu->pc = 0x80201EFCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80201F00: {
        /* @nimbus pc=80201F00 word=C1A40004 op=lfs */
        cpu->pc = 0x80201F00u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201F04: {
        /* @nimbus pc=80201F04 word=C1840008 op=lfs */
        cpu->pc = 0x80201F04u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201F08: {
        /* @nimbus pc=80201F08 word=C0040000 op=lfs */
        cpu->pc = 0x80201F08u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201F0C: {
        /* @nimbus pc=80201F0C word=EDAD02B2 op=fmuls */
        cpu->pc = 0x80201F0Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201F10: {
        /* @nimbus pc=80201F10 word=ED8C0272 op=fmuls */
        cpu->pc = 0x80201F10u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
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
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201F14: {
        /* @nimbus pc=80201F14 word=D1A1000C op=stfs */
        cpu->pc = 0x80201F14u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201F18: {
        /* @nimbus pc=80201F18 word=EC0002F2 op=fmuls */
        cpu->pc = 0x80201F18u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201F1C: {
        /* @nimbus pc=80201F1C word=D1810010 op=stfs */
        cpu->pc = 0x80201F1Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201F20: {
        /* @nimbus pc=80201F20 word=D0010008 op=stfs */
        cpu->pc = 0x80201F20u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201F24: {
        /* @nimbus pc=80201F24 word=C1AB0004 op=lfs */
        cpu->pc = 0x80201F24u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201F28: {
        /* @nimbus pc=80201F28 word=C18B0008 op=lfs */
        cpu->pc = 0x80201F28u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201F2C: {
        /* @nimbus pc=80201F2C word=EC00682A op=fadds */
        cpu->pc = 0x80201F2Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201F30: {
        /* @nimbus pc=80201F30 word=C16300BC op=lfs */
        cpu->pc = 0x80201F30u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201F34: {
        /* @nimbus pc=80201F34 word=EC00602A op=fadds */
        cpu->pc = 0x80201F34u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80201F38: {
        /* @nimbus pc=80201F38 word=EDA0582A op=fadds */
        cpu->pc = 0x80201F38u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201F3C: {
        /* @nimbus pc=80201F3C word=FC0D3800 op=fcmpu */
        cpu->pc = 0x80201F3Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->gpr[10] = n_gpr_10;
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
    n_80201F40: {
        /* @nimbus pc=80201F40 word=418100E0 op=bc */
        cpu->pc = 0x80201F40u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80202020;
        }
    }
    n_80201F44: {
        /* @nimbus pc=80201F44 word=3D208034 op=addis */
        cpu->pc = 0x80201F44u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80201F48: {
        /* @nimbus pc=80201F48 word=C0095BBC op=lfs */
        cpu->pc = 0x80201F48u;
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
        const u32 v2 = (v1 + 0x5BBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201F4C: {
        /* @nimbus pc=80201F4C word=FC0D0000 op=fcmpu */
        cpu->pc = 0x80201F4Cu;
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
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_80201F50: {
        /* @nimbus pc=80201F50 word=4C620382 op=cror */
        cpu->pc = 0x80201F50u;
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
    n_80201F54: {
        /* @nimbus pc=80201F54 word=41830008 op=bc */
        cpu->pc = 0x80201F54u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201F5C;
        }
    }
    n_80201F58: {
        /* @nimbus pc=80201F58 word=39400000 op=addi */
        cpu->pc = 0x80201F58u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_80201F5C: {
        /* @nimbus pc=80201F5C word=392300C0 op=addi */
        cpu->pc = 0x80201F5Cu;
        n_downcount -= 21;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xC0u);
        n_gpr_9 = v1;
    }
    n_80201F60: {
        /* @nimbus pc=80201F60 word=C16300C0 op=lfs */
        cpu->pc = 0x80201F60u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xC0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201F64: {
        /* @nimbus pc=80201F64 word=C1290008 op=lfs */
        cpu->pc = 0x80201F64u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_9 = v4;
        n_ps1_9 = v4;
        cpu->ps1[9] = n_ps1_9;
    }
    n_80201F68: {
        /* @nimbus pc=80201F68 word=C1490004 op=lfs */
        cpu->pc = 0x80201F68u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80201F6C: {
        /* @nimbus pc=80201F6C word=C1A40004 op=lfs */
        cpu->pc = 0x80201F6Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201F70: {
        /* @nimbus pc=80201F70 word=C1840008 op=lfs */
        cpu->pc = 0x80201F70u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201F74: {
        /* @nimbus pc=80201F74 word=C0040000 op=lfs */
        cpu->pc = 0x80201F74u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201F78: {
        /* @nimbus pc=80201F78 word=EDAD02B2 op=fmuls */
        cpu->pc = 0x80201F78u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[9] = n_fpr_9;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_9 = cpu->fpr[9];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[9] = n_fpr_9;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_9 = cpu->fpr[9];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_9 = cpu->fpr[9];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201F7C: {
        /* @nimbus pc=80201F7C word=ED8C0272 op=fmuls */
        cpu->pc = 0x80201F7Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_9);
            cpu->fpr[9] = n_fpr_9;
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
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[9] = n_fpr_9;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0x9u);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201F80: {
        /* @nimbus pc=80201F80 word=D1A1000C op=stfs */
        cpu->pc = 0x80201F80u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201F84: {
        /* @nimbus pc=80201F84 word=EC0002F2 op=fmuls */
        cpu->pc = 0x80201F84u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201F88: {
        /* @nimbus pc=80201F88 word=D1810010 op=stfs */
        cpu->pc = 0x80201F88u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201F8C: {
        /* @nimbus pc=80201F8C word=D0010008 op=stfs */
        cpu->pc = 0x80201F8Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201F90: {
        /* @nimbus pc=80201F90 word=C1AB0004 op=lfs */
        cpu->pc = 0x80201F90u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201F94: {
        /* @nimbus pc=80201F94 word=C18B0008 op=lfs */
        cpu->pc = 0x80201F94u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201F98: {
        /* @nimbus pc=80201F98 word=EC00682A op=fadds */
        cpu->pc = 0x80201F98u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201F9C: {
        /* @nimbus pc=80201F9C word=C16300CC op=lfs */
        cpu->pc = 0x80201F9Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xCCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201FA0: {
        /* @nimbus pc=80201FA0 word=EC00602A op=fadds */
        cpu->pc = 0x80201FA0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80201FA4: {
        /* @nimbus pc=80201FA4 word=EDA0582A op=fadds */
        cpu->pc = 0x80201FA4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201FA8: {
        /* @nimbus pc=80201FA8 word=FC0D3800 op=fcmpu */
        cpu->pc = 0x80201FA8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->gpr[10] = n_gpr_10;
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
    n_80201FAC: {
        /* @nimbus pc=80201FAC word=41810074 op=bc */
        cpu->pc = 0x80201FACu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80202020;
        }
    }
    n_80201FB0: {
        /* @nimbus pc=80201FB0 word=3D208034 op=addis */
        cpu->pc = 0x80201FB0u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80201FB4: {
        /* @nimbus pc=80201FB4 word=C0095BBC op=lfs */
        cpu->pc = 0x80201FB4u;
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
        const u32 v2 = (v1 + 0x5BBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201FB8: {
        /* @nimbus pc=80201FB8 word=FC0D0000 op=fcmpu */
        cpu->pc = 0x80201FB8u;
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
        const f64 v1 = n_fpr_13;
        const f64 v2 = n_fpr_0;
        cpu->fpr[0] = n_fpr_0;
        cpu->downcount = n_downcount;
        nimbus_ppc_fcmp(cpu, 0x0u, v1, v2, 0x0u);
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
    n_80201FBC: {
        /* @nimbus pc=80201FBC word=4C620382 op=cror */
        cpu->pc = 0x80201FBCu;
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
    n_80201FC0: {
        /* @nimbus pc=80201FC0 word=41830008 op=bc */
        cpu->pc = 0x80201FC0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80201FC8;
        }
    }
    n_80201FC4: {
        /* @nimbus pc=80201FC4 word=39400000 op=addi */
        cpu->pc = 0x80201FC4u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_80201FC8: {
        /* @nimbus pc=80201FC8 word=392300D0 op=addi */
        cpu->pc = 0x80201FC8u;
        n_downcount -= 22;
        const u32 v0 = n_gpr_3;
        const u32 v1 = (v0 + 0xD0u);
        n_gpr_9 = v1;
    }
    n_80201FCC: {
        /* @nimbus pc=80201FCC word=C1840008 op=lfs */
        cpu->pc = 0x80201FCCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80201FD0: {
        /* @nimbus pc=80201FD0 word=C1A90008 op=lfs */
        cpu->pc = 0x80201FD0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 + 0x8u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201FD4: {
        /* @nimbus pc=80201FD4 word=C16300D0 op=lfs */
        cpu->pc = 0x80201FD4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xD0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_80201FD8: {
        /* @nimbus pc=80201FD8 word=ED8C0372 op=fmuls */
        cpu->pc = 0x80201FD8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_12 = v5;
                    n_ps1_12 = v5;
                    cpu->ps1[12] = n_ps1_12;
                } else {
                    cpu->fpr[11] = n_fpr_11;
                    cpu->gpr[9] = n_gpr_9;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xDu);
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                }
            } else {
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xDu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xCu, 0xCu, 0xDu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80201FDC: {
        /* @nimbus pc=80201FDC word=C1490004 op=lfs */
        cpu->pc = 0x80201FDCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[9] = n_gpr_9;
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_10 = v4;
        n_ps1_10 = v4;
        cpu->ps1[10] = n_ps1_10;
    }
    n_80201FE0: {
        /* @nimbus pc=80201FE0 word=C1A40004 op=lfs */
        cpu->pc = 0x80201FE0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80201FE4: {
        /* @nimbus pc=80201FE4 word=C0040000 op=lfs */
        cpu->pc = 0x80201FE4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v1 + 0x0u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_80201FE8: {
        /* @nimbus pc=80201FE8 word=EDAD02B2 op=fmuls */
        cpu->pc = 0x80201FE8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_10);
            cpu->fpr[10] = n_fpr_10;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_13 = v5;
                    n_ps1_13 = v5;
                    cpu->ps1[13] = n_ps1_13;
                } else {
                    cpu->fpr[0] = n_fpr_0;
                    cpu->fpr[11] = n_fpr_11;
                    cpu->fpr[12] = n_fpr_12;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_11 = cpu->fpr[11];
                    n_fpr_12 = cpu->fpr[12];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[0] = n_fpr_0;
                cpu->fpr[11] = n_fpr_11;
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
                n_fpr_12 = cpu->fpr[12];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[10] = n_fpr_10;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0xDu, 0xDu, 0xAu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
            n_fpr_12 = cpu->fpr[12];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201FEC: {
        /* @nimbus pc=80201FEC word=D1810010 op=stfs */
        cpu->pc = 0x80201FECu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x10u);
        const f64 v3 = n_fpr_12;
        cpu->fpr[12] = n_fpr_12;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201FF0: {
        /* @nimbus pc=80201FF0 word=EC0002F2 op=fmuls */
        cpu->pc = 0x80201FF0u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const u64 v3 = nimbus_f64_bits(v2);
            if ((((v3 & 0x7FF0000000000000ull) != 0x0ull) || ((v3 & 0xFFFFFFFFFFFFFull) == 0x0ull))) {
                const f64 v4 = (v1 * nimbus_multiplier25(v3));
                if (((nimbus_f64_bits(v4) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                    const f64 v5 = ((f64)(nimbus_round_single(cpu->fpscr, v4)));
                    n_fpr_0 = v5;
                    n_ps1_0 = v5;
                    cpu->ps1[0] = n_ps1_0;
                } else {
                    cpu->fpr[13] = n_fpr_13;
                    cpu->gpr[10] = n_gpr_10;
                    cpu->downcount = n_downcount;
                    nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                    n_fpr_0 = cpu->fpr[0];
                    n_fpr_7 = cpu->fpr[7];
                    n_fpr_13 = cpu->fpr[13];
                }
            } else {
                cpu->fpr[13] = n_fpr_13;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fmuls(cpu, 0x0u, 0x0u, 0xBu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80201FF4: {
        /* @nimbus pc=80201FF4 word=D1A1000C op=stfs */
        cpu->pc = 0x80201FF4u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0xCu);
        const f64 v3 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201FF8: {
        /* @nimbus pc=80201FF8 word=D0010008 op=stfs */
        cpu->pc = 0x80201FF8u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_1;
        const u32 v2 = (v1 + 0x8u);
        const f64 v3 = n_fpr_0;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v2, 4u, (u64)(nimbus_f32_bits_from_f64(v3)))) return;
    }
    n_80201FFC: {
        /* @nimbus pc=80201FFC word=C1AB0004 op=lfs */
        cpu->pc = 0x80201FFCu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_11;
        const u32 v2 = (v1 + 0x4u);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_13 = v4;
        n_ps1_13 = v4;
        cpu->ps1[13] = n_ps1_13;
    }
    n_80202000: {
        /* @nimbus pc=80202000 word=C18B0008 op=lfs */
        cpu->pc = 0x80202000u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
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
        n_fpr_12 = v4;
        n_ps1_12 = v4;
        cpu->ps1[12] = n_ps1_12;
    }
    n_80202004: {
        /* @nimbus pc=80202004 word=EC00682A op=fadds */
        cpu->pc = 0x80202004u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_13);
            cpu->fpr[13] = n_fpr_13;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[12] = n_fpr_12;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_12 = cpu->fpr[12];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->fpr[13] = n_fpr_13;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xDu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_12 = cpu->fpr[12];
        }
    }
    n_80202008: {
        /* @nimbus pc=80202008 word=C16300DC op=lfs */
        cpu->pc = 0x80202008u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v1 + 0xDCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_11 = v4;
        n_ps1_11 = v4;
        cpu->ps1[11] = n_ps1_11;
    }
    n_8020200C: {
        /* @nimbus pc=8020200C word=EC00602A op=fadds */
        cpu->pc = 0x8020200Cu;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_12);
            cpu->fpr[12] = n_fpr_12;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_0 = v4;
                n_ps1_0 = v4;
                cpu->ps1[0] = n_ps1_0;
            } else {
                cpu->fpr[11] = n_fpr_11;
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
                n_fpr_0 = cpu->fpr[0];
                n_fpr_7 = cpu->fpr[7];
                n_fpr_11 = cpu->fpr[11];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->fpr[12] = n_fpr_12;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0x0u, 0x0u, 0xCu);
            n_fpr_0 = cpu->fpr[0];
            n_fpr_7 = cpu->fpr[7];
            n_fpr_11 = cpu->fpr[11];
        }
    }
    n_80202010: {
        /* @nimbus pc=80202010 word=EDA0582A op=fadds */
        cpu->pc = 0x80202010u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->downcount = n_downcount;
            return;
        }
        if (nimbus_recomp_fast_fp()) {
            const f64 v1 = nimbus_recomp_fp_operand(n_fpr_0);
            cpu->fpr[0] = n_fpr_0;
            const f64 v2 = nimbus_recomp_fp_operand(n_fpr_11);
            cpu->fpr[11] = n_fpr_11;
            const f64 v3 = (v1 + v2);
            if (((nimbus_f64_bits(v3) & 0x7FF0000000000000ull) != 0x7FF0000000000000ull)) {
                const f64 v4 = ((f64)(nimbus_round_single(cpu->fpscr, v3)));
                n_fpr_13 = v4;
                n_ps1_13 = v4;
                cpu->ps1[13] = n_ps1_13;
            } else {
                cpu->gpr[10] = n_gpr_10;
                cpu->downcount = n_downcount;
                nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
                n_fpr_7 = cpu->fpr[7];
                n_fpr_13 = cpu->fpr[13];
            }
        } else {
            cpu->fpr[0] = n_fpr_0;
            cpu->fpr[11] = n_fpr_11;
            cpu->gpr[10] = n_gpr_10;
            cpu->downcount = n_downcount;
            nimbus_ppc_fadds(cpu, 0xDu, 0x0u, 0xBu);
            n_fpr_7 = cpu->fpr[7];
            n_fpr_13 = cpu->fpr[13];
        }
    }
    n_80202014: {
        /* @nimbus pc=80202014 word=FC0D3800 op=fcmpu */
        cpu->pc = 0x80202014u;
        if (!(cpu->msr & NIMBUS_MSR_FP)) {
            ((NimbusHandTx2 *)cpu)->failed = true;
            return;
        }
        const bool v0 = true;
        if ((!v0)) {
            cpu->gpr[10] = n_gpr_10;
            cpu->fpr[13] = n_fpr_13;
            cpu->downcount = n_downcount;
            return;
        }
        const f64 v1 = n_fpr_13;
        cpu->fpr[13] = n_fpr_13;
        const f64 v2 = n_fpr_7;
        cpu->gpr[10] = n_gpr_10;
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
    n_80202018: {
        /* @nimbus pc=80202018 word=4C620382 op=cror */
        cpu->pc = 0x80202018u;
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
    n_8020201C: {
        /* @nimbus pc=8020201C word=41830028 op=bc */
        cpu->pc = 0x8020201Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_80202044;
        }
    }
    n_80202020: {
        /* @nimbus pc=80202020 word=3D20803B op=addis */
        cpu->pc = 0x80202020u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x803B0000u);
        n_gpr_9 = v0;
    }
    n_80202024: {
        /* @nimbus pc=80202024 word=8169D7EC op=lwz */
        cpu->pc = 0x80202024u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0xFFFFD7ECu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_11 = v2;
    }
    n_80202028: {
        /* @nimbus pc=80202028 word=2C0B0000 op=cmpi */
        cpu->pc = 0x80202028u;
        const u32 v0 = n_gpr_11;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8020202C: {
        /* @nimbus pc=8020202C word=41820010 op=bc */
        cpu->pc = 0x8020202Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[11] = n_gpr_11;
            goto n_8020203C;
        }
    }
    n_80202030: {
        /* @nimbus pc=80202030 word=812B038C op=lwz */
        cpu->pc = 0x80202030u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_11;
        const u32 v1 = (v0 + 0x38Cu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80202034: {
        /* @nimbus pc=80202034 word=39290001 op=addi */
        cpu->pc = 0x80202034u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_9 = v1;
    }
    n_80202038: {
        /* @nimbus pc=80202038 word=912B038C op=stw */
        cpu->pc = 0x80202038u;
        const u32 v0 = n_gpr_11;
        cpu->gpr[11] = n_gpr_11;
        const u32 v1 = (v0 + 0x38Cu);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx2_write((NimbusHandTx2 *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8020203C: {
        /* @nimbus pc=8020203C word=38600000 op=addi */
        cpu->pc = 0x8020203Cu;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80202040: {
        /* @nimbus pc=80202040 word=4800002C op=b */
        cpu->pc = 0x80202040u;
        goto n_8020206C;
    }
    n_80202044: {
        /* @nimbus pc=80202044 word=3D208034 op=addis */
        cpu->pc = 0x80202044u;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_9 = v0;
    }
    n_80202048: {
        /* @nimbus pc=80202048 word=C0095BBC op=lfs */
        cpu->pc = 0x80202048u;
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
        const u32 v2 = (v1 + 0x5BBCu);
        u64 n_tx_v3;
        if (!nimbus_hand_tx2_read((NimbusHandTx2 *)cpu, v2, 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        const f64 v4 = nimbus_f64_from_f32_bits(v3);
        n_fpr_0 = v4;
        n_ps1_0 = v4;
        cpu->ps1[0] = n_ps1_0;
    }
    n_8020204C: {
        /* @nimbus pc=8020204C word=FC0D0000 op=fcmpu */
        cpu->pc = 0x8020204Cu;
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
        const f64 v1 = n_fpr_13;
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
    n_80202050: {
        /* @nimbus pc=80202050 word=4C620382 op=cror */
        cpu->pc = 0x80202050u;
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
    n_80202054: {
        /* @nimbus pc=80202054 word=41830008 op=bc */
        cpu->pc = 0x80202054u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        if ((true && (((v0 >> 0x1Cu) & 0x1u) == 0x1u))) {
            goto n_8020205C;
        }
    }
    n_80202058: {
        /* @nimbus pc=80202058 word=39400000 op=addi */
        cpu->pc = 0x80202058u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_10 = v0;
    }
    n_8020205C: {
        /* @nimbus pc=8020205C word=2C0A0000 op=cmpi */
        cpu->pc = 0x8020205Cu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_10;
        cpu->gpr[10] = n_gpr_10;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80202060: {
        /* @nimbus pc=80202060 word=38600002 op=addi */
        cpu->pc = 0x80202060u;
        const u32 v0 = (0x0u + 0x2u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80202064: {
        /* @nimbus pc=80202064 word=41820008 op=bc */
        cpu->pc = 0x80202064u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8020206C;
        }
    }
    n_80202068: {
        /* @nimbus pc=80202068 word=38600001 op=addi */
        cpu->pc = 0x80202068u;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_3 = v0;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8020206C: {
        /* @nimbus pc=8020206C word=38210018 op=addi */
        cpu->pc = 0x8020206Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x18u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_80202070: {
        /* @nimbus pc=80202070 word=4E800020 op=bclr */
        cpu->pc = 0x80202070u;
        const u32 v0 = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            cpu->downcount = n_downcount;
            return;
        }
    }
    cpu->pc = 0x80202074u;
    cpu->downcount = n_downcount;
    return;
}

void func_80201A20(NimbusCPU *cpu) {
    NimbusHandTx2 frame;
    if (cpu->pc != 0x80201A20u || !nimbus_hand_tx2_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_80201A20_base(cpu);
        return;
    }
    nimbus_hand_br_func_80201A20(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx2_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_80201A20_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx2_commit(cpu, &frame);
    if (frame.indirect) NIMBUS_TEST_INDIRECT(frame.indirect_target, frame.indirect_return);
}

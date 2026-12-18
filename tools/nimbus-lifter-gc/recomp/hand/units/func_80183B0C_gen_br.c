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

/* Nimbus 0.1.0; options 4551432a63c4d0feaa488e1146b9a3b749deb837b10db08b3226c5a38e2de731. Independently emitted from guest instructions. */
static void nimbus_hand_br_func_80183B0C(NimbusCPU *cpu) {
    u32 n_gpr_0 = cpu->gpr[0];
    u32 n_gpr_1 = cpu->gpr[1];
    u32 n_gpr_3 = cpu->gpr[3];
    u32 n_gpr_4 = cpu->gpr[4];
    u32 n_gpr_5 = cpu->gpr[5];
    u32 n_gpr_6 = cpu->gpr[6];
    u32 n_gpr_9 = cpu->gpr[9];
    u32 n_gpr_11 = cpu->gpr[11];
    u32 n_gpr_13 = cpu->gpr[13];
    u32 n_gpr_23 = cpu->gpr[23];
    u32 n_gpr_24 = cpu->gpr[24];
    u32 n_gpr_25 = cpu->gpr[25];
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
    u32 n_lr = cpu->lr;
    s64 n_downcount = cpu->downcount;
    bool n_cycle_80183D50 = false;
    bool n_cycle_80183F9C = false;
    bool n_cycle_80184070 = false;
    bool n_cycle_801841B0 = false;
    switch (cpu->pc) {
        case 0x80183B0Cu: goto n_80183B0C;
        case 0x80183B10u: goto n_80183B10;
        case 0x80183B14u: goto n_80183B14;
        case 0x80183B18u: goto n_80183B18;
        case 0x80183B1Cu: goto n_80183B1C;
        case 0x80183B20u: goto n_80183B20;
        case 0x80183B24u: goto n_80183B24;
        case 0x80183B28u: goto n_80183B28;
        case 0x80183B2Cu: goto n_80183B2C;
        case 0x80183B30u: goto n_80183B30;
        case 0x80183B34u: goto n_80183B34;
        case 0x80183B38u: goto n_80183B38;
        case 0x80183B3Cu: goto n_80183B3C;
        case 0x80183B40u: goto n_80183B40;
        case 0x80183B44u: goto n_80183B44;
        case 0x80183B48u: goto n_80183B48;
        case 0x80183B4Cu: goto n_80183B4C;
        case 0x80183B50u: goto n_80183B50;
        case 0x80183B54u: goto n_80183B54;
        case 0x80183B58u: goto n_80183B58;
        case 0x80183B5Cu: goto n_80183B5C;
        case 0x80183B60u: goto n_80183B60;
        case 0x80183B64u: goto n_80183B64;
        case 0x80183B68u: goto n_80183B68;
        case 0x80183B6Cu: goto n_80183B6C;
        case 0x80183B70u: goto n_80183B70;
        case 0x80183B74u: goto n_80183B74;
        case 0x80183B78u: goto n_80183B78;
        case 0x80183B7Cu: goto n_80183B7C;
        case 0x80183B80u: goto n_80183B80;
        case 0x80183B84u: goto n_80183B84;
        case 0x80183B88u: goto n_80183B88;
        case 0x80183B8Cu: goto n_80183B8C;
        case 0x80183B90u: goto n_80183B90;
        case 0x80183B94u: goto n_80183B94;
        case 0x80183B98u: goto n_80183B98;
        case 0x80183B9Cu: goto n_80183B9C;
        case 0x80183BA0u: goto n_80183BA0;
        case 0x80183BA4u: goto n_80183BA4;
        case 0x80183BA8u: goto n_80183BA8;
        case 0x80183BACu: goto n_80183BAC;
        case 0x80183BB0u: goto n_80183BB0;
        case 0x80183BB4u: goto n_80183BB4;
        case 0x80183BB8u: goto n_80183BB8;
        case 0x80183BBCu: goto n_80183BBC;
        case 0x80183BC0u: goto n_80183BC0;
        case 0x80183BC4u: goto n_80183BC4;
        case 0x80183BC8u: goto n_80183BC8;
        case 0x80183BCCu: goto n_80183BCC;
        case 0x80183BD0u: goto n_80183BD0;
        case 0x80183BD4u: goto n_80183BD4;
        case 0x80183BD8u: goto n_80183BD8;
        case 0x80183BDCu: goto n_80183BDC;
        case 0x80183BE0u: goto n_80183BE0;
        case 0x80183BE4u: goto n_80183BE4;
        case 0x80183BE8u: goto n_80183BE8;
        case 0x80183BECu: goto n_80183BEC;
        case 0x80183BF0u: goto n_80183BF0;
        case 0x80183BF4u: goto n_80183BF4;
        case 0x80183BF8u: goto n_80183BF8;
        case 0x80183BFCu: goto n_80183BFC;
        case 0x80183C00u: goto n_80183C00;
        case 0x80183C04u: goto n_80183C04;
        case 0x80183C08u: goto n_80183C08;
        case 0x80183C0Cu: goto n_80183C0C;
        case 0x80183C10u: goto n_80183C10;
        case 0x80183C14u: goto n_80183C14;
        case 0x80183C18u: goto n_80183C18;
        case 0x80183C1Cu: goto n_80183C1C;
        case 0x80183C20u: goto n_80183C20;
        case 0x80183C24u: goto n_80183C24;
        case 0x80183C28u: goto n_80183C28;
        case 0x80183C2Cu: goto n_80183C2C;
        case 0x80183C30u: goto n_80183C30;
        case 0x80183C34u: goto n_80183C34;
        case 0x80183C38u: goto n_80183C38;
        case 0x80183C3Cu: goto n_80183C3C;
        case 0x80183C40u: goto n_80183C40;
        case 0x80183C44u: goto n_80183C44;
        case 0x80183C48u: goto n_80183C48;
        case 0x80183C4Cu: goto n_80183C4C;
        case 0x80183C50u: goto n_80183C50;
        case 0x80183C54u: goto n_80183C54;
        case 0x80183C58u: goto n_80183C58;
        case 0x80183C5Cu: goto n_80183C5C;
        case 0x80183C60u: goto n_80183C60;
        case 0x80183C64u: goto n_80183C64;
        case 0x80183C68u: goto n_80183C68;
        case 0x80183C6Cu: goto n_80183C6C;
        case 0x80183C70u: goto n_80183C70;
        case 0x80183C74u: goto n_80183C74;
        case 0x80183C78u: goto n_80183C78;
        case 0x80183C7Cu: goto n_80183C7C;
        case 0x80183C80u: goto n_80183C80;
        case 0x80183C84u: goto n_80183C84;
        case 0x80183C88u: goto n_80183C88;
        case 0x80183C8Cu: goto n_80183C8C;
        case 0x80183C90u: goto n_80183C90;
        case 0x80183C94u: goto n_80183C94;
        case 0x80183C98u: goto n_80183C98;
        case 0x80183C9Cu: goto n_80183C9C;
        case 0x80183CA0u: goto n_80183CA0;
        case 0x80183CA4u: goto n_80183CA4;
        case 0x80183CA8u: goto n_80183CA8;
        case 0x80183CACu: goto n_80183CAC;
        case 0x80183CB0u: goto n_80183CB0;
        case 0x80183CB4u: goto n_80183CB4;
        case 0x80183CB8u: goto n_80183CB8;
        case 0x80183CBCu: goto n_80183CBC;
        case 0x80183CC0u: goto n_80183CC0;
        case 0x80183CC4u: goto n_80183CC4;
        case 0x80183CC8u: goto n_80183CC8;
        case 0x80183CCCu: goto n_80183CCC;
        case 0x80183CD0u: goto n_80183CD0;
        case 0x80183CD4u: goto n_80183CD4;
        case 0x80183CD8u: goto n_80183CD8;
        case 0x80183CDCu: goto n_80183CDC;
        case 0x80183CE0u: goto n_80183CE0;
        case 0x80183CE4u: goto n_80183CE4;
        case 0x80183CE8u: goto n_80183CE8;
        case 0x80183CECu: goto n_80183CEC;
        case 0x80183CF0u: goto n_80183CF0;
        case 0x80183CF4u: goto n_80183CF4;
        case 0x80183CF8u: goto n_80183CF8;
        case 0x80183CFCu: goto n_80183CFC;
        case 0x80183D00u: goto n_80183D00;
        case 0x80183D04u: goto n_80183D04;
        case 0x80183D08u: goto n_80183D08;
        case 0x80183D0Cu: goto n_80183D0C;
        case 0x80183D10u: goto n_80183D10;
        case 0x80183D14u: goto n_80183D14;
        case 0x80183D18u: goto n_80183D18;
        case 0x80183D1Cu: goto n_80183D1C;
        case 0x80183D20u: goto n_80183D20;
        case 0x80183D24u: goto n_80183D24;
        case 0x80183D28u: goto n_80183D28;
        case 0x80183D2Cu: goto n_80183D2C;
        case 0x80183D30u: goto n_80183D30;
        case 0x80183D34u: goto n_80183D34;
        case 0x80183D38u: goto n_80183D38;
        case 0x80183D3Cu: goto n_80183D3C;
        case 0x80183D40u: goto n_80183D40;
        case 0x80183D44u: goto n_80183D44;
        case 0x80183D48u: goto n_80183D48;
        case 0x80183D4Cu: goto n_80183D4C;
        case 0x80183D50u: goto n_80183D50;
        case 0x80183D54u: goto n_80183D54;
        case 0x80183D58u: goto n_80183D58;
        case 0x80183D5Cu: goto n_80183D5C;
        case 0x80183D60u: goto n_80183D60;
        case 0x80183D64u: goto n_80183D64;
        case 0x80183D68u: goto n_80183D68;
        case 0x80183D6Cu: goto n_80183D6C;
        case 0x80183D70u: goto n_80183D70;
        case 0x80183D74u: goto n_80183D74;
        case 0x80183D78u: goto n_80183D78;
        case 0x80183D7Cu: goto n_80183D7C;
        case 0x80183D80u: goto n_80183D80;
        case 0x80183D84u: goto n_80183D84;
        case 0x80183D88u: goto n_80183D88;
        case 0x80183D8Cu: goto n_80183D8C;
        case 0x80183D90u: goto n_80183D90;
        case 0x80183D94u: goto n_80183D94;
        case 0x80183D98u: goto n_80183D98;
        case 0x80183D9Cu: goto n_80183D9C;
        case 0x80183DA0u: goto n_80183DA0;
        case 0x80183DA4u: goto n_80183DA4;
        case 0x80183DA8u: goto n_80183DA8;
        case 0x80183DACu: goto n_80183DAC;
        case 0x80183DB0u: goto n_80183DB0;
        case 0x80183DB4u: goto n_80183DB4;
        case 0x80183DB8u: goto n_80183DB8;
        case 0x80183DBCu: goto n_80183DBC;
        case 0x80183DC0u: goto n_80183DC0;
        case 0x80183DC4u: goto n_80183DC4;
        case 0x80183DC8u: goto n_80183DC8;
        case 0x80183DCCu: goto n_80183DCC;
        case 0x80183DD0u: goto n_80183DD0;
        case 0x80183DD4u: goto n_80183DD4;
        case 0x80183DD8u: goto n_80183DD8;
        case 0x80183DDCu: goto n_80183DDC;
        case 0x80183DE0u: goto n_80183DE0;
        case 0x80183DE4u: goto n_80183DE4;
        case 0x80183DE8u: goto n_80183DE8;
        case 0x80183DECu: goto n_80183DEC;
        case 0x80183DF0u: goto n_80183DF0;
        case 0x80183DF4u: goto n_80183DF4;
        case 0x80183DF8u: goto n_80183DF8;
        case 0x80183DFCu: goto n_80183DFC;
        case 0x80183E00u: goto n_80183E00;
        case 0x80183E04u: goto n_80183E04;
        case 0x80183E08u: goto n_80183E08;
        case 0x80183E0Cu: goto n_80183E0C;
        case 0x80183E10u: goto n_80183E10;
        case 0x80183E14u: goto n_80183E14;
        case 0x80183E18u: goto n_80183E18;
        case 0x80183E1Cu: goto n_80183E1C;
        case 0x80183E20u: goto n_80183E20;
        case 0x80183E24u: goto n_80183E24;
        case 0x80183E28u: goto n_80183E28;
        case 0x80183E2Cu: goto n_80183E2C;
        case 0x80183E30u: goto n_80183E30;
        case 0x80183E34u: goto n_80183E34;
        case 0x80183E38u: goto n_80183E38;
        case 0x80183E3Cu: goto n_80183E3C;
        case 0x80183E40u: goto n_80183E40;
        case 0x80183E44u: goto n_80183E44;
        case 0x80183E48u: goto n_80183E48;
        case 0x80183E4Cu: goto n_80183E4C;
        case 0x80183E50u: goto n_80183E50;
        case 0x80183E54u: goto n_80183E54;
        case 0x80183E58u: goto n_80183E58;
        case 0x80183E5Cu: goto n_80183E5C;
        case 0x80183E60u: goto n_80183E60;
        case 0x80183E64u: goto n_80183E64;
        case 0x80183E68u: goto n_80183E68;
        case 0x80183E6Cu: goto n_80183E6C;
        case 0x80183E70u: goto n_80183E70;
        case 0x80183E74u: goto n_80183E74;
        case 0x80183E78u: goto n_80183E78;
        case 0x80183E7Cu: goto n_80183E7C;
        case 0x80183E80u: goto n_80183E80;
        case 0x80183E84u: goto n_80183E84;
        case 0x80183E88u: goto n_80183E88;
        case 0x80183E8Cu: goto n_80183E8C;
        case 0x80183E90u: goto n_80183E90;
        case 0x80183E94u: goto n_80183E94;
        case 0x80183E98u: goto n_80183E98;
        case 0x80183E9Cu: goto n_80183E9C;
        case 0x80183EA0u: goto n_80183EA0;
        case 0x80183EA4u: goto n_80183EA4;
        case 0x80183EA8u: goto n_80183EA8;
        case 0x80183EACu: goto n_80183EAC;
        case 0x80183EB0u: goto n_80183EB0;
        case 0x80183EB4u: goto n_80183EB4;
        case 0x80183EB8u: goto n_80183EB8;
        case 0x80183EBCu: goto n_80183EBC;
        case 0x80183EC0u: goto n_80183EC0;
        case 0x80183EC4u: goto n_80183EC4;
        case 0x80183EC8u: goto n_80183EC8;
        case 0x80183ECCu: goto n_80183ECC;
        case 0x80183ED0u: goto n_80183ED0;
        case 0x80183ED4u: goto n_80183ED4;
        case 0x80183ED8u: goto n_80183ED8;
        case 0x80183EDCu: goto n_80183EDC;
        case 0x80183EE0u: goto n_80183EE0;
        case 0x80183EE4u: goto n_80183EE4;
        case 0x80183EE8u: goto n_80183EE8;
        case 0x80183EECu: goto n_80183EEC;
        case 0x80183EF0u: goto n_80183EF0;
        case 0x80183EF4u: goto n_80183EF4;
        case 0x80183EF8u: goto n_80183EF8;
        case 0x80183EFCu: goto n_80183EFC;
        case 0x80183F00u: goto n_80183F00;
        case 0x80183F04u: goto n_80183F04;
        case 0x80183F08u: goto n_80183F08;
        case 0x80183F0Cu: goto n_80183F0C;
        case 0x80183F10u: goto n_80183F10;
        case 0x80183F14u: goto n_80183F14;
        case 0x80183F18u: goto n_80183F18;
        case 0x80183F1Cu: goto n_80183F1C;
        case 0x80183F20u: goto n_80183F20;
        case 0x80183F24u: goto n_80183F24;
        case 0x80183F28u: goto n_80183F28;
        case 0x80183F2Cu: goto n_80183F2C;
        case 0x80183F30u: goto n_80183F30;
        case 0x80183F34u: goto n_80183F34;
        case 0x80183F38u: goto n_80183F38;
        case 0x80183F3Cu: goto n_80183F3C;
        case 0x80183F40u: goto n_80183F40;
        case 0x80183F44u: goto n_80183F44;
        case 0x80183F48u: goto n_80183F48;
        case 0x80183F4Cu: goto n_80183F4C;
        case 0x80183F50u: goto n_80183F50;
        case 0x80183F54u: goto n_80183F54;
        case 0x80183F58u: goto n_80183F58;
        case 0x80183F5Cu: goto n_80183F5C;
        case 0x80183F60u: goto n_80183F60;
        case 0x80183F64u: goto n_80183F64;
        case 0x80183F68u: goto n_80183F68;
        case 0x80183F6Cu: goto n_80183F6C;
        case 0x80183F70u: goto n_80183F70;
        case 0x80183F74u: goto n_80183F74;
        case 0x80183F78u: goto n_80183F78;
        case 0x80183F7Cu: goto n_80183F7C;
        case 0x80183F80u: goto n_80183F80;
        case 0x80183F84u: goto n_80183F84;
        case 0x80183F88u: goto n_80183F88;
        case 0x80183F8Cu: goto n_80183F8C;
        case 0x80183F90u: goto n_80183F90;
        case 0x80183F94u: goto n_80183F94;
        case 0x80183F98u: goto n_80183F98;
        case 0x80183F9Cu: goto n_80183F9C;
        case 0x80183FA0u: goto n_80183FA0;
        case 0x80183FA4u: goto n_80183FA4;
        case 0x80183FA8u: goto n_80183FA8;
        case 0x80183FACu: goto n_80183FAC;
        case 0x80183FB0u: goto n_80183FB0;
        case 0x80183FB4u: goto n_80183FB4;
        case 0x80183FB8u: goto n_80183FB8;
        case 0x80183FBCu: goto n_80183FBC;
        case 0x80183FC0u: goto n_80183FC0;
        case 0x80183FC4u: goto n_80183FC4;
        case 0x80183FC8u: goto n_80183FC8;
        case 0x80183FCCu: goto n_80183FCC;
        case 0x80183FD0u: goto n_80183FD0;
        case 0x80183FD4u: goto n_80183FD4;
        case 0x80183FD8u: goto n_80183FD8;
        case 0x80183FDCu: goto n_80183FDC;
        case 0x80183FE0u: goto n_80183FE0;
        case 0x80183FE4u: goto n_80183FE4;
        case 0x80183FE8u: goto n_80183FE8;
        case 0x80183FECu: goto n_80183FEC;
        case 0x80183FF0u: goto n_80183FF0;
        case 0x80183FF4u: goto n_80183FF4;
        case 0x80183FF8u: goto n_80183FF8;
        case 0x80183FFCu: goto n_80183FFC;
        case 0x80184000u: goto n_80184000;
        case 0x80184004u: goto n_80184004;
        case 0x80184008u: goto n_80184008;
        case 0x8018400Cu: goto n_8018400C;
        case 0x80184010u: goto n_80184010;
        case 0x80184014u: goto n_80184014;
        case 0x80184018u: goto n_80184018;
        case 0x8018401Cu: goto n_8018401C;
        case 0x80184020u: goto n_80184020;
        case 0x80184024u: goto n_80184024;
        case 0x80184028u: goto n_80184028;
        case 0x8018402Cu: goto n_8018402C;
        case 0x80184030u: goto n_80184030;
        case 0x80184034u: goto n_80184034;
        case 0x80184038u: goto n_80184038;
        case 0x8018403Cu: goto n_8018403C;
        case 0x80184040u: goto n_80184040;
        case 0x80184044u: goto n_80184044;
        case 0x80184048u: goto n_80184048;
        case 0x8018404Cu: goto n_8018404C;
        case 0x80184050u: goto n_80184050;
        case 0x80184054u: goto n_80184054;
        case 0x80184058u: goto n_80184058;
        case 0x8018405Cu: goto n_8018405C;
        case 0x80184060u: goto n_80184060;
        case 0x80184064u: goto n_80184064;
        case 0x80184068u: goto n_80184068;
        case 0x8018406Cu: goto n_8018406C;
        case 0x80184070u: goto n_80184070;
        case 0x80184074u: goto n_80184074;
        case 0x80184078u: goto n_80184078;
        case 0x8018407Cu: goto n_8018407C;
        case 0x80184080u: goto n_80184080;
        case 0x80184084u: goto n_80184084;
        case 0x80184088u: goto n_80184088;
        case 0x8018408Cu: goto n_8018408C;
        case 0x80184090u: goto n_80184090;
        case 0x80184094u: goto n_80184094;
        case 0x80184098u: goto n_80184098;
        case 0x8018409Cu: goto n_8018409C;
        case 0x801840A0u: goto n_801840A0;
        case 0x801840A4u: goto n_801840A4;
        case 0x801840A8u: goto n_801840A8;
        case 0x801840ACu: goto n_801840AC;
        case 0x801840B0u: goto n_801840B0;
        case 0x801840B4u: goto n_801840B4;
        case 0x801840B8u: goto n_801840B8;
        case 0x801840BCu: goto n_801840BC;
        case 0x801840C0u: goto n_801840C0;
        case 0x801840C4u: goto n_801840C4;
        case 0x801840C8u: goto n_801840C8;
        case 0x801840CCu: goto n_801840CC;
        case 0x801840D0u: goto n_801840D0;
        case 0x801840D4u: goto n_801840D4;
        case 0x801840D8u: goto n_801840D8;
        case 0x801840DCu: goto n_801840DC;
        case 0x801840E0u: goto n_801840E0;
        case 0x801840E4u: goto n_801840E4;
        case 0x801840E8u: goto n_801840E8;
        case 0x801840ECu: goto n_801840EC;
        case 0x801840F0u: goto n_801840F0;
        case 0x801840F4u: goto n_801840F4;
        case 0x801840F8u: goto n_801840F8;
        case 0x801840FCu: goto n_801840FC;
        case 0x80184100u: goto n_80184100;
        case 0x80184104u: goto n_80184104;
        case 0x80184108u: goto n_80184108;
        case 0x8018410Cu: goto n_8018410C;
        case 0x80184110u: goto n_80184110;
        case 0x80184114u: goto n_80184114;
        case 0x80184118u: goto n_80184118;
        case 0x8018411Cu: goto n_8018411C;
        case 0x80184120u: goto n_80184120;
        case 0x80184124u: goto n_80184124;
        case 0x80184128u: goto n_80184128;
        case 0x8018412Cu: goto n_8018412C;
        case 0x80184130u: goto n_80184130;
        case 0x80184134u: goto n_80184134;
        case 0x80184138u: goto n_80184138;
        case 0x8018413Cu: goto n_8018413C;
        case 0x80184140u: goto n_80184140;
        case 0x80184144u: goto n_80184144;
        case 0x80184148u: goto n_80184148;
        case 0x8018414Cu: goto n_8018414C;
        case 0x80184150u: goto n_80184150;
        case 0x80184154u: goto n_80184154;
        case 0x80184158u: goto n_80184158;
        case 0x8018415Cu: goto n_8018415C;
        case 0x80184160u: goto n_80184160;
        case 0x80184164u: goto n_80184164;
        case 0x80184168u: goto n_80184168;
        case 0x8018416Cu: goto n_8018416C;
        case 0x80184170u: goto n_80184170;
        case 0x80184174u: goto n_80184174;
        case 0x80184178u: goto n_80184178;
        case 0x8018417Cu: goto n_8018417C;
        case 0x80184180u: goto n_80184180;
        case 0x80184184u: goto n_80184184;
        case 0x80184188u: goto n_80184188;
        case 0x8018418Cu: goto n_8018418C;
        case 0x80184190u: goto n_80184190;
        case 0x80184194u: goto n_80184194;
        case 0x80184198u: goto n_80184198;
        case 0x8018419Cu: goto n_8018419C;
        case 0x801841A0u: goto n_801841A0;
        case 0x801841A4u: goto n_801841A4;
        case 0x801841A8u: goto n_801841A8;
        case 0x801841ACu: goto n_801841AC;
        case 0x801841B0u: goto n_801841B0;
        case 0x801841B4u: goto n_801841B4;
        case 0x801841B8u: goto n_801841B8;
        case 0x801841BCu: goto n_801841BC;
        case 0x801841C0u: goto n_801841C0;
        case 0x801841C4u: goto n_801841C4;
        case 0x801841C8u: goto n_801841C8;
        case 0x801841CCu: goto n_801841CC;
        case 0x801841D0u: goto n_801841D0;
        case 0x801841D4u: goto n_801841D4;
        case 0x801841D8u: goto n_801841D8;
        case 0x801841DCu: goto n_801841DC;
        case 0x801841E0u: goto n_801841E0;
        case 0x801841E4u: goto n_801841E4;
        case 0x801841E8u: goto n_801841E8;
        case 0x801841ECu: goto n_801841EC;
        case 0x801841F0u: goto n_801841F0;
        case 0x801841F4u: goto n_801841F4;
        case 0x801841F8u: goto n_801841F8;
        case 0x801841FCu: goto n_801841FC;
        case 0x80184200u: goto n_80184200;
        case 0x80184204u: goto n_80184204;
        case 0x80184208u: goto n_80184208;
        case 0x8018420Cu: goto n_8018420C;
        case 0x80184210u: goto n_80184210;
        case 0x80184214u: goto n_80184214;
        case 0x80184218u: goto n_80184218;
        case 0x8018421Cu: goto n_8018421C;
        case 0x80184220u: goto n_80184220;
        case 0x80184224u: goto n_80184224;
        case 0x80184228u: goto n_80184228;
        case 0x8018422Cu: goto n_8018422C;
        case 0x80184230u: goto n_80184230;
        case 0x80184234u: goto n_80184234;
        default:
            cpu->downcount = n_downcount;
            return;
    }
    n_80183B0C: {
        /* @nimbus pc=80183B0C word=9421FFD0 op=stwu */
        cpu->pc = 0x80183B0Cu;
        n_downcount -= 19;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xFFFFFFD0u);
        const u32 v2 = n_gpr_1;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
        n_gpr_1 = v1;
    }
    n_80183B10: {
        /* @nimbus pc=80183B10 word=7C0802A6 op=mfspr */
        cpu->pc = 0x80183B10u;
        const u32 v0 = n_lr;
        n_gpr_0 = v0;
    }
    n_80183B14: {
        /* @nimbus pc=80183B14 word=BEE1000C op=stmw */
        cpu->pc = 0x80183B14u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xCu);
        const u32 v2 = n_gpr_23;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, (u64)(v2))) return;
        const u32 v3 = n_gpr_24;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, (u64)(v3))) return;
        const u32 v4 = n_gpr_25;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, (u64)(v4))) return;
        const u32 v5 = n_gpr_26;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, (u64)(v5))) return;
        const u32 v6 = n_gpr_27;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x10u), 4u, (u64)(v6))) return;
        const u32 v7 = n_gpr_28;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x14u), 4u, (u64)(v7))) return;
        const u32 v8 = n_gpr_29;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x18u), 4u, (u64)(v8))) return;
        const u32 v9 = n_gpr_30;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x1Cu), 4u, (u64)(v9))) return;
        const u32 v10 = n_gpr_31;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, (v1 + 0x20u), 4u, (u64)(v10))) return;
    }
    n_80183B18: {
        /* @nimbus pc=80183B18 word=90010034 op=stw */
        cpu->pc = 0x80183B18u;
        const u32 v0 = n_gpr_1;
        cpu->gpr[1] = n_gpr_1;
        const u32 v1 = (v0 + 0x34u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183B1C: {
        /* @nimbus pc=80183B1C word=7C9C2378 op=or */
        cpu->pc = 0x80183B1Cu;
        const u32 v0 = n_gpr_4;
        const u32 v1 = n_gpr_4;
        const u32 v2 = (v0 | v1);
        n_gpr_28 = v2;
        cpu->gpr[28] = n_gpr_28;
    }
    n_80183B20: {
        /* @nimbus pc=80183B20 word=7C7D1B78 op=or */
        cpu->pc = 0x80183B20u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_29 = v2;
        cpu->gpr[29] = n_gpr_29;
    }
    n_80183B24: {
        /* @nimbus pc=80183B24 word=7CB82B78 op=or */
        cpu->pc = 0x80183B24u;
        const u32 v0 = n_gpr_5;
        const u32 v1 = n_gpr_5;
        const u32 v2 = (v0 | v1);
        n_gpr_24 = v2;
        cpu->gpr[24] = n_gpr_24;
    }
    n_80183B28: {
        /* @nimbus pc=80183B28 word=7CDA3378 op=or */
        cpu->pc = 0x80183B28u;
        const u32 v0 = n_gpr_6;
        const u32 v1 = n_gpr_6;
        const u32 v2 = (v0 | v1);
        n_gpr_26 = v2;
        cpu->gpr[26] = n_gpr_26;
    }
    n_80183B2C: {
        /* @nimbus pc=80183B2C word=4BFFE1B9 op=b */
        cpu->pc = 0x80183B2Cu;
        n_lr = 0x80183B30u;
        cpu->lr = n_lr;
        cpu->pc = 0x80181CE4u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183B30: {
        /* @nimbus pc=80183B30 word=801C0000 op=lwz */
        cpu->pc = 0x80183B30u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80183B34: {
        /* @nimbus pc=80183B34 word=74090400 op=andis. */
        cpu->pc = 0x80183B34u;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 & 0x4000000u);
        n_gpr_9 = v1;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_80183B38: {
        /* @nimbus pc=80183B38 word=5400017E op=rlwinm */
        cpu->pc = 0x80183B38u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x7FFFFFFu);
        n_gpr_0 = v1;
    }
    n_80183B3C: {
        /* @nimbus pc=80183B3C word=41820008 op=bc */
        cpu->pc = 0x80183B3Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80183B44;
        }
    }
    n_80183B40: {
        /* @nimbus pc=80183B40 word=6400F800 op=oris */
        cpu->pc = 0x80183B40u;
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (v0 | 0xF8000000u);
        n_gpr_0 = v1;
    }
    n_80183B44: {
        /* @nimbus pc=80183B44 word=7FF80050 op=subf */
        cpu->pc = 0x80183B44u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_24;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_31 = v3;
        cpu->gpr[31] = n_gpr_31;
    }
    n_80183B48: {
        /* @nimbus pc=80183B48 word=7F83E378 op=or */
        cpu->pc = 0x80183B48u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183B4C: {
        /* @nimbus pc=80183B4C word=480021AD op=b */
        cpu->pc = 0x80183B4Cu;
        n_lr = 0x80183B50u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185CF8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183B50: {
        /* @nimbus pc=80183B50 word=3B600000 op=addi */
        cpu->pc = 0x80183B50u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_27 = v0;
        cpu->gpr[27] = n_gpr_27;
    }
    n_80183B54: {
        /* @nimbus pc=80183B54 word=7C7E1B78 op=or */
        cpu->pc = 0x80183B54u;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
        cpu->gpr[30] = n_gpr_30;
    }
    n_80183B58: {
        /* @nimbus pc=80183B58 word=7F83E378 op=or */
        cpu->pc = 0x80183B58u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183B5C: {
        /* @nimbus pc=80183B5C word=480021E9 op=b */
        cpu->pc = 0x80183B5Cu;
        n_lr = 0x80183B60u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185D44u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183B60: {
        /* @nimbus pc=80183B60 word=3BDE0004 op=addi */
        cpu->pc = 0x80183B60u;
        n_downcount -= 52;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_30 = v1;
    }
    n_80183B64: {
        /* @nimbus pc=80183B64 word=7FDCF214 op=add */
        cpu->pc = 0x80183B64u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_30 = v3;
    }
    n_80183B68: {
        /* @nimbus pc=80183B68 word=7F3E1A14 op=add */
        cpu->pc = 0x80183B68u;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_25 = v3;
    }
    n_80183B6C: {
        /* @nimbus pc=80183B6C word=7D38C850 op=subf */
        cpu->pc = 0x80183B6Cu;
        const u32 v0 = n_gpr_24;
        const u32 v1 = n_gpr_25;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_9 = v3;
    }
    n_80183B70: {
        /* @nimbus pc=80183B70 word=7F3ECB78 op=or */
        cpu->pc = 0x80183B70u;
        const u32 v0 = n_gpr_25;
        const u32 v1 = n_gpr_25;
        cpu->gpr[25] = n_gpr_25;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
        cpu->gpr[30] = n_gpr_30;
    }
    n_80183B74: {
        /* @nimbus pc=80183B74 word=7C09D396 op=divwu */
        cpu->pc = 0x80183B74u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_gpr_26;
        const bool v2 = (v1 == 0x0u);
        const u32 v3 = (v2 ? 0x0u : (v0 / v1));
        n_gpr_0 = v3;
    }
    n_80183B78: {
        /* @nimbus pc=80183B78 word=7C00D1D6 op=mullw */
        cpu->pc = 0x80183B78u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_26;
        const s64 v2 = (((s64)(((s32)(v0)))) * ((s64)(((s32)(v1)))));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_80183B7C: {
        /* @nimbus pc=80183B7C word=7D204851 op=subf */
        cpu->pc = 0x80183B7Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_9 = v3;
        const u32 v4 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v3)) < (0)) ? 0x8u : ((v3 == 0x0u) ? 0x2u : 0x4u)) | v4)) & 15u);
    }
    n_80183B80: {
        /* @nimbus pc=80183B80 word=41820008 op=bc */
        cpu->pc = 0x80183B80u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[9] = n_gpr_9;
            goto n_80183B88;
        }
    }
    n_80183B84: {
        /* @nimbus pc=80183B84 word=7D3B4B78 op=or */
        cpu->pc = 0x80183B84u;
        n_downcount -= 1;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v0 | v1);
        n_gpr_27 = v2;
    }
    n_80183B88: {
        /* @nimbus pc=80183B88 word=7FFBF850 op=subf */
        cpu->pc = 0x80183B88u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_27;
        cpu->gpr[27] = n_gpr_27;
        const u32 v1 = n_gpr_31;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_31 = v3;
    }
    n_80183B8C: {
        /* @nimbus pc=80183B8C word=800D8840 op=lwz */
        cpu->pc = 0x80183B8Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80183B90: {
        /* @nimbus pc=80183B90 word=2C000000 op=cmpi */
        cpu->pc = 0x80183B90u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183B94: {
        /* @nimbus pc=80183B94 word=40820048 op=bc */
        cpu->pc = 0x80183B94u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80183BDC;
        }
    }
    n_80183B98: {
        /* @nimbus pc=80183B98 word=38000001 op=addi */
        cpu->pc = 0x80183B98u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_80183B9C: {
        /* @nimbus pc=80183B9C word=900D8840 op=stw */
        cpu->pc = 0x80183B9Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183BA0: {
        /* @nimbus pc=80183BA0 word=2C1F0000 op=cmpi */
        cpu->pc = 0x80183BA0u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183BA4: {
        /* @nimbus pc=80183BA4 word=40800030 op=bc */
        cpu->pc = 0x80183BA4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x0u))) {
            goto n_80183BD4;
        } else {
            cpu->gpr[31] = n_gpr_31;
        }
    }
    n_80183BA8: {
        /* @nimbus pc=80183BA8 word=3C608034 op=addis */
        cpu->pc = 0x80183BA8u;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_80183BAC: {
        /* @nimbus pc=80183BAC word=3C808034 op=addis */
        cpu->pc = 0x80183BACu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_80183BB0: {
        /* @nimbus pc=80183BB0 word=3CC08034 op=addis */
        cpu->pc = 0x80183BB0u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_80183BB4: {
        /* @nimbus pc=80183BB4 word=3863D9B4 op=addi */
        cpu->pc = 0x80183BB4u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFD9B4u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183BB8: {
        /* @nimbus pc=80183BB8 word=3884D5A8 op=addi */
        cpu->pc = 0x80183BB8u;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80183BBC: {
        /* @nimbus pc=80183BBC word=38C6D5E8 op=addi */
        cpu->pc = 0x80183BBCu;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80183BC0: {
        /* @nimbus pc=80183BC0 word=38A00C59 op=addi */
        cpu->pc = 0x80183BC0u;
        const u32 v0 = (0x0u + 0xC59u);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80183BC4: {
        /* @nimbus pc=80183BC4 word=4BFFA8A1 op=b */
        cpu->pc = 0x80183BC4u;
        n_lr = 0x80183BC8u;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183BC8: {
        /* @nimbus pc=80183BC8 word=2C030000 op=cmpi */
        cpu->pc = 0x80183BC8u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183BCC: {
        /* @nimbus pc=80183BCC word=40820008 op=bc */
        cpu->pc = 0x80183BCCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80183BD4;
        }
    }
    n_80183BD0: {
        /* @nimbus pc=80183BD0 word=00000001 op=unknown */
    }
    n_80183BD4: {
        /* @nimbus pc=80183BD4 word=38000000 op=addi */
        cpu->pc = 0x80183BD4u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_80183BD8: {
        /* @nimbus pc=80183BD8 word=900D8840 op=stw */
        cpu->pc = 0x80183BD8u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183BDC: {
        /* @nimbus pc=80183BDC word=57FF003A op=rlwinm */
        cpu->pc = 0x80183BDCu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0xFFFFFFFCu);
        n_gpr_31 = v1;
    }
    n_80183BE0: {
        /* @nimbus pc=80183BE0 word=281F0040 op=cmpli */
        cpu->pc = 0x80183BE0u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((v0 < 0x40u) ? 0x8u : ((v0 > 0x40u) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183BE4: {
        /* @nimbus pc=80183BE4 word=40810544 op=bc */
        cpu->pc = 0x80183BE4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x0u))) {
            cpu->gpr[31] = n_gpr_31;
            goto n_80184128;
        }
    }
    n_80183BE8: {
        /* @nimbus pc=80183BE8 word=801C0000 op=lwz */
        cpu->pc = 0x80183BE8u;
        n_downcount -= 11;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80183BEC: {
        /* @nimbus pc=80183BEC word=3BFFFFFC op=addi */
        cpu->pc = 0x80183BECu;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 + 0xFFFFFFFCu);
        n_gpr_31 = v1;
    }
    n_80183BF0: {
        /* @nimbus pc=80183BF0 word=57E9017E op=rlwinm */
        cpu->pc = 0x80183BF0u;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x7FFFFFFu);
        n_gpr_9 = v1;
    }
    n_80183BF4: {
        /* @nimbus pc=80183BF4 word=7FA3EB78 op=or */
        cpu->pc = 0x80183BF4u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183BF8: {
        /* @nimbus pc=80183BF8 word=54000008 op=rlwinm */
        cpu->pc = 0x80183BF8u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0xF8000000u);
        n_gpr_0 = v1;
    }
    n_80183BFC: {
        /* @nimbus pc=80183BFC word=7F84E378 op=or */
        cpu->pc = 0x80183BFCu;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80183C00: {
        /* @nimbus pc=80183C00 word=7C004B78 op=or */
        cpu->pc = 0x80183C00u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v0 | v1);
        n_gpr_0 = v2;
    }
    n_80183C04: {
        /* @nimbus pc=80183C04 word=38A00000 op=addi */
        cpu->pc = 0x80183C04u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80183C08: {
        /* @nimbus pc=80183C08 word=901C0000 op=stw */
        cpu->pc = 0x80183C08u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183C0C: {
        /* @nimbus pc=80183C0C word=38C00000 op=addi */
        cpu->pc = 0x80183C0Cu;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_6 = v0;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80183C10: {
        /* @nimbus pc=80183C10 word=4BFFE605 op=b */
        cpu->pc = 0x80183C10u;
        n_lr = 0x80183C14u;
        cpu->lr = n_lr;
        cpu->pc = 0x80182214u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183C14: {
        /* @nimbus pc=80183C14 word=281B0040 op=cmpli */
        cpu->pc = 0x80183C14u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_27;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((v0 < 0x40u) ? 0x8u : ((v0 > 0x40u) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183C18: {
        /* @nimbus pc=80183C18 word=40810018 op=bc */
        cpu->pc = 0x80183C18u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x0u))) {
            goto n_80183C30;
        }
    }
    n_80183C1C: {
        /* @nimbus pc=80183C1C word=7F3BF050 op=subf */
        cpu->pc = 0x80183C1Cu;
        n_downcount -= 5;
        const u32 v0 = n_gpr_27;
        const u32 v1 = n_gpr_30;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_25 = v3;
    }
    n_80183C20: {
        /* @nimbus pc=80183C20 word=7FA3EB78 op=or */
        cpu->pc = 0x80183C20u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183C24: {
        /* @nimbus pc=80183C24 word=7FC5F378 op=or */
        cpu->pc = 0x80183C24u;
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_gpr_30;
        const u32 v2 = (v0 | v1);
        n_gpr_5 = v2;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80183C28: {
        /* @nimbus pc=80183C28 word=7F24CB78 op=or */
        cpu->pc = 0x80183C28u;
        const u32 v0 = n_gpr_25;
        const u32 v1 = n_gpr_25;
        cpu->gpr[25] = n_gpr_25;
        const u32 v2 = (v0 | v1);
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80183C2C: {
        /* @nimbus pc=80183C2C word=4BFFE541 op=b */
        cpu->pc = 0x80183C2Cu;
        n_lr = 0x80183C30u;
        cpu->lr = n_lr;
        cpu->pc = 0x8018216Cu;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183C30: {
        /* @nimbus pc=80183C30 word=7F83E378 op=or */
        cpu->pc = 0x80183C30u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183C34: {
        /* @nimbus pc=80183C34 word=480020C5 op=b */
        cpu->pc = 0x80183C34u;
        n_lr = 0x80183C38u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185CF8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183C38: {
        /* @nimbus pc=80183C38 word=7C7E1B78 op=or */
        cpu->pc = 0x80183C38u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
        cpu->gpr[30] = n_gpr_30;
    }
    n_80183C3C: {
        /* @nimbus pc=80183C3C word=7F83E378 op=or */
        cpu->pc = 0x80183C3Cu;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183C40: {
        /* @nimbus pc=80183C40 word=48002105 op=b */
        cpu->pc = 0x80183C40u;
        n_lr = 0x80183C44u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185D44u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183C44: {
        /* @nimbus pc=80183C44 word=3BDE0004 op=addi */
        cpu->pc = 0x80183C44u;
        n_downcount -= 5;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_30 = v1;
    }
    n_80183C48: {
        /* @nimbus pc=80183C48 word=7F24CB78 op=or */
        cpu->pc = 0x80183C48u;
        const u32 v0 = n_gpr_25;
        const u32 v1 = n_gpr_25;
        const u32 v2 = (v0 | v1);
        n_gpr_4 = v2;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80183C4C: {
        /* @nimbus pc=80183C4C word=7FDCF214 op=add */
        cpu->pc = 0x80183C4Cu;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_30 = v3;
    }
    n_80183C50: {
        /* @nimbus pc=80183C50 word=7C7E1A14 op=add */
        cpu->pc = 0x80183C50u;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_3 = v3;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183C54: {
        /* @nimbus pc=80183C54 word=4BFFE5A9 op=b */
        cpu->pc = 0x80183C54u;
        n_lr = 0x80183C58u;
        cpu->lr = n_lr;
        cpu->pc = 0x801821FCu;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183C58: {
        /* @nimbus pc=80183C58 word=7C7D1B78 op=or */
        cpu->pc = 0x80183C58u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_29 = v2;
    }
    n_80183C5C: {
        /* @nimbus pc=80183C5C word=800D8840 op=lwz */
        cpu->pc = 0x80183C5Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80183C60: {
        /* @nimbus pc=80183C60 word=2C000000 op=cmpi */
        cpu->pc = 0x80183C60u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183C64: {
        /* @nimbus pc=80183C64 word=40820064 op=bc */
        cpu->pc = 0x80183C64u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80183CC8;
        } else {
            cpu->gpr[29] = n_gpr_29;
        }
    }
    n_80183C68: {
        /* @nimbus pc=80183C68 word=38000001 op=addi */
        cpu->pc = 0x80183C68u;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_80183C6C: {
        /* @nimbus pc=80183C6C word=900D8840 op=stw */
        cpu->pc = 0x80183C6Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183C70: {
        /* @nimbus pc=80183C70 word=48002089 op=b */
        cpu->pc = 0x80183C70u;
        n_lr = 0x80183C74u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185CF8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183C74: {
        /* @nimbus pc=80183C74 word=7C7E1B78 op=or */
        cpu->pc = 0x80183C74u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
        cpu->gpr[30] = n_gpr_30;
    }
    n_80183C78: {
        /* @nimbus pc=80183C78 word=7FA3EB78 op=or */
        cpu->pc = 0x80183C78u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183C7C: {
        /* @nimbus pc=80183C7C word=480020C9 op=b */
        cpu->pc = 0x80183C7Cu;
        n_lr = 0x80183C80u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185D44u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183C80: {
        /* @nimbus pc=80183C80 word=3BDE0004 op=addi */
        cpu->pc = 0x80183C80u;
        n_downcount -= 5;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_30 = v1;
    }
    n_80183C84: {
        /* @nimbus pc=80183C84 word=7FDDF214 op=add */
        cpu->pc = 0x80183C84u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_30 = v3;
    }
    n_80183C88: {
        /* @nimbus pc=80183C88 word=7FDE1A14 op=add */
        cpu->pc = 0x80183C88u;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_30 = v3;
    }
    n_80183C8C: {
        /* @nimbus pc=80183C8C word=7C1EC800 op=cmp */
        cpu->pc = 0x80183C8Cu;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = n_gpr_25;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_80183C90: {
        /* @nimbus pc=80183C90 word=41820030 op=bc */
        cpu->pc = 0x80183C90u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80183CC0;
        }
    }
    n_80183C94: {
        /* @nimbus pc=80183C94 word=3C608034 op=addis */
        cpu->pc = 0x80183C94u;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_80183C98: {
        /* @nimbus pc=80183C98 word=3C808034 op=addis */
        cpu->pc = 0x80183C98u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_80183C9C: {
        /* @nimbus pc=80183C9C word=3CC08034 op=addis */
        cpu->pc = 0x80183C9Cu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_80183CA0: {
        /* @nimbus pc=80183CA0 word=3863DA60 op=addi */
        cpu->pc = 0x80183CA0u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFDA60u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183CA4: {
        /* @nimbus pc=80183CA4 word=3884D5A8 op=addi */
        cpu->pc = 0x80183CA4u;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80183CA8: {
        /* @nimbus pc=80183CA8 word=38C6D5E8 op=addi */
        cpu->pc = 0x80183CA8u;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80183CAC: {
        /* @nimbus pc=80183CAC word=38A00C7E op=addi */
        cpu->pc = 0x80183CACu;
        const u32 v0 = (0x0u + 0xC7Eu);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80183CB0: {
        /* @nimbus pc=80183CB0 word=4BFFA7B5 op=b */
        cpu->pc = 0x80183CB0u;
        n_lr = 0x80183CB4u;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183CB4: {
        /* @nimbus pc=80183CB4 word=2C030000 op=cmpi */
        cpu->pc = 0x80183CB4u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183CB8: {
        /* @nimbus pc=80183CB8 word=40820008 op=bc */
        cpu->pc = 0x80183CB8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80183CC0;
        }
    }
    n_80183CBC: {
        /* @nimbus pc=80183CBC word=00000001 op=unknown */
    }
    n_80183CC0: {
        /* @nimbus pc=80183CC0 word=38000000 op=addi */
        cpu->pc = 0x80183CC0u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_80183CC4: {
        /* @nimbus pc=80183CC4 word=900D8840 op=stw */
        cpu->pc = 0x80183CC4u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183CC8: {
        /* @nimbus pc=80183CC8 word=7FA3EB78 op=or */
        cpu->pc = 0x80183CC8u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        cpu->gpr[29] = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183CCC: {
        /* @nimbus pc=80183CCC word=3AE00000 op=addi */
        cpu->pc = 0x80183CCCu;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_23 = v0;
        cpu->gpr[23] = n_gpr_23;
    }
    n_80183CD0: {
        /* @nimbus pc=80183CD0 word=48002109 op=b */
        cpu->pc = 0x80183CD0u;
        n_lr = 0x80183CD4u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185DD8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183CD4: {
        /* @nimbus pc=80183CD4 word=393D0004 op=addi */
        cpu->pc = 0x80183CD4u;
        n_downcount -= 49;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_9 = v1;
    }
    n_80183CD8: {
        /* @nimbus pc=80183CD8 word=7C091B96 op=divwu */
        cpu->pc = 0x80183CD8u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_gpr_3;
        const bool v2 = (v1 == 0x0u);
        const u32 v3 = (v2 ? 0x0u : (v0 / v1));
        n_gpr_0 = v3;
    }
    n_80183CDC: {
        /* @nimbus pc=80183CDC word=7D3B4B78 op=or */
        cpu->pc = 0x80183CDCu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v0 | v1);
        n_gpr_27 = v2;
        cpu->gpr[27] = n_gpr_27;
    }
    n_80183CE0: {
        /* @nimbus pc=80183CE0 word=7C0019D6 op=mullw */
        cpu->pc = 0x80183CE0u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_3;
        const s64 v2 = (((s64)(((s32)(v0)))) * ((s64)(((s32)(v1)))));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_80183CE4: {
        /* @nimbus pc=80183CE4 word=7D204851 op=subf */
        cpu->pc = 0x80183CE4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_9 = v3;
        const u32 v4 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v3)) < (0)) ? 0x8u : ((v3 == 0x0u) ? 0x2u : 0x4u)) | v4)) & 15u);
    }
    n_80183CE8: {
        /* @nimbus pc=80183CE8 word=41820008 op=bc */
        cpu->pc = 0x80183CE8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[9] = n_gpr_9;
            goto n_80183CF0;
        }
    }
    n_80183CEC: {
        /* @nimbus pc=80183CEC word=7EE91850 op=subf */
        cpu->pc = 0x80183CECu;
        n_downcount -= 1;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_3;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_23 = v3;
        cpu->gpr[23] = n_gpr_23;
    }
    n_80183CF0: {
        /* @nimbus pc=80183CF0 word=800D8840 op=lwz */
        cpu->pc = 0x80183CF0u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80183CF4: {
        /* @nimbus pc=80183CF4 word=2C000000 op=cmpi */
        cpu->pc = 0x80183CF4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183CF8: {
        /* @nimbus pc=80183CF8 word=40820048 op=bc */
        cpu->pc = 0x80183CF8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80183D40;
        }
    }
    n_80183CFC: {
        /* @nimbus pc=80183CFC word=38000001 op=addi */
        cpu->pc = 0x80183CFCu;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_80183D00: {
        /* @nimbus pc=80183D00 word=900D8840 op=stw */
        cpu->pc = 0x80183D00u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183D04: {
        /* @nimbus pc=80183D04 word=2C1A0000 op=cmpi */
        cpu->pc = 0x80183D04u;
        const u32 v0 = n_gpr_26;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183D08: {
        /* @nimbus pc=80183D08 word=40820030 op=bc */
        cpu->pc = 0x80183D08u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80183D38;
        }
    }
    n_80183D0C: {
        /* @nimbus pc=80183D0C word=3C608034 op=addis */
        cpu->pc = 0x80183D0Cu;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_80183D10: {
        /* @nimbus pc=80183D10 word=3C808034 op=addis */
        cpu->pc = 0x80183D10u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_80183D14: {
        /* @nimbus pc=80183D14 word=3CC08034 op=addis */
        cpu->pc = 0x80183D14u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_80183D18: {
        /* @nimbus pc=80183D18 word=3863D604 op=addi */
        cpu->pc = 0x80183D18u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFD604u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183D1C: {
        /* @nimbus pc=80183D1C word=3884D5A8 op=addi */
        cpu->pc = 0x80183D1Cu;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80183D20: {
        /* @nimbus pc=80183D20 word=38C6D5E8 op=addi */
        cpu->pc = 0x80183D20u;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80183D24: {
        /* @nimbus pc=80183D24 word=38A002F7 op=addi */
        cpu->pc = 0x80183D24u;
        const u32 v0 = (0x0u + 0x2F7u);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80183D28: {
        /* @nimbus pc=80183D28 word=4BFFA73D op=b */
        cpu->pc = 0x80183D28u;
        n_lr = 0x80183D2Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183D2C: {
        /* @nimbus pc=80183D2C word=2C030000 op=cmpi */
        cpu->pc = 0x80183D2Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183D30: {
        /* @nimbus pc=80183D30 word=40820008 op=bc */
        cpu->pc = 0x80183D30u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80183D38;
        }
    }
    n_80183D34: {
        /* @nimbus pc=80183D34 word=00000001 op=unknown */
    }
    n_80183D38: {
        /* @nimbus pc=80183D38 word=38000000 op=addi */
        cpu->pc = 0x80183D38u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_80183D3C: {
        /* @nimbus pc=80183D3C word=900D8840 op=stw */
        cpu->pc = 0x80183D3Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183D40: {
        /* @nimbus pc=80183D40 word=39200000 op=addi */
        cpu->pc = 0x80183D40u;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_9 = v0;
    }
    n_80183D44: {
        /* @nimbus pc=80183D44 word=2C1A0001 op=cmpi */
        cpu->pc = 0x80183D44u;
        const u32 v0 = n_gpr_26;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x1u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183D48: {
        /* @nimbus pc=80183D48 word=41820018 op=bc */
        cpu->pc = 0x80183D48u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80183D60;
        }
    }
    n_80183D4C: {
        /* @nimbus pc=80183D4C word=39600001 op=addi */
        cpu->pc = 0x80183D4Cu;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_11 = v0;
    }
    n_80183D50: {
        /* @nimbus pc=80183D50 word=39290001 op=addi */
        n_cycle_80183D50 = true;
        n_downcount -= 4;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_9 = v1;
    }
    n_80183D54: {
        /* @nimbus pc=80183D54 word=7D604830 op=slw */
        const u32 v0 = n_gpr_11;
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 & 0x3Fu);
        const u32 v3 = ((v2 >= 0x20u) ? 0x0u : (v0 << (v2 & 0x1Fu)));
        n_gpr_0 = v3;
    }
    n_80183D58: {
        /* @nimbus pc=80183D58 word=7C1A0000 op=cmp */
        const u32 v0 = n_gpr_26;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_80183D5C: {
        /* @nimbus pc=80183D5C word=4082FFF4 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->pc = 0x80183D50u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_80183D50;
        } else {
            cpu->gpr[11] = n_gpr_11;
        }
        if (n_cycle_80183D50) cpu->pc = 0x80183D60u;
        n_cycle_80183D50 = false;
    }
    n_80183D60: {
        /* @nimbus pc=80183D60 word=801D0000 op=lwz */
        cpu->pc = 0x80183D60u;
        n_downcount -= 8;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80183D64: {
        /* @nimbus pc=80183D64 word=5529D808 op=rlwinm */
        cpu->pc = 0x80183D64u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (nimbus_rotl32(v0, 0x1Bu) & 0xF8000000u);
        n_gpr_9 = v1;
    }
    n_80183D68: {
        /* @nimbus pc=80183D68 word=5400017E op=rlwinm */
        cpu->pc = 0x80183D68u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x7FFFFFFu);
        n_gpr_0 = v1;
    }
    n_80183D6C: {
        /* @nimbus pc=80183D6C word=7C004B78 op=or */
        cpu->pc = 0x80183D6Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v0 | v1);
        n_gpr_0 = v2;
    }
    n_80183D70: {
        /* @nimbus pc=80183D70 word=901D0000 op=stw */
        cpu->pc = 0x80183D70u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183D74: {
        /* @nimbus pc=80183D74 word=74090400 op=andis. */
        cpu->pc = 0x80183D74u;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 & 0x4000000u);
        n_gpr_9 = v1;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_80183D78: {
        /* @nimbus pc=80183D78 word=541F017E op=rlwinm */
        cpu->pc = 0x80183D78u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x7FFFFFFu);
        n_gpr_31 = v1;
    }
    n_80183D7C: {
        /* @nimbus pc=80183D7C word=41820008 op=bc */
        cpu->pc = 0x80183D7Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[31] = n_gpr_31;
            goto n_80183D84;
        }
    }
    n_80183D80: {
        /* @nimbus pc=80183D80 word=67FFF800 op=oris */
        cpu->pc = 0x80183D80u;
        n_downcount -= 1;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 | 0xF8000000u);
        n_gpr_31 = v1;
        cpu->gpr[31] = n_gpr_31;
    }
    n_80183D84: {
        /* @nimbus pc=80183D84 word=7FA3EB78 op=or */
        cpu->pc = 0x80183D84u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183D88: {
        /* @nimbus pc=80183D88 word=3BC00000 op=addi */
        cpu->pc = 0x80183D88u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_30 = v0;
        cpu->gpr[30] = n_gpr_30;
    }
    n_80183D8C: {
        /* @nimbus pc=80183D8C word=4800204D op=b */
        cpu->pc = 0x80183D8Cu;
        n_lr = 0x80183D90u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185DD8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183D90: {
        /* @nimbus pc=80183D90 word=7C1B1B96 op=divwu */
        cpu->pc = 0x80183D90u;
        n_downcount -= 47;
        const u32 v0 = n_gpr_27;
        const u32 v1 = n_gpr_3;
        const bool v2 = (v1 == 0x0u);
        const u32 v3 = (v2 ? 0x0u : (v0 / v1));
        n_gpr_0 = v3;
    }
    n_80183D94: {
        /* @nimbus pc=80183D94 word=7C0019D6 op=mullw */
        cpu->pc = 0x80183D94u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_3;
        const s64 v2 = (((s64)(((s32)(v0)))) * ((s64)(((s32)(v1)))));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_80183D98: {
        /* @nimbus pc=80183D98 word=7C00D851 op=subf */
        cpu->pc = 0x80183D98u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_27;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
        const u32 v4 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v3)) < (0)) ? 0x8u : ((v3 == 0x0u) ? 0x2u : 0x4u)) | v4)) & 15u);
    }
    n_80183D9C: {
        /* @nimbus pc=80183D9C word=41820008 op=bc */
        cpu->pc = 0x80183D9Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[0] = n_gpr_0;
            goto n_80183DA4;
        }
    }
    n_80183DA0: {
        /* @nimbus pc=80183DA0 word=7FC01850 op=subf */
        cpu->pc = 0x80183DA0u;
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_3;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_30 = v3;
    }
    n_80183DA4: {
        /* @nimbus pc=80183DA4 word=813D0000 op=lwz */
        cpu->pc = 0x80183DA4u;
        n_downcount -= 10;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80183DA8: {
        /* @nimbus pc=80183DA8 word=7C1EF850 op=subf */
        cpu->pc = 0x80183DA8u;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = n_gpr_31;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_80183DAC: {
        /* @nimbus pc=80183DAC word=7C00BA14 op=add */
        cpu->pc = 0x80183DACu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_23;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_80183DB0: {
        /* @nimbus pc=80183DB0 word=55290008 op=rlwinm */
        cpu->pc = 0x80183DB0u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0xF8000000u);
        n_gpr_9 = v1;
    }
    n_80183DB4: {
        /* @nimbus pc=80183DB4 word=5400017E op=rlwinm */
        cpu->pc = 0x80183DB4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x7FFFFFFu);
        n_gpr_0 = v1;
    }
    n_80183DB8: {
        /* @nimbus pc=80183DB8 word=7D290378 op=or */
        cpu->pc = 0x80183DB8u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = (v0 | v1);
        n_gpr_9 = v2;
    }
    n_80183DBC: {
        /* @nimbus pc=80183DBC word=913D0000 op=stw */
        cpu->pc = 0x80183DBCu;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183DC0: {
        /* @nimbus pc=80183DC0 word=800D8840 op=lwz */
        cpu->pc = 0x80183DC0u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80183DC4: {
        /* @nimbus pc=80183DC4 word=2C000000 op=cmpi */
        cpu->pc = 0x80183DC4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183DC8: {
        /* @nimbus pc=80183DC8 word=40820358 op=bc */
        cpu->pc = 0x80183DC8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80184120;
        }
    }
    n_80183DCC: {
        /* @nimbus pc=80183DCC word=38000001 op=addi */
        cpu->pc = 0x80183DCCu;
        n_downcount -= 5;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_80183DD0: {
        /* @nimbus pc=80183DD0 word=900D8840 op=stw */
        cpu->pc = 0x80183DD0u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183DD4: {
        /* @nimbus pc=80183DD4 word=3BE00000 op=addi */
        cpu->pc = 0x80183DD4u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_31 = v0;
        cpu->gpr[31] = n_gpr_31;
    }
    n_80183DD8: {
        /* @nimbus pc=80183DD8 word=7FA3EB78 op=or */
        cpu->pc = 0x80183DD8u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183DDC: {
        /* @nimbus pc=80183DDC word=48001FFD op=b */
        cpu->pc = 0x80183DDCu;
        n_lr = 0x80183DE0u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185DD8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183DE0: {
        /* @nimbus pc=80183DE0 word=7C1B1B96 op=divwu */
        cpu->pc = 0x80183DE0u;
        n_downcount -= 47;
        const u32 v0 = n_gpr_27;
        const u32 v1 = n_gpr_3;
        const bool v2 = (v1 == 0x0u);
        const u32 v3 = (v2 ? 0x0u : (v0 / v1));
        n_gpr_0 = v3;
    }
    n_80183DE4: {
        /* @nimbus pc=80183DE4 word=7C0019D6 op=mullw */
        cpu->pc = 0x80183DE4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_3;
        const s64 v2 = (((s64)(((s32)(v0)))) * ((s64)(((s32)(v1)))));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_80183DE8: {
        /* @nimbus pc=80183DE8 word=7C00D851 op=subf */
        cpu->pc = 0x80183DE8u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_27;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
        const u32 v4 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v3)) < (0)) ? 0x8u : ((v3 == 0x0u) ? 0x2u : 0x4u)) | v4)) & 15u);
    }
    n_80183DEC: {
        /* @nimbus pc=80183DEC word=41820008 op=bc */
        cpu->pc = 0x80183DECu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[0] = n_gpr_0;
            goto n_80183DF4;
        }
    }
    n_80183DF0: {
        /* @nimbus pc=80183DF0 word=7FE01850 op=subf */
        cpu->pc = 0x80183DF0u;
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_3;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_31 = v3;
    }
    n_80183DF4: {
        /* @nimbus pc=80183DF4 word=2C1F0000 op=cmpi */
        cpu->pc = 0x80183DF4u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183DF8: {
        /* @nimbus pc=80183DF8 word=41820030 op=bc */
        cpu->pc = 0x80183DF8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80183E28;
        }
    }
    n_80183DFC: {
        /* @nimbus pc=80183DFC word=3C608034 op=addis */
        cpu->pc = 0x80183DFCu;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_80183E00: {
        /* @nimbus pc=80183E00 word=3C808034 op=addis */
        cpu->pc = 0x80183E00u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_80183E04: {
        /* @nimbus pc=80183E04 word=3CC08034 op=addis */
        cpu->pc = 0x80183E04u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_80183E08: {
        /* @nimbus pc=80183E08 word=3863DA84 op=addi */
        cpu->pc = 0x80183E08u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFDA84u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183E0C: {
        /* @nimbus pc=80183E0C word=3884D5A8 op=addi */
        cpu->pc = 0x80183E0Cu;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80183E10: {
        /* @nimbus pc=80183E10 word=38C6D5E8 op=addi */
        cpu->pc = 0x80183E10u;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80183E14: {
        /* @nimbus pc=80183E14 word=38A00C84 op=addi */
        cpu->pc = 0x80183E14u;
        const u32 v0 = (0x0u + 0xC84u);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80183E18: {
        /* @nimbus pc=80183E18 word=4BFFA64D op=b */
        cpu->pc = 0x80183E18u;
        n_lr = 0x80183E1Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183E1C: {
        /* @nimbus pc=80183E1C word=2C030000 op=cmpi */
        cpu->pc = 0x80183E1Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183E20: {
        /* @nimbus pc=80183E20 word=40820008 op=bc */
        cpu->pc = 0x80183E20u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80183E28;
        }
    }
    n_80183E24: {
        /* @nimbus pc=80183E24 word=00000001 op=unknown */
    }
    n_80183E28: {
        /* @nimbus pc=80183E28 word=39200001 op=addi */
        cpu->pc = 0x80183E28u;
        n_downcount -= 6;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_9 = v0;
    }
    n_80183E2C: {
        /* @nimbus pc=80183E2C word=912D8840 op=stw */
        cpu->pc = 0x80183E2Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183E30: {
        /* @nimbus pc=80183E30 word=801D0000 op=lwz */
        cpu->pc = 0x80183E30u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80183E34: {
        /* @nimbus pc=80183E34 word=74090400 op=andis. */
        cpu->pc = 0x80183E34u;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 & 0x4000000u);
        n_gpr_9 = v1;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_80183E38: {
        /* @nimbus pc=80183E38 word=5400017E op=rlwinm */
        cpu->pc = 0x80183E38u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x7FFFFFFu);
        n_gpr_0 = v1;
    }
    n_80183E3C: {
        /* @nimbus pc=80183E3C word=41820008 op=bc */
        cpu->pc = 0x80183E3Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80183E44;
        }
    }
    n_80183E40: {
        /* @nimbus pc=80183E40 word=6400F800 op=oris */
        cpu->pc = 0x80183E40u;
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (v0 | 0xF8000000u);
        n_gpr_0 = v1;
    }
    n_80183E44: {
        /* @nimbus pc=80183E44 word=7C00C040 op=cmpl */
        cpu->pc = 0x80183E44u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_24;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((v0 < v1) ? 0x8u : ((v0 > v1) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_80183E48: {
        /* @nimbus pc=80183E48 word=40800030 op=bc */
        cpu->pc = 0x80183E48u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Fu) & 0x1u) == 0x0u))) {
            goto n_80183E78;
        }
    }
    n_80183E4C: {
        /* @nimbus pc=80183E4C word=3C608034 op=addis */
        cpu->pc = 0x80183E4Cu;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_80183E50: {
        /* @nimbus pc=80183E50 word=3C808034 op=addis */
        cpu->pc = 0x80183E50u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_80183E54: {
        /* @nimbus pc=80183E54 word=3CC08034 op=addis */
        cpu->pc = 0x80183E54u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_80183E58: {
        /* @nimbus pc=80183E58 word=3863DAA8 op=addi */
        cpu->pc = 0x80183E58u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFDAA8u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183E5C: {
        /* @nimbus pc=80183E5C word=3884D5A8 op=addi */
        cpu->pc = 0x80183E5Cu;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80183E60: {
        /* @nimbus pc=80183E60 word=38C6D5E8 op=addi */
        cpu->pc = 0x80183E60u;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80183E64: {
        /* @nimbus pc=80183E64 word=38A00C85 op=addi */
        cpu->pc = 0x80183E64u;
        const u32 v0 = (0x0u + 0xC85u);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80183E68: {
        /* @nimbus pc=80183E68 word=4BFFA5FD op=b */
        cpu->pc = 0x80183E68u;
        n_lr = 0x80183E6Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183E6C: {
        /* @nimbus pc=80183E6C word=2C030000 op=cmpi */
        cpu->pc = 0x80183E6Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183E70: {
        /* @nimbus pc=80183E70 word=40820008 op=bc */
        cpu->pc = 0x80183E70u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80183E78;
        }
    }
    n_80183E74: {
        /* @nimbus pc=80183E74 word=00000001 op=unknown */
    }
    n_80183E78: {
        /* @nimbus pc=80183E78 word=38000001 op=addi */
        cpu->pc = 0x80183E78u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_80183E7C: {
        /* @nimbus pc=80183E7C word=900D8840 op=stw */
        cpu->pc = 0x80183E7Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183E80: {
        /* @nimbus pc=80183E80 word=7F83E378 op=or */
        cpu->pc = 0x80183E80u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183E84: {
        /* @nimbus pc=80183E84 word=48001E75 op=b */
        cpu->pc = 0x80183E84u;
        n_lr = 0x80183E88u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185CF8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183E88: {
        /* @nimbus pc=80183E88 word=7C7E1B78 op=or */
        cpu->pc = 0x80183E88u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
        cpu->gpr[30] = n_gpr_30;
    }
    n_80183E8C: {
        /* @nimbus pc=80183E8C word=7F83E378 op=or */
        cpu->pc = 0x80183E8Cu;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183E90: {
        /* @nimbus pc=80183E90 word=48001EB5 op=b */
        cpu->pc = 0x80183E90u;
        n_lr = 0x80183E94u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185D44u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183E94: {
        /* @nimbus pc=80183E94 word=3BDE0004 op=addi */
        cpu->pc = 0x80183E94u;
        n_downcount -= 5;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_30 = v1;
    }
    n_80183E98: {
        /* @nimbus pc=80183E98 word=7FDCF214 op=add */
        cpu->pc = 0x80183E98u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_30 = v3;
    }
    n_80183E9C: {
        /* @nimbus pc=80183E9C word=7FDE1A14 op=add */
        cpu->pc = 0x80183E9Cu;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_30 = v3;
    }
    n_80183EA0: {
        /* @nimbus pc=80183EA0 word=7C1EE800 op=cmp */
        cpu->pc = 0x80183EA0u;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = n_gpr_29;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_80183EA4: {
        /* @nimbus pc=80183EA4 word=41820030 op=bc */
        cpu->pc = 0x80183EA4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80183ED4;
        }
    }
    n_80183EA8: {
        /* @nimbus pc=80183EA8 word=3C608034 op=addis */
        cpu->pc = 0x80183EA8u;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_80183EAC: {
        /* @nimbus pc=80183EAC word=3C808034 op=addis */
        cpu->pc = 0x80183EACu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_80183EB0: {
        /* @nimbus pc=80183EB0 word=3CC08034 op=addis */
        cpu->pc = 0x80183EB0u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_80183EB4: {
        /* @nimbus pc=80183EB4 word=3863DAD0 op=addi */
        cpu->pc = 0x80183EB4u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFDAD0u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183EB8: {
        /* @nimbus pc=80183EB8 word=3884D5A8 op=addi */
        cpu->pc = 0x80183EB8u;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80183EBC: {
        /* @nimbus pc=80183EBC word=38C6D5E8 op=addi */
        cpu->pc = 0x80183EBCu;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80183EC0: {
        /* @nimbus pc=80183EC0 word=38A00C86 op=addi */
        cpu->pc = 0x80183EC0u;
        const u32 v0 = (0x0u + 0xC86u);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80183EC4: {
        /* @nimbus pc=80183EC4 word=4BFFA5A1 op=b */
        cpu->pc = 0x80183EC4u;
        n_lr = 0x80183EC8u;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183EC8: {
        /* @nimbus pc=80183EC8 word=2C030000 op=cmpi */
        cpu->pc = 0x80183EC8u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183ECC: {
        /* @nimbus pc=80183ECC word=40820008 op=bc */
        cpu->pc = 0x80183ECCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80183ED4;
        }
    }
    n_80183ED0: {
        /* @nimbus pc=80183ED0 word=00000001 op=unknown */
    }
    n_80183ED4: {
        /* @nimbus pc=80183ED4 word=39200001 op=addi */
        cpu->pc = 0x80183ED4u;
        n_downcount -= 6;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_9 = v0;
    }
    n_80183ED8: {
        /* @nimbus pc=80183ED8 word=912D8840 op=stw */
        cpu->pc = 0x80183ED8u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183EDC: {
        /* @nimbus pc=80183EDC word=801C0000 op=lwz */
        cpu->pc = 0x80183EDCu;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80183EE0: {
        /* @nimbus pc=80183EE0 word=74090400 op=andis. */
        cpu->pc = 0x80183EE0u;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 & 0x4000000u);
        n_gpr_9 = v1;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_80183EE4: {
        /* @nimbus pc=80183EE4 word=5400017E op=rlwinm */
        cpu->pc = 0x80183EE4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x7FFFFFFu);
        n_gpr_0 = v1;
    }
    n_80183EE8: {
        /* @nimbus pc=80183EE8 word=41820008 op=bc */
        cpu->pc = 0x80183EE8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80183EF0;
        }
    }
    n_80183EEC: {
        /* @nimbus pc=80183EEC word=6400F800 op=oris */
        cpu->pc = 0x80183EECu;
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (v0 | 0xF8000000u);
        n_gpr_0 = v1;
    }
    n_80183EF0: {
        /* @nimbus pc=80183EF0 word=2C00003B op=cmpi */
        cpu->pc = 0x80183EF0u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x3Bu))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x3Bu))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183EF4: {
        /* @nimbus pc=80183EF4 word=41810030 op=bc */
        cpu->pc = 0x80183EF4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Eu) & 0x1u) == 0x1u))) {
            goto n_80183F24;
        }
    }
    n_80183EF8: {
        /* @nimbus pc=80183EF8 word=3C608034 op=addis */
        cpu->pc = 0x80183EF8u;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_80183EFC: {
        /* @nimbus pc=80183EFC word=3C808034 op=addis */
        cpu->pc = 0x80183EFCu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_80183F00: {
        /* @nimbus pc=80183F00 word=3CC08034 op=addis */
        cpu->pc = 0x80183F00u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_80183F04: {
        /* @nimbus pc=80183F04 word=3863DAF8 op=addi */
        cpu->pc = 0x80183F04u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFDAF8u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183F08: {
        /* @nimbus pc=80183F08 word=3884D5A8 op=addi */
        cpu->pc = 0x80183F08u;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80183F0C: {
        /* @nimbus pc=80183F0C word=38C6D5E8 op=addi */
        cpu->pc = 0x80183F0Cu;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80183F10: {
        /* @nimbus pc=80183F10 word=38A00C87 op=addi */
        cpu->pc = 0x80183F10u;
        const u32 v0 = (0x0u + 0xC87u);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80183F14: {
        /* @nimbus pc=80183F14 word=4BFFA551 op=b */
        cpu->pc = 0x80183F14u;
        n_lr = 0x80183F18u;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183F18: {
        /* @nimbus pc=80183F18 word=2C030000 op=cmpi */
        cpu->pc = 0x80183F18u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183F1C: {
        /* @nimbus pc=80183F1C word=40820008 op=bc */
        cpu->pc = 0x80183F1Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80183F24;
        }
    }
    n_80183F20: {
        /* @nimbus pc=80183F20 word=00000001 op=unknown */
    }
    n_80183F24: {
        /* @nimbus pc=80183F24 word=38000001 op=addi */
        cpu->pc = 0x80183F24u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_80183F28: {
        /* @nimbus pc=80183F28 word=900D8840 op=stw */
        cpu->pc = 0x80183F28u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183F2C: {
        /* @nimbus pc=80183F2C word=7FA3EB78 op=or */
        cpu->pc = 0x80183F2Cu;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183F30: {
        /* @nimbus pc=80183F30 word=48001DC9 op=b */
        cpu->pc = 0x80183F30u;
        n_lr = 0x80183F34u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185CF8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183F34: {
        /* @nimbus pc=80183F34 word=7C7E1B78 op=or */
        cpu->pc = 0x80183F34u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 | v1);
        n_gpr_30 = v2;
        cpu->gpr[30] = n_gpr_30;
    }
    n_80183F38: {
        /* @nimbus pc=80183F38 word=7FA3EB78 op=or */
        cpu->pc = 0x80183F38u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183F3C: {
        /* @nimbus pc=80183F3C word=48001E09 op=b */
        cpu->pc = 0x80183F3Cu;
        n_lr = 0x80183F40u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185D44u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183F40: {
        /* @nimbus pc=80183F40 word=3BDE0004 op=addi */
        cpu->pc = 0x80183F40u;
        n_downcount -= 5;
        const u32 v0 = n_gpr_30;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_30 = v1;
    }
    n_80183F44: {
        /* @nimbus pc=80183F44 word=7FDDF214 op=add */
        cpu->pc = 0x80183F44u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_30 = v3;
    }
    n_80183F48: {
        /* @nimbus pc=80183F48 word=7FDE1A14 op=add */
        cpu->pc = 0x80183F48u;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = n_gpr_3;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_30 = v3;
    }
    n_80183F4C: {
        /* @nimbus pc=80183F4C word=7C1EC800 op=cmp */
        cpu->pc = 0x80183F4Cu;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = n_gpr_25;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_80183F50: {
        /* @nimbus pc=80183F50 word=41820030 op=bc */
        cpu->pc = 0x80183F50u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80183F80;
        }
    }
    n_80183F54: {
        /* @nimbus pc=80183F54 word=3C608034 op=addis */
        cpu->pc = 0x80183F54u;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_80183F58: {
        /* @nimbus pc=80183F58 word=3C808034 op=addis */
        cpu->pc = 0x80183F58u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_80183F5C: {
        /* @nimbus pc=80183F5C word=3CC08034 op=addis */
        cpu->pc = 0x80183F5Cu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_80183F60: {
        /* @nimbus pc=80183F60 word=3863DA60 op=addi */
        cpu->pc = 0x80183F60u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFDA60u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183F64: {
        /* @nimbus pc=80183F64 word=3884D5A8 op=addi */
        cpu->pc = 0x80183F64u;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80183F68: {
        /* @nimbus pc=80183F68 word=38C6D5E8 op=addi */
        cpu->pc = 0x80183F68u;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80183F6C: {
        /* @nimbus pc=80183F6C word=38A00C88 op=addi */
        cpu->pc = 0x80183F6Cu;
        const u32 v0 = (0x0u + 0xC88u);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80183F70: {
        /* @nimbus pc=80183F70 word=4BFFA4F5 op=b */
        cpu->pc = 0x80183F70u;
        n_lr = 0x80183F74u;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183F74: {
        /* @nimbus pc=80183F74 word=2C030000 op=cmpi */
        cpu->pc = 0x80183F74u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183F78: {
        /* @nimbus pc=80183F78 word=40820008 op=bc */
        cpu->pc = 0x80183F78u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80183F80;
        }
    }
    n_80183F7C: {
        /* @nimbus pc=80183F7C word=00000001 op=unknown */
    }
    n_80183F80: {
        /* @nimbus pc=80183F80 word=38000001 op=addi */
        cpu->pc = 0x80183F80u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_80183F84: {
        /* @nimbus pc=80183F84 word=900D8840 op=stw */
        cpu->pc = 0x80183F84u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183F88: {
        /* @nimbus pc=80183F88 word=7FA3EB78 op=or */
        cpu->pc = 0x80183F88u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183F8C: {
        /* @nimbus pc=80183F8C word=48001E35 op=b */
        cpu->pc = 0x80183F8Cu;
        n_lr = 0x80183F90u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185DC0u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183F90: {
        /* @nimbus pc=80183F90 word=7F7FDB78 op=or */
        cpu->pc = 0x80183F90u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_27;
        const u32 v1 = n_gpr_27;
        const u32 v2 = (v0 | v1);
        n_gpr_31 = v2;
    }
    n_80183F94: {
        /* @nimbus pc=80183F94 word=7F601839 op=and */
        cpu->pc = 0x80183F94u;
        const u32 v0 = n_gpr_27;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 & v1);
        n_gpr_0 = v2;
        cpu->gpr[0] = n_gpr_0;
        const u32 v3 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v2)) < (0)) ? 0x8u : ((v2 == 0x0u) ? 0x2u : 0x4u)) | v3)) & 15u);
    }
    n_80183F98: {
        /* @nimbus pc=80183F98 word=41820010 op=bc */
        cpu->pc = 0x80183F98u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80183FA8;
        }
    }
    n_80183F9C: {
        /* @nimbus pc=80183F9C word=3BFF0004 op=addi */
        n_cycle_80183F9C = true;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_31 = v1;
    }
    n_80183FA0: {
        /* @nimbus pc=80183FA0 word=7FE91839 op=and */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 & v1);
        n_gpr_9 = v2;
        cpu->gpr[9] = n_gpr_9;
        const u32 v3 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v2)) < (0)) ? 0x8u : ((v2 == 0x0u) ? 0x2u : 0x4u)) | v3)) & 15u);
    }
    n_80183FA4: {
        /* @nimbus pc=80183FA4 word=4082FFF8 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->gpr[31] = n_gpr_31;
                cpu->pc = 0x80183F9Cu;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_80183F9C;
        }
        if (n_cycle_80183F9C) cpu->pc = 0x80183FA8u;
        n_cycle_80183F9C = false;
    }
    n_80183FA8: {
        /* @nimbus pc=80183FA8 word=800D8840 op=lwz */
        cpu->pc = 0x80183FA8u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80183FAC: {
        /* @nimbus pc=80183FAC word=2C000000 op=cmpi */
        cpu->pc = 0x80183FACu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183FB0: {
        /* @nimbus pc=80183FB0 word=40820058 op=bc */
        cpu->pc = 0x80183FB0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80184008;
        }
    }
    n_80183FB4: {
        /* @nimbus pc=80183FB4 word=38000001 op=addi */
        cpu->pc = 0x80183FB4u;
        n_downcount -= 6;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_80183FB8: {
        /* @nimbus pc=80183FB8 word=900D8840 op=stw */
        cpu->pc = 0x80183FB8u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80183FBC: {
        /* @nimbus pc=80183FBC word=3BDFFFFC op=addi */
        cpu->pc = 0x80183FBCu;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 + 0xFFFFFFFCu);
        n_gpr_30 = v1;
    }
    n_80183FC0: {
        /* @nimbus pc=80183FC0 word=7FDDF050 op=subf */
        cpu->pc = 0x80183FC0u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_30 = v3;
        cpu->gpr[30] = n_gpr_30;
    }
    n_80183FC4: {
        /* @nimbus pc=80183FC4 word=7FA3EB78 op=or */
        cpu->pc = 0x80183FC4u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183FC8: {
        /* @nimbus pc=80183FC8 word=48001D31 op=b */
        cpu->pc = 0x80183FC8u;
        n_lr = 0x80183FCCu;
        cpu->lr = n_lr;
        cpu->pc = 0x80185CF8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183FCC: {
        /* @nimbus pc=80183FCC word=7C1E1800 op=cmp */
        cpu->pc = 0x80183FCCu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_gpr_3;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_80183FD0: {
        /* @nimbus pc=80183FD0 word=41820030 op=bc */
        cpu->pc = 0x80183FD0u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80184000;
        }
    }
    n_80183FD4: {
        /* @nimbus pc=80183FD4 word=3C608034 op=addis */
        cpu->pc = 0x80183FD4u;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_80183FD8: {
        /* @nimbus pc=80183FD8 word=3C808034 op=addis */
        cpu->pc = 0x80183FD8u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_80183FDC: {
        /* @nimbus pc=80183FDC word=3CC08034 op=addis */
        cpu->pc = 0x80183FDCu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_80183FE0: {
        /* @nimbus pc=80183FE0 word=3863D574 op=addi */
        cpu->pc = 0x80183FE0u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFD574u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80183FE4: {
        /* @nimbus pc=80183FE4 word=3884D5A8 op=addi */
        cpu->pc = 0x80183FE4u;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80183FE8: {
        /* @nimbus pc=80183FE8 word=38C6D5E8 op=addi */
        cpu->pc = 0x80183FE8u;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80183FEC: {
        /* @nimbus pc=80183FEC word=38A00289 op=addi */
        cpu->pc = 0x80183FECu;
        const u32 v0 = (0x0u + 0x289u);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80183FF0: {
        /* @nimbus pc=80183FF0 word=4BFFA475 op=b */
        cpu->pc = 0x80183FF0u;
        n_lr = 0x80183FF4u;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80183FF4: {
        /* @nimbus pc=80183FF4 word=2C030000 op=cmpi */
        cpu->pc = 0x80183FF4u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80183FF8: {
        /* @nimbus pc=80183FF8 word=40820008 op=bc */
        cpu->pc = 0x80183FF8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80184000;
        }
    }
    n_80183FFC: {
        /* @nimbus pc=80183FFC word=00000001 op=unknown */
    }
    n_80184000: {
        /* @nimbus pc=80184000 word=38000000 op=addi */
        cpu->pc = 0x80184000u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_80184004: {
        /* @nimbus pc=80184004 word=900D8840 op=stw */
        cpu->pc = 0x80184004u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80184008: {
        /* @nimbus pc=80184008 word=801D0000 op=lwz */
        cpu->pc = 0x80184008u;
        n_downcount -= 4;
        const u32 v0 = n_gpr_29;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_8018400C: {
        /* @nimbus pc=8018400C word=74090400 op=andis. */
        cpu->pc = 0x8018400Cu;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 & 0x4000000u);
        n_gpr_9 = v1;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_80184010: {
        /* @nimbus pc=80184010 word=5400017E op=rlwinm */
        cpu->pc = 0x80184010u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x7FFFFFFu);
        n_gpr_0 = v1;
    }
    n_80184014: {
        /* @nimbus pc=80184014 word=41820008 op=bc */
        cpu->pc = 0x80184014u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8018401C;
        }
    }
    n_80184018: {
        /* @nimbus pc=80184018 word=6400F800 op=oris */
        cpu->pc = 0x80184018u;
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (v0 | 0xF8000000u);
        n_gpr_0 = v1;
    }
    n_8018401C: {
        /* @nimbus pc=8018401C word=7C1F0214 op=add */
        cpu->pc = 0x8018401Cu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_80184020: {
        /* @nimbus pc=80184020 word=7C00C800 op=cmp */
        cpu->pc = 0x80184020u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_25;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_80184024: {
        /* @nimbus pc=80184024 word=41820030 op=bc */
        cpu->pc = 0x80184024u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80184054;
        }
    }
    n_80184028: {
        /* @nimbus pc=80184028 word=3C608034 op=addis */
        cpu->pc = 0x80184028u;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_8018402C: {
        /* @nimbus pc=8018402C word=3C808034 op=addis */
        cpu->pc = 0x8018402Cu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_80184030: {
        /* @nimbus pc=80184030 word=3CC08034 op=addis */
        cpu->pc = 0x80184030u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_80184034: {
        /* @nimbus pc=80184034 word=3863DB14 op=addi */
        cpu->pc = 0x80184034u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFDB14u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80184038: {
        /* @nimbus pc=80184038 word=3884D5A8 op=addi */
        cpu->pc = 0x80184038u;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_8018403C: {
        /* @nimbus pc=8018403C word=38C6D5E8 op=addi */
        cpu->pc = 0x8018403Cu;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80184040: {
        /* @nimbus pc=80184040 word=38A00C89 op=addi */
        cpu->pc = 0x80184040u;
        const u32 v0 = (0x0u + 0xC89u);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80184044: {
        /* @nimbus pc=80184044 word=4BFFA421 op=b */
        cpu->pc = 0x80184044u;
        n_lr = 0x80184048u;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80184048: {
        /* @nimbus pc=80184048 word=2C030000 op=cmpi */
        cpu->pc = 0x80184048u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_8018404C: {
        /* @nimbus pc=8018404C word=40820008 op=bc */
        cpu->pc = 0x8018404Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80184054;
        }
    }
    n_80184050: {
        /* @nimbus pc=80184050 word=00000001 op=unknown */
    }
    n_80184054: {
        /* @nimbus pc=80184054 word=38000001 op=addi */
        cpu->pc = 0x80184054u;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_80184058: {
        /* @nimbus pc=80184058 word=900D8840 op=stw */
        cpu->pc = 0x80184058u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_8018405C: {
        /* @nimbus pc=8018405C word=7FA3EB78 op=or */
        cpu->pc = 0x8018405Cu;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80184060: {
        /* @nimbus pc=80184060 word=48001D61 op=b */
        cpu->pc = 0x80184060u;
        n_lr = 0x80184064u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185DC0u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80184064: {
        /* @nimbus pc=80184064 word=7F7FDB78 op=or */
        cpu->pc = 0x80184064u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_27;
        const u32 v1 = n_gpr_27;
        const u32 v2 = (v0 | v1);
        n_gpr_31 = v2;
    }
    n_80184068: {
        /* @nimbus pc=80184068 word=7FE01839 op=and */
        cpu->pc = 0x80184068u;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 & v1);
        n_gpr_0 = v2;
        cpu->gpr[0] = n_gpr_0;
        const u32 v3 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v2)) < (0)) ? 0x8u : ((v2 == 0x0u) ? 0x2u : 0x4u)) | v3)) & 15u);
    }
    n_8018406C: {
        /* @nimbus pc=8018406C word=41820010 op=bc */
        cpu->pc = 0x8018406Cu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_8018407C;
        }
    }
    n_80184070: {
        /* @nimbus pc=80184070 word=3BFF0004 op=addi */
        n_cycle_80184070 = true;
        n_downcount -= 3;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_31 = v1;
    }
    n_80184074: {
        /* @nimbus pc=80184074 word=7FE91839 op=and */
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_3;
        const u32 v2 = (v0 & v1);
        n_gpr_9 = v2;
        cpu->gpr[9] = n_gpr_9;
        const u32 v3 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v2)) < (0)) ? 0x8u : ((v2 == 0x0u) ? 0x2u : 0x4u)) | v3)) & 15u);
    }
    n_80184078: {
        /* @nimbus pc=80184078 word=4082FFF8 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->gpr[31] = n_gpr_31;
                cpu->pc = 0x80184070u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_80184070;
        }
        if (n_cycle_80184070) cpu->pc = 0x8018407Cu;
        n_cycle_80184070 = false;
    }
    n_8018407C: {
        /* @nimbus pc=8018407C word=800D8840 op=lwz */
        cpu->pc = 0x8018407Cu;
        n_downcount -= 3;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80184080: {
        /* @nimbus pc=80184080 word=2C000000 op=cmpi */
        cpu->pc = 0x80184080u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80184084: {
        /* @nimbus pc=80184084 word=40820058 op=bc */
        cpu->pc = 0x80184084u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_801840DC;
        }
    }
    n_80184088: {
        /* @nimbus pc=80184088 word=38000001 op=addi */
        cpu->pc = 0x80184088u;
        n_downcount -= 6;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_8018408C: {
        /* @nimbus pc=8018408C word=900D8840 op=stw */
        cpu->pc = 0x8018408Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80184090: {
        /* @nimbus pc=80184090 word=3BDFFFFC op=addi */
        cpu->pc = 0x80184090u;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 + 0xFFFFFFFCu);
        n_gpr_30 = v1;
    }
    n_80184094: {
        /* @nimbus pc=80184094 word=7FDDF050 op=subf */
        cpu->pc = 0x80184094u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_30 = v3;
        cpu->gpr[30] = n_gpr_30;
    }
    n_80184098: {
        /* @nimbus pc=80184098 word=7FA3EB78 op=or */
        cpu->pc = 0x80184098u;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8018409C: {
        /* @nimbus pc=8018409C word=48001C5D op=b */
        cpu->pc = 0x8018409Cu;
        n_lr = 0x801840A0u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185CF8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801840A0: {
        /* @nimbus pc=801840A0 word=7C1E1800 op=cmp */
        cpu->pc = 0x801840A0u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_30;
        const u32 v1 = n_gpr_3;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_801840A4: {
        /* @nimbus pc=801840A4 word=41820030 op=bc */
        cpu->pc = 0x801840A4u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801840D4;
        }
    }
    n_801840A8: {
        /* @nimbus pc=801840A8 word=3C608034 op=addis */
        cpu->pc = 0x801840A8u;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_801840AC: {
        /* @nimbus pc=801840AC word=3C808034 op=addis */
        cpu->pc = 0x801840ACu;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_801840B0: {
        /* @nimbus pc=801840B0 word=3CC08034 op=addis */
        cpu->pc = 0x801840B0u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_801840B4: {
        /* @nimbus pc=801840B4 word=3863D574 op=addi */
        cpu->pc = 0x801840B4u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFD574u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801840B8: {
        /* @nimbus pc=801840B8 word=3884D5A8 op=addi */
        cpu->pc = 0x801840B8u;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_801840BC: {
        /* @nimbus pc=801840BC word=38C6D5E8 op=addi */
        cpu->pc = 0x801840BCu;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_801840C0: {
        /* @nimbus pc=801840C0 word=38A00289 op=addi */
        cpu->pc = 0x801840C0u;
        const u32 v0 = (0x0u + 0x289u);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_801840C4: {
        /* @nimbus pc=801840C4 word=4BFFA3A1 op=b */
        cpu->pc = 0x801840C4u;
        n_lr = 0x801840C8u;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801840C8: {
        /* @nimbus pc=801840C8 word=2C030000 op=cmpi */
        cpu->pc = 0x801840C8u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801840CC: {
        /* @nimbus pc=801840CC word=40820008 op=bc */
        cpu->pc = 0x801840CCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_801840D4;
        }
    }
    n_801840D0: {
        /* @nimbus pc=801840D0 word=00000001 op=unknown */
    }
    n_801840D4: {
        /* @nimbus pc=801840D4 word=38000000 op=addi */
        cpu->pc = 0x801840D4u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_801840D8: {
        /* @nimbus pc=801840D8 word=900D8840 op=stw */
        cpu->pc = 0x801840D8u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801840DC: {
        /* @nimbus pc=801840DC word=7C1FD396 op=divwu */
        cpu->pc = 0x801840DCu;
        n_downcount -= 47;
        const u32 v0 = n_gpr_31;
        const u32 v1 = n_gpr_26;
        const bool v2 = (v1 == 0x0u);
        const u32 v3 = (v2 ? 0x0u : (v0 / v1));
        n_gpr_0 = v3;
    }
    n_801840E0: {
        /* @nimbus pc=801840E0 word=7C00D1D6 op=mullw */
        cpu->pc = 0x801840E0u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_26;
        const s64 v2 = (((s64)(((s32)(v0)))) * ((s64)(((s32)(v1)))));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_801840E4: {
        /* @nimbus pc=801840E4 word=7C1F0000 op=cmp */
        cpu->pc = 0x801840E4u;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_801840E8: {
        /* @nimbus pc=801840E8 word=41820030 op=bc */
        cpu->pc = 0x801840E8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_80184118;
        }
    }
    n_801840EC: {
        /* @nimbus pc=801840EC word=3C608034 op=addis */
        cpu->pc = 0x801840ECu;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_801840F0: {
        /* @nimbus pc=801840F0 word=3C808034 op=addis */
        cpu->pc = 0x801840F0u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_801840F4: {
        /* @nimbus pc=801840F4 word=3CC08034 op=addis */
        cpu->pc = 0x801840F4u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_801840F8: {
        /* @nimbus pc=801840F8 word=3863DB5C op=addi */
        cpu->pc = 0x801840F8u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFDB5Cu);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801840FC: {
        /* @nimbus pc=801840FC word=3884D5A8 op=addi */
        cpu->pc = 0x801840FCu;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80184100: {
        /* @nimbus pc=80184100 word=38C6D5E8 op=addi */
        cpu->pc = 0x80184100u;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80184104: {
        /* @nimbus pc=80184104 word=38A00C8A op=addi */
        cpu->pc = 0x80184104u;
        const u32 v0 = (0x0u + 0xC8Au);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80184108: {
        /* @nimbus pc=80184108 word=4BFFA35D op=b */
        cpu->pc = 0x80184108u;
        n_lr = 0x8018410Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8018410C: {
        /* @nimbus pc=8018410C word=2C030000 op=cmpi */
        cpu->pc = 0x8018410Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80184110: {
        /* @nimbus pc=80184110 word=40820008 op=bc */
        cpu->pc = 0x80184110u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80184118;
        }
    }
    n_80184114: {
        /* @nimbus pc=80184114 word=00000001 op=unknown */
    }
    n_80184118: {
        /* @nimbus pc=80184118 word=38000000 op=addi */
        cpu->pc = 0x80184118u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_8018411C: {
        /* @nimbus pc=8018411C word=900D8840 op=stw */
        cpu->pc = 0x8018411Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80184120: {
        /* @nimbus pc=80184120 word=7FBCEB78 op=or */
        cpu->pc = 0x80184120u;
        n_downcount -= 2;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_29;
        const u32 v2 = (v0 | v1);
        n_gpr_28 = v2;
    }
    n_80184124: {
        /* @nimbus pc=80184124 word=480000FC op=b */
        cpu->pc = 0x80184124u;
        goto n_80184220;
    }
    n_80184128: {
        /* @nimbus pc=80184128 word=7F83E378 op=or */
        cpu->pc = 0x80184128u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8018412C: {
        /* @nimbus pc=8018412C word=3B600000 op=addi */
        cpu->pc = 0x8018412Cu;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_27 = v0;
        cpu->gpr[27] = n_gpr_27;
    }
    n_80184130: {
        /* @nimbus pc=80184130 word=48001CA9 op=b */
        cpu->pc = 0x80184130u;
        n_lr = 0x80184134u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185DD8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_80184134: {
        /* @nimbus pc=80184134 word=393C0004 op=addi */
        cpu->pc = 0x80184134u;
        n_downcount -= 49;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x4u);
        n_gpr_9 = v1;
    }
    n_80184138: {
        /* @nimbus pc=80184138 word=7C091B96 op=divwu */
        cpu->pc = 0x80184138u;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_gpr_3;
        const bool v2 = (v1 == 0x0u);
        const u32 v3 = (v2 ? 0x0u : (v0 / v1));
        n_gpr_0 = v3;
    }
    n_8018413C: {
        /* @nimbus pc=8018413C word=7D3D4B78 op=or */
        cpu->pc = 0x8018413Cu;
        const u32 v0 = n_gpr_9;
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v0 | v1);
        n_gpr_29 = v2;
        cpu->gpr[29] = n_gpr_29;
    }
    n_80184140: {
        /* @nimbus pc=80184140 word=7C0019D6 op=mullw */
        cpu->pc = 0x80184140u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_3;
        const s64 v2 = (((s64)(((s32)(v0)))) * ((s64)(((s32)(v1)))));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_80184144: {
        /* @nimbus pc=80184144 word=7D204851 op=subf */
        cpu->pc = 0x80184144u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_9 = v3;
        const u32 v4 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v3)) < (0)) ? 0x8u : ((v3 == 0x0u) ? 0x2u : 0x4u)) | v4)) & 15u);
    }
    n_80184148: {
        /* @nimbus pc=80184148 word=41820008 op=bc */
        cpu->pc = 0x80184148u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[9] = n_gpr_9;
            goto n_80184150;
        }
    }
    n_8018414C: {
        /* @nimbus pc=8018414C word=7F691850 op=subf */
        cpu->pc = 0x8018414Cu;
        n_downcount -= 1;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_3;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_27 = v3;
        cpu->gpr[27] = n_gpr_27;
    }
    n_80184150: {
        /* @nimbus pc=80184150 word=800D8840 op=lwz */
        cpu->pc = 0x80184150u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80184154: {
        /* @nimbus pc=80184154 word=2C000000 op=cmpi */
        cpu->pc = 0x80184154u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80184158: {
        /* @nimbus pc=80184158 word=40820048 op=bc */
        cpu->pc = 0x80184158u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_801841A0;
        }
    }
    n_8018415C: {
        /* @nimbus pc=8018415C word=38000001 op=addi */
        cpu->pc = 0x8018415Cu;
        n_downcount -= 4;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_0 = v0;
    }
    n_80184160: {
        /* @nimbus pc=80184160 word=900D8840 op=stw */
        cpu->pc = 0x80184160u;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80184164: {
        /* @nimbus pc=80184164 word=2C1A0000 op=cmpi */
        cpu->pc = 0x80184164u;
        const u32 v0 = n_gpr_26;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80184168: {
        /* @nimbus pc=80184168 word=40820030 op=bc */
        cpu->pc = 0x80184168u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80184198;
        }
    }
    n_8018416C: {
        /* @nimbus pc=8018416C word=3C608034 op=addis */
        cpu->pc = 0x8018416Cu;
        n_downcount -= 8;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_3 = v0;
    }
    n_80184170: {
        /* @nimbus pc=80184170 word=3C808034 op=addis */
        cpu->pc = 0x80184170u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_4 = v0;
    }
    n_80184174: {
        /* @nimbus pc=80184174 word=3CC08034 op=addis */
        cpu->pc = 0x80184174u;
        const u32 v0 = (0x0u + 0x80340000u);
        n_gpr_6 = v0;
    }
    n_80184178: {
        /* @nimbus pc=80184178 word=3863D604 op=addi */
        cpu->pc = 0x80184178u;
        const u32 v0 = n_gpr_3;
        cpu->gpr[3] = n_gpr_3;
        const u32 v1 = (v0 + 0xFFFFD604u);
        n_gpr_3 = v1;
        cpu->gpr[3] = n_gpr_3;
    }
    n_8018417C: {
        /* @nimbus pc=8018417C word=3884D5A8 op=addi */
        cpu->pc = 0x8018417Cu;
        const u32 v0 = n_gpr_4;
        cpu->gpr[4] = n_gpr_4;
        const u32 v1 = (v0 + 0xFFFFD5A8u);
        n_gpr_4 = v1;
        cpu->gpr[4] = n_gpr_4;
    }
    n_80184180: {
        /* @nimbus pc=80184180 word=38C6D5E8 op=addi */
        cpu->pc = 0x80184180u;
        const u32 v0 = n_gpr_6;
        cpu->gpr[6] = n_gpr_6;
        const u32 v1 = (v0 + 0xFFFFD5E8u);
        n_gpr_6 = v1;
        cpu->gpr[6] = n_gpr_6;
    }
    n_80184184: {
        /* @nimbus pc=80184184 word=38A002F7 op=addi */
        cpu->pc = 0x80184184u;
        const u32 v0 = (0x0u + 0x2F7u);
        n_gpr_5 = v0;
        cpu->gpr[5] = n_gpr_5;
    }
    n_80184188: {
        /* @nimbus pc=80184188 word=4BFFA2DD op=b */
        cpu->pc = 0x80184188u;
        n_lr = 0x8018418Cu;
        cpu->lr = n_lr;
        cpu->pc = 0x8017E464u;
        cpu->downcount = n_downcount;
        return;
    }
    n_8018418C: {
        /* @nimbus pc=8018418C word=2C030000 op=cmpi */
        cpu->pc = 0x8018418Cu;
        n_downcount -= 2;
        const u32 v0 = n_gpr_3;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x0u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x0u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_80184190: {
        /* @nimbus pc=80184190 word=40820008 op=bc */
        cpu->pc = 0x80184190u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            goto n_80184198;
        }
    }
    n_80184194: {
        /* @nimbus pc=80184194 word=00000001 op=unknown */
    }
    n_80184198: {
        /* @nimbus pc=80184198 word=38000000 op=addi */
        cpu->pc = 0x80184198u;
        n_downcount -= 2;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_0 = v0;
    }
    n_8018419C: {
        /* @nimbus pc=8018419C word=900D8840 op=stw */
        cpu->pc = 0x8018419Cu;
        const u32 v0 = n_gpr_13;
        const u32 v1 = (v0 + 0xFFFF8840u);
        const u32 v2 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801841A0: {
        /* @nimbus pc=801841A0 word=39200000 op=addi */
        cpu->pc = 0x801841A0u;
        n_downcount -= 3;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_9 = v0;
    }
    n_801841A4: {
        /* @nimbus pc=801841A4 word=2C1A0001 op=cmpi */
        cpu->pc = 0x801841A4u;
        const u32 v0 = n_gpr_26;
        const u32 v1 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(0x1u))) ? 0x8u : ((((s32)(v0)) > ((s32)(0x1u))) ? 0x4u : 0x2u)) | v1)) & 15u);
    }
    n_801841A8: {
        /* @nimbus pc=801841A8 word=41820018 op=bc */
        cpu->pc = 0x801841A8u;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            goto n_801841C0;
        }
    }
    n_801841AC: {
        /* @nimbus pc=801841AC word=39600001 op=addi */
        cpu->pc = 0x801841ACu;
        n_downcount -= 1;
        const u32 v0 = (0x0u + 0x1u);
        n_gpr_11 = v0;
    }
    n_801841B0: {
        /* @nimbus pc=801841B0 word=39290001 op=addi */
        n_cycle_801841B0 = true;
        n_downcount -= 4;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (v0 + 0x1u);
        n_gpr_9 = v1;
    }
    n_801841B4: {
        /* @nimbus pc=801841B4 word=7D604830 op=slw */
        const u32 v0 = n_gpr_11;
        const u32 v1 = n_gpr_9;
        const u32 v2 = (v1 & 0x3Fu);
        const u32 v3 = ((v2 >= 0x20u) ? 0x0u : (v0 << (v2 & 0x1Fu)));
        n_gpr_0 = v3;
    }
    n_801841B8: {
        /* @nimbus pc=801841B8 word=7C1A0000 op=cmp */
        const u32 v0 = n_gpr_26;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v0)) < ((s32)(v1))) ? 0x8u : ((((s32)(v0)) > ((s32)(v1))) ? 0x4u : 0x2u)) | v2)) & 15u);
    }
    n_801841BC: {
        /* @nimbus pc=801841BC word=4082FFF4 op=bc */
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x0u))) {
            const s64 v1 = n_downcount;
            if ((v1 <= (-256ll))) {
                cpu->gpr[9] = n_gpr_9;
                cpu->gpr[11] = n_gpr_11;
                cpu->pc = 0x801841B0u;
                cpu->downcount = n_downcount;
                return;
            }
            goto n_801841B0;
        } else {
            cpu->gpr[11] = n_gpr_11;
        }
        if (n_cycle_801841B0) cpu->pc = 0x801841C0u;
        n_cycle_801841B0 = false;
    }
    n_801841C0: {
        /* @nimbus pc=801841C0 word=801C0000 op=lwz */
        cpu->pc = 0x801841C0u;
        n_downcount -= 8;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_801841C4: {
        /* @nimbus pc=801841C4 word=5529D808 op=rlwinm */
        cpu->pc = 0x801841C4u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (nimbus_rotl32(v0, 0x1Bu) & 0xF8000000u);
        n_gpr_9 = v1;
    }
    n_801841C8: {
        /* @nimbus pc=801841C8 word=5400017E op=rlwinm */
        cpu->pc = 0x801841C8u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x7FFFFFFu);
        n_gpr_0 = v1;
    }
    n_801841CC: {
        /* @nimbus pc=801841CC word=7C004B78 op=or */
        cpu->pc = 0x801841CCu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = (v0 | v1);
        n_gpr_0 = v2;
    }
    n_801841D0: {
        /* @nimbus pc=801841D0 word=901C0000 op=stw */
        cpu->pc = 0x801841D0u;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_0;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_801841D4: {
        /* @nimbus pc=801841D4 word=74090400 op=andis. */
        cpu->pc = 0x801841D4u;
        const u32 v0 = n_gpr_0;
        const u32 v1 = (v0 & 0x4000000u);
        n_gpr_9 = v1;
        cpu->gpr[9] = n_gpr_9;
        const u32 v2 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v1)) < (0)) ? 0x8u : ((v1 == 0x0u) ? 0x2u : 0x4u)) | v2)) & 15u);
    }
    n_801841D8: {
        /* @nimbus pc=801841D8 word=541F017E op=rlwinm */
        cpu->pc = 0x801841D8u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x7FFFFFFu);
        n_gpr_31 = v1;
    }
    n_801841DC: {
        /* @nimbus pc=801841DC word=41820008 op=bc */
        cpu->pc = 0x801841DCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[31] = n_gpr_31;
            goto n_801841E4;
        }
    }
    n_801841E0: {
        /* @nimbus pc=801841E0 word=67FFF800 op=oris */
        cpu->pc = 0x801841E0u;
        n_downcount -= 1;
        const u32 v0 = n_gpr_31;
        cpu->gpr[31] = n_gpr_31;
        const u32 v1 = (v0 | 0xF8000000u);
        n_gpr_31 = v1;
        cpu->gpr[31] = n_gpr_31;
    }
    n_801841E4: {
        /* @nimbus pc=801841E4 word=7F83E378 op=or */
        cpu->pc = 0x801841E4u;
        n_downcount -= 3;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_801841E8: {
        /* @nimbus pc=801841E8 word=3BC00000 op=addi */
        cpu->pc = 0x801841E8u;
        const u32 v0 = (0x0u + 0x0u);
        n_gpr_30 = v0;
        cpu->gpr[30] = n_gpr_30;
    }
    n_801841EC: {
        /* @nimbus pc=801841EC word=48001BED op=b */
        cpu->pc = 0x801841ECu;
        n_lr = 0x801841F0u;
        cpu->lr = n_lr;
        cpu->pc = 0x80185DD8u;
        cpu->downcount = n_downcount;
        return;
    }
    n_801841F0: {
        /* @nimbus pc=801841F0 word=7C1D1B96 op=divwu */
        cpu->pc = 0x801841F0u;
        n_downcount -= 47;
        const u32 v0 = n_gpr_29;
        const u32 v1 = n_gpr_3;
        const bool v2 = (v1 == 0x0u);
        const u32 v3 = (v2 ? 0x0u : (v0 / v1));
        n_gpr_0 = v3;
    }
    n_801841F4: {
        /* @nimbus pc=801841F4 word=7C0019D6 op=mullw */
        cpu->pc = 0x801841F4u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_3;
        const s64 v2 = (((s64)(((s32)(v0)))) * ((s64)(((s32)(v1)))));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_801841F8: {
        /* @nimbus pc=801841F8 word=7C00E851 op=subf */
        cpu->pc = 0x801841F8u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_29;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
        const u32 v4 = n_xer_so;
        n_cr_0 = ((u32)((((((s32)(v3)) < (0)) ? 0x8u : ((v3 == 0x0u) ? 0x2u : 0x4u)) | v4)) & 15u);
    }
    n_801841FC: {
        /* @nimbus pc=801841FC word=41820008 op=bc */
        cpu->pc = 0x801841FCu;
        const u32 v0 = ((((((((0x0u | (n_cr_0 << 0x1Cu)) | (n_cr_1 << 0x18u)) | (n_cr_2 << 0x14u)) | (n_cr_3 << 0x10u)) | (n_cr_4 << 0xCu)) | (n_cr_5 << 0x8u)) | (n_cr_6 << 0x4u)) | (n_cr_7 << 0x0u));
        cpu->cr = (cpu->cr & 0x0FFFFFFFu) | (((u32)(n_cr_0) & 15u) << 28);
        if ((true && (((v0 >> 0x1Du) & 0x1u) == 0x1u))) {
            cpu->gpr[0] = n_gpr_0;
            goto n_80184204;
        }
    }
    n_80184200: {
        /* @nimbus pc=80184200 word=7FC01850 op=subf */
        cpu->pc = 0x80184200u;
        n_downcount -= 1;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_3;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_30 = v3;
    }
    n_80184204: {
        /* @nimbus pc=80184204 word=813C0000 op=lwz */
        cpu->pc = 0x80184204u;
        n_downcount -= 7;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x0u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_9 = v2;
    }
    n_80184208: {
        /* @nimbus pc=80184208 word=7C1EF850 op=subf */
        cpu->pc = 0x80184208u;
        const u32 v0 = n_gpr_30;
        cpu->gpr[30] = n_gpr_30;
        const u32 v1 = n_gpr_31;
        const u64 v2 = ((((u64)((~v0))) + ((u64)(v1))) + ((u64)(0x1u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_8018420C: {
        /* @nimbus pc=8018420C word=7C00DA14 op=add */
        cpu->pc = 0x8018420Cu;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = n_gpr_27;
        const u64 v2 = ((((u64)(v0)) + ((u64)(v1))) + ((u64)(0x0u)));
        const u32 v3 = ((u32)(v2));
        n_gpr_0 = v3;
    }
    n_80184210: {
        /* @nimbus pc=80184210 word=55290008 op=rlwinm */
        cpu->pc = 0x80184210u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0xF8000000u);
        n_gpr_9 = v1;
    }
    n_80184214: {
        /* @nimbus pc=80184214 word=5400017E op=rlwinm */
        cpu->pc = 0x80184214u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v1 = (nimbus_rotl32(v0, 0x0u) & 0x7FFFFFFu);
        n_gpr_0 = v1;
    }
    n_80184218: {
        /* @nimbus pc=80184218 word=7D290378 op=or */
        cpu->pc = 0x80184218u;
        const u32 v0 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        const u32 v1 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        const u32 v2 = (v0 | v1);
        n_gpr_9 = v2;
    }
    n_8018421C: {
        /* @nimbus pc=8018421C word=913C0000 op=stw */
        cpu->pc = 0x8018421Cu;
        const u32 v0 = n_gpr_28;
        const u32 v1 = (v0 + 0x0u);
        const u32 v2 = n_gpr_9;
        cpu->gpr[9] = n_gpr_9;
        if (!nimbus_hand_tx_write((NimbusHandTx *)cpu, v1, 4u, (u64)(v2))) return;
    }
    n_80184220: {
        /* @nimbus pc=80184220 word=7F83E378 op=or */
        cpu->pc = 0x80184220u;
        n_downcount -= 17;
        const u32 v0 = n_gpr_28;
        const u32 v1 = n_gpr_28;
        cpu->gpr[28] = n_gpr_28;
        const u32 v2 = (v0 | v1);
        n_gpr_3 = v2;
        cpu->gpr[3] = n_gpr_3;
    }
    n_80184224: {
        /* @nimbus pc=80184224 word=80010034 op=lwz */
        cpu->pc = 0x80184224u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x34u);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, v1, 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_0 = v2;
    }
    n_80184228: {
        /* @nimbus pc=80184228 word=7C0803A6 op=mtspr */
        cpu->pc = 0x80184228u;
        const u32 v0 = n_gpr_0;
        cpu->gpr[0] = n_gpr_0;
        n_lr = v0;
    }
    n_8018422C: {
        /* @nimbus pc=8018422C word=BAE1000C op=lmw */
        cpu->pc = 0x8018422Cu;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0xCu);
        u64 n_tx_v2;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x0u), 4u, &n_tx_v2)) return;
        const u32 v2 = (u32)n_tx_v2;
        n_gpr_23 = v2;
        cpu->gpr[23] = n_gpr_23;
        u64 n_tx_v3;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x4u), 4u, &n_tx_v3)) return;
        const u32 v3 = (u32)n_tx_v3;
        n_gpr_24 = v3;
        cpu->gpr[24] = n_gpr_24;
        u64 n_tx_v4;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x8u), 4u, &n_tx_v4)) return;
        const u32 v4 = (u32)n_tx_v4;
        n_gpr_25 = v4;
        cpu->gpr[25] = n_gpr_25;
        u64 n_tx_v5;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0xCu), 4u, &n_tx_v5)) return;
        const u32 v5 = (u32)n_tx_v5;
        n_gpr_26 = v5;
        cpu->gpr[26] = n_gpr_26;
        u64 n_tx_v6;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x10u), 4u, &n_tx_v6)) return;
        const u32 v6 = (u32)n_tx_v6;
        n_gpr_27 = v6;
        cpu->gpr[27] = n_gpr_27;
        u64 n_tx_v7;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x14u), 4u, &n_tx_v7)) return;
        const u32 v7 = (u32)n_tx_v7;
        n_gpr_28 = v7;
        cpu->gpr[28] = n_gpr_28;
        u64 n_tx_v8;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x18u), 4u, &n_tx_v8)) return;
        const u32 v8 = (u32)n_tx_v8;
        n_gpr_29 = v8;
        cpu->gpr[29] = n_gpr_29;
        u64 n_tx_v9;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x1Cu), 4u, &n_tx_v9)) return;
        const u32 v9 = (u32)n_tx_v9;
        n_gpr_30 = v9;
        cpu->gpr[30] = n_gpr_30;
        u64 n_tx_v10;
        if (!nimbus_hand_tx_read((NimbusHandTx *)cpu, (v1 + 0x20u), 4u, &n_tx_v10)) return;
        const u32 v10 = (u32)n_tx_v10;
        n_gpr_31 = v10;
        cpu->gpr[31] = n_gpr_31;
    }
    n_80184230: {
        /* @nimbus pc=80184230 word=38210030 op=addi */
        cpu->pc = 0x80184230u;
        const u32 v0 = n_gpr_1;
        const u32 v1 = (v0 + 0x30u);
        n_gpr_1 = v1;
        cpu->gpr[1] = n_gpr_1;
    }
    n_80184234: {
        /* @nimbus pc=80184234 word=4E800020 op=bclr */
        cpu->pc = 0x80184234u;
        const u32 v0 = n_lr;
        cpu->lr = n_lr;
        const u32 v1 = (v0 & 0xFFFFFFFCu);
        if (true) {
            cpu->pc = v1;
            goto n_resume;
        }
    }
    cpu->pc = 0x80184238u;
    cpu->downcount = n_downcount;
    return;
    n_resume:
    if (n_downcount <= -256) {
        cpu->downcount = n_downcount;
        return;
    }
    switch (cpu->pc) {
        case 0x80183B30u:
            n_gpr_24 = cpu->gpr[24];
            n_gpr_28 = cpu->gpr[28];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183B30;
        case 0x80183B50u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_28 = cpu->gpr[28];
            goto n_80183B50;
        case 0x80183B60u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_24 = cpu->gpr[24];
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
            goto n_80183B60;
        case 0x80183BC8u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_31 = cpu->gpr[31];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183BC8;
        case 0x80183C14u:
            n_gpr_27 = cpu->gpr[27];
            n_gpr_28 = cpu->gpr[28];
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
            goto n_80183C14;
        case 0x80183C30u:
            n_gpr_28 = cpu->gpr[28];
            goto n_80183C30;
        case 0x80183C38u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_28 = cpu->gpr[28];
            goto n_80183C38;
        case 0x80183C44u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_30 = cpu->gpr[30];
            goto n_80183C44;
        case 0x80183C58u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183C58;
        case 0x80183C74u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_29 = cpu->gpr[29];
            goto n_80183C74;
        case 0x80183C80u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_25 = cpu->gpr[25];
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
            goto n_80183C80;
        case 0x80183CB4u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_29 = cpu->gpr[29];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183CB4;
        case 0x80183CD4u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_29 = cpu->gpr[29];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183CD4;
        case 0x80183D2Cu:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_29 = cpu->gpr[29];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183D2C;
        case 0x80183D90u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_23 = cpu->gpr[23];
            n_gpr_27 = cpu->gpr[27];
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
            goto n_80183D90;
        case 0x80183DE0u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_24 = cpu->gpr[24];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_31 = cpu->gpr[31];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183DE0;
        case 0x80183E1Cu:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_24 = cpu->gpr[24];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_29 = cpu->gpr[29];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183E1C;
        case 0x80183E6Cu:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_28 = cpu->gpr[28];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183E6C;
        case 0x80183E88u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_28 = cpu->gpr[28];
            goto n_80183E88;
        case 0x80183E94u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_28 = cpu->gpr[28];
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
            goto n_80183E94;
        case 0x80183EC8u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_28 = cpu->gpr[28];
            n_gpr_29 = cpu->gpr[29];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183EC8;
        case 0x80183F18u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_29 = cpu->gpr[29];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183F18;
        case 0x80183F34u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_29 = cpu->gpr[29];
            goto n_80183F34;
        case 0x80183F40u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_25 = cpu->gpr[25];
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
            goto n_80183F40;
        case 0x80183F74u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_29 = cpu->gpr[29];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183F74;
        case 0x80183F90u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_29 = cpu->gpr[29];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183F90;
        case 0x80183FCCu:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_25 = cpu->gpr[25];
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
            goto n_80183FCC;
        case 0x80183FF4u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_25 = cpu->gpr[25];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_31 = cpu->gpr[31];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80183FF4;
        case 0x80184048u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_29 = cpu->gpr[29];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80184048;
        case 0x80184064u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_27 = cpu->gpr[27];
            n_gpr_29 = cpu->gpr[29];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80184064;
        case 0x801840A0u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_26 = cpu->gpr[26];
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
            goto n_801840A0;
        case 0x801840C8u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_29 = cpu->gpr[29];
            n_gpr_31 = cpu->gpr[31];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_801840C8;
        case 0x8018410Cu:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_29 = cpu->gpr[29];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_8018410C;
        case 0x80184134u:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_28 = cpu->gpr[28];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_80184134;
        case 0x8018418Cu:
            n_gpr_3 = cpu->gpr[3];
            n_gpr_13 = cpu->gpr[13];
            n_gpr_26 = cpu->gpr[26];
            n_gpr_28 = cpu->gpr[28];
            n_cr_1 = ((cpu->cr >> 24) & 15u);
            n_cr_2 = ((cpu->cr >> 20) & 15u);
            n_cr_3 = ((cpu->cr >> 16) & 15u);
            n_cr_4 = ((cpu->cr >> 12) & 15u);
            n_cr_5 = ((cpu->cr >> 8) & 15u);
            n_cr_6 = ((cpu->cr >> 4) & 15u);
            n_cr_7 = ((cpu->cr >> 0) & 15u);
            n_xer_so = ((cpu->xer >> 31) & 1u);
            goto n_8018418C;
        case 0x801841F0u:
            n_gpr_1 = cpu->gpr[1];
            n_gpr_3 = cpu->gpr[3];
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
            goto n_801841F0;
        default:
            cpu->downcount = n_downcount;
            return;
    }
}

void func_80183B0C(NimbusCPU *cpu) {
    NimbusHandTx frame;
    if (cpu->pc != 0x80183B0Cu || !nimbus_hand_tx_begin(&frame, cpu)) {
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_80183B0C_base(cpu);
        return;
    }
    nimbus_hand_br_func_80183B0C(&frame.cpu);
    if (frame.failed) {
        nimbus_hand_tx_abort(&frame);
        NIMBUS_HAND_TX_AUDIT(cpu, 0);
        func_80183B0C_base(cpu);
        return;
    }
    NIMBUS_HAND_TX_AUDIT(cpu, 1);
    nimbus_hand_tx_commit(cpu, &frame);
}

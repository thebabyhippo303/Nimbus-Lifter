/* Copyright (c) 2026 The Nimbus Project. All rights reserved.
 * Closed suffix of TexBind__SetWrap, reconstructed from owned IR.
 * Only dispatcher resume8024F540 is handled; no guest call is inlined. */
#include "nimbus_hand.h"

#ifdef NIMBUS_HAND_TEX_WRAP_AUDIT
extern void nimbus_hand_tex_wrap_audit(NimbusCPU *, int);
#define TW_AUDIT(cpu, accepted) nimbus_hand_tex_wrap_audit(cpu, accepted)
#else
#define TW_AUDIT(cpu, accepted) ((void)0)
#endif

typedef struct {
    u32 object, flag_word, s, t, old_flags, r0, cr0, saved_return;
    unsigned cost, update_cost;
    bool update;
} NimbusTexWrapPlan;

static inline bool tw_span(NimbusCPU *cpu, u32 ea, u32 size, u32 alignment) {
    return nimbus_hand_ram(cpu, ea, size, alignment) &&
           size <= NIMBUS_FIXED_RAM_SIZE && nimbus_ppc_ram_offset(ea) <= NIMBUS_FIXED_RAM_SIZE - size;
}
static inline u32 tw_peek32(u32 ea) {
    u32 value; memcpy(&value, NIMBUS_FIXED_RAM + nimbus_ppc_ram_offset(ea), 4);
    return NIMBUS_BE32(value);
}
static inline u32 tw_peek16(u32 ea) {
    u16 value; memcpy(&value, NIMBUS_FIXED_RAM + nimbus_ppc_ram_offset(ea), 2);
    return NIMBUS_BE16(value);
}
static inline bool tw_disjoint(u32 a, u32 an, u32 b, u32 bn) {
    const u32 x = nimbus_ppc_ram_offset(a), y = nimbus_ppc_ram_offset(b);
    return x + an <= y || y + bn <= x;
}
static inline u32 tw_compare(u32 a, u32 b, u32 so) {
    return ((s32)a < (s32)b ? 8u : a == b ? 2u : 4u) | so;
}

static bool tw_prepare(NimbusCPU *cpu, NimbusTexWrapPlan *plan) {
    if (NIMBUS_HAND_FORCE_FALLBACK || cpu->pc != 0x8024F540u || !cpu->ram || cpu->exception ||
            nimbus_ppc_mem_write_journal || cpu->ram_write_counter ||
            !tw_span(cpu, cpu->gpr[1] + 12u, 28u, 4u)) return false;
    const u32 ret = tw_peek32(cpu->gpr[1] + 36u) & ~3u;
    if (ret == 0x8024F514u || ret == 0x8024F520u || ret == 0x8024F524u ||
            ret == 0x8024F530u || ret == 0x8024F540u) return false;
    plan->saved_return = ret;
    const u32 resource = cpu->gpr[3];
    unsigned cost = 2;
    if (!resource) { plan->object = 0; cost += 2; }
    else {
        if (!tw_span(cpu, resource, 8u, 4u)) return false;
        const u32 base = tw_peek32(resource + 4u);
        cost += 4;
        plan->object = 0;
        if (base) {
            plan->object = base + (cpu->gpr[31] - tw_peek16(resource)) * 168u;
            cost += 6;
        }
        ++cost;
    }
    const u32 flags_address = cpu->gpr[13] + 0xffff92c4u;
    if (!tw_span(cpu, flags_address, 4u, 4u)) return false;
    plan->flag_word = tw_peek32(flags_address); cost += 3;
    const u32 so = (cpu->xer >> 31) & 1u;
    plan->r0 = plan->flag_word;
    plan->cr0 = ((plan->flag_word & 2u) ? 4u : 2u) | so;
    plan->s = cpu->gpr[30]; plan->t = cpu->gpr[29]; plan->update = false;
    if (!(plan->flag_word & 2u)) {
        cost += 2;
        bool change = cpu->gpr[27] != 0;
        if (!change) {
            if (!tw_span(cpu, plan->object + 36u, 2u, 1u)) return false;
            const u32 offset = nimbus_ppc_ram_offset(plan->object + 36u);
            const u32 old_s = NIMBUS_FIXED_RAM[offset]; cost += 3;
            change = plan->s != old_s;
            if (!change) {
                const u32 old_t = NIMBUS_FIXED_RAM[offset + 1u]; cost += 3;
                plan->r0 = old_t; plan->cr0 = tw_compare(plan->t, old_t, so);
                change = plan->t != old_t;
            }
        }
        if (change) {
            if (!tw_span(cpu, plan->object + 36u, 12u, 4u) ||
                    !tw_span(cpu, plan->object + 162u, 2u, 2u) ||
                    !tw_disjoint(plan->object + 36u, 12u, cpu->gpr[1] + 12u, 28u) ||
                    !tw_disjoint(plan->object + 162u, 2u, cpu->gpr[1] + 12u, 28u)) return false;
            plan->old_flags = tw_peek16(plan->object + 162u);
            cost += 7; plan->update_cost = cost; plan->update = true;
            cost += 6;
            plan->r0 = plan->s == 1u && plan->t == 1u ? plan->old_flags | 8u : 0u;
            plan->cr0 = tw_compare(plan->t, 1u, so);
        }
    }
    plan->cost = cost + 16u;
    return true;
}

void func_8024F4EC(NimbusCPU *cpu) {
    NimbusTexWrapPlan plan;
    if (!tw_prepare(cpu, &plan)) { TW_AUDIT(cpu, 0); func_8024F4EC_base(cpu); return; }
    TW_AUDIT(cpu, 1);
    const s64 initial_downcount = cpu->downcount;
    const u32 stack = cpu->gpr[1], so = (cpu->xer >> 31) & 1u;
    cpu->gpr[3] = plan.object; cpu->gpr[9] = plan.flag_word & 2u;
    if (plan.update) {
        cpu->gpr[0] = plan.old_flags;
        cpu->cr = (cpu->cr & 0x0fffffffu) | (tw_compare(plan.s, 1u, so) << 28);
        cpu->downcount = initial_downcount - plan.update_cost;
        cpu->pc = 0x8024F5A8u; nimbus_mem_write8(cpu, plan.object + 36u, (u8)plan.s);
        cpu->gpr[0] |= 8u;
        cpu->pc = 0x8024F5B0u; nimbus_mem_write8(cpu, plan.object + 37u, (u8)plan.t);
        cpu->pc = 0x8024F5B4u; nimbus_mem_write16(cpu, plan.object + 162u, (u16)cpu->gpr[0]);
        cpu->downcount = initial_downcount - plan.update_cost - 2;
        if (plan.s == 1u) { cpu->pc = 0x8024F5BCu; nimbus_mem_write32(cpu, plan.object + 40u, plan.s); }
        else { cpu->gpr[0] = 0; cpu->pc = 0x8024F5C8u; nimbus_mem_write32(cpu, plan.object + 40u, 0); }
        cpu->cr = (cpu->cr & 0x0fffffffu) | (plan.cr0 << 28);
        cpu->downcount = initial_downcount - plan.update_cost - 6;
        if (plan.t == 1u) { cpu->pc = 0x8024F5D4u; nimbus_mem_write32(cpu, plan.object + 44u, plan.t); }
        else { cpu->gpr[0] = 0; cpu->pc = 0x8024F5E0u; nimbus_mem_write32(cpu, plan.object + 44u, 0); }
    }
    cpu->gpr[0] = plan.r0;
    cpu->cr = (cpu->cr & 0x0fffffffu) | (plan.cr0 << 28);
    cpu->downcount = initial_downcount - plan.cost;
    cpu->pc = 0x8024F5E4u; cpu->gpr[0] = nimbus_mem_read32(cpu, stack + 36u);
    cpu->pc = 0x8024F5E8u; cpu->lr = cpu->gpr[0];
    cpu->pc = 0x8024F5ECu;
    for (unsigned index = 0; index < 5u; ++index) cpu->gpr[27u + index] = nimbus_mem_read32(cpu, stack + 12u + 4u * index);
    cpu->gpr[1] = stack + 32u;
    cpu->pc = cpu->lr & ~3u;
}

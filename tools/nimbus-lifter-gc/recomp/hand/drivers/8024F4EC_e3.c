/* Copyright (c) 2026 The Nimbus Project. All rights reserved. */
#include "generated.h"
#include <assert.h>
#include <fenv.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>

unsigned char sagas_gp_buf[NIMBUS_GP_CAP + 8];
unsigned sagas_gp_n;
int sagas_gp_direct;
unsigned char *sagas_vmem;
char sagas_fm_dep;
unsigned char nimbus_replacement_enabled_flags[1] = {1};
static NimbusCPU initial, *current_cpu;
static u8 *original_ram, *reference_ram;
static u8 original_gp[NIMBUS_GP_CAP + 8];
static fenv_t original_env;
static unsigned audits, accepted_audit, callbacks, total, accepted, fallback, outer;
static unsigned long long compared_callbacks;

void nimbus_hand_tex_wrap_audit(NimbusCPU *cpu, int ok) {
    fenv_t env; memset(&env, 0, sizeof(env)); fegetenv(&env);
    assert(!memcmp(cpu, &initial, sizeof(initial)));
    assert(!memcmp(NIMBUS_FIXED_RAM, original_ram, NIMBUS_FIXED_RAM_SIZE));
    assert(!memcmp(sagas_gp_buf, original_gp, sizeof(original_gp)) && sagas_gp_n == 0);
    assert(!memcmp(&env, &original_env, sizeof(env)) && callbacks == 0);
    ++audits; accepted_audit = !!ok;
}
static u64 read_external(NimbusCPU *cpu, u32 address, u8 width) {
    ++callbacks; cpu->gpr[18] ^= address + width; sagas_gp_buf[0] ^= (u8)address;
    return width == 2 ? 10u : 0x80010000u;
}
static void write_external(NimbusCPU *cpu, u32 address, u64 value, u8 width) {
    ++callbacks; cpu->gpr[19] ^= address ^ (u32)value ^ width; sagas_gp_buf[1] ^= (u8)value;
}
static void journal(u32 off, u32 size, void *user) {
    (void)user; ++callbacks; current_cpu->gpr[20] ^= off + size;
}
static void word(u32 address, u32 value) {
    const u32 bits = NIMBUS_BE32(value); memcpy(NIMBUS_FIXED_RAM + nimbus_ppc_ram_offset(address), &bits, 4);
}
static void half(u32 address, u16 value) {
    const u16 bits = NIMBUS_BE16(value); memcpy(NIMBUS_FIXED_RAM + nimbus_ppc_ram_offset(address), &bits, 2);
}

static void one(unsigned seed, unsigned variant, u32 entry) {
    memset(NIMBUS_FIXED_RAM, 0xa5, NIMBUS_FIXED_RAM_SIZE);
    memset(&initial, 0, sizeof(initial));
    for (unsigned i = 0; i < 32; ++i) {
        initial.gpr[i] = 0x13579bdfu ^ (seed * 2654435761u + i);
        initial.fpr[i] = nimbus_f64_from_bits(0x7ff0000000000001ull + i);
        initial.ps1[i] = nimbus_f64_from_bits(0xfff8000000000001ull + i);
    }
    const u32 choices[] = {0,1,2,0xffffffffu,0x101u};
    initial.pc = entry; initial.gpr[1] = 0x80004000u + (variant == 3);
    initial.gpr[3] = 0x80008000u; initial.gpr[13] = 0x80020000u;
    initial.gpr[31] = 10u + seed % 4u;
    initial.gpr[30] = initial.gpr[4] = choices[seed % 5u];
    initial.gpr[29] = initial.gpr[5] = choices[(seed / 5u) % 5u];
    initial.gpr[27] = initial.gpr[6] = seed % 3u == 0;
    initial.msr = seed & 8u ? NIMBUS_MSR_FP : 0;
    initial.fpscr = seed & 7u; initial.xer = seed & 1u ? 0x80000000u : 0;
    initial.cr = seed * 0x1234567u; initial.lr = 0x80112233u;
    initial.downcount = -4097 + (s64)(seed % 9u);
    initial.ram = NIMBUS_FIXED_RAM; initial.ram_size = NIMBUS_FIXED_RAM_SIZE;
    initial.external_read = read_external; initial.external_write = write_external;
    const u32 stack = initial.gpr[1];
    for (unsigned i = 0; i < 5; ++i) word(stack + 12u + 4u * i, 0x10203040u + seed + i);
    word(stack + 36u, variant == 5 ? 0x8024F540u : 0x80009003u);
    u32 object = 0x80010000u + (seed % 4u) * 168u;
    if (variant == 4) { object = stack - 24u; initial.gpr[31] = 10; initial.gpr[27] = 1; }
    half(initial.gpr[3], 10);
    word(initial.gpr[3] + 4u, object - (initial.gpr[31] - 10u) * 168u);
    NIMBUS_FIXED_RAM[nimbus_ppc_ram_offset(object + 36u)] = (u8)(initial.gpr[30] + ((seed >> 1) & 1u));
    NIMBUS_FIXED_RAM[nimbus_ppc_ram_offset(object + 37u)] = (u8)(initial.gpr[29] + ((seed >> 2) & 1u));
    half(object + 162u, (u16)(seed ^ 0x7654u));
    word(object + 40u, 0xdeadbeefu); word(object + 44u, 0xcafebabeu);
    u32 flags = seed % 7u == 0 ? 2u : 0u;
    if (variant == 4) flags = 0;
    if (seed % 17u == 0 && variant == 0) { initial.gpr[3] = 0; flags = 2; }
    if (seed % 19u == 0 && initial.gpr[3] && variant == 0) { word(initial.gpr[3] + 4u, 0); flags = 2; }
    if (variant == 5) flags = 2;
    word(initial.gpr[13] + 0xffff92c4u, flags);
    if (variant == 2) initial.ram_write_counter = (u64 *)(NIMBUS_FIXED_RAM + 0x10024);
    if (variant == 6) initial.gpr[3] = 0xcc000100u;
    nimbus_ppc_set_mem_write_journal(variant == 1 ? journal : NULL, NULL);
    nimbus_replacement_enabled_flags[0] = variant == 7 ? 0 : 1;
    nimbus_ppc_fpscr_control_updated(&initial);
    feclearexcept(FE_ALL_EXCEPT); feraiseexcept(FE_INVALID | FE_INEXACT);
    memset(&original_env, 0, sizeof(original_env)); fegetenv(&original_env);
    memcpy(original_ram, NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE);
    memset(original_gp, 0x5c, sizeof(original_gp));
    NimbusCPU reference = initial, candidate = initial;
    memcpy(sagas_gp_buf, original_gp, sizeof(original_gp)); sagas_gp_n = 0; sagas_gp_direct = 0;
    callbacks = 0; current_cpu = &reference; func_8024F4EC_base(&reference);
    const unsigned expected_callbacks = callbacks, expected_gp_n = sagas_gp_n;
    u8 expected_gp[NIMBUS_GP_CAP + 8]; memcpy(expected_gp, sagas_gp_buf, sizeof(expected_gp));
    fenv_t expected_env; memset(&expected_env, 0, sizeof(expected_env)); fegetenv(&expected_env);
    memcpy(reference_ram, NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE);
    memcpy(NIMBUS_FIXED_RAM, original_ram, NIMBUS_FIXED_RAM_SIZE);
    memcpy(sagas_gp_buf, original_gp, sizeof(original_gp)); sagas_gp_n = 0; sagas_gp_direct = 0;
    callbacks = audits = accepted_audit = 0; current_cpu = &candidate; fesetenv(&original_env);
    func_8024F4EC(&candidate);
    fenv_t actual_env; memset(&actual_env, 0, sizeof(actual_env)); fegetenv(&actual_env);
    assert(!memcmp(&candidate, &reference, sizeof(reference)));
    assert(!memcmp(NIMBUS_FIXED_RAM, reference_ram, NIMBUS_FIXED_RAM_SIZE));
    assert(!memcmp(sagas_gp_buf, expected_gp, sizeof(expected_gp)) && sagas_gp_n == expected_gp_n);
    assert(!memcmp(&actual_env, &expected_env, sizeof(actual_env)) && callbacks == expected_callbacks);
    if (entry != 0x8024F540u || variant == 7) { assert(!audits); ++outer; }
    else {
        assert(audits == 1);
        if (variant == 0 && !NIMBUS_HAND_FORCE_FALLBACK) assert(accepted_audit);
        if (variant != 0 || NIMBUS_HAND_FORCE_FALLBACK) assert(!accepted_audit);
        if (accepted_audit) ++accepted; else ++fallback;
    }
    compared_callbacks += callbacks; ++total;
}

int main(void) {
    assert(mmap(NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE, PROT_READ | PROT_WRITE,
                MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == NIMBUS_FIXED_RAM);
    original_ram = malloc(NIMBUS_FIXED_RAM_SIZE); reference_ram = malloc(NIMBUS_FIXED_RAM_SIZE);
    assert(original_ram && reference_ram);
    for (unsigned mode = 0; mode < 2; ++mode) {
        nimbus_ppc_set_fp_status_exact((int)mode);
        for (unsigned seed = 0; seed < 2000; ++seed) one(seed, 0, 0x8024F540u);
        for (unsigned variant = 1; variant <= 7; ++variant)
            for (unsigned seed = 1; seed <= 8; ++seed) one(seed, variant, 0x8024F540u);
        for (u32 entry = 0x8024F4ECu; entry <= 0x8024F5F8u; entry += 4u)
            if (entry != 0x8024F540u) one(5, 8, entry);
        printf("PASS FP-status=%s: every unhandled entry and 2000 suffix inputs\n", mode ? "exact" : "fast");
    }
    printf("TexWrap suffix: PASS total=%u accepted=%u semantic_fallback=%u outer_fallback=%u callbacks=%llu\n",
           total, accepted, fallback, outer, compared_callbacks);
    free(original_ram); free(reference_ram); assert(!munmap(NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE));
    return 0;
}

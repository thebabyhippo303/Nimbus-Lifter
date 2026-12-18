/* Copyright (c) 2026 The Nimbus Project. All rights reserved.
 * Deterministic entry-state vectors for generated transaction units. */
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
int sagas_fp_fast;
unsigned char nimbus_replacement_enabled_flags[1] = {1};
static NimbusCPU initial, *current_cpu;
static unsigned char *template_ram, *initial_ram, *reference_ram;
static unsigned char initial_gp[NIMBUS_GP_CAP + 8];
static fenv_t initial_env;
static unsigned audit_count, was_accepted, callbacks, total, accepted, fallback, outer;
static unsigned long long compared_callbacks;
#ifdef NIMBUS_HAND_TEST_UNAVAILABLE
static const u32 unavailable_entries[] = NIMBUS_HAND_TEST_UNAVAILABLE;
static bool handles_unavailable(u32 pc) {
    for (unsigned i = 0; i < sizeof(unavailable_entries) / sizeof(*unavailable_entries); ++i)
        if (pc == unavailable_entries[i]) return true;
    return false;
}
#endif

void nimbus_hand_tx_audit(NimbusCPU *cpu, int ok) {
    assert(!memcmp(cpu, &initial, sizeof(initial)));
    assert(!memcmp(NIMBUS_FIXED_RAM, initial_ram, NIMBUS_FIXED_RAM_SIZE));
    assert(!memcmp(sagas_gp_buf, initial_gp, sizeof(initial_gp)) && sagas_gp_n == 0);
    assert(callbacks == 0);
    if (!ok) {
        fenv_t environment; memset(&environment, 0, sizeof(environment)); fegetenv(&environment);
        assert(!memcmp(&environment, &initial_env, sizeof(environment)));
    }
    ++audit_count; was_accepted = !!ok;
}

static u64 external_read(NimbusCPU *cpu, u32 address, u8 size) {
    ++callbacks; cpu->gpr[27] ^= address + size;
    return 0x80010000u;
}
static void external_write(NimbusCPU *cpu, u32 address, u64 value, u8 size) {
    ++callbacks; cpu->gpr[28] ^= address ^ (u32)value ^ size;
    sagas_gp_buf[0] ^= (u8)value;
}
static void journal(u32 offset, u32 size, void *user) {
    (void)user; ++callbacks; current_cpu->gpr[29] ^= offset + size;
}
#if defined(NIMBUS_HAND_TEST_OCTREE) || defined(NIMBUS_HAND_TEST_TEX_FILTER) || defined(NIMBUS_HAND_TEST_GEOMETRY)
static void fixture_word(u32 address, u32 value) {
    const u32 bits = NIMBUS_BE32(value);
    memcpy(NIMBUS_FIXED_RAM + nimbus_ppc_ram_offset(address), &bits, 4);
}
#endif

static void vector(unsigned seed, unsigned variant) {
    memcpy(NIMBUS_FIXED_RAM, template_ram, NIMBUS_FIXED_RAM_SIZE);
    memset(&initial, 0, sizeof(initial));
    initial.pc = NIMBUS_HAND_TEST_START; initial.lr = 0x80009000u;
    initial.msr = variant == 1 ? 0 : NIMBUS_MSR_FP;
    initial.hid2 = NIMBUS_PPC_HID2_PSE | NIMBUS_PPC_HID2_LSQE;
    initial.ram = NIMBUS_FIXED_RAM; initial.ram_size = NIMBUS_FIXED_RAM_SIZE;
    initial.external_read = external_read; initial.external_write = external_write;
    initial.downcount = (s64)(seed % 7u) - 3;
    initial.fpscr = seed & 7u;
    initial.cr = seed * 2654435761u; initial.xer = seed & 127u;
    for (unsigned reg = 0; reg < 32; ++reg) {
        initial.gpr[reg] = seed % 4u == 0 ? 0x80010000u : seed % 4u == 1 ? 0u : seed % 4u == 2 ? 1u : 4u;
        initial.fpr[reg] = (double)(reg + 1); initial.ps1[reg] = -(double)(reg + 1);
    }
    initial.gpr[1] = 0x80100000u; initial.gpr[2] = initial.gpr[13] = 0x80300000u;
    initial.gpr[3] = 0x80010000u; initial.gpr[4] = seed % 3u ? 0x80011000u : 0u;
#ifdef NIMBUS_HAND_TEST_UNAVAILABLE
    initial.pc = unavailable_entries[seed % (sizeof(unavailable_entries) / sizeof(*unavailable_entries))];
    initial.msr = ((seed * 2654435761u) & ~NIMBUS_MSR_FP) | (variant == 1 ? NIMBUS_MSR_FP : 0u);
#endif
#ifdef NIMBUS_HAND_TEST_GEOMETRY
    const u32 patterns[] = {0u,0x80000000u,0x3f800000u,0xbf800000u,0x7f800000u,
                           0xff800000u,0x7fc00001u,0x7f800001u,1u,0x007fffffu,
                           0x00800000u,0x7f7fffffu,0x3f000000u,0x40000000u};
    initial.gpr[4] = seed & 1u ? 0xc0010000u : 0x80011000u;
    initial.gpr[5] = 0x80012000u;
    for (unsigned object = 0; object < 3; ++object)
        for (unsigned word = 0; word < 128; ++word)
            fixture_word(0x80010000u + object * 0x1000u + word * 4u,
                         patterns[(seed + word + object * 3u) % (sizeof(patterns) / sizeof(*patterns))]);
    const s64 budgets[] = {-4097,-4096,-4095,-257,-256,-255,100,2000};
    initial.downcount = budgets[seed % 8u];
#endif
#ifdef NIMBUS_HAND_TEST_TEX_FILTER
    initial.pc = 0x8024F648u;
    initial.gpr[30] = seed % 4u;
    initial.gpr[31] = seed % 7u;
    initial.gpr[28] = seed & 1u;
    fixture_word(initial.gpr[3], 0u);
    fixture_word(initial.gpr[3] + 4u, 0x80011000u);
    fixture_word(initial.gpr[1] + 28u, initial.lr);
    fixture_word(initial.gpr[13] - 0x6d3cu, seed & 2u);
#endif
#ifdef NIMBUS_HAND_TEST_OCTREE
    initial.gpr[4] = 0x80011000u;
    const s64 budgets[] = {-4097,-4096,-4095,-257,-256,-255,100,2000};
    initial.downcount = budgets[seed % 8u];
    fixture_word(initial.gpr[3] + 0x770u, seed % 3u);
    fixture_word(initial.gpr[3] + 0x54u, 0u);
    for (unsigned depth = 0; depth < 3; ++depth) {
        const u32 node = initial.gpr[3] + 0x70u + depth * 56u;
        fixture_word(node + 0x28u, depth ? 0x41200000u : 0u);
        fixture_word(node + 0x2cu, 0u); fixture_word(node + 0x30u, 0u);
        fixture_word(node + 0x34u, 0x3f800000u);
    }
    fixture_word(initial.gpr[4], seed & 1u ? 0x40000000u : 0u);
    fixture_word(initial.gpr[4] + 4u, 0u); fixture_word(initial.gpr[4] + 8u, 0u);
#endif
    if (variant == 2) initial.ram_write_counter = (u64 *)(NIMBUS_FIXED_RAM + 0x4000);
    if (variant == 4) initial.gpr[1] = initial.gpr[3] = initial.gpr[4] = 0xcc008000u;
    if (variant == 5) initial.pc += 4u * (1u + seed % ((NIMBUS_HAND_TEST_END - NIMBUS_HAND_TEST_START) / 4u));
#ifdef NIMBUS_HAND_TEST_TEX_FILTER
    if (variant == 5) initial.pc = NIMBUS_HAND_TEST_START + seed * 4u;
#endif
#ifdef NIMBUS_HAND_TEST_UNAVAILABLE
    if (variant == 5) initial.pc = NIMBUS_HAND_TEST_START + seed * 4u;
#endif
#ifdef NIMBUS_HAND_TEST_PSQ
    if (variant == 7) initial.gqr[0] = 0x00010001u;
    if (variant == 8) initial.hid2 &= ~NIMBUS_PPC_HID2_PSE;
    if (variant == 9) initial.hid2 &= ~NIMBUS_PPC_HID2_LSQE;
#endif
    nimbus_ppc_set_mem_write_journal(variant == 3 ? journal : NULL, NULL);
    nimbus_replacement_enabled_flags[0] = variant == 6 ? 0 : 1;
    memcpy(initial_ram, NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE);
    memset(initial_gp, 0x3c, sizeof(initial_gp));
    nimbus_ppc_fpscr_control_updated(&initial);
    feclearexcept(FE_ALL_EXCEPT); feraiseexcept(FE_INVALID);
    memset(&initial_env, 0, sizeof(initial_env)); fegetenv(&initial_env);
    NimbusCPU reference = initial, candidate = initial;
    memcpy(sagas_gp_buf, initial_gp, sizeof(initial_gp)); sagas_gp_n = 0; sagas_gp_direct = 0;
    callbacks = 0; current_cpu = &reference;
    NIMBUS_HAND_TEST_BASE(&reference);
    const unsigned reference_callbacks = callbacks, reference_gp_n = sagas_gp_n;
    unsigned char reference_gp[NIMBUS_GP_CAP + 8]; memcpy(reference_gp, sagas_gp_buf, sizeof(reference_gp));
    fenv_t reference_env; memset(&reference_env, 0, sizeof(reference_env)); fegetenv(&reference_env);
    memcpy(reference_ram, NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE);
    memcpy(NIMBUS_FIXED_RAM, initial_ram, NIMBUS_FIXED_RAM_SIZE);
    memcpy(sagas_gp_buf, initial_gp, sizeof(initial_gp)); sagas_gp_n = 0; sagas_gp_direct = 0;
    callbacks = audit_count = was_accepted = 0; current_cpu = &candidate; fesetenv(&initial_env);
    NIMBUS_HAND_TEST_SYMBOL(&candidate);
    fenv_t result_env; memset(&result_env, 0, sizeof(result_env)); fegetenv(&result_env);
    assert(!memcmp(&reference, &candidate, sizeof(reference)));
    assert(!memcmp(NIMBUS_FIXED_RAM, reference_ram, NIMBUS_FIXED_RAM_SIZE));
    assert(!memcmp(sagas_gp_buf, reference_gp, sizeof(reference_gp)) && sagas_gp_n == reference_gp_n);
    assert(callbacks == reference_callbacks);
    assert(!memcmp(&result_env, &reference_env, sizeof(result_env)));
    if (variant == 5 || variant == 6) { assert(audit_count == 0); ++outer; }
    else { assert(audit_count == 1); if (was_accepted) ++accepted; else ++fallback; }
    if (variant == 1 || variant == 2 || variant == 3 || variant == 5 || variant == 6 || variant >= 7 ||
            NIMBUS_HAND_FORCE_FALLBACK) assert(!was_accepted);
    compared_callbacks += callbacks; ++total;
}

int main(void) {
    assert(mmap(NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE, PROT_READ | PROT_WRITE,
                MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == NIMBUS_FIXED_RAM);
    template_ram = malloc(NIMBUS_FIXED_RAM_SIZE); initial_ram = malloc(NIMBUS_FIXED_RAM_SIZE);
    reference_ram = malloc(NIMBUS_FIXED_RAM_SIZE); assert(template_ram && initial_ram && reference_ram);
    const u32 value = NIMBUS_BE32(0x80010000u);
    for (unsigned at = 0; at < NIMBUS_FIXED_RAM_SIZE; at += 4) memcpy(template_ram + at, &value, 4);
    for (unsigned mode = 0; mode < 2; ++mode) {
        nimbus_ppc_set_fp_status_exact((int)mode);
        sagas_fp_fast = !mode;
        unsigned initial_accepted = accepted;
        for (unsigned seed = 0; seed < 2000; ++seed) vector(seed, 0);
        for (unsigned kind = 1; kind <= 6; ++kind)
            for (unsigned seed = 0; seed < 8; ++seed) {
#if defined(NIMBUS_HAND_TEST_TEX_FILTER) || defined(NIMBUS_HAND_TEST_UNAVAILABLE)
                if (kind == 5) break;
#endif
                vector(seed, kind);
            }
#ifdef NIMBUS_HAND_TEST_TEX_FILTER
        for (unsigned offset = 0; offset <= NIMBUS_HAND_TEST_END - NIMBUS_HAND_TEST_START; offset += 4u)
            if (NIMBUS_HAND_TEST_START + offset != 0x8024F648u) vector(offset / 4u, 5);
#endif
#ifdef NIMBUS_HAND_TEST_UNAVAILABLE
        for (unsigned offset = 0; offset <= NIMBUS_HAND_TEST_END - NIMBUS_HAND_TEST_START; offset += 4u)
            if (!handles_unavailable(NIMBUS_HAND_TEST_START + offset)) vector(offset / 4u, 5);
#endif
#ifdef NIMBUS_HAND_TEST_PSQ
        for (unsigned kind = 7; kind <= 9; ++kind)
            for (unsigned seed = 0; seed < 8; ++seed) vector(seed, kind);
#endif
        printf("PASS FP-status=%s accepted=%u force=%d\n", mode ? "exact" : "fast", accepted - initial_accepted,
               NIMBUS_HAND_FORCE_FALLBACK);
    }
    printf("generated hand/base: PASS total=%u accepted=%u semantic_fallback=%u outer_fallback=%u callbacks=%llu\n",
           total, accepted, fallback, outer, compared_callbacks);
    free(template_ram); free(initial_ram); free(reference_ram);
    assert(!munmap(NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE));
    return 0;
}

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
static NimbusCPU initial;
static unsigned char *saved_ram, *expected_ram;
static unsigned char initial_gp[NIMBUS_GP_CAP + 8];
static fenv_t initial_env;
static unsigned audits, accepts, external_calls, initial_direct;

void tx_audit(NimbusCPU *cpu, int accepted) {
    fenv_t environment;
    memset(&environment, 0, sizeof(environment)); fegetenv(&environment);
    assert(!memcmp(cpu, &initial, sizeof(initial)));
    assert(!memcmp(NIMBUS_FIXED_RAM, saved_ram, NIMBUS_FIXED_RAM_SIZE));
    assert(!memcmp(sagas_gp_buf, initial_gp, sizeof(initial_gp)));
    assert(sagas_gp_n == 0 && sagas_gp_direct == (int)initial_direct);
    assert(external_calls == 0);
    if (!accepted) assert(!memcmp(&environment, &initial_env, sizeof(environment)));
    ++audits; accepts += !!accepted;
}

static void journal(u32 off, u32 size, void *user) { (void)off; (void)size; (void)user; }
static void external_write(NimbusCPU *cpu, u32 address, u64 value, u8 size) {
    assert(address == 0xcc008000u && size == 4u);
    ++external_calls; cpu->gpr[20] ^= (u32)value;
    sagas_gp_buf[0] ^= (u8)value;
}
static void word(unsigned offset, u32 value) {
    const u32 ordered = NIMBUS_BE32(value);
    memcpy(NIMBUS_FIXED_RAM + offset, &ordered, 4);
}

int main(void) {
    void *mapped = mmap(NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    assert(mapped == NIMBUS_FIXED_RAM);
    saved_ram = malloc(NIMBUS_FIXED_RAM_SIZE); expected_ram = malloc(NIMBUS_FIXED_RAM_SIZE);
    assert(saved_ram && expected_ram);
    unsigned cases = 0;
    for (unsigned mode = 0; mode < 2; ++mode) {
        nimbus_ppc_set_fp_status_exact((int)mode);
        for (unsigned variant = 0; variant < 6; ++variant) {
            for (unsigned seed = 0; seed < 12; ++seed) {
                memset(&initial, 0, sizeof(initial));
                memset(NIMBUS_FIXED_RAM, 0x5a, NIMBUS_FIXED_RAM_SIZE);
                initial.pc = 0x80001000u; initial.lr = 0x80009000u;
                initial.msr = variant == 4 ? 0 : NIMBUS_MSR_FP;
                initial.ram = NIMBUS_FIXED_RAM; initial.ram_size = NIMBUS_FIXED_RAM_SIZE;
                initial.external_write = external_write;
                initial.gpr[3] = 0x80002000u;
                initial.gpr[4] = variant == 0 || variant == 2 || variant == 3 ? 0xc0002004u : 0xcc008000u;
                initial.fpr[1] = 1.0; initial.fpr[2] = 3.0;
                initial.downcount = -4097 + (s64)(seed % 3);
                initial.fpscr = seed & 3u;
                word(0x2000, 0x12345678u ^ seed);
                if (variant == 2) initial.ram_write_counter = (u64 *)(NIMBUS_FIXED_RAM + 0x2000);
                nimbus_ppc_set_mem_write_journal(variant == 3 ? journal : NULL, NULL);
                memcpy(saved_ram, NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE);
                memset(initial_gp, 0x3c, sizeof(initial_gp));
                initial_direct = variant == 5;
                NimbusCPU reference = initial, candidate = initial;
                nimbus_ppc_fpscr_updated(&reference);
                feclearexcept(FE_ALL_EXCEPT); feraiseexcept(FE_INVALID);
                memset(&initial_env, 0, sizeof(initial_env)); fegetenv(&initial_env);
                /* fpscr_updated can alter guest bits; compare the exact same entry. */
                initial = reference; candidate = initial;
                memcpy(sagas_gp_buf, initial_gp, sizeof(initial_gp)); sagas_gp_n = 0; sagas_gp_direct = initial_direct;
                external_calls = 0; func_80001000_base(&reference);
                const unsigned ref_external = external_calls, ref_gp_n = sagas_gp_n;
                unsigned char expected_gp[NIMBUS_GP_CAP + 8]; memcpy(expected_gp, sagas_gp_buf, sizeof(expected_gp));
                fenv_t expected_env; memset(&expected_env, 0, sizeof(expected_env)); fegetenv(&expected_env);
                memcpy(expected_ram, NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE);
                memcpy(NIMBUS_FIXED_RAM, saved_ram, NIMBUS_FIXED_RAM_SIZE);
                memcpy(sagas_gp_buf, initial_gp, sizeof(initial_gp)); sagas_gp_n = 0; sagas_gp_direct = initial_direct;
                external_calls = audits = accepts = 0; fesetenv(&initial_env);
                func_80001000(&candidate);
                fenv_t result_env; memset(&result_env, 0, sizeof(result_env)); fegetenv(&result_env);
                assert(audits == 1);
                assert(accepts == (unsigned)(variant == 0 && !NIMBUS_HAND_FORCE_FALLBACK));
                assert(!memcmp(&reference, &candidate, sizeof(reference)));
                assert(!memcmp(NIMBUS_FIXED_RAM, expected_ram, NIMBUS_FIXED_RAM_SIZE));
                assert(!memcmp(sagas_gp_buf, expected_gp, sizeof(expected_gp)) && sagas_gp_n == ref_gp_n);
                assert(external_calls == ref_external);
                assert(!memcmp(&expected_env, &result_env, sizeof(expected_env)));
                ++cases;
            }
        }
    }
    printf("transaction hand/base: PASS %u cases, force=%d\n", cases, NIMBUS_HAND_FORCE_FALLBACK);
    free(saved_ram); free(expected_ram); assert(!munmap(NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE));
    return 0;
}

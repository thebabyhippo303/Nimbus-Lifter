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
static NimbusCPU *current_cpu, marker_cpu;
static fenv_t marker_env;
static unsigned marker_count, marker_target, marker_return, marker_gp_n;
static unsigned char marker_gp[NIMBUS_GP_CAP + 8];
static unsigned char *marker_ram;

void observe_marker(u32 target, u32 continuation) {
    assert(current_cpu->pc == target && current_cpu->lr == continuation);
    ++marker_count; marker_target = target; marker_return = continuation;
    memcpy(&marker_cpu, current_cpu, sizeof(marker_cpu));
    memset(&marker_env, 0, sizeof(marker_env)); fegetenv(&marker_env);
    memcpy(marker_ram, NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE);
    memcpy(marker_gp, sagas_gp_buf, sizeof(marker_gp)); marker_gp_n = sagas_gp_n;
}

static void external_write(NimbusCPU *cpu, u32 address, u64 value, u8 size) {
    assert(address == 0xcc008000u && size == 4);
    cpu->gpr[14] ^= (u32)value; sagas_gp_buf[1] ^= (u8)value;
    fesetround(FE_UPWARD); feraiseexcept(FE_INEXACT);
}

int main(void) {
    assert(mmap(NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE, PROT_READ | PROT_WRITE,
                MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == NIMBUS_FIXED_RAM);
    marker_ram = malloc(NIMBUS_FIXED_RAM_SIZE);
    unsigned char *expected_marker_ram = malloc(NIMBUS_FIXED_RAM_SIZE);
    unsigned char *expected_final_ram = malloc(NIMBUS_FIXED_RAM_SIZE);
    assert(marker_ram && expected_marker_ram && expected_final_ram);
    const u32 targets[] = {0x80009000u, 0x80001004u, 0x80001008u, 0x80001010u};
    const s64 budgets[] = {100, -4097, -4096, -4095};
    unsigned cases = 0;
    for (unsigned mode = 0; mode < 2; ++mode) {
      nimbus_ppc_set_fp_status_exact((int)mode);
      for (unsigned target = 0; target < 4; ++target) {
       for (unsigned budget = 0; budget < 4; ++budget) {
        for (unsigned io = 0; io < 2; ++io) {
            NimbusCPU initial; memset(&initial, 0, sizeof(initial));
            initial.pc = 0x80001000u; initial.lr = 0x80009998u; initial.msr = NIMBUS_MSR_FP;
            initial.ram = NIMBUS_FIXED_RAM; initial.ram_size = NIMBUS_FIXED_RAM_SIZE;
            initial.gpr[3] = targets[target]; initial.gpr[4] = 0x12345678u;
            initial.gpr[5] = io ? 0xcc008000u : 0x80002000u;
            initial.downcount = budgets[budget]; initial.external_write = external_write;
            initial.reserve_valid = true; initial.reserve_addr = 0x80002000u;
            fenv_t environment; memset(&environment, 0, sizeof(environment));
            fesetround(FE_DOWNWARD); feclearexcept(FE_ALL_EXCEPT); feraiseexcept(FE_INVALID); fegetenv(&environment);
            NimbusCPU expected = initial, actual = initial;
            memset(NIMBUS_FIXED_RAM, 0x5a, NIMBUS_FIXED_RAM_SIZE);
            memset(sagas_gp_buf, 0xa5, sizeof(sagas_gp_buf)); sagas_gp_n = 3; sagas_gp_direct = 0;
            marker_count = 0; current_cpu = &expected; func_80001000_base(&expected);
            unsigned expected_count = marker_count, expected_target = marker_target, expected_return = marker_return;
            NimbusCPU expected_marker_cpu = marker_cpu;
            fenv_t expected_marker_env = marker_env, expected_final_env;
            memset(&expected_final_env, 0, sizeof(expected_final_env)); fegetenv(&expected_final_env);
            memcpy(expected_marker_ram, marker_ram, NIMBUS_FIXED_RAM_SIZE);
            memcpy(expected_final_ram, NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE);
            unsigned char expected_marker_gp[NIMBUS_GP_CAP + 8], expected_final_gp[NIMBUS_GP_CAP + 8];
            memcpy(expected_marker_gp, marker_gp, sizeof(marker_gp));
            memcpy(expected_final_gp, sagas_gp_buf, sizeof(sagas_gp_buf));
            unsigned expected_marker_gp_n = marker_gp_n, expected_final_gp_n = sagas_gp_n;
            memset(NIMBUS_FIXED_RAM, 0x5a, NIMBUS_FIXED_RAM_SIZE);
            memset(sagas_gp_buf, 0xa5, sizeof(sagas_gp_buf)); sagas_gp_n = 3; sagas_gp_direct = 0;
            marker_count = 0; current_cpu = &actual; fesetenv(&environment);
            func_80001000(&actual);
            fenv_t actual_env; memset(&actual_env, 0, sizeof(actual_env)); fegetenv(&actual_env);
            assert(marker_count == expected_count);
            if (marker_count) {
                assert(marker_target == expected_target && marker_return == expected_return);
                assert(!memcmp(&marker_cpu, &expected_marker_cpu, sizeof(marker_cpu)));
                assert(!memcmp(&marker_env, &expected_marker_env, sizeof(marker_env)));
                assert(!memcmp(marker_ram, expected_marker_ram, NIMBUS_FIXED_RAM_SIZE));
                assert(!memcmp(marker_gp, expected_marker_gp, sizeof(marker_gp)) && marker_gp_n == expected_marker_gp_n);
            }
            assert(!memcmp(&actual, &expected, sizeof(actual)));
            assert(!memcmp(&actual_env, &expected_final_env, sizeof(actual_env)));
            assert(!memcmp(NIMBUS_FIXED_RAM, expected_final_ram, NIMBUS_FIXED_RAM_SIZE));
            assert(!memcmp(sagas_gp_buf, expected_final_gp, sizeof(sagas_gp_buf)) && sagas_gp_n == expected_final_gp_n);
            ++cases;
        }
       }
      }
    }
    printf("indirect marker: PASS %u full observation/final-state cases\n", cases);
    free(marker_ram); free(expected_marker_ram); free(expected_final_ram);
    assert(!munmap(NIMBUS_FIXED_RAM, NIMBUS_FIXED_RAM_SIZE));
    return 0;
}

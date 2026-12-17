// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* abi_layout: prints the offset and size of every CPU-state field and the struct size. Built once against this
 * header (-DNIMBUS_R2) and once against the header it replaces; the two outputs must be identical, because the host,
 * save states and every built core depend on the layout. */
#include <stddef.h>
#include <stdio.h>
#ifdef NIMBUS_R2
#include "nimbus_cpu.h"
typedef NimbusCPU State;
#else
#include "cpu/cpu.h"
typedef CPUState State;
#endif

#define FIELDS(X)                                                                                                       \
    X(gpr) X(fpr) X(ps1) X(pc) X(lr) X(ctr) X(cr) X(xer) X(fpscr) X(msr) X(srr0) X(srr1) X(dar) X(dsisr) X(ear)        \
    X(hid2) X(timebase) X(sr) X(gqr) X(exception) X(program_exception) X(tlb_last_vps) X(tlb_last_index)              \
    X(tlb_invalidate_count) X(external_addr) X(external_value) X(external_rid) X(external_read_count)                  \
    X(external_write_count) X(reserve_addr) X(reserve_valid) X(locked_cache_tag) X(locked_cache_valid)                 \
    X(external_read) X(external_write) X(external_read32) X(external_write32) X(instruction_fallback) X(host_call)     \
    X(external_user_data) X(ram) X(ram_size) X(external_pointer) X(downcount) X(cycle_budget) X(exram) X(mem2)        \
    X(exram_size) X(mem2_size) X(spr_read) X(spr_write) X(cache_control) X(ram_write_counter)

unsigned char sagas_gp_buf[4096 + 64];
unsigned sagas_gp_n;
int sagas_gp_direct;
unsigned char* sagas_vmem;
char sagas_fm_dep;

int main(void) {
#define PRINT(f) printf("%-22s %5zu %4zu\n", #f, offsetof(State, f), sizeof(((State*)0)->f));
    FIELDS(PRINT)
    printf("%-22s %5zu\n", "sizeof", sizeof(State));
    return 0;
}

// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* Compile with emitted replacements.c, bridge_compat_nimbus.c, and a small
 * generated.h defining u32, CPUState { u32 ram_size; }, and declarations for
 * ppc_host_call and nimbus_call_original. This catches a second wrapper
 * invocation after a matched-C wrapper returns false.
 */
#include "generated.h"
#include <assert.h>

extern int sagas_dispatch(CPUState *, u32);
extern int nimbus_dispatch_replacement(CPUState *, u32);
extern void hy_replacements_init(void);
extern unsigned char sagas_dc_allow[];
extern unsigned char hy_enabled[];

static unsigned wrapper_calls, host_calls, original_calls;

int ppc_host_call(CPUState *cpu, u32 address) {
    (void)cpu;
    ++host_calls;
    return address == 0x80002000u;
}
int nimbus_call_original(CPUState *cpu, u32 address) {
    (void)cpu;
    ++original_calls;
    return address == 0x80001000u;
}

int hy_80001000(CPUState *cpu) {
    (void)cpu;
    ++wrapper_calls;
    return 0; /* Declines the replacement; generated function must run. */
}

/* A regression that routes compatibility dispatch through nimbus_call would
 * re-enter the emitted replacement switch and invoke hy_80001000 again. */
int nimbus_call(CPUState *cpu, u32 address) {
    if (nimbus_dispatch_replacement(cpu, address)) return 1;
    return nimbus_call_original(cpu, address);
}

static int bridge_try_then_fallback(CPUState *cpu, u32 address) {
    if (nimbus_dispatch_replacement(cpu, address)) return 1;
    return sagas_dispatch(cpu, address);
}

int main(void) {
    CPUState cpu = {0};
    cpu.ram_size = 0x01000000u;
    hy_replacements_init();
    assert(hy_enabled[0] == 1u);
    assert(bridge_try_then_fallback(&cpu, 0x80001000u));
    assert(wrapper_calls == 1u && host_calls == 1u && original_calls == 1u);
    assert(sagas_dispatch(&cpu, 0x00002000u));
    assert(host_calls == 3u && original_calls == 2u);
    assert(sagas_dc_allow[0] == 0);
    return 0;
}

// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* Standalone driver for backend.replacements.emit() output.
 * A desktop test can generate a minimal generated.h with:
 *   #include <stdint.h>
 *   typedef uint32_t u32;
 *   typedef struct NimbusCPU { u32 pc, lr; } NimbusCPU;
 * and generate replacements.c for matched addresses 80001000 and 80002000,
 * then a hand row at 80003000. Compile with NIMBUS_REPLACEMENT_STATS.
 * Run separate processes with HY_DISABLE unset, all, and 80002000.
 */
#include "generated.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

extern unsigned nimbus_replacement_count, hy_repl_count;
extern unsigned nimbus_control_count, nimbus_hand_count;
extern const unsigned char nimbus_control_roles[];
extern int nimbus_hand_index(u32);
extern int nimbus_control_index(u32, unsigned);
extern const u32 nimbus_replacement_addresses[], hy_repl_addrs[];
extern unsigned char nimbus_replacement_enabled_flags[], hy_enabled[];
extern unsigned long nimbus_replacement_hits[], hy_repl_hits[];
extern const unsigned char sagas_hybrid_has_calls[];
extern int nimbus_dispatch_replacement(NimbusCPU *, u32);
extern int nimbus_replacement_enabled(u32);
extern int nimbus_replacement_has_calls(u32);
extern int nimbus_replacement_allow_direct(u32);
extern int nimbus_replacement_leaf_kind(u32);

static unsigned first_calls, second_calls;
int hy_80001000(NimbusCPU *cpu) { ++first_calls; cpu->pc = cpu->lr; return 1; }
int hy_80002000(NimbusCPU *cpu) { ++second_calls; cpu->pc = cpu->lr; return 1; }

int main(void) {
    NimbusCPU cpu = {0};
    cpu.pc = 0x80001000u;
    cpu.lr = 0x80004000u;
    const char *disable = getenv("HY_DISABLE");
    int all = disable && strcmp(disable, "all") == 0;
    int second_off = all || (disable && strcmp(disable, "80002000") == 0);
    assert(nimbus_replacement_count == 3u && hy_repl_count == 2u);
    assert(nimbus_control_count == 3u && nimbus_hand_count == 1u);
    /* Roles describe table regions. Old kind=hand rows keep their primary
       slot; HAND lookup aliases that existing byte, requiring no suffix. */
    assert(nimbus_control_roles[0] == 0 && nimbus_control_roles[2] == 0);
    assert(nimbus_hand_index(0x80003000u) == 2);
    assert(nimbus_control_index(0x80003000u, 0) == 2);
    assert(nimbus_control_index(0x80003000u, 1) == 2);
    assert(hy_repl_addrs[0] == 0x80001000u && hy_repl_addrs[1] == 0x80002000u);
    assert(nimbus_replacement_addresses[2] == 0x80003000u);
    assert(&hy_enabled[0] == &nimbus_replacement_enabled_flags[0]);
    assert(&hy_repl_hits[0] == &nimbus_replacement_hits[0]);
    assert(sagas_hybrid_has_calls[0] == 1u);
    assert(nimbus_replacement_has_calls(0x80001000u));
    assert(!nimbus_replacement_has_calls(0x80002000u));
    assert(!nimbus_dispatch_replacement(&cpu, 0x80001004u));
    assert(!nimbus_dispatch_replacement(&cpu, 0x80003000u)); /* hand attaches by symbol */
    assert(!nimbus_dispatch_replacement(&cpu, 0x80005000u));
    assert(nimbus_replacement_enabled(0x80001000u) == !all);
    assert(nimbus_replacement_enabled(0x80002000u) == !second_off);
    assert(nimbus_replacement_allow_direct(0x80001000u) == all);
    assert(nimbus_replacement_leaf_kind(0x80001000u) == !all);
    assert(nimbus_dispatch_replacement(&cpu, 0x80001000u) == !all);
    assert(first_calls == (unsigned)!all);
    if (!all) assert(cpu.pc == cpu.lr);
    assert(nimbus_dispatch_replacement(&cpu, 0x80002000u) == !second_off);
    assert(second_calls == (unsigned)!second_off);
    hy_enabled[0] = 0; /* Host mode can disable a callback wrapper by index. */
    assert(!nimbus_dispatch_replacement(&cpu, 0x80001000u));
    assert(first_calls == (unsigned)!all);
#if defined(NIMBUS_REPLACEMENT_STATS)
    assert(hy_repl_hits[0] == (unsigned long)!all);
#endif
    return 0;
}

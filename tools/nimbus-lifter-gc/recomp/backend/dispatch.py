# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Address-sorted interval lookup and the dispatcher protocol (DP-1..4)."""


def emit(ranges,replacements_enabled=False,hybrid_bridge=False):
    if hybrid_bridge and not replacements_enabled:
        raise ValueError('hybrid bridge dispatch requires replacement metadata')
    entries="\n".join(f"    {{0x{r.start:08X}u, 0x{r.end:08X}u, {r.symbol}}}," for r in ranges)
    return (('#define NIMBUS_ENABLE_REPLACEMENTS 1\n' if replacements_enabled else '')+
            ('#define NIMBUS_HYBRID_BRIDGE 1\n' if hybrid_bridge else ''))+'''#include "generated.h"
#include <stddef.h>
typedef struct { u32 first, past; NimbusFunction function; } NimbusRange;
static const NimbusRange nimbus_ranges[] = {
'''+entries+'''
};
NimbusFunction nimbus_lookup(u32 address) {
    size_t lo = 0, hi = sizeof(nimbus_ranges) / sizeof(nimbus_ranges[0]);
    if (address & 3u) return 0;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (address < nimbus_ranges[mid].first) hi = mid;
        else if (address >= nimbus_ranges[mid].past) lo = mid + 1;
        else return nimbus_ranges[mid].function;
    }
    return 0;
}
#if defined(NIMBUS_ENABLE_REPLACEMENTS)
extern int nimbus_dispatch_replacement(NimbusCPU *, u32);
#endif
enum {
    NIMBUS_ROUTE_HOOKS = 1u,
    NIMBUS_ROUTE_PHYSICAL_ALIAS = 2u
};
/* Resolve one route before entering generated code. The alias permission is
   consumed on a miss, so callbacks cannot cause a second alias attempt. */
static int nimbus_try_call(NimbusCPU *cpu, u32 address, unsigned route) {
    NimbusFunction selected;
    for (;;) {
        if (route & NIMBUS_ROUTE_HOOKS) {
#if defined(NIMBUS_ENABLE_REPLACEMENTS)
            if (nimbus_dispatch_replacement(cpu, address)) return 1;
#endif
            if (nimbus_ppc_host_call(cpu, address)) return 1;
        }
        selected = nimbus_lookup(address);
        if (selected) break;
        if (!(route & NIMBUS_ROUTE_PHYSICAL_ALIAS) || address >= cpu->ram_size)
            return 0;
        route &= ~NIMBUS_ROUTE_PHYSICAL_ALIAS;
        address |= 0x80000000u;
    }
    cpu->pc = address;
    selected(cpu);
    return 1;
}
int nimbus_call_original(NimbusCPU *cpu, u32 address) {
    /* ABI entry used by the bridge after its replacement and host decisions. */
    return nimbus_try_call(cpu, address, 0u);
}
#if defined(NIMBUS_HYBRID_BRIDGE)
extern int sagas_hybrid_dispatch(NimbusCPU *, u32);
#endif
int nimbus_call(NimbusCPU *cpu, u32 address) {
#if defined(NIMBUS_HYBRID_BRIDGE)
    /* All high-address entries, including leaves and interior resume tokens,
       go through the owned bridge once. A low physical alias gets its own host
       and generated lookup first, then its high alias enters the bridge. */
    if (address < cpu->ram_size) {
        if (nimbus_ppc_host_call(cpu, address)) return 1;
        if (nimbus_call_original(cpu, address)) return 1;
        address |= 0x80000000u;
    }
    cpu->pc = address;
    return sagas_hybrid_dispatch(cpu, address);
#else
    return nimbus_try_call(cpu, address,
                           NIMBUS_ROUTE_HOOKS | NIMBUS_ROUTE_PHYSICAL_ALIAS);
#endif
}
u32 nimbus_run_blocks(NimbusCPU *cpu, u32 limit) {
    u32 count = 0;
    while (count < limit && !cpu->exception && nimbus_call(cpu, cpu->pc)) ++count;
    return count;
}
'''

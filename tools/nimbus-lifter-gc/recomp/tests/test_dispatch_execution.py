# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Compile the emitted dispatcher and check observable routing contracts."""

from pathlib import Path
import subprocess
import tempfile
import unittest

from recomp.backend import dispatch
from recomp.frontend.ranges import FunctionRange


HEADER = '''#include <stdint.h>
typedef uint32_t u32;
typedef struct NimbusCPU {
    u32 pc, lr, ram_size, result;
    int exception;
} NimbusCPU;
typedef void (*NimbusFunction)(NimbusCPU *);
int nimbus_ppc_host_call(NimbusCPU *, u32);
int nimbus_call(NimbusCPU *, u32);
int nimbus_call_original(NimbusCPU *, u32);
u32 nimbus_run_blocks(NimbusCPU *, u32);
void func_00002000(NimbusCPU *);
void func_80001000(NimbusCPU *);
void func_80002000(NimbusCPU *);
'''

DRIVER = r'''
#include "generated.h"
#include <assert.h>
#include <string.h>

typedef struct { char kind; u32 address, pc; } Event;
static Event events[32];
static unsigned event_count, generated_calls;
static u32 host_accept, replacement_accept, next_pc;
static int shrink_ram, expand_ram, bridge_result, stop_after;
static void record(char kind, u32 address, const NimbusCPU *cpu) {
    assert(event_count < 32);
    events[event_count++] = (Event){kind, address, cpu->pc};
}
static void reset(NimbusCPU *cpu) {
    *cpu = (NimbusCPU){.pc=0x12345678u, .lr=0xABCDEF00u,
                      .ram_size=0x01800000u, .result=17u};
    event_count = generated_calls = 0;
    host_accept = replacement_accept = 0xFFFFFFFFu;
    next_pc = cpu->lr;
    shrink_ram = expand_ram = stop_after = 0;
    bridge_result = 0;
}
static void event(unsigned index, char kind, u32 address, u32 pc) {
    assert(index < event_count);
    assert(events[index].kind == kind && events[index].address == address);
    assert(events[index].pc == pc);
}
int nimbus_dispatch_replacement(NimbusCPU *cpu, u32 address) {
    record('R', address, cpu);
    cpu->result += 100u;
    if (address != replacement_accept) return 0;
    cpu->pc = 0xAAAA0000u;
    return 1;
}
int nimbus_ppc_host_call(NimbusCPU *cpu, u32 address) {
    record('H', address, cpu);
    cpu->result += 10u;
    if (shrink_ram) cpu->ram_size = address;
    if (expand_ram) cpu->ram_size = 0x01800000u;
    if (address != host_accept) return 0;
    cpu->pc = 0xBBBB0000u;
    return 1;
}
int sagas_hybrid_dispatch(NimbusCPU *cpu, u32 address) {
    record('B', address, cpu);
    cpu->result += 1000u;
    return bridge_result;
}
static void generated(NimbusCPU *cpu, u32 start) {
    record('G', start, cpu);
    ++generated_calls;
    cpu->result += 1u;
    cpu->pc = next_pc;
    if (stop_after && generated_calls == (unsigned)stop_after) cpu->exception = 1;
}
void func_00002000(NimbusCPU *cpu) { generated(cpu, 0x2000u); }
void func_80001000(NimbusCPU *cpu) { generated(cpu, 0x80001000u); }
void func_80002000(NimbusCPU *cpu) { generated(cpu, 0x80002000u); }

static void original_contract(void) {
    const u32 hits[] = {0x2000u, 0x2004u, 0x80001000u, 0x80001004u};
    const u32 misses[] = {0x1000u, 0x2001u, 0x2008u, 0x80001008u, 0xFFFFFFFFu};
    NimbusCPU cpu;
    for (unsigned i=0; i<sizeof hits/sizeof hits[0]; ++i) {
        reset(&cpu); host_accept = replacement_accept = hits[i];
        assert(nimbus_call_original(&cpu, hits[i]) == 1);
        assert(event_count == 1 && generated_calls == 1 && cpu.result == 18u);
        event(0, 'G', hits[i] & ~7u, hits[i]);
        assert(cpu.pc == cpu.lr);
    }
    for (unsigned i=0; i<sizeof misses/sizeof misses[0]; ++i) {
        reset(&cpu); host_accept = replacement_accept = misses[i];
        NimbusCPU before = cpu;
        assert(nimbus_call_original(&cpu, misses[i]) == 0);
        assert(event_count == 0 && !memcmp(&before, &cpu, sizeof cpu));
    }
}

#if !TEST_BRIDGE
static void ordinary_contract(void) {
    NimbusCPU cpu;
    const unsigned hook_count = TEST_REPLACEMENTS ? 2u : 1u;
    const u32 hook_delta = TEST_REPLACEMENTS ? 110u : 10u;
    reset(&cpu);
    assert(nimbus_call(&cpu, 0x1000u) == 1);
    assert(event_count == 2u*hook_count + 1u);
    event(hook_count-1u, 'H', 0x1000u, 0x12345678u);
    event(2u*hook_count-1u, 'H', 0x80001000u, 0x12345678u);
    event(2u*hook_count, 'G', 0x80001000u, 0x80001000u);
    assert(cpu.pc == cpu.lr && cpu.result == 18u + 2u*hook_delta);

    reset(&cpu);
    assert(nimbus_call(&cpu, 0x2004u) == 1);
    assert(event_count == hook_count+1u);
    event(hook_count, 'G', 0x2000u, 0x2004u);

    reset(&cpu); host_accept = 0x80001001u;
    assert(nimbus_call(&cpu, host_accept) == 1);
    assert(generated_calls == 0 && cpu.pc == 0xBBBB0000u);
    assert(event_count == hook_count);

#if TEST_REPLACEMENTS
    reset(&cpu); replacement_accept = host_accept = 0x1000u;
    assert(nimbus_call(&cpu, 0x1000u) == 1);
    assert(event_count == 1 && cpu.pc == 0xAAAA0000u && cpu.result == 117u);
    event(0, 'R', 0x1000u, 0x12345678u);
#endif

    reset(&cpu); shrink_ram = 1;
    assert(nimbus_call(&cpu, 0x1000u) == 0);
    assert(event_count == hook_count && cpu.ram_size == 0x1000u);
    assert(cpu.pc == 0x12345678u && cpu.result == 17u + hook_delta);

    reset(&cpu); cpu.ram_size = 0; expand_ram = 1;
    assert(nimbus_call(&cpu, 0x1000u) == 1);
    assert(generated_calls == 1 && event_count == 2u*hook_count+1u);

    reset(&cpu);
    assert(nimbus_call(&cpu, cpu.ram_size) == 0);
    assert(event_count == hook_count && cpu.pc == 0x12345678u);
    reset(&cpu);
    assert(nimbus_call(&cpu, 0x1001u) == 0);
    assert(event_count == 2u*hook_count && generated_calls == 0);
    reset(&cpu); cpu.ram_size = 0xFFFFFFFFu;
    assert(nimbus_call(&cpu, 0x90001000u) == 0);
    assert(event_count == 2u*hook_count); /* Alias permission is used only once. */

    reset(&cpu); cpu.pc = next_pc = 0x80001000u;
    assert(nimbus_run_blocks(&cpu, 0u) == 0 && event_count == 0);
    assert(nimbus_run_blocks(&cpu, 3u) == 3 && generated_calls == 3);
    reset(&cpu); cpu.pc = next_pc = 0x80001000u; stop_after = 2;
    assert(nimbus_run_blocks(&cpu, 3u) == 2 && cpu.exception == 1);
    reset(&cpu); cpu.pc = 0x80001000u; cpu.exception = 1;
    assert(nimbus_run_blocks(&cpu, 3u) == 0 && event_count == 0);
    reset(&cpu); cpu.pc = 0x90001000u;
    assert(nimbus_run_blocks(&cpu, 3u) == 0 && generated_calls == 0);
}
#else
static void bridge_contract(void) {
    NimbusCPU cpu;
    reset(&cpu); host_accept = replacement_accept = 0x80001004u;
    assert(nimbus_call(&cpu, 0x80001004u) == 0);
    assert(event_count == 1 && generated_calls == 0 && cpu.result == 1017u);
    event(0, 'B', 0x80001004u, 0x80001004u);

    reset(&cpu); bridge_result = 1;
    assert(nimbus_call(&cpu, 0x1000u) == 1);
    assert(event_count == 2 && generated_calls == 0);
    event(0, 'H', 0x1000u, 0x12345678u);
    event(1, 'B', 0x80001000u, 0x80001000u);

    reset(&cpu); replacement_accept = 0x2004u;
    assert(nimbus_call(&cpu, 0x2004u) == 1);
    assert(event_count == 2 && generated_calls == 1 && cpu.result == 28u);
    event(0, 'H', 0x2004u, 0x12345678u);
    event(1, 'G', 0x2000u, 0x2004u);

    reset(&cpu); host_accept = 0x1000u;
    assert(nimbus_call(&cpu, 0x1000u) == 1);
    assert(event_count == 1 && cpu.pc == 0xBBBB0000u && generated_calls == 0);

    reset(&cpu); cpu.ram_size = 0x1000u;
    assert(nimbus_call(&cpu, 0x1000u) == 0);
    assert(event_count == 1);
    event(0, 'B', 0x1000u, 0x1000u);
}
#endif
int main(void) {
    original_contract();
#if TEST_BRIDGE
    bridge_contract();
#else
    ordinary_contract();
#endif
    return 0;
}
'''


class DispatchExecutionTests(unittest.TestCase):
    def check_dispatch(self, replacements_enabled, hybrid_bridge, optimization):
        ranges = (FunctionRange(0x2000, 0x2008, 'func_00002000'),
                  FunctionRange(0x80001000, 0x80001008, 'func_80001000'),
                  FunctionRange(0x80002000, 0x80002008, 'func_80002000'))
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / 'generated.h').write_text(HEADER)
            (root / 'dispatch.c').write_text(dispatch.emit(
                ranges, replacements_enabled, hybrid_bridge))
            (root / 'driver.c').write_text(DRIVER)
            compiled = subprocess.run([
                'clang-20', '-std=c11', optimization, '-Wall', '-Wextra', '-Werror',
                '-DTEST_REPLACEMENTS=' + str(int(replacements_enabled)),
                '-DTEST_BRIDGE=' + str(int(hybrid_bridge)), '-I' + str(root),
                str(root / 'dispatch.c'), str(root / 'driver.c'),
                '-o', str(root / 'driver')], capture_output=True, text=True, timeout=60)
            self.assertEqual(compiled.returncode, 0, compiled.stderr)
            executed = subprocess.run([str(root / 'driver')],
                                      capture_output=True, text=True, timeout=10)
            self.assertEqual(executed.returncode, 0, executed.stderr)

    def test_generated_and_host_O0(self):
        self.check_dispatch(False, False, '-O0')

    def test_generated_and_host_O2(self):
        self.check_dispatch(False, False, '-O2')

    def test_replacements_O0(self):
        self.check_dispatch(True, False, '-O0')

    def test_replacements_O2(self):
        self.check_dispatch(True, False, '-O2')

    def test_hybrid_bridge_O0(self):
        self.check_dispatch(True, True, '-O0')

    def test_hybrid_bridge_O2(self):
        self.check_dispatch(True, True, '-O2')


if __name__ == '__main__':
    unittest.main()

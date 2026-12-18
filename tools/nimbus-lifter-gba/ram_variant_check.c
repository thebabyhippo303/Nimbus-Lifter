// Generated fixture: Thumb MOV r0,#1 / #2 at one IWRAM PC and #4 in EWRAM.
// This proves matching loaded bytes selects translated code, without interpreting.
#define _GNU_SOURCE
#define AGB_NATIVE_STRICT
#include "rt/agb_native.h"
#include <assert.h>
int main(int argc, char** argv) {
  if (argc != 2) return 2;
  static AgbMachine m;
  assert(agb_load(&m, argv[1], NULL));
  for (unsigned value = 1; value <= 2; ++value) {
    m.gba->mem.wram1[0x100] = value; m.gba->mem.wram1[0x101] = 0x20;
    m.gba->cpu.registers[PC] = 0x03000100;
    m.gba->cpu.registers[CPSR] = 0x3f;
    m.gba->cpu.phased_op_id = 0; m.gba->cpu.wait_for_interrupt = 0;
    m.gba->cpu.i_cycles = 0; m.gba->mem.requests = 0;
    agbn_cpu_step(m.gba);
    assert(m.gba->cpu.registers[0] == value);
    assert(m.gba->cpu.registers[PC] == 0x03000102);
  }
  m.gba->mem.wram0[0x100] = 4; m.gba->mem.wram0[0x101] = 0x20;
  m.gba->cpu.registers[PC] = 0x02000100;
  m.gba->cpu.i_cycles = 0; m.gba->mem.requests = 0;
  agbn_cpu_step(m.gba);
  assert(m.gba->cpu.registers[0] == 4);
  m.gba->mem.wram1[0x100] = 3;
  const AgbnEntry* e = agbn_find(m.gba, 0x03000101);
  assert(e && e->fn(m.gba, e->idx) == 2);
  assert(agbn_execution.entries == 3 && agbn_execution.fallback == 0);
  puts("PASS: two IWRAM variants and EWRAM code execute natively; an uncompiled variant is rejected");
  return 0;
}

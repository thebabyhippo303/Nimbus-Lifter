// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// PS2 guest address space (Nimbus 1.8 lane CORE). One 2 GB reservation per console; guest address & 0x7FFFFFFF is
// the offset. Views (Linux memfd / Windows section placeholders, same recipe as runtime/nimbus-cpu-psp/src/nimbus_psp_mem.c):
//   0x00000000 32 MB main RAM (cached; KSEG0 folds here)      0x20000000 same RAM (uncached; KSEG1 folds here)
//   0x30000000 same RAM (uncached accelerated, 0x30100000)    0x70000000 16 KB scratchpad (mapped at OS granularity)
//   0x11000000 64 KB VU0/VU1 micro+data memory
// Everything else is PROT_NONE / NOACCESS. EE I/O (0x10000000) and GS privileged (0x12000000) never get a mapping: the
// lifter routes accesses there to nimbus_ps2_io_* (statically for constant bases, with a range check otherwise), and
// any access that still reaches the reservation unmapped faults; the fault handler reports the guest address loudly.
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct NimbusPs2Mem {
  uint8_t* base;              /* reservation base == NimbusPs2Ctx.mem */
  uint8_t* ram;               /* base + 0 */
  uint8_t* spr;               /* base + 0x70000000 */
  uint8_t* vumem;             /* base + 0x11000000 */
  uint64_t faults;
  int fd_ram, fd_spr, fd_vu;  /* Linux */
  void* win_section[3];       /* Windows: RAM, SPR, VU sections */
  struct { uint32_t off, size; int32_t kind; } win_piece[64];
  uint32_t win_pieces;
  size_t spr_map;
} NimbusPs2Mem;

/* fault callback: guest address (masked) and host pc; called before the process dies on an unmapped access */
typedef void (*NimbusPs2FaultFn)(void* user, uint32_t guest_addr, uintptr_t host_pc);
int  nimbus_ps2_mem_init(NimbusPs2Mem* m);      /* 0 ok, -1 failure (no fallback: generated code needs the flat space) */
void nimbus_ps2_mem_free(NimbusPs2Mem* m);
void nimbus_ps2_mem_set_fault_reporter(NimbusPs2FaultFn fn, void* user);

#ifdef __cplusplus
}
#endif

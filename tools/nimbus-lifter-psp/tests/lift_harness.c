// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// Test harness for lifted synthetic programs (no game code). Provides the lift-contract hooks (HLE stub trap, budget hook that
// alternates "continue" and "unwind", trap recording) plus the per-thread dispatcher loop, and runs
// the lifted module and the reference interpreter on identical memory images. Both final states are written in the
// qemu dump layout: r[0..31] | hi | lo | f[0..31] bits | fcr31 (268 bytes), then the scratch window.
// usage: lift_harness MEMIMG ENTRY STACK_TOP SCRATCH_ADDR SCRATCH_LEN BUDGET OUT_LIFTED OUT_REF
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "nimbus_psp_lift.h"
#include "allegrex_ref.h"

struct NimbusPspMachine {
  NimbusPspMachineHead head; int64_t refill; uint64_t expiries, unwinds;
  int trapped; uint32_t trap_kind, trap_pc;
};
#define MAGIC 0x08000010u

int nimbus_psp_hle_call(NimbusPspCtx* c, uint32_t nid) {
  (void)nid; c->m->trapped = 1; c->m->trap_kind = 100; c->m->trap_pc = c->pc; return NIMBUS_PSP_TRAP;
}
void nimbus_psp_trap(NimbusPspCtx* c, uint32_t kind, uint32_t pc, uint32_t word) {
  (void)word; if (!c->m->trapped) { c->m->trapped = 1; c->m->trap_kind = kind; c->m->trap_pc = pc; }
}
/* alternate: odd expiries continue inline (refill), even expiries unwind to the dispatcher loop (budget stays <= 0) */
void nimbus_psp_budget_expired(NimbusPspCtx* c) {
  struct NimbusPspMachine* m = c->m;
  m->expiries++;
  if (m->expiries & 1) c->budget += m->refill; else m->unwinds++;
}

static uint8_t* load(const char* path) {
  uint8_t* M = mmap(0, NIMBUS_PSP_SPACE_BYTES, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
  if (M == MAP_FAILED) { perror("mmap"); exit(2); }
  FILE* f = fopen(path, "rb"); if (!f) { perror(path); exit(2); }
  uint32_t hdr[2];
  while (fread(hdr, 4, 2, f) == 2) {
    if ((uint64_t)(hdr[0] & NIMBUS_PSP_ADDR_MASK) + hdr[1] > NIMBUS_PSP_SPACE_BYTES) { fprintf(stderr, "bad segment\n"); exit(2); }
    if (fread(M + (hdr[0] & NIMBUS_PSP_ADDR_MASK), 1, hdr[1], f) != hdr[1]) { fprintf(stderr, "short read\n"); exit(2); }
  }
  fclose(f);
  return M;
}

static void dump(const char* path, NimbusPspCtx* c, uint32_t sa, uint32_t sl) {
  FILE* f = fopen(path, "wb"); if (!f) { perror(path); exit(2); }
  fwrite(c->r, 4, 32, f); fwrite(&c->hi, 4, 1, f); fwrite(&c->lo, 4, 1, f); fwrite(c->f, 4, 32, f);
  fwrite(&c->fcr31, 4, 1, f); fwrite(c->mem + (sa & NIMBUS_PSP_ADDR_MASK), 1, sl, f); fclose(f);
}

static void init(NimbusPspCtx* c, struct NimbusPspMachine* m, uint8_t* mem, uint32_t entry, uint32_t sp) {
  memset(c, 0, sizeof *c); c->r[29] = sp; c->r[31] = MAGIC; c->pc = entry; c->m = m; c->mem = mem;
}

int main(int argc, char** argv) {
  if (argc != 9) { fprintf(stderr, "usage: %s MEMIMG ENTRY STACK SCRATCH LEN BUDGET OUT_LIFTED OUT_REF\n", argv[0]); return 2; }
  uint32_t entry = (uint32_t)strtoul(argv[2], 0, 0), sp = (uint32_t)strtoul(argv[3], 0, 0);
  uint32_t sa = (uint32_t)strtoul(argv[4], 0, 0), sl = (uint32_t)strtoul(argv[5], 0, 0);
  int64_t budget = strtoll(argv[6], 0, 0);
  int rc = 0;
  {
    struct NimbusPspMachine m; memset(&m, 0, sizeof m); m.refill = budget;
    uint8_t* mem = load(argv[1]); m.head.mem_base = mem;
    NimbusPspCtx c; init(&c, &m, mem, entry, sp);
    uint64_t rounds = 0;
    while (c.pc != MAGIC && !m.trapped && rounds < 100000000ull) {   /* per-thread dispatcher (ADR-4 2.1) */
      if (c.budget <= 0) c.budget += budget;
      nimbus_psp_game_dispatch(&c);
      rounds++;
    }
    if (m.trapped) { printf("LIFTED trap kind=%u pc=%08x\n", m.trap_kind, m.trap_pc); rc |= 4; }
    if (c.pc != MAGIC) { printf("LIFTED did not finish pc=%08x\n", c.pc); rc |= 4; }
    printf("LIFTED dispatches=%llu budget_expiries=%llu unwinds=%llu\n", (unsigned long long)rounds,
           (unsigned long long)m.expiries, (unsigned long long)m.unwinds);
    dump(argv[7], &c, sa, sl);
  }
  {
    struct NimbusPspMachine m; memset(&m, 0, sizeof m);
    NimbusPspCtx c; init(&c, &m, load(argv[1]), entry, sp);
    uint64_t steps = 0;
    int r = nimbus_psp_ref_run(&c, c.mem, MAGIC, 200000000ull, &steps);
    if (r) { printf("REF rc=%d pc=%08x\n", r, c.pc); rc |= 8; }
    printf("REF steps=%llu\n", (unsigned long long)steps);
    dump(argv[8], &c, sa, sl);
  }
  return rc;
}

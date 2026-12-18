// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// agb_backup_trace.c: every CPU access to the cartridge save window (0x0E000000-0x0FFFFFFF) on the oracle, for building or checking a
// native save device (Tern/OPUSA, GBA sweep 2026-12-01: the Sonic Advance carts save to Flash, which the native gbadev did not have;
// Botan radio gba #21 asked for the chip ID the game accepts, the size it writes and a trace of the 0x5555/0x2AAA commands).
// Analysis tool only: the oracle (rt/agb_rt.h, MIT SkyEmu) is never linked into a product.
//   agb_backup_trace ROM SAVE SCRIPT OUTDIR --to FRAME [--from STATE] [--chip-id MMDD] [--quiet-reads] [--watch LO:HI]
// --watch LO:HI (hex, inclusive-exclusive) traces CPU accesses to that window instead of the save window, e.g. 04000140:04000160 for the
// JOY Bus registers (ASOE78's Tiny Chao Garden writes JOYSTAT); the line then shows the IO halfword before and after the access.
// SCRIPT as agb_step ("FIRST LAST KEY[+KEY...]"). SAVE is copied to OUTDIR/work.sav; the machine writes the copy. --chip-id sets the
// two Flash ID bytes the oracle answers in ID mode (MM = manufacturer at 0x0E000000, DD = device at 0x0E000001; SkyEmu's default for a
// 64 KB chip is BF D4) to measure which IDs the game's library accepts. Output lines (stdout), one per access:
//   F frame  PC pc  R|W addr  [data]  type T  state S->S'  idmode I->I'  bank B->B'  [backup +offset old->new ...]
// data is the byte the CPU stored (writes) or the byte the bus returned (reads, low byte). At the end: the save type the oracle chose, its
// size, the bytes that are not 0xFF in work.sav, and the highest offset written.
//   build: clang-20 -std=gnu11 -O2 -w -I "$AGB_RUNTIME" -I "$AGB_RUNTIME/third_party/skyemu-agb" -I "$AGB_RUNTIME/third_party/skyemu" agb_backup_trace.c -o agb_backup_trace -lm -lpthread
#define _GNU_SOURCE
#include <stdint.h>
static void bt_hook(void* g, uint32_t a, int w, uint32_t data);
#define BT_DATA_0 0u
#define BT_DATA_1 ((uint32_t)data)
#define BT_CAT(a, b) a##b
#define AGB_CPU_BUS(g, a, w) bt_hook((g), (a), (w), BT_CAT(BT_DATA_, w))
#include "rt/agb_rt.h"

typedef struct { long first, last; uint32_t keys; } Hold;
static Hold* holds; static int nholds;
static void load_input(const char* path) {
  static const char* names[] = {"A", "B", "SELECT", "START", "RIGHT", "LEFT", "UP", "DOWN", "R", "L"};
  FILE* f = fopen(path, "r"); if (!f) { fprintf(stderr, "cannot read the input script %s\n", path); exit(2); }
  char line[512];
  while (fgets(line, sizeof line, f)) {
    long a, b; char keys[256]; if (line[0] == '#' || sscanf(line, "%ld %ld %255s", &a, &b, keys) != 3) continue;
    uint32_t m = 0;
    for (char* t = strtok(keys, "+"); t; t = strtok(NULL, "+")) { int k = -1; for (int i = 0; i < 10; i++) if (!strcmp(t, names[i])) k = i;
      if (k < 0) { fprintf(stderr, "unknown key %s\n", t); exit(2); } m |= 1u << k; }
    holds = realloc(holds, (size_t)(nholds + 1) * sizeof *holds); holds[nholds++] = (Hold){a, b, m};
  }
  fclose(f);
}
static uint32_t keys_at(long f) { uint32_t k = 0; for (int i = 0; i < nholds; i++) if (f >= holds[i].first && f <= holds[i].last) k |= holds[i].keys; return k; }

static AgbMachine M;
static int quiet_reads;
static uint32_t watch_lo = 0x0e000000u, watch_hi = 0x10000000u; static int watch_io;
static long max_written = -1;
static uint8_t shadow[131072];
// The hook runs before the access; the access's effect is read at the next hook call or at the end of the frame.
static struct { int live, w; uint32_t a, data, pc; long frame; int state, idmode, bank; uint16_t io_before; } pend;
static void bt_resolve(void) {
  if (!pend.live) return; pend.live = 0;
  gba_t* g = M.gba; const size_t n = agb_backup_bytes(&M) ? agb_backup_bytes(&M) : sizeof shadow;
  const int st = g->cart.flash_state, id = g->cart.in_chip_id_mode, bank = g->cart.flash_bank;
  int changed = 0; for (size_t i = 0; i < n; i++) if (shadow[i] != g->mem.cart_backup[i]) { changed = 1; break; }
  if (!pend.w && quiet_reads && !changed && st == pend.state && id == pend.idmode && bank == pend.bank) return;
  if (watch_io) { printf("F %ld PC %08x %c %08x %02x io %04x->%04x\n", pend.frame, pend.pc, pend.w ? 'W' : 'R', pend.a, pend.w ? pend.data & 0xff : 0,
                         pend.io_before, *(uint16_t*)(g->mem.io + ((pend.a - 0x04000000u) & 0x3feu))); return; }
  printf("F %ld PC %08x %c %08x", pend.frame, pend.pc, pend.w ? 'W' : 'R', pend.a);
  if (pend.w) printf(" %02x", pend.data & 0xff); else printf(" %02x", (g->mem.openbus_word >> (8 * (pend.a & 1))) & 0xff);   // the bus keeps the read halfword twice; a byte read takes its lane
  printf(" type %d state %02x->%02x idmode %d->%d bank %d->%d", g->cart.backup_type, pend.state, st, pend.idmode, id, pend.bank, bank);
  if (changed) { int shown = 0; printf(" backup");
    for (size_t i = 0; i < n; i++) if (shadow[i] != g->mem.cart_backup[i]) {
      if (shown < 8) printf(" +%05zx %02x->%02x", i, shadow[i], g->mem.cart_backup[i]); shown++;
      if (g->mem.cart_backup[i] != 0xff && (long)i > max_written) max_written = (long)i; shadow[i] = g->mem.cart_backup[i]; }
    if (shown > 8) printf(" (+%d more)", shown - 8); }
  printf("\n");
}
static void bt_hook(void* gv, uint32_t a, int w, uint32_t data) {
  bt_resolve();
  if (a < watch_lo || a >= watch_hi) return;
  gba_t* g = (gba_t*)gv;
  pend.live = 1; pend.w = w; pend.a = a; pend.data = data; pend.pc = g->cpu.registers[15]; pend.frame = (long)M.frames;
  pend.state = g->cart.flash_state; pend.idmode = g->cart.in_chip_id_mode; pend.bank = g->cart.flash_bank;
  if (watch_io) pend.io_before = *(uint16_t*)(g->mem.io + ((a - 0x04000000u) & 0x3feu));
}

int main(int argc, char** argv) {
  if (argc < 5) { fprintf(stderr, "usage: agb_backup_trace ROM SAVE SCRIPT OUTDIR --to FRAME [--from STATE] [--chip-id MMDD] [--quiet-reads]\n"); return 2; }
  const char *rom = argv[1], *sav = argv[2], *script = argv[3], *dir = argv[4], *from = NULL; long to = -1; int chip = -1;
  for (int i = 5; i < argc; i++) {
    if (!strcmp(argv[i], "--to") && i + 1 < argc) to = atol(argv[++i]); else if (!strcmp(argv[i], "--from") && i + 1 < argc) from = argv[++i];
    else if (!strcmp(argv[i], "--chip-id") && i + 1 < argc) chip = (int)strtol(argv[++i], NULL, 16);
    else if (!strcmp(argv[i], "--quiet-reads")) quiet_reads = 1;
    else if (!strcmp(argv[i], "--watch") && i + 1 < argc) { if (sscanf(argv[++i], "%x:%x", &watch_lo, &watch_hi) != 2 || watch_lo >= watch_hi) { fprintf(stderr, "--watch LO:HI\n"); return 2; }
      watch_io = (watch_lo >> 24) == 4 && (watch_hi - 1) >> 24 == 4; }
    else { fprintf(stderr, "unknown argument %s\n", argv[i]); return 2; }
  }
  if (to < 0) { fprintf(stderr, "--to FRAME is required\n"); return 2; }
  load_input(script);
  char work[1200]; snprintf(work, sizeof work, "%s/work.sav", dir);
  { size_t n = 0; uint8_t* d = sb_load_file_data(sav, &n); FILE* f = fopen(work, "wb"); if (!d || !f) { fprintf(stderr, "cannot copy %s to %s\n", sav, work); return 1; }
    fwrite(d, 1, n, f); fclose(f); sb_free_file_data(d); }
  if (!agb_load(&M, rom, work)) return 1;
  if (from && !agb_state_load(&M, from)) { fprintf(stderr, "%s: %s\n", from, agb_state_err); return 1; }
  if (chip >= 0) { M.gba->mem.flash_chip_id[0] = (uint8_t)(chip >> 8); M.gba->mem.flash_chip_id[1] = (uint8_t)chip; }
  memcpy(shadow, M.gba->mem.cart_backup, sizeof shadow);
  printf("# rom %s, backup type %d (%zu bytes), chip id %02x %02x, from frame %llu to %ld\n", rom, M.gba->cart.backup_type, agb_backup_bytes(&M),
         M.gba->mem.flash_chip_id[0], M.gba->mem.flash_chip_id[1], (unsigned long long)M.frames, to);
  int16_t audio[4096];
  while ((long)M.frames < to) {
    agb_set_keys(&M, keys_at((long)M.frames)); agb_run_frame(&M); bt_resolve();
    while (agb_audio_drain(&M, audio, sizeof audio / sizeof *audio)) {}
  }
  agb_save_flush(&M, 1);
  const size_t n = agb_backup_bytes(&M); size_t used = 0; for (size_t i = 0; i < n; i++) used += M.gba->mem.cart_backup[i] != 0xff;
  printf("# end frame %llu: backup type %d, %zu bytes, %zu not 0xFF, highest written offset %ld, saved %s\n", (unsigned long long)M.frames,
         M.gba->cart.backup_type, n, used, max_written, work);
  char st[1200]; snprintf(st, sizeof st, "%s/state-%05ld.st", dir, to); agb_state_save(&M, st);
  return 0;
}

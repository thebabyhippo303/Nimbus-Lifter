// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// native_check.c: the exactness gate of the native core's machine loop (rt/agb_native.h) against gba_tick (rt/agb_rt.h) (analysis tool).
// Two machines from the same ROM and save run the same inputs (hires_check's story replay: menus, a story fight with random combos and the
// specials helper); every frame their RAM digests (all memories, IO and CPU registers), core pictures, N x pictures and audio streams are compared.
// Timing of each loop is reported too (both run in one process, so it is a ratio, not a benchmark).
//   native_check ROM SAVE [--frames N] [--story S] [--scale N] [--pack FILE] [--specials] [--no-core-picture] [--state-in FILE] [--event-steps]
//   build: tools/check_native.sh GENERATED.c ROM SAVE [checker arguments]
// The reference interpreter is used only inside this differential analysis tool.
#define _GNU_SOURCE
#include <time.h>
static void agb_ppu_hook(void* gba, int x, int y);
#define AGB_PPU_HOOK(g, x, y) agb_ppu_hook((void*)(g), (x), (y))
#include "rt/agb_native.h"
#include "rt/agb_hires.h"
#ifndef AGBN_HAVE_CODE
#error "native_check must include generated code via AGB_NATIVE_CODE"
#endif

static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static uint64_t fnv(uint64_t h, const void* p, size_t n) { const uint8_t* b = (const uint8_t*)p; for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 0x100000001b3ull; } return h; }

int main(int argc, char** argv) {
  if (argc < 3) { fprintf(stderr, "usage: native_check ROM SAVE [--frames N] [--story S] [--scale N] [--pack FILE] [--specials] [--no-core-picture] [--state-in FILE] [--event-steps]\n"); return 2; }
  const char *rom = argv[1], *sav = argv[2], *packfile = NULL, *state_in = NULL; long frames = 4301; int story = 3, n = 1, specials = 0;
  for (int i = 3; i < argc; i++) {
    if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atol(argv[++i]); else if (!strcmp(argv[i], "--story") && i + 1 < argc) story = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--scale") && i + 1 < argc) n = atoi(argv[++i]); else if (!strcmp(argv[i], "--pack") && i + 1 < argc) packfile = argv[++i];
    else if (!strcmp(argv[i], "--event-steps")) agb_nrt_event_only = 1;
    else if (!strcmp(argv[i], "--specials")) specials = 1; else if (!strcmp(argv[i], "--no-core-picture")) agb_core_draw = 0;
    else if (!strcmp(argv[i], "--state-in") && i + 1 < argc) state_in = argv[++i];
  }
  // private copies of the save for each machine
  const char* sv[2] = {"native_check_a.sav", "native_check_b.sav"};
  { size_t m = 0; uint8_t* d = sb_load_file_data(sav, &m); if (!d) return 1; for (int i = 0; i < 2; i++) { FILE* f = fopen(sv[i], "wb"); if (!f) return 1; fwrite(d, 1, m, f); fclose(f); } sb_free_file_data(d); }
  static AgbMachine M[2]; for (int i = 0; i < 2; i++) if (!agb_load(&M[i], rom, sv[i])) return 1;
  if (state_in) for (int i = 0; i < 2; i++) if (!agb_state_load(&M[i], state_in)) { fprintf(stderr, "cannot load %s\n", state_in); return 1; }
  static AgbHires H[2]; static AgbHdPack PK;
  if (n > 1) for (int i = 0; i < 2; i++) if (!agb_hires_set(&H[i], n)) return 1;
  if (packfile) { if (!agb_hd_load(&PK, packfile)) return 1; for (int i = 0; i < 2; i++) agb_hires_pack(&H[i], &PK); }
  uint64_t rs = 0x9e3779b97f4a7c15ull; uint32_t combo = 0; int hold = 0; long infight = 0;
  long bad_ram = 0, bad_pic = 0, bad_hi = 0, bad_aud = 0, first = -1; double t[2] = {0, 0}; uint64_t seq[2] = {0xcbf29ce484222325ull, 0xcbf29ce484222325ull};
  static int16_t ab[2][65536]; size_t aud_n[2] = {0, 0};
  for (long f = 0; f < frames; f++) {
    uint32_t k = 0;   // hires_check's story replay, decided on machine A
    if (f >= 980 && f < 984) k = AGB_START; else if (f >= 1100 && f < 1104) k = AGB_START; else if (f >= 1400 && f < 1404) k = AGB_A;
    else if (f >= 1700 && f < 1700 + story * 30 && (f - 1700) % 30 < 4) k = AGB_DOWN; else if (f >= 1760 + story * 30 && f < 1764 + story * 30) k = AGB_A;
    else if (f > 1900 && f % 14 < 3) k = AGB_A; else if (f > 1900 && f % 97 == 50) k = AGB_START;
    uint8_t* w1 = M[0].gba->mem.wram1; uint32_t fp = *(uint32_t*)(w1 + 0x2808 + 0xa4); uint16_t hp = *(uint16_t*)(w1 + 0x2808 + 0x1e);
    int fight = fp >= 0x08b00000u && fp < 0x08c20000u && hp > 0x100; infight = fight ? infight + 1 : 0;
    if (specials && fight) {
      static const uint32_t C[] = {AGB_R | AGB_A, AGB_R | AGB_B, AGB_L | AGB_A, AGB_L | AGB_B, AGB_R | AGB_UP | AGB_A, AGB_R | AGB_DOWN | AGB_B, AGB_A | AGB_B, AGB_L | AGB_R, AGB_R, AGB_L, AGB_B, AGB_A};
      if (--hold <= 0) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; combo = C[(rs >> 11) % (sizeof C / sizeof *C)]; hold = 6 + (int)((rs >> 40) % 14); }
      k = hold > 4 ? combo : 0;
    }
    for (int i = 0; i < 2; i++) {
      uint8_t* w = M[i].gba->mem.wram1;
      if (specials && fight) { *(uint16_t*)(w + 0x2720 + 0x2a) = 0x7fff; *(uint16_t*)(w + 0x2808 + 0x2a) = 0x7fff; }
      if (fight && (!specials || infight > 2400) && f % 120 == 0) *(uint16_t*)(w + 0x2808 + 0x1e) = 0;
      agb_set_keys(&M[i], k);
      if (n > 1) agb_hires_attach(&H[i]);
      const double t0 = now_s();
      if (i == 0) agb_run_frame(&M[0]); else agb_nrt_run_frame(&M[1]);
      t[i] += now_s() - t0;
      aud_n[i] = agb_audio_drain(&M[i], ab[i], sizeof ab[i] / sizeof *ab[i]);
    }
    const uint64_t ra = agb_ram_digest(&M[0]), rb = agb_ram_digest(&M[1]); seq[0] = (seq[0] ^ ra) * 0x100000001b3ull; seq[1] = (seq[1] ^ rb) * 0x100000001b3ull;
    const int pic_ok = !agb_core_draw || agb_frame_digest(&M[0]) == agb_frame_digest(&M[1]);
    const int hi_ok = n == 1 || f < 2 || fnv(0xcbf29ce484222325ull, H[0].out, (size_t)H[0].w * H[0].h * 4) == fnv(0xcbf29ce484222325ull, H[1].out, (size_t)H[1].w * H[1].h * 4);
    const int aud_ok = aud_n[0] == aud_n[1] && !memcmp(ab[0], ab[1], aud_n[0] * 2);
    bad_ram += ra != rb; bad_pic += !pic_ok; bad_hi += !hi_ok; bad_aud += !aud_ok;
    if ((ra != rb || !pic_ok || !hi_ok) && first < 0) {
      first = f; const gba_t *a = M[0].gba, *b = M[1].gba;
      printf("first difference at frame %ld: ram %s, core picture %s, N x picture %s\n", f, ra == rb ? "equal" : "differs", pic_ok ? "equal" : "differs", hi_ok ? "equal" : "differs");
      const struct { const char* nm; const uint8_t *x, *y; size_t sz; } R[] = {{"ewram", a->mem.wram0, b->mem.wram0, sizeof a->mem.wram0}, {"iwram", a->mem.wram1, b->mem.wram1, sizeof a->mem.wram1},
        {"vram", a->mem.vram, b->mem.vram, sizeof a->mem.vram}, {"palette", a->mem.palette, b->mem.palette, sizeof a->mem.palette}, {"oam", a->mem.oam, b->mem.oam, sizeof a->mem.oam},
        {"io", a->mem.io, b->mem.io, sizeof a->mem.io}, {"cpu regs", (const uint8_t*)a->cpu.registers, (const uint8_t*)b->cpu.registers, sizeof a->cpu.registers}};
      for (size_t r = 0; r < sizeof R / sizeof *R; r++) { long nd = 0, at = -1; for (size_t j = 0; j < R[r].sz; j++) if (R[r].x[j] != R[r].y[j]) { if (at < 0) at = (long)j; nd++; }
        if (nd) printf("  %s: %ld bytes differ, first at +0x%lx (%02x / %02x)\n", R[r].nm, nd, at, R[r].x[at], R[r].y[at]); }
      printf("  pc %08x / %08x, scan clock %u / %u, total clocks %llu / %llu\n", a->cpu.registers[PC], b->cpu.registers[PC], a->ppu.scan_clock, b->ppu.scan_clock,
             (unsigned long long)a->rtc.total_clocks_ticked, (unsigned long long)b->rtc.total_clocks_ticked);
    }
  }
  printf("%ld frames: RAM digests differ in %ld, core pictures in %ld, N x pictures in %ld; audio differs in %ld frames\n", frames, bad_ram, bad_pic, bad_hi, bad_aud);
  printf("RAM sequence digests: gba_tick %016llx, native loop %016llx\n", (unsigned long long)seq[0], (unsigned long long)seq[1]);
#ifdef AGB_NRT_STATS
  printf("windows %llu, classic steps %llu (DMA %llu, interrupt pipe / serial %llu), window instructions %llu (%.1f per window), bus syncs %llu, halted advances %llu\n", (unsigned long long)agb_nrt_st[0], (unsigned long long)agb_nrt_st[1], (unsigned long long)agb_nrt_st[6], (unsigned long long)agb_nrt_st[7], (unsigned long long)agb_nrt_st[2], (double)agb_nrt_st[2] / (agb_nrt_st[0] ? agb_nrt_st[0] : 1), (unsigned long long)agb_nrt_st[3], (unsigned long long)agb_nrt_st[4]);
#endif
  printf("time per frame (same process, ratio only): gba_tick %.3f ms, native loop %.3f ms (%.2fx)\n", t[0] * 1e3 / frames, t[1] * 1e3 / frames, t[0] / t[1]);
  remove(sv[0]); remove(sv[1]);
  printf("Native execution: entries=%llu phases=%llu fallback=%llu first_missing=%08x\n",
    (unsigned long long)agbn_execution.entries, (unsigned long long)agbn_execution.phases,
    (unsigned long long)agbn_execution.fallback, agbn_execution.first_missing);
  return bad_ram || bad_pic || bad_hi || bad_aud || !agbn_execution.entries || agbn_execution.fallback ? 1 : 0;
}

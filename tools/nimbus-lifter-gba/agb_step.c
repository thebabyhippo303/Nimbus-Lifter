// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// agb_step.c: the oracle in steps (analysis tool; REIGAN 2.4, BZME01 deeper play, owner radio #1431). Writing an input script that plays a
// game far (out of the first house, through a dungeon) means many short probes; replaying from boot costs a minute per 11,000 frames on the
// interpreter. agb_step runs the same interpreter (rt/agb_rt.h) from boot or from a save state it wrote itself, to an absolute frame, and
// leaves a save state and pictures there, so each probe only runs its own few hundred frames. The script keeps absolute frames, so the
// finished script replays from boot unchanged in the oracle, cov_trace (--input) and the native host (--input).
//   agb_step ROM SAVE SCRIPT OUTDIR --to FRAME [--from STATE] [--shots F,F,...] [--every N] [--peek16 ADDR,ADDR,...] [--ram]
// SCRIPT: lines "FIRST LAST KEY[+KEY...]" (frames inclusive; keys A B SELECT START RIGHT LEFT UP DOWN R L; '#' comments).
// Writes OUTDIR/state-FRAME.st, OUTDIR/shot-FRAME.ppm at FRAME, at each --shots frame and every N frames with --every.
// --peek16: with every picture, print the 16-bit words at these EWRAM/IWRAM addresses (hex), read from the arrays without a bus access
// --video: with every picture (one console) also video-FRAME.bin = VRAM 0x18000 + palette 0x400 + OAM 0x400 + IO 0x400 (SABA binding
//   sweeps, owner gba #834: snapshots matched to the static inventory, never harvested as textures)
// --ram: with every picture also iwram-FRAME.bin and ewram-FRAME.bin (entity lists, collision maps: BZME01 gEntities 0x030015a0,
// gMapBottom 0x02025eb0). (BZME01: 0x03000bf4 area|room<<8, 0x03000bf6/8 room origin x/y, 0x0300118e/0x03001192 Link's x/y; zeldaret/tmc linker.ld, entity.h).
// --input2 SCRIPT2 (Tern/OPUSA, GBA sweep, link play for SABA): two consoles on the oracle's cable (rt/agb_link.h, as cov_trace --link-boot),
// console 1 on SCRIPT, console 2 on SCRIPT2 (its own copy of SAVE, or --save2 FILE); pictures are 480x160 (console 1 left, console 2 right),
// the state is a pair state (pair-FRAME.st) and --from takes one; --ram writes both consoles (iwram-FRAME-c1.bin ...). Without --input2 the
// link hook stays out of the way and a run is the same as before.
//   build: clang-20 -std=gnu11 -O2 -w -I "$AGB_RUNTIME" -I "$AGB_RUNTIME/third_party/skyemu-agb" -I "$AGB_RUNTIME/third_party/skyemu" agb_step.c -o agb_step -lm -lpthread
#define _GNU_SOURCE
static int agb_sio_hook(void* gba);
#define AGB_SIO_HOOK(g) agb_sio_hook((void*)(g))
#include "rt/agb_rt.h"
#include "rt/agb_link.h"

typedef struct { long first, last; uint32_t keys; } Hold;
static Hold* holds; static int nholds;
static Hold* holds2; static int nholds2;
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
static uint32_t keys2_at(long f) { uint32_t k = 0; for (int i = 0; i < nholds2; i++) if (f >= holds2[i].first && f <= holds2[i].last) k |= holds2[i].keys; return k; }
static unsigned npeek; static uint32_t peeks[16];
static void peek(const AgbMachine* m, long f) {
  if (!npeek) return; printf("frame %ld", f);
  for (unsigned i = 0; i < npeek; i++) { const uint32_t a = peeks[i]; const uint8_t* p = NULL;
    if (a >= 0x02000000u && a < 0x0203fffeu) p = m->gba->mem.wram0 + (a - 0x02000000u); else if (a >= 0x03000000u && a < 0x03007ffeu) p = m->gba->mem.wram1 + (a - 0x03000000u);
    if (p) printf(" %08x=%04x", a, (unsigned)(p[0] | p[1] << 8)); else printf(" %08x=?", a); }
  printf("\n");
}
static int ram_out, video_out;
static const AgbMachine* second;   // console 2 in --input2 mode
static int shot(const AgbMachine* m, const char* dir, long f) {
  if (second) {
    peek(m, f);
    if (ram_out) for (int c = 0; c < 2; c++) { const AgbMachine* x = c ? second : m; char q[1200]; FILE* o;
      snprintf(q, sizeof q, "%s/iwram-%05ld-c%d.bin", dir, f, c + 1); if (!(o = fopen(q, "wb")) || fwrite(x->gba->mem.wram1, 1, 0x8000, o) != 0x8000 || fclose(o)) return 0;
      snprintf(q, sizeof q, "%s/ewram-%05ld-c%d.bin", dir, f, c + 1); if (!(o = fopen(q, "wb")) || fwrite(x->gba->mem.wram0, 1, 0x40000, o) != 0x40000 || fclose(o)) return 0; }
    char p[1200]; snprintf(p, sizeof p, "%s/shot-%05ld.ppm", dir, f); FILE* o = fopen(p, "wb"); if (!o) return 0;
    fprintf(o, "P6\n480 160\n255\n");
    for (int y = 0; y < 160; y++) for (int c = 0; c < 2; c++) { const uint8_t* px = (c ? second : m)->scratch->framebuffer + y * 240 * 4; for (int x = 0; x < 240; x++) fwrite(px + x * 4, 1, 3, o); }
    return fclose(o) == 0;
  }
  peek(m, f);
  if (video_out) { char q[1200]; FILE* o;   // video-FRAME.bin: VRAM 0x18000 + palette RAM 0x400 + OAM 0x400 + IO 0x400, as the PPU sees them
    snprintf(q, sizeof q, "%s/video-%05ld.bin", dir, f);
    if (!(o = fopen(q, "wb")) || fwrite(m->gba->mem.vram, 1, 0x18000, o) != 0x18000 || fwrite(m->gba->mem.palette, 1, 0x400, o) != 0x400
        || fwrite(m->gba->mem.oam, 1, 0x400, o) != 0x400 || fwrite(m->gba->mem.io, 1, 0x400, o) != 0x400 || fclose(o)) return 0; }
  if (ram_out) { char q[1200]; FILE* o;
    snprintf(q, sizeof q, "%s/iwram-%05ld.bin", dir, f); if (!(o = fopen(q, "wb")) || fwrite(m->gba->mem.wram1, 1, 0x8000, o) != 0x8000 || fclose(o)) return 0;
    snprintf(q, sizeof q, "%s/ewram-%05ld.bin", dir, f); if (!(o = fopen(q, "wb")) || fwrite(m->gba->mem.wram0, 1, 0x40000, o) != 0x40000 || fclose(o)) return 0; }
  char p[1200]; snprintf(p, sizeof p, "%s/shot-%05ld.ppm", dir, f); FILE* o = fopen(p, "wb"); if (!o) return 0;
  fprintf(o, "P6\n240 160\n255\n"); const uint8_t* px = m->scratch->framebuffer;
  for (int i = 0; i < 240 * 160; i++) fwrite(px + i * 4, 1, 3, o);
  return fclose(o) == 0;
}
int main(int argc, char** argv) {
  if (argc < 5) { fprintf(stderr, "usage: agb_step ROM SAVE SCRIPT OUTDIR --to FRAME [--from STATE] [--shots F,F,...] [--every N] [--peek16 ADDR,...] [--ram] [--video] [--input2 SCRIPT2 [--save2 FILE]]\n"); return 2; }
  const char *rom = argv[1], *sav = argv[2], *script = argv[3], *dir = argv[4], *from = NULL, *shots = "", *script2 = NULL, *sav2 = NULL; long to = -1, every = 0;
  for (int i = 5; i < argc; i++) {
    if (!strcmp(argv[i], "--to") && i + 1 < argc) to = atol(argv[++i]); else if (!strcmp(argv[i], "--from") && i + 1 < argc) from = argv[++i];
    else if (!strcmp(argv[i], "--shots") && i + 1 < argc) shots = argv[++i]; else if (!strcmp(argv[i], "--every") && i + 1 < argc) every = atol(argv[++i]);
    else if (!strcmp(argv[i], "--ram")) ram_out = 1;
    else if (!strcmp(argv[i], "--video")) video_out = 1;
    else if (!strcmp(argv[i], "--input2") && i + 1 < argc) script2 = argv[++i]; else if (!strcmp(argv[i], "--save2") && i + 1 < argc) sav2 = argv[++i];
    else if (!strcmp(argv[i], "--peek16") && i + 1 < argc) { for (char* t = strtok(argv[++i], ","); t && npeek < 16; t = strtok(NULL, ",")) peeks[npeek++] = (uint32_t)strtoul(t, NULL, 16); }
    else { fprintf(stderr, "unknown argument %s\n", argv[i]); return 2; }
  }
  if (to < 0) { fprintf(stderr, "--to FRAME is required\n"); return 2; }
  load_input(script);
  if (script2) { Hold* h = holds; int n = nholds; holds = NULL; nholds = 0; load_input(script2); holds2 = holds; nholds2 = nholds; holds = h; nholds = n; }
  char work[1200]; snprintf(work, sizeof work, "%s/work.sav", dir);   // the oracle's habit: the machine writes a copy, never SAVE
  { size_t n = 0; uint8_t* d = sb_load_file_data(sav, &n); FILE* f = fopen(work, "wb"); if (!d || !f) { fprintf(stderr, "cannot copy %s to %s\n", sav, work); return 1; }
    fwrite(d, 1, n, f); fclose(f); sb_free_file_data(d); }
  static AgbMachine M; if (!agb_load(&M, rom, work)) return 1;
  static AgbMachine P; static AgbLink L;
  if (script2) {
    char work2[1200]; snprintf(work2, sizeof work2, "%s/work2.sav", dir);
    { size_t n = 0; uint8_t* d = sb_load_file_data(sav2 ? sav2 : sav, &n); FILE* f = fopen(work2, "wb"); if (!d || !f) { fprintf(stderr, "cannot copy the save to %s\n", work2); return 1; }
      fwrite(d, 1, n, f); fclose(f); sb_free_file_data(d); }
    if (!agb_load(&P, rom, work2)) return 1;
    L.m[0] = &M; L.m[1] = &P; second = &P;
    if (from && !agb_pair_state_load(&L, from)) { fprintf(stderr, "%s: %s\n", from, agb_state_err); return 1; }
  } else if (from && !agb_state_load(&M, from)) { fprintf(stderr, "%s: %s\n", from, agb_state_err); return 1; }
  if ((long)M.frames > to) { fprintf(stderr, "the state is at frame %llu, after --to %ld\n", (unsigned long long)M.frames, to); return 2; }
  int16_t audio[4096];
  while ((long)M.frames < to) {
    const long f = (long)M.frames; agb_set_keys(&M, keys_at(f));
    if (script2) { agb_set_keys(&P, keys2_at(f)); agb_link_run_frame(&L); while (agb_audio_drain(&P, audio, sizeof audio / sizeof *audio)) {} }
    else agb_run_frame(&M);
    while (agb_audio_drain(&M, audio, sizeof audio / sizeof *audio)) {}
    const long done = (long)M.frames; int want = every > 0 && done % every == 0;
    for (const char* s = shots; *s && !want;) { char* e; long v = strtol(s, &e, 10); if (e == s) break; if (v == done) want = 1; s = *e == ',' ? e + 1 : e; }
    if (want && done != to && !shot(&M, dir, done)) { fprintf(stderr, "cannot write a picture in %s\n", dir); return 1; }
  }
  if (!shot(&M, dir, to)) { fprintf(stderr, "cannot write a picture in %s\n", dir); return 1; }
  char st[1200]; snprintf(st, sizeof st, script2 ? "%s/pair-%05ld.st" : "%s/state-%05ld.st", dir, to);
  if (!(script2 ? agb_pair_state_save(&L, st) : agb_state_save(&M, st))) { fprintf(stderr, "cannot write %s\n", st); return 1; }
  if (script2) printf("frame %ld, RAM %016llx / %016llx, %llu transfers, pair state %s\n", to, (unsigned long long)agb_ram_digest(&M), (unsigned long long)agb_ram_digest(&P), (unsigned long long)L.transfers, st);
  else printf("frame %ld, RAM %016llx, state %s\n", to, (unsigned long long)agb_ram_digest(&M), st);
  return 0;
}

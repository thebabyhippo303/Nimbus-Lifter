// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// cov_trace.c: exact code coverage for the recompiler (tools/agb_recomp.py) (analysis tool). Runs the interpreter (rt/agb_rt.h) with an
// execution hook that sees every instruction start: address, ARM/Thumb, the opcode the CPU executes (from its pipeline, so code in RAM is
// recorded as it was when it ran), how often, and whether it was reached by a jump (branch, call, return, interrupt) rather than by falling
// through from the previous instruction. Input drivers: the story replay of hires_check / native_check (--story S [--specials]) or
// module_check's seeded random taps (--random SEED). Records are merged into OUT (created when missing).
//   cov_trace ROM SAVE OUT [--frames N] [--story S] [--specials] [--random SEED] [--input SCRIPT]
// --input SCRIPT (2.4, OPUS: a new game, AZLE01): the oracle's script format, lines "FIRST LAST KEY[+KEY...]" (frames inclusive; keys A B
// SELECT START RIGHT LEFT UP DOWN R L; '#' comments). It drives the pad alone: the story replay (Supersonic Warriors' own RAM) is not run.
// --link-boot (2.4, OPUS: AZLE01 Four Swords link timing): two linked consoles from boot (rt/agb_link.h), console 1 on --input, console 2 on
// --input2; build with -DAGB_LINK_TRACE to log each unit's SIOCNT/RCNT/SEND changes on SkyEmu's own clock (the oracle side of a link timing check).
//   build: clang-20 -std=gnu11 -O2 -w -I "$AGB_RUNTIME" -I "$AGB_RUNTIME/third_party/skyemu-agb" -I "$AGB_RUNTIME/third_party/skyemu" cov_trace.c -o cov_trace -lm -lpthread
#define _GNU_SOURCE
static int agb_sio_hook(void* gba);
#define AGB_SIO_HOOK(g) agb_sio_hook((void*)(g))
#define AGB_EXEC_HOOK_FN cov_hook
#include "rt/agb_rt.h"
#include "rt/agb_link.h"

typedef struct { uint32_t key, op; uint64_t count; uint8_t entry, used; } CovRec;   // key: address | 1 for Thumb
#define COV_CAP (1u << 22)
static CovRec* cov; static uint32_t cov_n, cov_next = 0xffffffffu;
static CovRec* cov_slot(uint32_t key, uint32_t op) {
  uint64_t h = ((uint64_t)key * 0x9e3779b97f4a7c15ull) ^ ((uint64_t)op * 0xc2b2ae3d27d4eb4full);
  for (uint32_t i = (uint32_t)(h >> 40) & (COV_CAP - 1);; i = (i + 1) & (COV_CAP - 1)) {
    CovRec* r = &cov[i];
    if (!r->used) { r->used = 1; r->key = key; r->op = op; cov_n++; return r; }
    if (r->key == key && r->op == op) return r;
  }
}
typedef struct {uint64_t calls,outside16[3];int64_t minimum[3],maximum[3];uint32_t first[3],extreme[3];} CovSwiStats;
static CovSwiStats cov_swi[256];static const char* cov_swi_path;
static int64_t cov_signed32(uint32_t value){return (value&0x80000000u)?(int64_t)value-0x100000000ll:value;}
static void cov_swi_record(arm7_t* cpu,int thumb,uint32_t opcode) {
 if(!cov_swi_path)return;
 unsigned service;
 if(thumb && (opcode&0xff00)==0xdf00)service=opcode&255;
 else if(!thumb && (opcode&0x0f000000)==0x0f000000 && arm7_check_cond_code(cpu,opcode))service=(opcode>>16)&255;
 else return;
 CovSwiStats* stats=&cov_swi[service];
 for(unsigned i=0;i<3;i++) {
  uint32_t raw=arm7_reg_read(cpu,i);int64_t value=cov_signed32(raw);
  if(!stats->calls){stats->first[i]=raw;stats->extreme[i]=raw;stats->minimum[i]=stats->maximum[i]=value;}
  if(value<stats->minimum[i])stats->minimum[i]=value;
  if(value>stats->maximum[i])stats->maximum[i]=value;
  if(value< -32768 || value>32767)stats->outside16[i]++;
  int64_t old=cov_signed32(stats->extreme[i]);if((value<0?-value:value)>(old<0?-old:old))stats->extreme[i]=raw;
 }
 stats->calls++;
}
static int cov_swi_write(void) {
 if(!cov_swi_path)return 1;FILE* f=fopen(cov_swi_path,"w");if(!f)return 0;
 fputs("{\n  \"source\":\"development interpreter oracle; input-domain evidence only\",\n  \"services\":[\n",f);
 int comma=0;
 for(unsigned service=0;service<256;service++) {
  CovSwiStats* stats=&cov_swi[service];if(!stats->calls)continue;
  fprintf(f,"%s    {\"service\":%u,\"calls\":%llu,\"inputs\":[",comma?",\n":"",service,(unsigned long long)stats->calls);comma=1;
  for(unsigned i=0;i<3;i++)fprintf(f,"%s{\"register\":%u,\"signed_min\":%lld,\"signed_max\":%lld,\"outside_signed16\":%llu,\"first_hex\":\"%08x\",\"max_abs_hex\":\"%08x\"}",i?",":"",i,(long long)stats->minimum[i],(long long)stats->maximum[i],(unsigned long long)stats->outside16[i],stats->first[i],stats->extreme[i]);
  fputs("]}",f);
 }
 fputs("\n  ]\n}\n",f);return fclose(f)==0;
}
/* --break ADDR[,ADDR...] (Marrow/OPUSB, B8KE01 link): at each instruction start on a listed address, one line on stderr with the console
 * (1, or 2 under --link-boot), the frame and r0-r4, r8, sp, lr; only reads. Without --break nothing changes. */
static uint32_t cov_breaks[16]; static int cov_nbreaks; static long cov_frame; static const void* cov_cpu2;
static void cov_break(arm7_t* cpu) {
  for (int i = 0; i < cov_nbreaks; i++) if (cpu->registers[PC] == cov_breaks[i]) {
    const uint32_t* r = cpu->registers;
    fprintf(stderr, "[break] %08x c%d f%ld r0 %08x r1 %08x r2 %08x r3 %08x r4 %08x r8 %08x sp %08x lr %08x\n", r[PC], (const void*)cpu == cov_cpu2 ? 2 : 1,
            cov_frame, r[0], r[1], r[2], r[3], r[4], r[8], r[13], r[14]);
  }
}
static void cov_hook(arm7_t* cpu) {
  if (cpu->phased_op_id || cpu->wait_for_interrupt) return;   // a pipeline fill or block transfer step, or halted: not an instruction start
  const int t = (cpu->registers[CPSR] >> 5) & 1; const uint32_t key = cpu->registers[PC] | (uint32_t)t;
  CovRec* r = cov_slot(key, t ? (cpu->prefetch_opcode[0] & 0xffff) : cpu->prefetch_opcode[0]);
  cov_swi_record(cpu,t,r->op);
  r->count++; if (key != cov_next) r->entry = 1;
  if (cov_nbreaks) cov_break(cpu);
  cov_next = (cpu->registers[PC] + (t ? 2u : 4u)) | (uint32_t)t;
}

typedef struct { long first, last; uint32_t keys; } CovHold;   /* --input (and --input2: console 2 of --link-boot) */
static CovHold* cov_holds; static int cov_nholds; static CovHold* cov_holds2; static int cov_nholds2;
static void cov_load_input_into(const char* path, CovHold** holds, int* nholds) {
  static const char* names[] = {"A", "B", "SELECT", "START", "RIGHT", "LEFT", "UP", "DOWN", "R", "L"};
  FILE* f = fopen(path, "r"); if (!f) { fprintf(stderr, "cannot read the input script %s\n", path); exit(2); }
  char line[512];
  while (fgets(line, sizeof line, f)) {
    long a, b; char keys[256]; if (line[0] == '#' || sscanf(line, "%ld %ld %255s", &a, &b, keys) != 3) continue;
    uint32_t m = 0;
    for (char* t = strtok(keys, "+"); t; t = strtok(NULL, "+")) { int k = -1; for (int i = 0; i < 10; i++) if (!strcmp(t, names[i])) k = i;
      if (k < 0) { fprintf(stderr, "unknown key %s\n", t); exit(2); } m |= 1u << k; }
    *holds = realloc(*holds, (size_t)(*nholds + 1) * sizeof **holds); (*holds)[(*nholds)++] = (CovHold){a, b, m};
  }
  fclose(f);
}
static void cov_load_input(const char* path) { cov_load_input_into(path, &cov_holds, &cov_nholds); }
static uint32_t cov_keys_of(const CovHold* h, int n, long f) { uint32_t k = 0; for (int i = 0; i < n; i++) if (f >= h[i].first && f <= h[i].last) k |= h[i].keys; return k; }
int main(int argc, char** argv) {
  if (argc < 4) { fprintf(stderr, "usage: cov_trace ROM SAVE OUT [--frames N] [--story S] [--specials] [--random SEED] [--input SCRIPT] [--link-boot --input2 SCRIPT] [--break ADDR[,ADDR...]]\n"); return 2; }
  const char *rom = argv[1], *sav = argv[2], *out = argv[3], *link_state = NULL; long frames = 4301, seed = -1; int story = 3, specials = 0, link_boot = 0;
  for (int i = 4; i < argc; i++) {
    if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atol(argv[++i]); else if (!strcmp(argv[i], "--story") && i + 1 < argc) story = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--swi-stats") && i + 1 < argc) cov_swi_path=argv[++i];
    else if (!strcmp(argv[i], "--link-state") && i + 1 < argc) link_state = argv[++i];
    else if (!strcmp(argv[i], "--input") && i + 1 < argc) cov_load_input(argv[++i]);
    else if (!strcmp(argv[i], "--input2") && i + 1 < argc) cov_load_input_into(argv[++i], &cov_holds2, &cov_nholds2);
    else if (!strcmp(argv[i], "--link-boot")) link_boot = 1;
    else if (!strcmp(argv[i], "--break") && i + 1 < argc) { for (char* t = strtok(argv[++i], ","); t && cov_nbreaks < 16; t = strtok(NULL, ",")) cov_breaks[cov_nbreaks++] = (uint32_t)strtoul(t, NULL, 16); }
    else if (!strcmp(argv[i], "--specials")) specials = 1; else if (!strcmp(argv[i], "--random") && i + 1 < argc) seed = atol(argv[++i]);
  }
  cov = calloc(COV_CAP, sizeof *cov); if (!cov) return 1;
  { FILE* f = fopen(out, "r"); char l[128];   // merge: ADDR T OPCODE COUNT ENTRY
    if (f) { while (fgets(l, sizeof l, f)) { unsigned a, t, op, e; unsigned long long c; if (l[0] == '#' || sscanf(l, "%x %u %x %llu %u", &a, &t, &op, &c, &e) != 5) continue;
        CovRec* r = cov_slot(a | t, op); r->count += c; r->entry |= (uint8_t)e; } fclose(f); } }
  const uint32_t before = cov_n;
  char tmp[64] = "cov_trace_work.sav";
  { size_t m = 0; uint8_t* d = sb_load_file_data(sav, &m); FILE* f = fopen(tmp, "wb"); if (!d || !f) return 1; fwrite(d, 1, m, f); fclose(f); sb_free_file_data(d); }
  static AgbMachine M; if (!agb_load(&M, rom, tmp)) return 1;
  if (link_boot) {   // two consoles from boot on the oracle's cable (console 2 on a fresh copy of the same save)
    static AgbMachine peer; char tmp2[64] = "cov_trace_work2.sav";
    { size_t m = 0; uint8_t* d = sb_load_file_data(sav, &m); FILE* f = fopen(tmp2, "wb"); if (!d || !f) return 1; fwrite(d, 1, m, f); fclose(f); sb_free_file_data(d); }
    if (!agb_load(&peer, rom, tmp2)) return 1;
    AgbLink link = {.m = {&M, &peer}}; int16_t audio[4096]; cov_cpu2 = &peer.gba->cpu;
    for (long frame = 0; frame < frames; ++frame) {
      cov_frame = frame;
      agb_set_keys(&M, cov_keys_of(cov_holds, cov_nholds, frame)); agb_set_keys(&peer, cov_keys_of(cov_holds2, cov_nholds2, frame));
      agb_link_run_frame(&link);
      for (int player = 0; player < 2; ++player) while (agb_audio_drain(link.m[player], audio, sizeof audio / sizeof *audio)) {}
    }
    printf("Link from boot: %ld frames, %llu transfers, RAM %016llx / %016llx\n", frames, (unsigned long long)link.transfers, (unsigned long long)agb_ram_digest(&M), (unsigned long long)agb_ram_digest(&peer));
    remove(tmp2); goto write_coverage;
  }
  if (link_state) {
    static AgbMachine peer;
    if (!agb_load(&peer, rom, NULL)) return 1;
    AgbLink link = {.m = {&M, &peer}};
    if (!agb_pair_state_load(&link, link_state)) { fprintf(stderr, "%s\n", agb_state_err); return 1; }
    unsigned long fight_frames = 0;
    uint64_t random = 0x9e3779b97f4a7c15ull ^ (uint64_t)(seed < 0 ? 0 : seed);
    int16_t audio[4096];
    for (long frame = 0; frame < frames; ++frame) {
      for (int player = 0; player < 2; ++player) {
        uint32_t keys = 0;
        if (!player) {
          if ((frame >= 30 && frame <= 33) || (frame >= 300 && frame <= 303) || (frame >= 700 && frame <= 703)) keys = AGB_A;
          else if (frame >= 120 && frame <= 123) keys = AGB_START;
        } else {
          for (int i = 0; i < 9; ++i) if (frame >= 20 + i * 14 && frame <= 23 + i * 14) keys = AGB_DOWN;
          if ((frame >= 166 && frame <= 169) || (frame >= 426 && frame <= 429) || (frame >= 740 && frame <= 743)) keys = AGB_A;
          else if (frame >= 256 && frame <= 259) keys = AGB_START;
        }
        if (seed >= 0 && frame > 800) {
          static const uint32_t combos[] = {AGB_A,AGB_B,AGB_R|AGB_A,AGB_R|AGB_B,AGB_L|AGB_A,AGB_L|AGB_B,AGB_UP,AGB_DOWN,AGB_LEFT,AGB_RIGHT,0};
          random ^= random << 13; random ^= random >> 7; random ^= random << 17;
          keys = frame % 12 < 8 ? combos[(random >> 11) % (sizeof combos / sizeof *combos)] : 0;
        }
        agb_set_keys(link.m[player], keys);
      }
      agb_link_run_frame(&link);
      const uint32_t fp = *(uint32_t*)(M.gba->mem.wram1 + 0x2808 + 0xa4);
      if (fp >= 0x08b00000u && fp < 0x08c20000u && (gba_io_read16(M.gba, GBA_DISPCNT) & 7) == 1) ++fight_frames;
      for (int player = 0; player < 2; ++player) while (agb_audio_drain(link.m[player], audio, sizeof audio / sizeof *audio)) {}
    }
    printf("Link coverage: %ld frames, %lu fight frames, %llu transfers, RAM %016llx / %016llx\n", frames, fight_frames,
      (unsigned long long)link.transfers, (unsigned long long)agb_ram_digest(&M), (unsigned long long)agb_ram_digest(&peer));
    if (!fight_frames || !link.transfers) { fprintf(stderr, "Link coverage did not reach a communicating fight\n"); return 1; }
    goto write_coverage;
  }
  uint64_t rs = 0x9e3779b97f4a7c15ull ^ (seed >= 0 ? (uint64_t)seed * 0xbf58476d1ce4e5b9ull : 0); uint32_t combo = 0, keys = 0; int hold = 0; long infight = 0;
  for (long f = 0; f < frames; f++) {
    cov_frame = f;
    uint32_t k = 0;
    if (cov_nholds) { for (int i = 0; i < cov_nholds; i++) if (f >= cov_holds[i].first && f <= cov_holds[i].last) k |= cov_holds[i].keys; }   // --input
    else if (seed >= 0) {   // module_check's taps
      static const uint32_t TAPS[] = {AGB_A, AGB_A, AGB_B, AGB_START, AGB_UP, AGB_DOWN, AGB_LEFT, AGB_RIGHT, AGB_L, AGB_R, AGB_R | AGB_A, AGB_L | AGB_B, 0, 0};
      if (f >= 300 && --hold <= 0) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; keys = TAPS[(rs >> 11) % (sizeof TAPS / sizeof *TAPS)]; hold = 10 + (int)((rs >> 40) % 30); }
      k = f >= 300 && hold > 6 ? keys : 0;
    } else {   // the story replay
      if (f >= 980 && f < 984) k = AGB_START; else if (f >= 1100 && f < 1104) k = AGB_START; else if (f >= 1400 && f < 1404) k = AGB_A;
      else if (f >= 1700 && f < 1700 + story * 30 && (f - 1700) % 30 < 4) k = AGB_DOWN; else if (f >= 1760 + story * 30 && f < 1764 + story * 30) k = AGB_A;
      else if (f > 1900 && f % 14 < 3) k = AGB_A; else if (f > 1900 && f % 97 == 50) k = AGB_START;
      uint8_t* w1 = M.gba->mem.wram1; uint32_t fp = *(uint32_t*)(w1 + 0x2808 + 0xa4); uint16_t hp = *(uint16_t*)(w1 + 0x2808 + 0x1e);
      int fight = fp >= 0x08b00000u && fp < 0x08c20000u && hp > 0x100; infight = fight ? infight + 1 : 0;
      if (specials && fight) {
        *(uint16_t*)(w1 + 0x2720 + 0x2a) = 0x7fff; *(uint16_t*)(w1 + 0x2808 + 0x2a) = 0x7fff;
        static const uint32_t C[] = {AGB_R | AGB_A, AGB_R | AGB_B, AGB_L | AGB_A, AGB_L | AGB_B, AGB_R | AGB_UP | AGB_A, AGB_R | AGB_DOWN | AGB_B, AGB_A | AGB_B, AGB_L | AGB_R, AGB_R, AGB_L, AGB_B, AGB_A};
        if (--hold <= 0) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; combo = C[(rs >> 11) % (sizeof C / sizeof *C)]; hold = 6 + (int)((rs >> 40) % 14); }
        k = hold > 4 ? combo : 0;
      }
      if (fight && (!specials || infight > 2400) && f % 120 == 0) *(uint16_t*)(w1 + 0x2808 + 0x1e) = 0;
    }
    agb_set_keys(&M, k); agb_run_frame(&M);
  }
write_coverage:;
  FILE* f = fopen(out, "w"); if (!f) return 1;
  fprintf(f, "# ADDR T OPCODE COUNT ENTRY (cov_trace)\n");
  for (uint32_t i = 0; i < COV_CAP; i++) if (cov[i].used) fprintf(f, "%08x %u %08x %llu %u\n", cov[i].key & ~1u, cov[i].key & 1u, cov[i].op, (unsigned long long)cov[i].count, cov[i].entry);
  fclose(f); remove(tmp);if(!cov_swi_write()){fprintf(stderr,"cannot write SWI input-domain stats\n");return 1;}
  printf("%s: %u instruction records (%u new)\n", out, cov_n, cov_n - before);
  return 0;
}

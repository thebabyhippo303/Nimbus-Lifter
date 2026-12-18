// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// demo_link.c: renders a Link VS fight for a demo video (analysis / media tool). Two linked consoles start from the Quick Versus state
// (games/AZJE/quick-versus/duel.sgs), pick fighters by script, then both players are driven by a seeded combo player (moves, attacks, ki blasts,
// specials; --full-ki keeps both fighters' ki full so the supers show; --cel: the fighter cel look). One console (--unit 0|1) draws the N x picture with the HD pack; its
// frames go to stdout as raw RGB24 (pipe into ffmpeg), its sound to --wav. Deterministic: the same arguments give the same fight, so the two
// consoles' videos of one fight come from two runs with --unit 0 and --unit 1. --probe prints the fighter records instead of frames.
//   demo_link ROM DUEL.sgs [--pack FILE] [--unit U] [--scale N] [--frames F] [--seed S] [--p2 STEPS] [--full-ki] [--cel] [--saver] [--ki P:FRAME:PCT] [--wav FILE] [--out FILE] [--keylog FRAME FILE] [--shot FRAME PREFIX] [--plain] [--probe]
//   build: clang-20 -std=gnu11 -O2 -w -I "$AGB_RUNTIME" -I "$AGB_RUNTIME/third_party/skyemu-agb" -I "$AGB_RUNTIME/third_party/skyemu" demo_link.c -o demo_link -lm -lpthread
#define _GNU_SOURCE
static int agb_sio_hook(void* gba);
#define AGB_SIO_HOOK(g) agb_sio_hook((void*)(g))
static void agb_ppu_hook(void* gba, int x, int y);
#define AGB_PPU_HOOK(g, x, y) agb_ppu_hook((void*)(g), (x), (y))
#include "rt/agb_rt.h"
#include "rt/agb_link.h"
#include "rt/agb_hires.h"
#include "rt/agb_look.h"

typedef struct { int a, b; uint32_t k; } Ev;
static uint32_t ev_keys(const Ev* e, int n, int f) { uint32_t k = 0; for (int i = 0; i < n; i++) if (f >= e[i].a && f < e[i].b) k |= e[i].k; return k; }
static void wav_header(FILE* f, uint32_t samples) {   // 16-bit stereo PCM at SE_AUDIO_SAMPLE_RATE
  const uint32_t rate = SE_AUDIO_SAMPLE_RATE, data = samples * 4; uint8_t h[44]; memcpy(h, "RIFF", 4); uint32_t v = 36 + data; memcpy(h + 4, &v, 4); memcpy(h + 8, "WAVEfmt ", 8);
  v = 16; memcpy(h + 16, &v, 4); uint16_t s = 1; memcpy(h + 20, &s, 2); s = 2; memcpy(h + 22, &s, 2); memcpy(h + 24, &rate, 4); v = rate * 4; memcpy(h + 28, &v, 4);
  s = 4; memcpy(h + 32, &s, 2); s = 16; memcpy(h + 34, &s, 2); memcpy(h + 36, "data", 4); memcpy(h + 40, &data, 4); fseek(f, 0, SEEK_SET); fwrite(h, 1, 44, f);
}
// the combo player: moves toward / around, attacks, ki blasts, specials; holds like a person's presses
typedef struct { uint64_t s; uint32_t keys; int hold, gap; int saving, cool, specials, chou; int target, next100, try_t, ki_press, ndone; long done_at[24]; } Bot;   // --saver: target, next100, the press being checked, specials done
// Special moves (R + A + B): 50% ki or more (the fighter record's ki: 25,600 = 100%); now and then the player waits for 100% (the "Chou" version).
// After a special the player lets it play out. Returns the keys to press this frame, or -1 to leave the frame to the combo player.
#define KI_FULL 25600
// --saver: each player alternates a 50% special and a 100% one (player 1 starts with 50%, player 2 with 100%), saves ki for it without firing
// ki blasts, and fires only once the fight is live (from AGB_SAVER_FROM frames after the fighter records appear: past READY / GO).
static int saver = 0;
#define AGB_SAVER_FROM 240
static long bot_special(Bot* b, int ki, long f) {
  if (b->cool > 0) { b->cool--; return b->cool > 150 ? 0 : -1; }   // the special plays (about 2.5 s), then normal play again
  if (saver) {   // press, then watch the gauge: a special that started spent its ki; one the fighter could not start (busy, hit) is pressed again
    if (b->try_t > 0) {
      b->try_t--;
      if (ki <= b->ki_press - KI_FULL / 3) {
        b->try_t = 0; b->cool = 270; b->specials++; if (b->ki_press >= KI_FULL * 19 / 20) b->chou++; if (b->ndone < 24) b->done_at[b->ndone++] = f;
        b->target = b->next100 ? KI_FULL : KI_FULL / 2; b->next100 = !b->next100;
      }
      return 0;   // hands off meanwhile: the fighter comes back to neutral
    }
    if (ki < b->target) return -1;
    b->ki_press = ki; b->try_t = 45; b->hold = 0; b->gap = 0;
    return AGB_R | AGB_A | AGB_B;
  }
  if (ki < KI_FULL / 2) { b->saving = -1; return -1; }
  if (b->saving < 0) b->saving = (int)((b->s >> 7) % 100) < 35;   // decided when the gauge crosses 50%: about one in three waits for 100%
  if (b->saving && ki < KI_FULL) return -1;
  b->cool = 300; b->specials++; if (ki >= KI_FULL) b->chou++; b->saving = -1; b->hold = 0; b->gap = 0;
  return AGB_R | AGB_A | AGB_B;
}
static uint32_t bot_rand(Bot* b) { b->s ^= b->s << 13; b->s ^= b->s >> 7; b->s ^= b->s << 17; return (uint32_t)(b->s >> 11); }
static uint32_t bot_keys(Bot* b, int ki) {
  static const uint32_t C[] = {AGB_A, AGB_A, AGB_A | AGB_RIGHT, AGB_A | AGB_LEFT, AGB_B, AGB_B, AGB_R | AGB_A, AGB_R | AGB_B, AGB_L | AGB_A, AGB_L | AGB_B,
    AGB_R | AGB_UP | AGB_A, AGB_R | AGB_DOWN | AGB_B, AGB_A | AGB_B, AGB_L | AGB_R, AGB_RIGHT, AGB_LEFT, AGB_UP, AGB_DOWN, AGB_RIGHT | AGB_UP, AGB_LEFT | AGB_DOWN, AGB_R, AGB_L};
  if (b->hold > 0) { b->hold--; return b->keys; }
  if (b->gap > 0) { b->gap--; return 0; }
  do b->keys = C[bot_rand(b) % (sizeof C / sizeof *C)]; while (saver && ki < b->target && (b->keys & AGB_B));   // saving: no ki blasts
  b->hold = 4 + (int)(bot_rand(b) % 16); b->gap = 1 + (int)(bot_rand(b) % 6);
  if (b->keys & (AGB_RIGHT | AGB_LEFT | AGB_UP | AGB_DOWN)) b->hold += 6 + (int)(bot_rand(b) % 20);
  return b->keys;
}

// --ki P:FRAME:PCT (repeatable): at FRAME player P's ki is raised to PCT % (both consoles hold both fighters' records at the same addresses,
// IWRAM 0x2720 / 0x2808, with the same values: written alike in both, the consoles stay in step). For the demo's 100 % specials: the combo
// player earns ki too slowly for them inside a short fight.
typedef struct { int p; long f; int pct; } Gift;
static Gift gifts[16]; static int ngift;

int main(int argc, char** argv) {
  if (argc < 3) { fprintf(stderr, "usage: demo_link ROM DUEL.sgs [--pack FILE] [--unit U] [--scale N] [--frames F] [--seed S] [--p2 STEPS] [--full-ki] [--wav FILE] [--probe]\n"); return 2; }
  const char *rom = argv[1], *duel = argv[2], *packfile = NULL, *wavp = NULL, *outp = NULL, *keylogp = NULL, *shotp = NULL; long keylog_at = -1, shot_at = -1; int unit = 0, scale = 8, p2 = 9, full_ki = 0, probe = 0, plain = 0, cel = 0; long frames = 3600; uint64_t seed = 1;
  for (int i = 3; i < argc; i++) {
    if (!strcmp(argv[i], "--pack") && i + 1 < argc) packfile = argv[++i]; else if (!strcmp(argv[i], "--unit") && i + 1 < argc) unit = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]); else if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atol(argv[++i]);
    else if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = strtoull(argv[++i], NULL, 0); else if (!strcmp(argv[i], "--p2") && i + 1 < argc) p2 = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--cel")) cel = 1;   /* the fighter cel look (rt/agb_look.h) */
    else if (!strcmp(argv[i], "--saver")) saver = 1;
    else if (!strcmp(argv[i], "--ki") && i + 1 < argc && ngift < 16) { int p, pc; long fr; if (sscanf(argv[++i], "%d:%ld:%d", &p, &fr, &pc) == 3 && p >= 1 && p <= 2) gifts[ngift++] = (Gift){p, fr, pc}; }   /* specials: 50% / 100% in turn, ki saved for them (bot_special) */
    else if (!strcmp(argv[i], "--full-ki")) full_ki = 1; else if (!strcmp(argv[i], "--wav") && i + 1 < argc) wavp = argv[++i]; else if (!strcmp(argv[i], "--probe")) probe = 1; else if (!strcmp(argv[i], "--plain")) plain = 1; /* the console's own 240 x 160 picture (no N x, no pack) */ else if (!strcmp(argv[i], "--out") && i + 1 < argc) outp = argv[++i]; else if (!strcmp(argv[i], "--keylog") && i + 2 < argc) { keylog_at = atol(argv[++i]); keylogp = argv[++i]; } else if (!strcmp(argv[i], "--shot") && i + 2 < argc) { shot_at = atol(argv[++i]); shotp = argv[++i]; }
  }
  static AgbMachine A, B; const char* tmp[2] = {"demo_link_p1.sav", "demo_link_p2.sav"};
  for (int i = 0; i < 2; i++) { FILE* f = fopen(tmp[i], "wb"); if (f) fclose(f); }
  if (!agb_load(&A, rom, tmp[0]) || !agb_load(&B, rom, tmp[1])) return 1;
  AgbLink L; memset(&L, 0, sizeof L); L.m[0] = &A; L.m[1] = &B;
  if (!agb_pair_state_load(&L, duel)) { fprintf(stderr, "cannot load %s: %s\n", duel, agb_state_err); return 1; }
  static AgbHires H; static AgbHdPack PK; AgbMachine* U = unit ? &B : &A;
  if (!probe && !plain) { if (!agb_hires_set(&H, scale)) return 1; agb_hires_attach(&H); agb_hires_only = U->gba; if (packfile) { if (!agb_hd_load(&PK, packfile)) return 1; agb_hires_pack(&H, &PK); } }
  // selection: P1 takes Goku (the cursor's start), P2 steps down p2 times; both start and confirm, then both press A on the VS screen
  static Ev s1[16], s2[64]; int n1 = 0, n2 = 0;
  s1[n1++] = (Ev){30, 33, AGB_A}; s1[n1++] = (Ev){120, 123, AGB_START}; s1[n1++] = (Ev){300, 303, AGB_A}; s1[n1++] = (Ev){700, 703, AGB_A};
  for (int i = 0; i < p2; i++) s2[n2++] = (Ev){20 + i * 14, 23 + i * 14, AGB_DOWN};
  const int t2 = 20 + p2 * 14 + 20; s2[n2++] = (Ev){t2, t2 + 3, AGB_A}; s2[n2++] = (Ev){t2 + 90, t2 + 93, AGB_START}; s2[n2++] = (Ev){t2 + 260, t2 + 263, AGB_A}; s2[n2++] = (Ev){740, 743, AGB_A};
  Bot b1 = {0x9e3779b97f4a7c15ull ^ seed, 0, 0, 0, -1, 0, 0, 0, KI_FULL / 2, 1}, b2 = {0xbf58476d1ce4e5b9ull ^ (seed * 7), 0, 0, 0, -1, 0, 0, 0, KI_FULL, 0}; static int fire_t[2]; long fired_at[2][64]; int nf[2] = {0, 0};
  const int fight_from = 900; const size_t px = plain ? 240u * 160u : (size_t)H.w * H.h; uint8_t* rgb = probe ? NULL : malloc(px * 3);
  FILE* vo = outp ? fopen(outp, "wb") : stdout; if (!vo) return 1;   // --out FILE (a named pipe into ffmpeg): frames apart from anything else on stdout
  FILE* wav = wavp ? fopen(wavp, "wb") : NULL; uint32_t wav_n = 0; if (wav) { uint8_t z[44] = {0}; fwrite(z, 1, 44, wav); }
  static int16_t ab[65536];
  for (long f = 0; f < frames; f++) {
    uint32_t k1 = ev_keys(s1, n1, (int)f), k2 = ev_keys(s2, n2, (int)f);
    if (f >= fight_from) {   // each player reads its own console's fighter record (P1: console 1's first record, P2: console 2's second)
      const uint8_t* w1 = A.gba->mem.wram1 + 0x2720; const uint8_t* w2 = B.gba->mem.wram1 + 0x2808;
      const uint32_t fp1 = *(const uint32_t*)(w1 + 0xa4), fp2 = *(const uint32_t*)(w2 + 0xa4);
      const int in1 = fp1 >= 0x08b00000u && fp1 < 0x08c20000u, in2 = fp2 >= 0x08b00000u && fp2 < 0x08c20000u;   // a fight is on (records live)
      static long live1 = -1, live2 = -1; if (in1 && live1 < 0) live1 = f; if (in2 && live2 < 0) live2 = f;
      const int ok1 = in1 && (!saver || f >= live1 + AGB_SAVER_FROM), ok2 = in2 && (!saver || f >= live2 + AGB_SAVER_FROM);
      const int ki1 = *(const uint16_t*)(w1 + 0x2a), ki2 = *(const uint16_t*)(w2 + 0x2a);
      long s1 = ok1 ? bot_special(&b1, ki1, f) : -1, s2 = ok2 ? bot_special(&b2, ki2, f) : -1;
      if (s1 > 0 && fire_t[0] == 0) { fire_t[0] = 4; if (nf[0] < 64) fired_at[0][nf[0]++] = f; }
      if (s2 > 0 && fire_t[1] == 0) { fire_t[1] = 4; if (nf[1] < 64) fired_at[1][nf[1]++] = f; }
      k1 = fire_t[0] ? (uint32_t)(AGB_R | AGB_A | AGB_B) : s1 >= 0 ? (uint32_t)s1 : bot_keys(&b1, ki1);
      k2 = fire_t[1] ? (uint32_t)(AGB_R | AGB_A | AGB_B) : s2 >= 0 ? (uint32_t)s2 : bot_keys(&b2, ki2);
      if (fire_t[0]) fire_t[0]--; if (fire_t[1]) fire_t[1]--;
    }
    { static long th = -2; if (th == -2) { const char* e = getenv("DEMO_HOLD"); th = e ? strtol(e, NULL, 0) : -1; }   // tests: P1 holds this key mask from 1000 to 1180, P2 stands still
      if (th >= 0 && f >= 1000 && f < 1180) { k1 = (uint32_t)th; k2 = 0; } }
    if (full_ki && f >= fight_from) for (int u = 0; u < 2; u++) { uint8_t* w = (u ? B : A).gba->mem.wram1;   // both consoles alike (they simulate both fighters)
        for (int r = 0; r < 2; r++) { uint8_t* rec = w + (r ? 0x2808 : 0x2720); const uint32_t fp = *(uint32_t*)(rec + 0xa4); if (fp >= 0x08b00000u && fp < 0x08c20000u) *(uint16_t*)(rec + 0x2a) = 0x7fff; } }
    static FILE* kl; if (f == keylog_at && keylogp) { kl = fopen(keylogp, "w"); if (kl) { agb_hd_keylog = kl; fprintf(kl, "frame %ld\n", f); } }   // the pack keys this frame draws (tools/keys_to_images.py)
    for (int g = 0; g < ngift; g++) if (gifts[g].f == f) for (int u = 0; u < 2; u++) {
        uint8_t* rec = (u ? B : A).gba->mem.wram1 + (gifts[g].p == 1 ? 0x2720 : 0x2808); const uint16_t want = (uint16_t)(KI_FULL * gifts[g].pct / 100);
        if (*(uint16_t*)(rec + 0x2a) < want) *(uint16_t*)(rec + 0x2a) = want; }
    if (!probe && !plain) agb_look_frame(&H, cel, U->gba);
    agb_set_keys(&A, k1); agb_set_keys(&B, k2); agb_link_run_frame(&L);
    if (kl && f == keylog_at) { agb_hd_keylog = NULL; fclose(kl); kl = NULL; }
    const size_t an = agb_audio_drain(U, ab, sizeof ab / sizeof *ab); if (wav) { fwrite(ab, 2, an, wav); wav_n += (uint32_t)(an / 2); }
    { int16_t junk[4096]; while (agb_audio_drain(unit ? &A : &B, junk, 4096)) {} }
    if (probe) { if (f % 120 == 0) for (int u = 0; u < 2; u++) { uint8_t* w = (u ? B : A).gba->mem.wram1;
        fprintf(stderr, "frame %ld console %d: rec0 fp %08x hp %04x ki %04x | rec1 fp %08x hp %04x ki %04x\n", f, u + 1, *(uint32_t*)(w + 0x2720 + 0xa4), *(uint16_t*)(w + 0x2720 + 0x1e), *(uint16_t*)(w + 0x2720 + 0x2a),
                *(uint32_t*)(w + 0x2808 + 0xa4), *(uint16_t*)(w + 0x2808 + 0x1e), *(uint16_t*)(w + 0x2808 + 0x2a)); } continue; }
    { static long oam_at = -2; if (oam_at == -2) { const char* e = getenv("DEMO_OAM"); oam_at = e ? strtol(e, NULL, 0) : -1; }   // analysis: console 1's sprite table this frame
      if (f == oam_at) for (int o = 0; o < 128; o++) { const uint16_t* a = (const uint16_t*)(U->gba->mem.oam + o * 8); if ((a[0] & 0x300) == 0x200) continue;
          fprintf(stderr, "oam %3d y %3d x %3d shape %d size %d aff %d mode %d 8bpp %d tile %4d prio %d pal %2d\n", o, a[0] & 0xff, a[1] & 0x1ff, a[0] >> 14, a[1] >> 14, (a[0] >> 8) & 1, (a[0] >> 10) & 3, (a[0] >> 13) & 1, a[2] & 0x3ff, (a[2] >> 10) & 3, a[2] >> 12); }
        if (f == oam_at) for (int bk = 0; bk < 16; bk++) { const uint16_t* pp = (const uint16_t*)(U->gba->mem.palette + 0x200 + bk * 32); fprintf(stderr, "pal %2d", bk);
          for (int i = 0; i < 16; i++) { const int r = (pp[i] & 31) * 8, g = ((pp[i] >> 5) & 31) * 8, b = ((pp[i] >> 10) & 31) * 8; fprintf(stderr, " %02x%02x%02x/%d", r, g, b, (2 * r + 5 * g + b) >> 3); } fprintf(stderr, "\n"); } }
    if (f == shot_at && shotp) {   // the N x picture and the console's own picture of this frame (PPM: PREFIX-nx.ppm, PREFIX-1x.ppm)
      char p[1200]; snprintf(p, sizeof p, "%s-nx.ppm", shotp); FILE* o = plain ? NULL : fopen(p, "wb"); if (o) { fprintf(o, "P6\n%d %d\n255\n", H.w, H.h); for (size_t i = 0; i < px; i++) fwrite(H.out + i, 1, 3, o); fclose(o); }
      snprintf(p, sizeof p, "%s-1x.ppm", shotp); o = fopen(p, "wb"); if (o) { fprintf(o, "P6\n240 160\n255\n"); for (int i = 0; i < 240 * 160; i++) fwrite(U->scratch->framebuffer + i * 4, 1, 3, o); fclose(o); } }
    const uint32_t* o = plain ? (const uint32_t*)U->scratch->framebuffer : H.out; for (size_t i = 0; i < px; i++) { rgb[i * 3] = (uint8_t)o[i]; rgb[i * 3 + 1] = (uint8_t)(o[i] >> 8); rgb[i * 3 + 2] = (uint8_t)(o[i] >> 16); }
    if (fwrite(rgb, 1, px * 3, vo) != px * 3) break;
  }
  if (wav) { wav_header(wav, wav_n); fclose(wav); }
  if (vo != stdout) fclose(vo);
  for (int p = 0; p < 2; p++) { const Bot* b = p ? &b2 : &b1; fprintf(stderr, "[demo] player %d: %d specials (%d at 100%%) at frames", p + 1, b->specials, b->chou);
    if (saver) for (int i = 0; i < b->ndone; i++) fprintf(stderr, " %ld", b->done_at[i]); else for (int i = 0; i < nf[p]; i++) fprintf(stderr, " %ld", fired_at[p][i]);
    fprintf(stderr, saver ? " (ki spent)\n" : "\n"); }
  fprintf(stderr, "[demo] %ld frames, %llu cable transfers, console %d at %dx%d\n", frames, (unsigned long long)L.transfers, unit + 1, plain ? 240 : H.w, plain ? 160 : H.h);
  remove(tmp[0]); remove(tmp[1]); return 0;
}

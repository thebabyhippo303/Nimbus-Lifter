// module_check.c — proof that a core module (rt/agb_module.h) behaves exactly like the runtime compiled in statically (analysis tool).
// Both run from boot with the same seeded inputs; every frame their RAM digests and pictures (N x with the pack when given) must be equal.
// Then the module's in-memory state is saved, 120 frames run, the state loaded again and the same 120 frames must repeat digest for digest.
//   module_check MODULE.so ROM SAVE [--frames N] [--scale S] [--pack FILE] [--seed X]
#define _GNU_SOURCE
#include <stdio.h>
#if defined(_WIN32)
#include <windows.h>
#define dlopen(p, f) ((void*)LoadLibraryA(p))
#define dlsym(l, n) ((void*)GetProcAddress((HMODULE)(l), (n)))
static const char* dlerror(void) { static char b[64]; snprintf(b, sizeof b, "LoadLibrary error %lu", (unsigned long)GetLastError()); return b; }
#else
#include <dlfcn.h>
#endif
static void agb_ppu_hook(void* gba, int x, int y);
#define AGB_PPU_HOOK(g, x, y) agb_ppu_hook((void*)(g), (x), (y))
#include "rt/agb_rt.h"
#include "rt/agb_hires.h"
#include "rt/agb_module.h"

static uint64_t fnv(const void* p, size_t n) { const uint8_t* b = (const uint8_t*)p; uint64_t h = 0xcbf29ce484222325ull; for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 0x100000001b3ull; } return h; }

int main(int argc, char** argv) {
  if (argc < 4) { fprintf(stderr, "usage: module_check MODULE.so ROM SAVE [--frames N] [--scale S] [--pack FILE] [--seed X]\n"); return 2; }
  const char *so = argv[1], *rom = argv[2], *sav = argv[3], *pack = NULL; long frames = 3000, seed = 7; int scale = 4;
  for (int i = 4; i < argc; i++) {
    if (!strcmp(argv[i], "--frames") && i + 1 < argc) frames = atol(argv[++i]); else if (!strcmp(argv[i], "--scale") && i + 1 < argc) scale = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--pack") && i + 1 < argc) pack = argv[++i]; else if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = atol(argv[++i]);
  }
  void* lib = dlopen(so, RTLD_NOW | RTLD_LOCAL); if (!lib) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 1; }
  NimbusAgbGetModule get = (NimbusAgbGetModule)dlsym(lib, NIMBUS_AGB_GET_MODULE); if (!get) { fprintf(stderr, "no %s\n", NIMBUS_AGB_GET_MODULE); return 1; }
  const NimbusAgbModule* mod = get();
  printf("module: abi %u, game %s, core %s, %ux%u at %.4f Hz, audio %u Hz\n", mod->abi_version, mod->game_id, mod->core_version, mod->lcd_w, mod->lcd_h, mod->frame_hz, mod->audio_rate);
  if (mod->abi_version != NIMBUS_AGB_ABI) { fprintf(stderr, "ABI %u, this checker speaks %u\n", mod->abi_version, NIMBUS_AGB_ABI); return 1; }
  char id[16], reason[160]; if (!mod->check_rom(rom, id, sizeof id, reason, sizeof reason)) { fprintf(stderr, "check_rom: %s\n", reason); return 1; }
  printf("check_rom: %s\n", id);
  // two private copies of the save: neither side may see the other's writes
  char s1[64] = "module_check_s1.sav", s2[64] = "module_check_s2.sav";   // in the working directory (portable)
  { size_t n = 0; uint8_t* d = sb_load_file_data(sav, &n); FILE* a = fopen(s1, "wb"); FILE* b = fopen(s2, "wb"); if (!d || !a || !b) return 1; fwrite(d, 1, n, a); fwrite(d, 1, n, b); fclose(a); fclose(b); sb_free_file_data(d); }
  char err[256]; NimbusAgbMachine* m = mod->create(rom, s2, err, sizeof err); if (!m) { fprintf(stderr, "create: %s\n", err); return 1; }
  static AgbMachine S; if (!agb_load(&S, rom, s1)) return 1;
  static AgbHires H; static AgbHdPack PK;
  if (scale > 1) { if (!agb_hires_set(&H, scale)) return 1; agb_hires_attach(&H); }
  if (pack) { if (!agb_hd_load(&PK, pack)) return 1; agb_hires_pack(&H, &PK); printf("pack: %u tiles (static), %d (module)\n", PK.ntiles, mod->set_pack(m, pack)); }
  printf("scale: %d (module)\n", mod->set_scale(m, scale));
  uint64_t rs = 0x9e3779b97f4a7c15ull ^ ((uint64_t)seed * 0xbf58476d1ce4e5b9ull); uint32_t keys = 0; int hold = 0; long bad_ram = 0, bad_pic = 0, first = -1;
  static const uint32_t TAPS[] = {AGB_A, AGB_A, AGB_B, AGB_START, AGB_UP, AGB_DOWN, AGB_LEFT, AGB_RIGHT, AGB_L, AGB_R, AGB_R | AGB_A, AGB_L | AGB_B, 0, 0};
  uint64_t* ram_log = calloc((size_t)frames, 8); uint32_t* key_log = calloc((size_t)frames, 4); uint64_t seq_ram = 0xcbf29ce484222325ull, seq_pic = 0xcbf29ce484222325ull;
  for (long f = 0; f < frames; f++) {
    if (f >= 300 && --hold <= 0) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; keys = TAPS[(rs >> 11) % (sizeof TAPS / sizeof *TAPS)]; hold = 10 + (int)((rs >> 40) % 30); }
    const uint32_t k = f >= 300 && hold > 6 ? keys : 0; key_log[f] = k;
    agb_core_draw = 1; agb_set_keys(&S, k); agb_run_frame(&S);
    mod->set_keys(m, k); mod->run_frame(m);
    const uint64_t a = agb_ram_digest(&S), b = mod->ram_digest(m); ram_log[f] = b; seq_ram = (seq_ram ^ b) * 0x100000001b3ull;
    uint32_t w, h; int hd; const uint32_t* pic = mod->picture(m, &w, &h, &hd);
    int pic_ok = 1;
    const uint64_t pd = fnv(pic, (size_t)w * h * 4); seq_pic = (seq_pic ^ pd) * 0x100000001b3ull;
    if (scale > 1 && f >= 3) pic_ok = w == (uint32_t)H.w && h == (uint32_t)H.h && pd == fnv(H.out, (size_t)H.w * H.h * 4);
    if (a != b) bad_ram++; if (!pic_ok) bad_pic++;
    if ((a != b || !pic_ok) && first < 0) { first = f; printf("first difference at frame %ld: ram %016llx / %016llx, picture %s\n", f, (unsigned long long)a, (unsigned long long)b, pic_ok ? "equal" : "differs"); }
  }
  printf("%ld frames: RAM digests differ in %ld, pictures in %ld\n", frames, bad_ram, bad_pic);
  printf("sequence digests (compare across platforms): RAM %016llx, picture %016llx\n", (unsigned long long)seq_ram, (unsigned long long)seq_pic);
  // in-memory states: save, run 120 frames, load, the same 120 frames again
  const size_t sz = mod->state_size(m); void* st = malloc(sz); long rep_bad = 0; uint64_t first_run[120];
  if (!mod->state_save_mem(m, st, sz)) { fprintf(stderr, "state_save_mem failed\n"); return 1; }
  for (int i = 0; i < 120; i++) { mod->set_keys(m, key_log[(frames - 120 + i) % frames]); mod->run_frame(m); first_run[i] = mod->ram_digest(m); }
  if (!mod->state_load_mem(m, st, sz)) { fprintf(stderr, "state_load_mem failed\n"); return 1; }
  for (int i = 0; i < 120; i++) { mod->set_keys(m, key_log[(frames - 120 + i) % frames]); mod->run_frame(m); if (mod->ram_digest(m) != first_run[i]) rep_bad++; }
  printf("state round trip (%zu bytes): %ld of 120 frames differ after reload\n", sz, rep_bad);
  // the cartridge save written twice in a row (it is replaced whole: rename() alone fails on Windows when the file exists)
  const int fl1 = mod->save_flush(m, 1), fl2 = mod->save_flush(m, 1);
  printf("save file written twice: %d, %d (1 = written)\n", fl1, fl2);
  // Link VS: a second machine on the cable, 400 linked frames, then a Link VS state: 120 frames, reload, the same 120 frames again
  long link_bad = 0; size_t lsz = 0;
  { char s3[64] = "module_check_s3.sav"; { size_t n = 0; uint8_t* d = sb_load_file_data(sav, &n); FILE* a = fopen(s3, "wb"); if (d && a) fwrite(d, 1, n, a); if (a) fclose(a); if (d) sb_free_file_data(d); }
    NimbusAgbMachine* m2 = mod->create(rom, s3, err, sizeof err);
    if (!m2 || !mod->link_pair(m, m2)) { printf("Link VS: cannot pair\n"); link_bad = 1; }
    else {
      uint64_t lr = 0x1234567ull, run1[120]; uint32_t lk[120][2];
      for (int i = 0; i < 400; i++) { lr ^= lr << 13; lr ^= lr >> 7; lr ^= lr << 17; mod->set_keys(m, (lr >> 20) % 3 == 0 ? NIMBUS_AGB_A : 0); mod->set_keys(m2, (lr >> 30) % 3 == 0 ? NIMBUS_AGB_START : 0); mod->link_run_frame(m, m2); }
      lsz = mod->link_state_size(m); void* ls = malloc(lsz);
      if (!mod->link_state_save_mem(m, ls, lsz)) { printf("Link VS: state save failed\n"); link_bad = 1; }
      for (int i = 0; i < 120; i++) { lr ^= lr << 13; lr ^= lr >> 7; lr ^= lr << 17; lk[i][0] = (lr >> 20) % 4 == 0 ? NIMBUS_AGB_A : 0; lk[i][1] = (lr >> 30) % 5 == 0 ? NIMBUS_AGB_RIGHT : 0;
        mod->set_keys(m, lk[i][0]); mod->set_keys(m2, lk[i][1]); mod->link_run_frame(m, m2); run1[i] = mod->ram_digest(m) ^ (mod->ram_digest(m2) * 3); }
      if (!mod->link_state_load_mem(m, ls, lsz)) { printf("Link VS: state load failed: %s\n", mod->state_error()); link_bad = 1; }
      for (int i = 0; i < 120; i++) { mod->set_keys(m, lk[i][0]); mod->set_keys(m2, lk[i][1]); mod->link_run_frame(m, m2); if ((mod->ram_digest(m) ^ (mod->ram_digest(m2) * 3)) != run1[i]) link_bad++; }
      free(ls);
    }
    printf("Link VS state round trip (%zu bytes): %ld of 120 frames differ after reload\n", lsz, link_bad);
    if (m2) mod->destroy(m2); remove(s3); }
  mod->destroy(m); remove(s1); remove(s2);
  return bad_ram || bad_pic || rep_bad || fl1 != 1 || fl2 != 1 || link_bad ? 1 : 0;
}

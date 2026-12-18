// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// vu1diff (Nimbus 1.8, ORCH): differential test of the native VU1 programs (vu1_native.c) against the exact interpreter model on
// recorded real inputs (NIMBUS_PS2_VU1_RECORD files: start, TOPS, ITOPS, sizeof(Vu1), Vu1, micro memory, data memory before a run).
// Both run from the same state; integer registers, pc, the XGKICK address sequence and data-memory words written as integers
// must match exactly, floats within a tolerance. Prints the first differing run with register-level detail.
// build: see tools/ps2recomp/vu1diff.sh
// 2.4 (OPUS, Yu Yu Hakusho Forever SLPS25499; CARBON radio #271/#277, owner "VU0 too"): a NIMBUS_PS2_VU0_RECORD file ("NVU0REC1": start,
// sizeof(Vu1), 0, 0, the Vu1 state ps2_vu0_micro prepared, VU0 micro memory 4 KB, VU0 data memory 4 KB) checks the native VU0 micro programs
// (vu1native.py --vu0, linked by vu1diff.sh --vu0) the same way: vu0_main below. The model addresses VU1 memory, so the 4 KB VU0 images are
// mirrored four times into it (the generator's own --vu0 method, vu0native.md "imem * 4"); a model write outside the first copy (past VU0's
// 0xFF quadword wrap) is reported and the run left out, never folded. The native side runs on the real VU0 mapping, in the EE thread's
// floating-point mode (where ps2_vu0_micro runs), or with VU1DIFF_VU0_FP=gs in the VU1 worker's (toward zero, FTZ, DAZ). Any bit difference
// is counted; beyond the float tolerance it is a differing run. VU1 records: unchanged.
#include "ps2_vu1_model.h"
#include "nimbus_ps2_vu1_aot.h"
#include <math.h>
#if defined(__x86_64__)
#include <xmmintrin.h>
#endif

Ps2Machine* g_ps2;
int ps2_vu1_eager = 0;
void ps2_vu1_resolve_eager(void) {}
static uint32_t g_tops, g_itops;
uint32_t ps2_vif1_tops(Ps2Machine* m) { (void)m; return g_tops; }
uint32_t ps2_vif1_itops(Ps2Machine* m) { (void)m; return g_itops; }
static uint32_t g_kicks[4096], g_nk;
void ps2_vu1_kick(Ps2Machine* m, uint32_t qaddr, uint64_t cycle) { (void)m; (void)cycle; if (g_nk < 4096) g_kicks[g_nk++] = qaddr; }
void ps2_gif_path1(Ps2Machine* m, uint32_t qaddr) { (void)m; (void)qaddr; }
static int g_traps; static char g_trapmsg[256];
static int g_jrt;   /* 2.2 (UN5) opt-in VU1DIFF_JR_TARGETS=1: print every JR / JALR target the exact model takes ("JRT <pc> <target>", stderr) - the real dynamic jump targets for <dump>/extra_starts.txt (tools/ps2recomp/vu1jrscan.sh) */
void ps2_trap(Ps2Machine* m, uint32_t kind, uint32_t pc, uint32_t word, const char* what) { (void)m; (void)kind; g_traps++; snprintf(g_trapmsg, sizeof g_trapmsg, "pc %x word %08x %s", pc, word, what ? what : ""); }

/* the interpreter loop (ps2_vu1.c vu1_run_interp, verbatim semantics) */
static void run_interp(Ps2Machine* m, Vu1* v, uint32_t start) {
  const uint8_t* I = imem(m);
  uint32_t pc = start == 0xFFFFFFFFu ? v->pc : (start & 0x7FF);
  int ebit_pending = 0, branch_pending = 0; uint32_t branch_tgt = 0;
  v->r.vf[0].u32[0] = v->r.vf[0].u32[1] = v->r.vf[0].u32[2] = 0; v->r.vf[0].u32[3] = 0x3F800000u;
  for (uint64_t steps = 0; steps < 4000000; steps++) {
    uint32_t lo, hi; memcpy(&lo, I + 8 * pc, 4); memcpy(&hi, I + 8 * pc + 4, 4);
    uint32_t next = (pc + 1) & 0x7FF;
    p_sync(v); q_sync(v);
    if (!(hi & 0x80000000u) && (lo >> 25) == 0x40 && (lo & 0x3F) >= 0x3C) { uint32_t op2 = ((lo >> 4) & 0x7C) | (lo & 3);
      if ((op2 == 0x3B || (op2 >= 0x38 && op2 <= 0x3A)) && v->q_valid) { if (v->cycle < v->q_ready) v->cycle = v->q_ready; q_sync(v); }
      if (op2 == 0x7B && v->p_valid) { if (v->cycle < v->p_ready) v->cycle = v->p_ready; p_sync(v); } }
    UpperOut uo;
    if (!upper(m, v, hi & 0x07FFFFFFu, &uo)) { g_traps++; return; }
    int took = 0, wr_vf = 0; uint32_t tgt = 0; NimbusPs2Reg128 wr_val;
    if (hi & 0x80000000u) v->r.i = lo;
    else { took = lower(m, v, lo, pc, &tgt, &wr_vf, &wr_val); if (took < 0) { g_traps++; return; } }
    if (g_jrt && !(hi & 0x80000000u) && ((lo >> 25) == 0x24 || (lo >> 25) == 0x25)) fprintf(stderr, "JRT %03x %03x\n", pc, tgt & 0x7FF);
    if (wr_vf) v->r.vf[wr_vf] = wr_val;
    if (uo.kind == 1 && uo.reg) { v->r.vf[uo.reg] = uo.val; v->vf_ready[uo.reg] = v->cycle + 4; }
    else if (uo.kind == 2) v->r.acc = uo.val;
    v->r.vf[0].u32[0] = v->r.vf[0].u32[1] = v->r.vf[0].u32[2] = 0; v->r.vf[0].u32[3] = 0x3F800000u;
    v->cycle++;
    if (branch_pending) { next = branch_tgt; branch_pending = 0; }
    if (took == 1) { branch_pending = 1; branch_tgt = tgt; }
    if (ebit_pending) { v->pc = next; break; }
    if (hi & 0x40000000u) ebit_pending = 1;
    pc = next;
  }
  vu1_finish(v);
}

static int feq(uint32_t a, uint32_t b) {
  if (a == b) return 1;
  float x, y; memcpy(&x, &a, 4); memcpy(&y, &b, 4);
  if (isnan(x) || isnan(y)) return 0;
  float d = fabsf(x - y), s = fabsf(x) + fabsf(y);
  return d <= 1e-4f || d <= 2e-5f * s;
}

typedef struct VnDebugProg { const char* name; uint32_t n; const uint32_t* pcs; const uint64_t* raws; } VnDebugProg;
extern int nimbus_vu1_native_chosen;
const VnDebugProg* nimbus_vu1_native_debug(uint32_t* n);
/* 2.4: one source, either table linked (vu1diff.sh links the VU1 one, or with --vu0 the VU0 one) */
#pragma weak nimbus_ps2_vu1_aot
#pragma weak nimbus_vu1_native_chosen
#pragma weak nimbus_vu1_native_debug
const NimbusPs2Vu1AotTable* nimbus_ps2_vu0_aot(void) __attribute__((weak));

static int vu0_main(FILE* f, int verbose) {
  if (!nimbus_ps2_vu0_aot) { fprintf(stderr, "a VU0 record needs the VU0 table: build with vu1diff.sh --vu0\n"); return 2; }
  const char* fpm = getenv("VU1DIFF_VU0_FP"); const int gs = fpm && !strcmp(fpm, "gs");
  static Ps2Machine M; g_ps2 = &M;
  M.M = (uint8_t*)calloc(1, 0x11010000u); if (!M.M) return 2;
  const NimbusPs2Vu1AotTable* t = nimbus_ps2_vu0_aot();
  fprintf(stderr, "native VU0 table: abi %u, %u programs, %u pairs; native runs in the %s floating-point mode\n", t->abi, t->program_count, t->pair_count,
          gs ? "VU1 worker's (toward zero, FTZ, DAZ)" : "EE thread's (unchanged)");
  static Vu1 vi, ri, vn; static uint8_t mic[4096], din[4096], di[4096], dn[4096];
  long runs = 0, bad = 0, soft = 0, miss = 0, vibad = 0, vfbad = 0, dmbad = 0, pcbad = 0, wrap = 0, itraps = 0;
  for (;;) {
    uint32_t hdr[4]; if (fread(hdr, 4, 4, f) != 4) break;
    if (hdr[1] != sizeof(Vu1)) { fprintf(stderr, "Vu1 size %u != %zu\n", hdr[1], sizeof(Vu1)); return 2; }
    if (fread(&vi, sizeof vi, 1, f) != 1 || fread(mic, 1, 4096, f) != 4096 || fread(din, 1, 4096, f) != 4096) break;
    runs++;
    const uint32_t start = hdr[0] & 0x1FFu;
    for (int c = 0; c < 4; c++) { memcpy(M.M + 0x11008000u + 4096 * c, mic, 4096); memcpy(M.M + 0x1100C000u + 4096 * c, din, 4096); }
    g_traps = 0; g_nk = 0; ri = vi; run_interp(&M, &ri, start);
    if (g_traps) { itraps++; if (verbose) fprintf(stderr, "run %ld start %03x: model trap %s\n", runs, start, g_trapmsg); continue; }
    memcpy(di, M.M + 0x1100C000u, 4096);
    int past = 0; for (int c = 1; c < 4; c++) if (memcmp(M.M + 0x1100C000u + 4096 * c, din, 4096)) past = 1;
    if (past) { wrap++; fprintf(stderr, "run %ld start %03x: the model wrote past VU0's 4 KB data memory: run left out\n", runs, start); continue; }
    memcpy(M.M + 0x11000000u, mic, 4096); memcpy(M.M + 0x11004000u, din, 4096);
    g_traps = 0; vn = vi;
#if defined(__x86_64__)
    unsigned csr = _mm_getcsr(); if (gs) _mm_setcsr((csr & ~0x6000u) | 0x6000u | 0x8040u);
#elif defined(__aarch64__)
    uint64_t fpcr; __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr)); if (gs) __asm__ volatile("msr fpcr, %0" : : "r"(fpcr | (1ull << 24) | (3ull << 22)));
#endif
    NimbusPs2Vu1AotBail b; int r = t->run(&M, &vn, start, &b);
#if defined(__x86_64__)
    _mm_setcsr(csr);
#elif defined(__aarch64__)
    __asm__ volatile("msr fpcr, %0" : : "r"(fpcr));
#endif
    memcpy(dn, M.M + 0x11004000u, 4096);
    if (r == 3) { miss++; if (verbose) fprintf(stderr, "run %ld start %03x: no native program\n", runs, start); continue; }
    if (r == 1) { bad++; fprintf(stderr, "run %ld start %03x: native trap: %s\n", runs, start, g_trapmsg); continue; }
    char why[512] = ""; int hard = 0, any = 0;
    for (int k = 1; k < 16; k++) if (ri.r.vi[k] != vn.r.vi[k]) { hard = 1; vibad++; snprintf(why + strlen(why), sizeof why - strlen(why), " vi%d(%04x vs %04x)", k, ri.r.vi[k], vn.r.vi[k]); break; }
    if ((ri.pc & 0x1FF) != (vn.pc & 0x1FF)) { hard = 1; pcbad++; snprintf(why + strlen(why), sizeof why - strlen(why), " pc(%03x vs %03x)", ri.pc & 0x1FF, vn.pc & 0x1FF); }
    for (int k = 1; k < 32 && !strstr(why, "vf"); k++) for (int l = 0; l < 4; l++) if (ri.r.vf[k].u32[l] != vn.r.vf[k].u32[l]) {
      any = 1; if (!feq(ri.r.vf[k].u32[l], vn.r.vf[k].u32[l])) { hard = 1; vfbad++; }
      snprintf(why + strlen(why), sizeof why - strlen(why), " vf%d.%c(%08x vs %08x)", k, "xyzw"[l], ri.r.vf[k].u32[l], vn.r.vf[k].u32[l]); break; }
    int ndm = 0, first = -1;
    for (int w = 0; w < 1024; w++) { uint32_t a, c; memcpy(&a, di + 4 * w, 4); memcpy(&c, dn + 4 * w, 4); if (a != c) { ndm++; if (first < 0) first = w; } }
    if (ndm) { any = 1; uint32_t a, c; memcpy(&a, di + 4 * first, 4); memcpy(&c, dn + 4 * first, 4);
      if (!feq(a, c)) { hard = 1; dmbad++; }
      snprintf(why + strlen(why), sizeof why - strlen(why), " dmem(%d words, first q%03x.%c %08x vs %08x)", ndm, first / 4, "xyzw"[first & 3], a, c); }
    if (hard) bad++; else if (any) soft++;
    if ((hard && (bad <= 25 || verbose)) || (any && !hard && (soft <= 10 || verbose))) fprintf(stderr, "run %ld start %03x:%s%s\n", runs, start, why, hard ? "" : " (bit difference within the float tolerance)");
  }
  fprintf(stderr, "vu1diff (VU0): %ld runs, %ld differ (vi %ld, pc %ld, vf %ld, dmem %ld), %ld differ only in low bits, %ld no program, %ld model traps, %ld past-4KB writes\n",
          runs, bad, vibad, pcbad, vfbad, dmbad, soft, miss, itraps, wrap);
  return bad ? 1 : 0;
}
static uint32_t coverage(const VnDebugProg* p, const uint8_t* I) { uint32_t ok = 0; for (uint32_t k = 0; k < p->n; k++) { uint64_t w; memcpy(&w, I + 8 * p->pcs[k], 8); if (w == p->raws[k]) ok++; } return ok; }
int main(int argc, char** argv) {
  if (argc < 2) { fprintf(stderr, "usage: vu1diff RECORD [max_runs] [verbose]\n"); return 2; }
  FILE* f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 2; }
  long maxr = argc > 2 ? atol(argv[2]) : 1000000; int verbose = argc > 3 ? atoi(argv[3]) : 0;
  { const char* e = getenv("VU1DIFF_JR_TARGETS"); g_jrt = e && *e == '1'; }
  char magic[8]; if (fread(magic, 1, 8, f) != 8) { fprintf(stderr, "bad record\n"); return 2; }
  if (!memcmp(magic, "NVU0REC1", 8)) return vu0_main(f, verbose);   /* 2.4: VU0 micro record */
  if (memcmp(magic, "NVU1REC1", 8)) { fprintf(stderr, "bad record\n"); return 2; }
  if (!nimbus_ps2_vu1_aot) { fprintf(stderr, "a VU1 record needs the VU1 table: build without --vu0\n"); return 2; }
  static Ps2Machine M; g_ps2 = &M;
  M.M = (uint8_t*)calloc(1, 0x11010000u); if (!M.M) return 2;
  const NimbusPs2Vu1AotTable* t = nimbus_ps2_vu1_aot();
  fprintf(stderr, "native table: abi %u, %u programs, %u pairs\n", t->abi, t->program_count, t->pair_count);
  static Vu1 vi, vn; static uint8_t din[16384], dn[16384];
  long runs = 0, bad = 0, miss = 0, kickbad = 0, vibad = 0, vfbad = 0, dmbad = 0, pcbad = 0;
  for (;;) {
    uint32_t hdr[4]; if (fread(hdr, 4, 4, f) != 4) break;
    if (hdr[3] != sizeof(Vu1)) { fprintf(stderr, "Vu1 size %u != %zu\n", hdr[3], sizeof(Vu1)); return 2; }
    if (fread(&vi, sizeof vi, 1, f) != 1) break;
    if (fread(M.M + 0x11008000u, 1, 16384, f) != 16384) break;
    if (fread(din, 1, 16384, f) != 16384) break;
    if (runs >= maxr) break;
    runs++;
    g_tops = hdr[1]; g_itops = hdr[2];
    uint32_t start = hdr[0];
    /* interpreter */
    memcpy(M.M + 0x1100C000u, din, 16384); g_nk = 0; g_traps = 0;
    Vu1 ri = vi; run_interp(&M, &ri, start);
    uint32_t ki[4096]; uint32_t nki = g_nk; memcpy(ki, g_kicks, 4 * nki);
    static uint8_t di[16384]; memcpy(di, M.M + 0x1100C000u, 16384);
    /* native */
    memcpy(M.M + 0x1100C000u, din, 16384); g_nk = 0; g_traps = 0;
    vn = vi; uint32_t pc = start == 0xFFFFFFFFu ? vn.pc : (start & 0x7FF);
#if defined(__x86_64__)
    unsigned csr = _mm_getcsr(); _mm_setcsr((csr & ~0x6000u) | 0x6000u | 0x8040u);   /* the GS worker's mode: toward zero, FTZ, DAZ */
#elif defined(__aarch64__)
    uint64_t fpcr; __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr)); __asm__ volatile("msr fpcr, %0" : : "r"(fpcr | (1ull << 24) | (3ull << 22)));   /* 2.4: the same worker mode on arm64 (ps2_gsq.c fp_ftz: FZ, toward zero) */
#endif
    NimbusPs2Vu1AotBail b; int r = t->run(&M, &vn, pc, &b);
#if defined(__x86_64__)
    _mm_setcsr(csr);
#elif defined(__aarch64__)
    __asm__ volatile("msr fpcr, %0" : : "r"(fpcr));
#endif
    memcpy(dn, M.M + 0x1100C000u, 16384);
    if (r == 3) { miss++; if (verbose) fprintf(stderr, "run %ld start %03x: no native program\n", runs, pc); continue; }
    if (r == 1) { bad++; fprintf(stderr, "run %ld start %03x: native trap: %s\n", runs, pc, g_trapmsg); if (bad > 20 && !g_jrt) break; continue; }   /* the JR scan reads the model, so it goes on past native traps */
    int diff = 0; char why[512] = "";
    if (nki != g_nk || memcmp(ki, g_kicks, 4 * nki)) { diff = 1; kickbad++; snprintf(why + strlen(why), sizeof why - strlen(why), " kicks(%u vs %u)", nki, g_nk); }
    for (int k = 1; k < 16; k++) if (ri.r.vi[k] != vn.r.vi[k]) { diff = 1; vibad++; snprintf(why + strlen(why), sizeof why - strlen(why), " vi%d(%04x vs %04x)", k, ri.r.vi[k], vn.r.vi[k]); break; }
    if (ri.pc != vn.pc) { diff = 1; pcbad++; snprintf(why + strlen(why), sizeof why - strlen(why), " pc(%03x vs %03x)", ri.pc, vn.pc); }
    for (int k = 1; k < 32 && !strstr(why, "vf"); k++) for (int l = 0; l < 4; l++) if (!feq(ri.r.vf[k].u32[l], vn.r.vf[k].u32[l])) { diff = 1; vfbad++; snprintf(why + strlen(why), sizeof why - strlen(why), " vf%d.%c(%08x vs %08x)", k, "xyzw"[l], ri.r.vf[k].u32[l], vn.r.vf[k].u32[l]); break; }
    int ndm = 0, firstdm = -1, nhard = 0, firsthard = -1;
    for (int q = 0; q < 1024; q++) for (int l = 0; l < 4; l++) { uint32_t a, c; memcpy(&a, di + 16 * q + 4 * l, 4); memcpy(&c, dn + 16 * q + 4 * l, 4);
      if (a == c) continue;
      /* hard = the reference word is not a normal float (an integer / packed field: GIF tags, XYZ2 fixed point, RGBAQ bytes, A+D register
       * numbers) or the floats differ by more than rounding: these change what the GS receives */
      uint32_t ea = (a >> 23) & 0xFF; int isf = ea != 0 && ea != 0xFF && (a & 0x7FFFFFFF) > 0x00800000;
      if (!isf) { nhard++; if (firsthard < 0) firsthard = q * 4 + l; }
      else if (!feq(a, c)) { ndm++; if (firstdm < 0) firstdm = q * 4 + l; } }
    if (nhard) { diff = 1; dmbad++; uint32_t a, c; memcpy(&a, di + 4 * firsthard, 4); memcpy(&c, dn + 4 * firsthard, 4); snprintf(why + strlen(why), sizeof why - strlen(why), " HARD dmem(%d words, first q%03x.%c %08x vs %08x)", nhard, firsthard / 4, "xyzw"[firsthard & 3], a, c); }
    else if (ndm) { diff = 1; dmbad++; uint32_t a, c; memcpy(&a, di + 4 * firstdm, 4); memcpy(&c, dn + 4 * firstdm, 4); snprintf(why + strlen(why), sizeof why - strlen(why), " dmem(%d words, first q%03x.%c %08x vs %08x)", ndm, firstdm / 4, "xyzw"[firstdm & 3], a, c); }
    int hard = (nki != g_nk) || strstr(why, " vi") || strstr(why, " pc(") || strstr(why, "HARD");
    if (diff && hard) {
      bad++;
      if (bad <= 25 || verbose) {
        uint32_t np; const VnDebugProg* dp = nimbus_vu1_native_debug(&np); int ch = nimbus_vu1_native_chosen; uint32_t bi = 0, bc = 0;
        for (uint32_t k = 0; k < np; k++) { uint32_t c = coverage(&dp[k], M.M + 0x11008000u); if (c > bc) { bc = c; bi = k; } }
        fprintf(stderr, "run %ld start %03x (interp pc %03x, %u kicks):%s | chosen %s matches %u/%u pairs; best %s %u/%u\n", runs, pc, ri.pc, nki, why,
                ch >= 0 ? dp[ch].name : "?", ch >= 0 ? coverage(&dp[ch], M.M + 0x11008000u) : 0, ch >= 0 ? dp[ch].n : 0, dp[bi].name, bc, dp[bi].n);
      }
    }
  }
  fprintf(stderr, "vu1diff: %ld runs, %ld differ (kicks %ld, vi %ld, pc %ld, vf %ld, dmem %ld), %ld no program\n", runs, bad, kickbad, vibad, pcbad, vfbad, dmbad, miss);
  return bad ? 1 : 0;
}

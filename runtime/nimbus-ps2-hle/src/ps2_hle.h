// Copyright (c) 2026 The Nimbus Project. All rights reserved.
// runtime/nimbus-ps2-hle (Nimbus 1.8, lane CORE): the PS2 machine around a lifted EE core.
//   - EE kernel (threads, semaphores, INTC/DMAC handlers, alarms) on host fibers with a deterministic virtual clock
//     (ps2_kernel.c; descends from specs/runtime/nimbus_ps2_kernel_sched.c + the PSP fiber recipe of nimbus-psp-hle/src/kernel/k_fiber.c)
//   - EE I/O: DMAC, INTC, timers, GS privileged registers, SIF registers (ps2_io.c; descends from specs/runtime/nimbus_ps2_machine.c
//     mmio + nimbus_ps2_timers_alarm.c)
//   - SIF command/RPC protocol and the HLE IOP servers (ps2_sif.c, ps2_iop.c; protocol per repos/Play/Source/ee/SIF.cpp, BSD-2)
//   - CDVD over the ISO image (ps2_iso.c; descends from specs/runtime/nimbus_ps2_cdfs_hle.c)
//   - VIF1 / VU1 / GIF -> GS state and NGSF frames (ps2_gs.c; descends from specs/runtime/nimbus_ps2_dma_vif_gif.c)
// Loud-trap rule: anything not implemented calls ps2_trap() (counted per kind, printed by ps2_report()).
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "nimbus_ps2_ctx.h"
#include "nimbus_ps2_lift.h"
#include "nimbus_ps2_mem.h"
/* CORE run 5 (freeze): every dev/test environment knob is read through PS2_DEVENV - NULL in a NIMBUS_PS2_RELEASE build, so
 * release defaults can not be changed from the environment (see CORE-LOG "RELEASE KNOBS"). */
#include <stdlib.h>
#ifdef NIMBUS_PS2_RELEASE
#define PS2_DEVENV(name) ((const char*)0)
#else
#define PS2_DEVENV(name) getenv(name)
#endif
#ifdef __cplusplus
extern "C" {
#endif

#define PS2_EE_HZ 294912000ull
#define PS2_FRAME_CYCLES 4920115ull          /* 294912000 / 59.94 */
#define PS2_HSYNC_CYCLES 18743ull            /* 294912000 / 15734.27 */
#define PS2_VBLANK_LEN (22ull * PS2_HSYNC_CYCLES)
#define PS2_BUS_DIV 2ull                     /* bus clock = EE / 2 */

#define PS2_PC_HALT 0x00000130u
#define PS2_PC_THREAD_EXIT 0x00000100u
#define PS2_PC_HANDLER_RET 0x00000120u
#define PS2_INTR_STACK 0x000F0000u           /* kernel-reserved RAM */

enum { PS2_MAX_THREADS = 256, PS2_MAX_SEMAS = 256, PS2_MAX_HANDLERS = 128, PS2_MAX_ALARMS = 64, PS2_MAX_EVENTS = 64 };
enum { THS_RUN = 1, THS_READY = 2, THS_WAIT = 4, THS_SUSPEND = 8, THS_WAITSUSPEND = 12, THS_DORMANT = 16 };
enum { WAIT_NONE = 0, WAIT_SLEEP = 1, WAIT_SEMA = 2 };

typedef struct Ps2Thread {
  int used;
  uint32_t status, wait, wait_id;
  uint32_t prio, init_prio, entry, stack, stack_size, gp, attr, option;
  uint32_t wakeup_count, heap_end;
  uint64_t cycles;
  int64_t rq;                                 /* ready order within a priority */
  void* fiber;
  int fiber_started;
  NimbusPs2Ctx ctx;
} Ps2Thread;

typedef struct Ps2Sema { int used; int32_t count, max, init; uint32_t attr, option; uint32_t nwait; } Ps2Sema;
typedef struct Ps2Handler { int used; uint32_t id, cause, fn, arg, gp; int64_t order; } Ps2Handler;
typedef struct Ps2Alarm { int used; uint64_t due; uint32_t cb, arg, gp, ticks; } Ps2Alarm;
typedef struct Ps2Event { int used; uint64_t time, seq; uint32_t kind, a, b; } Ps2Event;
enum { EV_VBLANK_START = 1, EV_VBLANK_END = 2, EV_ALARM = 3, EV_SIF = 4, EV_TIMER = 5, EV_CDVD = 6, EV_IOP = 7, EV_DMA = 8 };   /* EV_DMA: 2.2 PS2_DMAC22_VIF1_TIME only (a = channel) */

typedef struct Ps2DmaCh { uint32_t chcr, madr, qwc, tadr, asr0, asr1, sadr; } Ps2DmaCh;
typedef struct Ps2Timer { uint32_t mode, comp, hold; uint64_t base; uint32_t count_at_base; uint32_t gen; } Ps2Timer;

/* SIF packet queue (IOP -> EE) */
typedef struct Ps2SifPkt { uint64_t due; uint32_t size; uint8_t data[128]; uint32_t recv_addr, recv_size; uint8_t* recv_data; } Ps2SifPkt;

typedef struct Ps2Gs Ps2Gs;
typedef struct Ps2Iop Ps2Iop;

typedef struct Ps2Machine {
  NimbusPs2Mem mem;
  uint8_t* M;
  const NimbusPs2NativeModule* module;
  void (*dispatch)(NimbusPs2Ctx*);
  /* clock */
  uint64_t now, ev_seq, frame, vblank_count;
  int in_vblank;
  /* kernel */
  Ps2Thread th[PS2_MAX_THREADS];
  int cur;                                    /* running thread index, -1 = none */
  int64_t rq_head, rq_tail;
  int64_t slice;                              /* budget given to the running thread */
  int resched;                                /* a better thread or an interrupt is pending */
  Ps2Sema sema[PS2_MAX_SEMAS];
  Ps2Handler intc_h[PS2_MAX_HANDLERS], dmac_h[PS2_MAX_HANDLERS];
  uint32_t handler_serial; int64_t handler_order_lo, handler_order_hi;
  Ps2Alarm alarm[PS2_MAX_ALARMS];
  Ps2Event ev[PS2_MAX_EVENTS];
  NimbusPs2Ctx ictx;                          /* interrupt-handler context */
  int in_handler;
  uint32_t cop0_status;                       /* EIE bit 16 */
  uint32_t cop0_epc, cop0_errorepc;
  uint32_t vsync_flag_ptr, vsync_csr_ptr;
  uint32_t heap_end;
  void* main_fctx;                            /* host context of the scheduler loop */
  uint32_t custom_syscall[256];
  uint32_t deci2_buf[8];
  uint64_t dma_kicks[10], vu1_runs, xgkicks, vif_cmd_hist[128];
  int pcprof; uint32_t pcprof_pc[4096]; uint64_t pcprof_n[4096];
  /* io */
  uint32_t intc_stat, intc_mask;
  uint32_t d_ctrl, d_stat, d_pcr, d_sqwc, d_rbsr, d_rbor, d_stadr, d_enable;
  Ps2DmaCh dma[10];
  Ps2Timer tmr[4];
  uint64_t gs_priv[0x20];                     /* 0x12000000 + n*0x10 (PMODE..BGCOLOR) */
  uint64_t gs_csr, gs_imr, gs_busdir, gs_siglblid;
  uint32_t sif_mscom, sif_smcom, sif_msflg, sif_smflg, sif_ctrl;
  uint32_t vif1_regs[0x40], vif0_regs[0x40], gif_regs[0x10];
  /* sif */
  uint32_t sif_mainaddr, sif_subaddr, ee_recv_addr;
  Ps2SifPkt sifq[256]; uint32_t sifq_head, sifq_tail;
  int sif_acked;
  uint32_t sif_data_addr;
  uint64_t sif_cmd4_seen;                     /* EE address of the last RPC argument DMA */
  uint32_t sifdma_id; uint64_t sifdma_time[32];
  Ps2Iop* iop;
  Ps2Gs* gs;
  /* status */
  int halted;
  char halt_reason[256];
  uint64_t trap_count[NIMBUS_PS2_TRAP_KINDS];
  uint64_t trap_logged[NIMBUS_PS2_TRAP_KINDS];
  uint32_t trap_continue_mask;
  uint64_t syscall_count[512];
  FILE* log;
  int verbose;
  const char* iso_path;
  const char* memcard_dir;
  /* pad input (written by the host each frame): active-low button mask + analog */
  /* pad_analog = packet order [RX, RY, LX, LY] (0x80 centre, the host initialises it); pad_pressure = DualShock 2 pressure bytes in
   * packet order [RIGHT, LEFT, UP, DOWN, TRIANGLE, CIRCLE, CROSS, SQUARE, L1, R1, L2, R2] (0 released .. 0xFF full) */
  uint16_t pad_buttons[2]; uint8_t pad_analog[2][4]; uint8_t pad_pressure[2][12];
  /* frame hand-off */
  void (*on_frame)(void* user, struct Ps2Machine* m);
  void* on_frame_user;
} Ps2Machine;

extern Ps2Machine* g_ps2;

/* ps2_kernel.c */
int  ps2_machine_init(Ps2Machine* m, const NimbusPs2NativeModule* mod);
int  ps2_load_elf(Ps2Machine* m, const uint8_t* elf, size_t n, uint32_t* entry);
int  ps2_boot(Ps2Machine* m, uint32_t entry, const char* argv0);
void ps2_run_until(Ps2Machine* m, uint64_t t_end);        /* advances the virtual clock, running threads and events */
void ps2_trap(Ps2Machine* m, uint32_t kind, uint32_t pc, uint32_t word, const char* what);
/* ORCH "GS thread" (ps2_gsq.c): VIF1/VU1/GIF/gscore-emit on a worker fed by an ordered queue; join = drained + pending effects applied */
void ps2_gsq_init(Ps2Machine* m); int ps2_gsq_enabled(void); int ps2_gsq_in_worker(void); void ps2_gsq_set_timed(int on);
void ps2_gsq_join_at(Ps2Machine* m, const char* file, int line);
#define ps2_gsq_join(m) ps2_gsq_join_at((m), __FILE__, __LINE__)
void ps2_gsq_vif1(Ps2Machine* m, const uint32_t* w, uint32_t nwords); void ps2_gsq_vif1_ref(Ps2Machine* m, const uint32_t* w, uint32_t nwords); void ps2_gsq_set_ref(int on); void ps2_gsq_flush(void); void ps2_gs_lazy_flush(Ps2Machine* m); void ps2_gs_lazy_allow(int on); void ps2_gsq_path3(Ps2Machine* m, const uint8_t* qw, uint32_t nqw);
void ps2_gsq_gif(Ps2Machine* m, uint32_t path, const uint8_t* q, uint32_t nqw, int kick);   /* GIF traffic in stream order (kick: a new XGKICK packet) */
void ps2_gs_gif_run(Ps2Machine* m, uint32_t path, const uint8_t* q, uint32_t nqw, int kick);
void ps2_gsq_csr_set(Ps2Machine* m, uint32_t bits); int ps2_gsq_defer_trap(uint32_t kind, uint32_t pc, uint32_t word, const char* what);
void ps2_gsq_report(FILE* f); void ps2_gsq_shutdown(Ps2Machine* m);
struct NimbusPs2Vu1AotTable; void ps2_vu1_set_aot(const struct NimbusPs2Vu1AotTable* t);
/* 2.2 (SLES55605): VU0 micro mode, native (vu1native.py --vu0 in the core; no table = vcallms stays a loud trap) */
struct NimbusPs2VuRegs; void ps2_vu0_set_aot(const struct NimbusPs2Vu1AotTable* t); int ps2_vu0_micro(Ps2Machine* m, struct NimbusPs2VuRegs* r, uint32_t start);
 void ps2_vu1_aot_stats(uint64_t* runs, uint64_t* bails, uint64_t* miss);   /* ORCH: VU1 AOT */
void ps2_halt(Ps2Machine* m, const char* fmt, ...);
void ps2_report(Ps2Machine* m, FILE* f);
void ps2_log(Ps2Machine* m, const char* fmt, ...);
extern uint64_t ps2_trap_gen; int ps2_trap_gen_old(void);   /* CORE run 5 */
void ps2_raise_intc(Ps2Machine* m, uint32_t line);
void ps2_gs_event(Ps2Machine* m, uint32_t csr_bits);   /* GS CSR event bits now set: raises INTC line 0 for those GS_IMR leaves unmasked */
void ps2_dmac_irq_check(Ps2Machine* m);
void ps2_event_add(Ps2Machine* m, uint64_t time, uint32_t kind, uint32_t a, uint32_t b);
void ps2_events_changed(void);   /* 2.2 MOVIE: an event slot was freed outside ps2_kernel.c: the cached next event is found again (host-side cache, no state) */
void ps2_force_reschedule(Ps2Machine* m);
static inline uint8_t* ps2_ptr(Ps2Machine* m, uint32_t a) { return m->M + (a & 0x01FFFFFFu); }  /* main RAM only */
static inline uint32_t ps2_rd32(Ps2Machine* m, uint32_t a) { uint32_t v; memcpy(&v, ps2_ptr(m, a), 4); return v; }
static inline void ps2_wr32(Ps2Machine* m, uint32_t a, uint32_t v) { memcpy(ps2_ptr(m, a), &v, 4); }
uint8_t* ps2_guest_ptr(Ps2Machine* m, uint32_t a);          /* RAM (any alias) or SPR; NULL otherwise */

/* ps2_io.c */
void ps2_io_reset(Ps2Machine* m);
void ps2_dma_kick(Ps2Machine* m, int ch);
uint32_t ps2_timer_count(Ps2Machine* m, int n);
void ps2_timer_event(Ps2Machine* m, int n, uint32_t gen);

/* ps2_sif.c */
void ps2_sif_reset(Ps2Machine* m);
uint32_t ps2_sif_setdma(Ps2Machine* m, uint32_t list, uint32_t count);
void ps2_sif_ack(Ps2Machine* m);
void ps2_sif_pump(Ps2Machine* m);
uint32_t ps2_sif_getreg(Ps2Machine* m, uint32_t reg);
void ps2_sif_setreg(Ps2Machine* m, uint32_t reg, uint32_t v);
void ps2_sif_send(Ps2Machine* m, const void* pkt, uint32_t size, uint64_t delay);
void ps2_iop_vblank(Ps2Machine* m);
void ps2_iopk_event(Ps2Machine* m);

/* ps2_gs.c */
void ps2_gs_init(Ps2Machine* m);
/* 2.1 (ORCH; owner 2026-11-11 "no performance or visual diffs"): collector behaviours a game opts into (the host's per-game table,
 * nimbushost-ps2.c kGs21). 0 = everything exactly as 2.0 (Infinite World, Super DBZ). Set before the first frame. */
enum { PS2_GS21_UPLOADS = 1,    /* an upload onto a recent target laid out otherwise takes its blocks; a picture edit also holds them (abs) */
       PS2_GS21_RELAYOUT = 2,   /* a T8/T4 texture all of whose written blocks came from uploads of another layout is rebuilt (dg_relayout) */
       PS2_GS21_CLUT_DRAW = 4,     /* flat colour sprites blended into palette memory are applied to the CLUTs loaded from it (ps2_gs.c g_ovl) */
       PS2_GS21_MERGE = 8,         /* a TEX0 written again unchanged names the earlier record while their sources agree; a draw that only continues the last one joins it (ps2_gs.c g_vt, g_mg) */
       PS2_GS21_FASTCLUT = 16,     /* palettes decoded once per source (ps2_gs.c g_clutc); an unchanged palette under colour sprites keeps its blob */
       PS2_GS21_QUIET = 32,        /* the GS queue does not time its commands (ps2_gsq.c: only the busy figures of the exit report) */
       PS2_GS21_FASTSCAN = 64,     /* a relayout texture's blocks scanned once per resolution, without a call per block (ps2_gs.c dg_rel_scan2); rebuilt entries found by key; palette-page reach kept per FRAME / SCISSOR */
       PS2_GS21_CMEMO = 128,
       PS2_GS21_IDXTGT = 256,
       PS2_GS21_DISPH = 512,
       PS2_GS21_UPSTART = 1024, PS2_GS21_NATIVE_BATCH = 2048,
       PS2_GS21_CLUT_ON_TARGET = 4096 };   /* 2.2 (SLES55605's HUD palette at 15352 inside its 256x256 glow/shadow buffer): an upload onto a live target also holds its blocks (abs 2), read by CLUT loads only: a CLUT load reads the newest write, as VRAM does */   /* an upload edits a live picture by where its rectangle starts, not its base address (ps2_gs.c) */   /* an upload counts as a write into the displayed picture only inside the DISPLAY height, not ~15 rows (ps2_gs.c) */    /* an index read (T8H / T4HL / T4HH) of a buffer that is a colour target there reads the target, not newer uploads in its pages (ps2_gs.c dg_texsrc) */     /* a rebuilt texture found by the content of its blocks' upload lists (ps2_gs.c g_bh / g_cmemo), with every block newer than the page's last target draw */
/* 2.1 (ORCH): the IOP-side behaviours a game opts into (host-n6 kIop21 table); 0 = 2.0's IOP exactly */
enum { PS2_IOP21_HEAP = 1, PS2_IOP22_ONE_EVENT = 2 };   /* 2.2 ONE_EVENT (SLES55605): one pending IOP event; arming an earlier one drops the later ones (ps2_iopk.c arm) */
uint32_t ps2_iop_get21(void);   /* sceSifAllocIopHeap / sceSifFreeIopHeap as a real heap (ps2_iop.c heap21_*), its block table in IOP RAM */
void ps2_iop_set21(uint32_t flags);
/* 2.2 (CORE-OUGI): the DMAC behaviours a game opts into (host-n6 kDmac22 table); 0 = every transfer ends inside its CHCR write, as before.
 * VIF1_TIME (SLES55605): a VIF1 transfer keeps CHCR.STR set and raises D_STAT.CIS1 after its bus time, 2 EE cycles per quadword moved
 * (tags + data; the DMAC moves one quadword per bus clock, bus = EE / 2). The data still goes to the VIF / GS at the CHCR write (ps2_io.c). */
enum { PS2_DMAC22_VIF1_TIME = 1 };
void ps2_dmac_set22(uint32_t flags);
void ps2_io_dma_event(Ps2Machine* m, int ch);   /* EV_DMA: the timed transfer ends (STR clear, CIS set) */
void ps2_gs_set_gs21(uint32_t flags);
void ps2_gs_native_batch_renderer(int supported);
void ps2_gsq_bt3_wall(Ps2Machine* m, const uint8_t* qw, uint32_t nqw);   /* 2.1 (protocol 4) */
void ps2_gs_bt3_wall_capture(Ps2Machine* m);
void ps2_gs_path3(Ps2Machine* m, const uint8_t* qw, uint32_t nqw);
void ps2_vif1_feed(Ps2Machine* m, const uint32_t* w, uint32_t nwords);
void ps2_vif0_feed(Ps2Machine* m, const uint32_t* w, uint32_t nwords);
void ps2_gs_vsync(Ps2Machine* m);
typedef int (*Ps2GsGpuRead)(void* user, Ps2Machine* m, uint64_t frame_seq, uint8_t* dst, size_t cap);   /* guest readback: the sealed hidden frame frame_seq is taken with ps2_gs_frame_ref; 1 = dst holds the pixels */
typedef int (*Ps2GsGpuPeek)(void* user, uint64_t key, uint64_t min_seq, uint8_t* dst, size_t cap);   /* the newest finished grab of that region; 1 = dst holds it; never waits */
void ps2_gs_set_gpu_read(Ps2GsGpuRead fn, Ps2GsGpuPeek peek, void* user);
int  ps2_gs_has_readback(Ps2Machine* m);
int  ps2_gs_readback(Ps2Machine* m, uint8_t* dst, uint32_t bytes);   /* 1 = the pixels came from the GPU */
void ps2_gs_ram_mask_add(Ps2Machine* m, uint32_t guest_addr, uint32_t bytes);
const uint64_t* ps2_gs_ram_mask(Ps2Machine* m);   /* nimbushost_ps2_digest.h */
const uint32_t* ps2_gs_display(Ps2Machine* m, uint32_t* w, uint32_t* h);   /* interim software display (RGBA8) */

#ifdef __cplusplus
}
#endif

// Copyright (c) 2026 The Nimbus Project. All rights reserved.
/* gcopt_rt.h - helpers for code rewritten by gc-opt (~/gc-port-kit/gc-opt). Generated into the tree; do not edit.
 *
 * cp-run (gc-opt README "cp-run"): a run of lfs/stfs word copies is replaced, behind a precondition, by the same
 * mem_read32/mem_write32 calls without the f32 -> f64 -> f32 round trip and the per-instruction FP-available
 * checks. gcopt_ram_span() is that precondition's memory part: [ea, ea + span) lies wholly inside main RAM
 * through the 0x80000000 or the 0xC0000000 mirror, where the header's accessors take their plain RAM path
 * (no MMIO hook, no slow path, no exception, no MSR change). The same test as sagas_cp44 (tree-cg15 sagas_dc.h).
 */
#ifndef GCOPT_RT_H
#define GCOPT_RT_H
#ifndef GCOPT_RAM_SIZE
#define GCOPT_RAM_SIZE 0x01800000u   /* GameCube main RAM: 24 MiB */
#endif
static inline __attribute__((always_inline)) int gcopt_ram_span(u32 ea, u32 span) {
    return (u32)((ea & 0xBFFFFFFFu) - 0x80000000u) <= GCOPT_RAM_SIZE - span;
}
/* difftest reach probe: the gc-opt pipeline compiles the difftest objects with -DGCOPT_PROBE_DT, so every taken
   fast path counts into the harness's dt_probe_hits (summary.json stats.probe_runs: DST runs that took one).
   The counter is not part of the compared state. Never defined in a core build. */
#ifdef GCOPT_PROBE_DT
extern unsigned long dt_probe_hits;
#define GCOPT_PROBE() ((void)dt_probe_hits++)
#else
#define GCOPT_PROBE() ((void)0)
#endif
#endif

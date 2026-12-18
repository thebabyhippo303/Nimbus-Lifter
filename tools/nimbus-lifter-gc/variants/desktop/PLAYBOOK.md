# Port playbook

One pass through these phases per game. Every phase ends in a **gate**: do not start the next phase until it holds.
Paths: `S=~/sagas-gpu-test/sagas-standalone` (host), `L=~/sagas-gpu-test/llvm-core-20261022` (core build),
`CG=~/sagas-gpu-test/core-opt-20261021/tools/cg`, `X=<experiments dir>` (trees + headers), `G=<GXRuntime>`.
For a new game, make per-game copies of S, L and X (e.g. `~/ports/<GAMEID>/{host,core,trees}`) and keep the generic
code shared; see COMPONENTS.md for which files are which.

## Working rules (agreed with the user)
- **The release pipeline (PGO training + CSPGO + BOLT) runs once per core**, only after every lead is exhausted and
  folded into that core's tree. Test cores built with an existing profile (no training, no BOLT) and game runs on
  existing cores are fine for validation; say when you build one and why.
- **Exactness is the contract.** Any change to guest-visible behaviour (registers incl. CR/XER/FPSCR/ps1, RAM and MMIO
  order, exceptions, exits, downcount accounting) needs an exact fallback. Timing-only differences are named explicitly.
- **Verify every change**: production difftest (2 seeds x 2000 cases) for generated-C changes; one independent
  adversarial verifier for anything difftest cannot reach (fast paths behind preconditions, runtime/bridge changes).
  Both reverb verifiers and the direct-link verifier found real bugs that difftest passed.
- Measure CPU-thread **instructions** for A/B (stable); cycles swing with P/E-core placement. Final speed claims need a
  quiet-machine uncapped A/B against the previous core and Dolphin.
- Heavy jobs (builds, links, perf recordings, game runs) under `flock ~/.claude/jobs/<job>/tmp/heavy.lock` and
  `systemd-run --user --scope -p MemoryMax=...` (15 GB machine). Never launch with `nohup ... &` from a tool call: run
  it as a tracked background task; make scripts executable before relying on them.
- Agents work on copies, never on the live trees/sources (an agent once patched live sources through a symlinked copy).

## Phase 0 - Intake
1. Disc image: game ID, region, FST listing (file types tell you the asset formats; see gxtex `disc.py`).
2. `main.dol` (+ RELs if any). Symbol map if a decomp/naming project exists; otherwise DolRecomp still works unnamed.
3. SDK fingerprint: OS version strings in the DOL, the 0xC00 syscall handler words (Sagas: 7 instructions, no nops;
   other SDKs have 9 with two nops), AX vs other DSP ucode, GX revision.
4. Fill in GAME_PROFILE.template.md.
**Gate:** profile sheet filled; disc + DOL hashes recorded.

## Phase 1 - Recompile
`nimbus core ID plain [O1|O2]` does the whole phase from the DOL alone (no symbol map needed):
`funcscan` function boundaries (Sagas: 99.9% recall / 99.7% precision vs its real map) -> DolRecomp `hy_emit`
per-function C (container, via luna-run) -> `plain_core.py` core with the Nimbus Host ABI and the game-agnostic
runtime (`runtime/nimbus-cpu`) -> `games/ID/core/plain-o1/core.so`. Try it headless at once:
`gc-run --core ... --disc ... --headless --seconds 60 -v` with `GC_TRACE_DVD=1` (files read = how far it got).
Budokai 2 (GZ3E70) reaches a battle and Budokai 1 (GD7E70) its title this way, unmodified, 2026-10-22.
Later cores move to build.py (`--mode plain`, then the code generator passes).
**Gate:** the core links with the host ABI exports; headless boot reads the title files without `no native code at`.

## Rule: harvest every hand optimization into the Static Optimizer
The optimizer is the toolkit's memory: each game we hand-tune should make the next game faster out of the box.
After a hand fold passes its gate and shows a measured gain, before moving on:
1. Write it as a gcopt idiom (`gcopt/idioms/<name>.py`): a pattern that finds the sites in a DolRecomp tree, the
   transform, and the exactness gate it needs (difftest, exhaustive proof, or "verifier" with the reason).
2. Register it with its origin (game, fold, date) and the gain measured there (CPU-thread instructions A/B).
3. Add a selftest case from the game where it was found (`gcopt selftest`).
4. Run `nimbus optimize <fixture> scan` on the Budokai fixtures: how often does it apply elsewhere?
Correctness lessons count too: a bug class found by hand becomes an audit check (example: lazy FPU switching,
LESSONS.md - every hybrid C write/read of ctx->fpr needs hy_fp_claim).
Measure new-game value on the fixtures: plain core (`nimbus core ID plain`) vs plain + all idioms, headless A/B.

## Phase 2 - Host bring-up (boot to title, then gameplay)
The host emulates the hardware generically. Per game you usually only need:
- idle-loop skip: the OS idle loop PC in SelectThread and its SDA offset (`SAGAS_IDLE_PC`; Sagas 0x8016F394, -0x70D0);
- DSP: AX HLE covers AX games; other ucodes need work (check Phase 0);
- quirks: watch `SAGAS_TRACE_*` (DI, SI, VI, AI, DSP, IRQ, ...), `[host] unimplemented instruction`, `no native code at`.
Memory cards: pre-format new cards; in-game Format must work. Save states work; hybrid fibers block mid-call saves
(the host drains them).
**Gate:** cold boot -> title -> menus -> gameplay with input; memory card save/load; no unimplemented-instruction logs.

## Phase 3 - Renderer bring-up
GXRuntime handles GX generically. Compare screenshots with Dolphin at fixed scenes (`play.py LABEL SECONDS --shots`).
Typical work: missing GX features, EFB copies, palette formats, texture flashes, render-target formats.
**Gate:** identical-looking key scenes vs Dolphin; LIVE.json shows no `failed`/GX errors.

## Phase 4 - Baseline and harness
- A scripted input string that reaches a representative gameplay scene (Sagas: `32:START,37:A,41:A,45:A,49:A,
  56:START,58:A,60:START,62:A` -> Arrival scene by ~70 s emulated).
- HUD shows the core label (`SAGAS_HUD_CORE`), FPS, speed, max headroom, per-thread load.
- Dolphin reference on the same scene (quiet machine, uncapped, 2 runs).
- Tools: `cpu_ev.sh LABEL` (CPU-thread task-clock/cycles/instructions/iTLB/icache over emulated 70-88 s),
  `thread_iev.sh` (per-thread instructions), `validate_core.sh MODULE TAG` (screenshots + dispatcher histogram +
  CPU-thread profile), `SAGAS_MMIO_HIST=1` (slow-path memory traffic by region/address), `SAGAS_DISPATCH_HIST=1`.
Nimbus commands: `nimbus bench ID CORE 2` (uncapped gameplay %, vs DOLPHIN_REF_PCT, contamination check),
`nimbus ab ID A B` (instruction/cycle A/B), `nimbus profile-suite ID CORE` (full Nimbus Profiler report).
**Gate:** reproducible numbers (two runs agree on instructions within ~1%).

## Phase 5 - Matched C (when a decomp exists)
Byte-exact decompiled functions run natively as `hy_*` replacements through the bridge (fiber per guest thread, direct
calls both ways). Adapt them with tweak.py ("store D"); quarantine any that fail.
**Gate:** difftest of every replacement vs generated code; boot + gameplay with assertions=0.

## Phase 6 - Code generator passes (tools/cg)
Run the standard pipeline on the generated tree: regalloc, CR0, NI-aware FP fast paths, leaf inlining (kind=gen /
kind=repl with the core's live replacement table, core_repl.py), direct calls, loop budget, gather-pipe batching,
call protocol, FPSCR dead-flag pass (fix fpscr_pass.py's known bugs before reuse; see LESSONS).
**Gate:** production difftest (seeds 101/202 x 2000, both FP modes) passes for every changed function; unity batches
compile (syntax-check all batches: helper-name collisions happen when hand-written files share a batch).

## Phase 7 - Lead loop (repeat until leads are exhausted)
1. Profile on a test core: `nimbus profile-suite ID test` -> games/ID/profiles/<stamp>/REPORT.md (dispatcher reasons,
   slow-path memory, bottleneck thread, hot functions by name, already-folded functions marked). Also run the Nimbus
   Static Optimizer analyzers on a fresh tree before hand work.
2. Classify leads (most valuable first, from Sagas):
   - **dispatcher round trips** that should be direct: always-cold inline gates, unwinds from exceptions (`sc`),
     bridge token returns. Read the top dispatcher entries and ask why each one leaves native code.
   - **build/header gaps**: code not compiled with the fast header (follow every include), slow memory hooks.
   - **hot guest functions**: exact hand fast paths with a fallback (Nimbus/Opus style), translator re-translation.
   - **SDK idioms**: PPCSync, GX loaders, copies (lfs/stfs pairs), RenderState-style no-op calls.
3. Implement each with an exact fallback; difftest; adversarial verifier where difftest cannot reach.
4. Fold into the core's tree; log it in `<tree>/CONTENTS.md` with evidence.
5. Rebuild the test core (`buildt.sh`-style: existing profile, no training) and re-profile.
Stop when every remaining lead is under ~1% and needs disproportionate risk, or is measured as a dead end.
**Gate:** user agrees the leads are exhausted.

## Phase 8 - Release core (once)
All stages: `nimbus release ID <stage>` (tools/nimbus-release/release.sh; reads game.env; logs to <core>-release.log).
1. `gen` - instrumented build (fresh out dir).
2. Training: the user plays (`nimbus train ID`, as long and varied as possible; also dumps textures) and
   `nimbus release ID train 4` adds scripted runs. `merge` -> merged-pgo (plus EXTRA_PROFILES: older play of unchanged code).
3. `cs` (CSPGO build), train again (`nimbus train ID cs` and/or `release ID train 4`), `merge-cs`.
4. `final` (O2 and O3, --split), `ab` (picks the winner by cycles, logs instructions too).
5. `bolt play` - BOLT recorded while the user plays the winner (or `bolt` for a scripted recording).
6. `smoke <core>` - boot to gameplay, assertions=0, no GX errors; then the quiet A/B vs the previous core and Dolphin
   (`nimbus ab ID release <new core>`, uncapped runs for the headline number).
**Gate:** smoke passes and the A/B beats the previous core.

## Phase 9 - Renderer PGO
`renderer_pgo.sh gen`, train (scripted runs), `renderer_pgo.sh use` (allow `coverage-mismatch` for edited files).
**Gate:** per-thread instruction A/B vs the default renderer; screenshots identical.

## Phase 10 - Release
One-file `.run` (bootstrap + payload + menu), version label in the HUD, upload to Drive (`rclone`, remote `gdrive`).
**Gate:** cold-boot test on a clean profile; release notes with measured numbers.

## Phase 11 - Extras
Textures: runtime dump (`SAGAS_TEX_DUMP=<dir>`) + static extraction (`python3 -m gxtex extract --iso ISO --game ID`),
upscale offline, load through the replacement path (same file names).

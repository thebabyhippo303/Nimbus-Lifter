# Nimbus Port Kit

How we turned Dragon Ball Z: Sagas (GZEE70) into a native Linux program that runs several times faster than
Dolphin, packaged so the next games (Budokai 1/2/3, Spider-Man 2, ...) start from the finished pipeline instead of
from zero. Written 2026-10-22 from the C15 (Sagas) work.

Start with **PLAYBOOK.md** (the workflow, phase by phase, with commands and gates). **LESSONS.md** is what we learned
the hard way. **COMPONENTS.md** says where every piece lives and what is generic vs game-specific.
**GAME_PROFILE.template.md** is the per-game sheet to fill in.

## The architecture (C15)

```
 disc image (.iso)                                    game data stays on disc; host streams it (DI)
     |
 main.dol + linker map --DolRecomp (hy_emit)--> generated C: one func_XXXXXXXX per guest function   [per game, automatic]
     |                                   |
     |                       tools/cg code generator: regalloc, CR0/FP fast paths, leaf inlining,
     |                       direct calls, loop budget, gather-pipe batching, call protocol           [generic, re-run per game]
     |
 decompilation (optional, per game) -> matched C (byte-exact functions) -> "store D" tweaked C -> hy_* replacements
     |                                   bridge: fibers per guest thread, direct-linked calls,
     |                                   matched C <-> generated C in place                          [generic runtime]
     v
 LLVM core (build.py): Clang 20, fast header (fastmem asm-goto loads/stores, inline FP/psq), ThinLTO,
 PGO (instrumented play + scripted runs), CSPGO, BOLT, 2 MiB code pages   ->  GZEE70.so          [generic build, per-game inputs]
     |
 standalone host (sagas-host): Gekko hardware in C - PI/VI/DI/EXI/SI/AI/DSP(AX HLE)/ARAM, fastmem RAM mapping,
 fiber scheduler (strands), event timing, idle skip, save states, input, HUD hooks                 [generic + a few per-game constants]
     |
 GXRuntime renderer (libsagas_live_graphics.so): gather pipe -> GX command parser (GX thread) -> draw plans
 -> WebGPU/Dawn (Vulkan/GL) on the GPU thread; texture dump/replacement; PGO build                 [generic]
     |
 one-file release (.run): bootstrap + compressed payload + menu                                     [generic packaging, per-game assets]
```

Threads at run time: **CPU thread** (guest code; the speed limit), **GX thread** (parses the FIFO), **GPU thread**
(WebGPU submission), decode thread, audio. Optimise the CPU thread first: it is the bottleneck by about 2x.

## Results to beat (Sagas, Intel Core Ultra 7 155H)
- Compare by real uncapped GAME FPS from the same save state (nimbus-bench/uncapped.sh), not speed% or headroom
  estimates: Dolphin lets emulated time run while it waits on its GPU, so its speed% overstates frames at high res.
- Dolphin 2609a (OpenGL, Arrival, uncapped): 1x ~220-300 fps, 5x ~87 fps. C15B: 1x ~185 fps, 5x ~98 fps (GX-thread bound).
- C14SB (Sagas, previous release core): ~685% ceiling estimate (CPU thread 14.6% per emulated second).
- C15 test core: 25% fewer CPU-thread instructions than C14SB (32.4G -> 24.2G per scripted span) before its own PGO/BOLT.

## Quick map
| What | Where |
|---|---|
| Host (hardware emulation, launcher, HUD hooks) | `~/sagas-gpu-test/sagas-standalone/` (`host.c`, `build.sh`, `run.sh`, `play.py`) |
| Renderer | `~/sagas-gpu-test/native-runtime-wrapper-20261020/vendor/GXRuntime/` |
| LLVM core build | `~/sagas-gpu-test/llvm-core-20261022/` (`build.py`, `PLAN.json`, `sources/`) |
| Code generator + difftest | `~/sagas-gpu-test/core-opt-20261021/tools/cg/` (difftest production copy: `$X/cgwp/callproto/difftest`) |
| Generated-C trees | `X=~/agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021` (`tree-cg15/`, headers `inc-opt9/`) |
| DolRecomp | `~/sagas-gpu-test/moderngekko-native-20261020/dolrecomp-current/` |
| Decomp repo (matched C) | `~/agentlab/luna-01-disk/workspace/dbzsagas/repo/src/` |
| Texture tools | renderer `SAGAS_TEX_DUMP`, `~/sagas-textures/` (`gxtex` package, `pack_and_upload.sh`) |
| Design notes / reports | `~/sagas-gpu-test/core-opt-20261021/tools/cg/notes/` |

# Components: where they live, generic vs per-game

G = generic (reuse as is), P = per-game input or small per-game edits, S = Sagas-only (replace per game).

## Upstream (code generation)
| Component | Path | Kind | Notes |
|---|---|---|---|
| DolRecomp (`hy_emit`) | `~/sagas-gpu-test/moderngekko-native-20261020/dolrecomp-current/` | G | DOL/REL -> C or LLVM; writes RUN.json with input/output hashes |
| Generated tree | `$X/tree-cgNN/{funcs,unity}` | P | one `func_XXXXXXXX.c` per guest function, unity batches for the build |
| Code generator | `~/sagas-gpu-test/core-opt-20261021/tools/cg/` | G | regalloc.py, ir.py, inline.py (+core_repl.py), region_merge.py, loopbudget.py, gpbatch.py, fpfast.py, callproto.py, dcmerge.py, directlink_transform.py, strands_patch.py |
| Fast header | `$X/inc-opt9/cpu/cpu.h` | G | fastmem asm-goto loads/stores, inline psq/GQR, FP helpers; layout identical to DolRecomp's cpu.h |
| Tree runtime header | `tree-cg15/funcs/sagas_dc.h`, `sagas_dc_leaf.c` | G (names say sagas) | direct calls, inline gates, cg_* FP fast paths, RenderState no-op (S: address 0x80240FFC), Matrix copy (S), PPCSync hook |
| Difftest | `$X/cgwp/callproto/difftest/difftest.py` | G | production harness: --real-callees --dispatcher-model, fastmem adapter, seeds 101/202 x 2000 |
| Decomp repo | `~/agentlab/luna-01-disk/workspace/dbzsagas/repo/src/` | S | byte-exact matched C (per game project) |
| Matched-C adaptation | tweak.py ("store D"), `llvm-core-20261022/sources/deps/*` | P | 5935 replacements for Sagas |

## Core build
| Component | Path | Kind | Notes |
|---|---|---|---|
| build.py | `~/sagas-gpu-test/llvm-core-20261022/build.py` | G | stages native/batches/link; modes generate/csgen/use/plain; --fast-header (follows every include), --split, --cflags=..., ThinLTO cache |
| PLAN.json | same dir | P | jobs (160 native, 307 batches), include dirs, replacement set |
| Bridge | `sources/deps/92238f76c2f6/bridge_fcontext.c`, `hy_rt.{c,h}` | G | fibers per guest thread (strands), call_hook/run_to_token, direct-link (sagas_hy_direct_run) |
| Release pipeline | `$S/c15_pipeline.sh`, `~/.claude/jobs/15e6df6a/tmp/c15stage.sh`, `$S/train_c15.sh` | G (paths per core) | gen -> train -> merge -> csgen -> train -> O2/O3 -> A/B -> BOLT |

## Host
| Component | Path | Kind | Notes |
|---|---|---|---|
| sagas-host | `~/sagas-gpu-test/sagas-standalone/host.c` (2.8k lines) | G + few P | PI/VI/DI/EXI/SI/AI/DSP+AX HLE/ARAM, fastmem mapping (memfd at 0/0x80000000/0xC0000000 + VMEM 0x7E000000), events, idle skip, save states, strands service, jemalloc, hugetext/hugeram, thread placement, PPCSync HLE |
| Per-game bits in host.c | `idle_pc/idle_sda` (`SAGAS_IDLE_PC`), `apply_unlocks` (level table), `pad_watch` (pad object) | S | move into a per-game file when porting |
| Launch | `run.sh` (SAGAS_MODULE, SAGAS_HOST_BIN), `play.py` (screenshots, scripted input, SAGAS_GX_LIB) | G | |
| Env knobs | `SAGAS_*` (affinity, budget, fastmem, hugetext, strands, traces, histograms, HLE switches) | G | grep `getenv("SAGAS_` in host.c |

## Renderer (GXRuntime)
| Component | Path | Kind | Notes |
|---|---|---|---|
| Live renderer | `$G/out/sagas-linux-all-backends/native/sagas/libsagas_live_graphics.so` | G | GX thread parser, draw plans, WebGPU (Dawn) GPU thread |
| PGO renderer | `$G/out/pgo/...` via `$S/renderer_pgo.sh gen|use` | G | ~22% GPU-thread, ~11% GX-thread time saved |
| Texture dump | `graphics/aurora/lib/gfx/gxcore_draw.cpp` `sagas_texture_dump`, env `SAGAS_TEX_DUMP` | G | Dolphin-style names; skips per-frame (movie) buffers |
| Texture replacement | `graphics/aurora/lib/gfx/texture_replacement.cpp` | G | loads by the same names (to wire into the Sagas draw path) |

## Tools
| Tool | Path | Use |
|---|---|---|
| cpu_ev.sh / thread_iev.sh | `$S/` | CPU-thread counters / per-thread instructions over a fixed emulated span |
| validate_core.sh | `$S/` | screenshots + dispatcher histogram + CPU profile for a core |
| SAGAS_DISPATCH_HIST / SAGAS_MMIO_HIST | host env | why code leaves native; slow-path memory traffic |
| gxtex | `~/sagas-textures/gxtex/` | static texture extraction (generic library + per-game archive plugin) |
| rclone | `~/.local/bin/rclone`, remote `gdrive` (drive.file scope) | Drive uploads |
| Muse MCP | `~/agentlab/mcp/muse_mcp.py` | delegate long tasks to Muse (work on copies) |

## Nimbus Cheats (`~/nimbus/runtime/nimbus-cheats`)
Action Replay codes (encrypted or decrypted) for any game on Nimbus Host: F1 menu -> Cheats (master switch off =
vanilla, per-cheat toggles, add/edit/delete, live status), list in `user/cheats/<GAMEID>.ini` (Dolphin-style
sections), applied once per video field. `nimbus cheats ID check` decrypts and validates a list offline. Data
codes work; program-code patches are detected and skipped (recompiled code does not run from RAM). See its README.

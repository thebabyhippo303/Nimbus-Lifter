# Nimbus Static Optimizer (gc-opt, package `gcopt`)

Source-to-source optimizer for recompiled GameCube cores (DolRecomp per-function C trees). It is the toolkit's
memory: every optimization proven by hand on one game becomes an idiom here, so the next game starts faster.
Rule (PLAYBOOK "harvest every hand optimization"): an idiom records its origin game, its exactness argument and
its measured gain; it gets a selftest case.

```
python3 -m gcopt scan     --tree TREE [--io-sites LOG]            # dry run: what each idiom would change
python3 -m gcopt run      --tree TREE --out OUT [--idioms a,b] [--io-sites LOG] [--difftest]
python3 -m gcopt selftest [--exhaustive]                         # regression checks (6 cases)
python3 -m gcopt idioms                                          # registry with signature / transform / exactness
nimbus optimize ID scan|run|selftest                             # the same through the nimbus CLI (game.env TREE)
```
`TREE` is a directory with `funcs/func_XXXXXXXX.c` (hy_emit `generated/` or a hybrid tree). Off-Sagas trees: set
`GCOPT_CPU_HEADER` / `GCOPT_COMPILE_INCLUDES` to the generic runtime (`~/nimbus/runtime/nimbus-cpu[/fast]`) for the
compile check. `run` copies the tree (with its `generated.h`), applies the idioms, reverts any file that does not
compile, optionally gates with the Sagas difftest, and writes `GCOPT_REPORT.md`.

## Idioms

| Idiom | Origin | What | Exactness | Measured |
|---|---|---|---|---|
| `inline-kind` | Sagas C15 (DrawGeometry GXSetArray) | retag cg-inline sites whose kind disagrees with the replacement table | difftest model | Sagas: 25.6M+25.6M dispatcher entries / 90 s removed |
| `sc-hle` | Sagas C15 (PPCSync) | `sc` system calls -> host HLE hook (`sagas_sc_hle`) | host verifies the handler | Sagas: 2.57M exceptions / 90 s; Budokai 2: ~0% (not hot) |
| `cp-run` | Sagas C15 (Matrix__Copy4x4) | lfs/stfs word-copy runs without the f32 round trip | exhaustive 2^32 proof | Budokai 2: ~0% (not hot) |
| `fp-inline` | Sagas C15 "FPSCR pass" | inline fcmp/fdivs/frsp/fsub fast paths + dead FPSCR[FPCC] writes | per-op bit-exact construction; Sagas difftest 1,323 functions | Budokai 2: ~0% (956 functions rewritten; FP compares not hot) |
| `mmio-io` | Budokai 2 (new-game fastmem) | profile-guided `_io` accessors in functions that fault on hardware registers | same slow accessor the fault handler emulates | Budokai 2 fast core: 715k -> 38 faults / 70 s, -0.5% instructions, -1.4% cycles |

## New games: measured ladder (Budokai 2, headless, exactly 60 s of emulated time, 5 rounds)
`nimbus-bench/headless_ab.sh` runs each core uncapped to `--emu-seconds 60` and counts the whole run, so the guest
workload is fixed and instruction counts do not depend on machine load (an earlier capped-wall method also counted the
host's pacing loop and was starved by a concurrent build; its numbers are superseded).

| Core | Instructions | Cycles |
|---|---|---|
| plain (DOL -> funcscan -> hy_emit -> O2) | 215.3G | 50.8G |
| + sc-hle, cp-run | -0.0% | +0.1% |
| fast header (C15 architecture) | -37.5% | -23.1% |
| fast + mmio-io | -38.0% | -24.5% |
| fast + mmio-io + fp-inline | -37.9% | -24.6% |
| fast + mmio-io + Nimbus Codegen regalloc (tools/cg/regalloc.py, unchanged) | -41.8% (125.3G) | -31.5% |

Correctness: the fast + all-idioms core reads the identical disc-file sequence (61 reads, same offsets and emulated
times) as the plain core over the same 60 s scripted run.

Regalloc on a new game: run `tools/cg/regalloc.py SRC/funcs DST/funcs` and append `tools/cg/cg_fp.h` to the tree's
generated.h (it is normally appended to Sagas' sagas_dc.h); build with `plain_core.py --fast`. Budokai 2: 7,379
functions allocated in 82 s, identical disc-read sequence, -6.9% instructions / -9.8% cycles on top of fast+mmio-io.

Next generic passes to harvest from C15: the rest of the Nimbus Codegen pipeline (inline, callproto, loopbudget,
region_merge; they need the DC call runtime, sagas_dc.h), then the PGO -> CSPGO -> BOLT pipeline (`nimbus release`).
(Inline fadds/fmuls/fsubs fast paths are not a candidate: measured 7% slower than the out-of-line copies on Sagas.)

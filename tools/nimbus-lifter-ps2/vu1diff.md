# vu1diff.c / vu1diff.sh: compare recorded VU1 inputs

## Why it exists

The Infinite World native VU1 work (Nimbus 1.8) needed the generated programs
compared with the exact interpreter model on the **same recorded inputs**.
Naruto Ultimate Ninja 5 (2.2) added the opt-in JR/JALR target stream so missing
dynamic targets could be collected in one model replay (`vu1diff.c:2`, `:24`;
`TTT/PS2_1_8/Fable_Orchestrator_1.8.MD:229`).

This is the existing checker's actual comparison contract, not a claim of
strict bit equality for every VU field. See the
[exactness playbook](../../NIMBUS-PS2-RESEARCH/tools/VU1-EXACTNESS-PLAYBOOK.md).

## What it does

The C program links the chosen lift's `vu1_native.c` and `vu1n_*.c` with runtime
headers/model. It reads the `NVU1REC1` file produced before VU1 invocations by
`NIMBUS_PS2_VU1_RECORD` (`runtime/nimbus-ps2-hle/src/ps2_vu1.c:118`). Each record
holds start, TOPS, ITOPS, `sizeof(Vu1)`, full Vu1 input, 16 KB micro memory and
16 KB data memory. A start of 0xffffffff resumes at the saved PC.

For each input, it runs the model, restores the same input memory/state and
runs the native table. On x86-64 the native call gets round-toward-zero with
FTZ/DAZ, then the previous MXCSR is restored. On arm64 (2.4) it gets the same
worker mode as `ps2_gsq.c` `fp_ftz` (FPCR FZ + round toward zero), then the
previous FPCR is restored.

Android device run (2.4, OPUS; YYH `--fast` set on the RP5): build with the NDK
and copy the checker out instead of running it, then run it on the device:

```sh
VU1DIFF_CC=$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android29-clang \
VU1DIFF_OUT=/tmp/vu1diff-a64 NIMBUS_TREE=TREE vu1diff.sh LIFTDIR -
adb push /tmp/vu1diff-a64 RECORD /data/local/tmp/   # then: adb shell /data/local/tmp/vu1diff-a64 /data/local/tmp/RECORD 40000
```

On 2026-11-28 the SLPS25499 y13 (reference) and y14 (`--fast`) lifts gave the
same counts on the RP5 as on x86-64 (15,000 runs, 6 differ, vf 1333, dmem 6).

The comparison (`:110`–`:135`) collects:

| Field / summary counter | Check |
|---|---|
| `kicks` | XGKICK **address sequence** and count, buffered up to 4,096 addresses per side. The cycle argument and memory-at-kick snapshots are not compared. |
| `vi` | vi1..vi15 exactly; the first differing integer register per run is reported. |
| `pc` | Final PC exactly. |
| `vf` | vf1..vf31.xyzw with `feq`; the first failing component per run increments this counter. |
| `dmem` | All final 16 KB words. Raw-identical words pass. Others are classified by the reference bits: non-normal-float-like words are HARD; normal-float-like words use `feq`. This is a bit-pattern heuristic, not a typed map of integer stores. |

`feq` accepts identical raw bits first. Otherwise NaNs fail, and ordinary
values pass if absolute error <= 1e-4 **or** error <= 2e-5 × (abs(model) +
abs(native)) (`:57`). This is not bit equality even when all counters are zero.
ACC, Q/P/I/R, MAC/STATUS/CLIP and the full pipeline/interlock state are not
separately compared by the end-state checks.

The checker prints a native-table header, selected hard-difference detail and:

```text
vu1diff: RUNS runs, BAD differ (kicks K, vi I, pc P, vf F, dmem D), MISS no program
```

### The 2.2 JR target opt-in and the “20-trap” guard

`VU1DIFF_JR_TARGETS=1` sets `g_jrt` (source checks the first character is `1`).
During the **model** loop, every executed JR/JALR prints this to stderr:

```text
JRT SOURCE_PC TARGET_PC
```

Both are hexadecimal **pair PCs**, already masked to 0x7ff. Do not divide JRT
targets by 8. The ordinary runtime message “VU1 jump outside the compiled
program” instead reports a **byte PC**, which must be divided by 8. Use
[vu1jrscan.sh](vu1jrscan.md) to aggregate JRT targets into an audited dump list.

Without this opt-in, the native-trap branch does `bad++` and breaks if
`bad > 20`. Thus an all-trap file stops on its **21st** counted failure, not
its twentieth. Prior hard failures also contribute to bad. This guard is
only in the `r == 1` branch; ordinary hard mismatches do not take that early
break. With JR-target logging enabled the guard is bypassed, letting the
model scan continue despite native traps (`:42`, `:73`, `:108`). Each model
invocation still has a 4,000,000-pair loop bound (`:33`).

## How to use it

Examples are **unexecuted**; compilation and record replay belong on a
separately authorized build machine. The record/lift/temp products stay
outside the source tree.

```sh
bash "$TREE/MASTER-TOOL-MIRROR/tools/ps2recomp/vu1diff.sh" "$LIFT" "$RECORD" 8000 1
VU1DIFF_JR_TARGETS=1 bash "$TREE/MASTER-TOOL-MIRROR/tools/ps2recomp/vu1diff.sh" \
  "$LIFT" "$RECORD" 8000 0
```

Wrapper arguments: `LIFTDIR RECORD [max_runs] [verbose]`. Its max defaults to
100,000 and verbose to 0. Standalone binary arguments are the same except
LIFTDIR is linked in at build time; standalone max defaults to 1,000,000.
Verbose is an integer interpreted as zero/nonzero. Missing standalone record
argument prints usage and returns 2. There is no help/dry-run interface.

The legacy shell wrapper (`vu1diff.sh:4`–`:13`):

- Hard-codes source root as `~/nimbus`; `TREE` in the example only locates the
  script. It does **not** override that internal root. Use the intended tree
  at that location or a separately prepared/authorized wrapper for another
  snapshot; [vu1jrscan.sh](vu1jrscan.md) supports `NIMBUS_TREE` for its own build.
- Reads `runtime/nimbus-cpu-ps2/determinism.flags`, uses fixed `clang-20`,
  `-std=gnu11 -O1 -g -w`, runtime/lift include paths and model ID `"diff"`.
- Compiles dispatcher/checker, then `vu1n_*.c` with up to 16 parallel jobs;
  links with `-lm` into `${TMPDIR:-/tmp}/vu1diff.PID` and replays the record.
- Removes that temporary directory after a successful replay. Because it uses
  `set -e`, a nonzero build/replay exits before the written cleanup/rc capture,
  normally leaving artifacts. Cleanup is not installed as an EXIT trap.
- Expands include/flag strings through the shell; it is not a general
  space-safe argv builder. No `CC` or source-root override is implemented.

Keep the real checker exit status when redirecting/piping output. Strip lines
containing `relay_key` before showing/copying logs. Neither this C checker nor
the wrapper provides that filter itself.

## Things to know

**Exit status alone is insufficient** (`vu1diff.c:107`, `:124`, `:135`, `:136`):

- Return 1 means counted BAD > 0, not necessarily all possible differences.
- A native return 3 increments MISS and skips further comparison for that run;
  MISS does not make the final exit nonzero.
- Floats-only vf/normal-float dmem differences can increment category counters
  without incrementing BAD. A kick-address mismatch with equal kick counts
  also lacks the `hard` condition unless another hard difference occurs.
- Return 0 therefore does not establish zero misses, zero category counters,
  identical kicks, or strict VU equality. Inspect the **entire** summary and
  require representative nonzero run counts. A stronger full-state/ordered-
  kick proof needs additional explicit comparison; it is not supplied here.
- Return 2 covers explicit usage/open/magic/Vu1-size/allocation errors.
  Short trailing reads simply leave the loop, so a truncated or header-only
  file can produce a normal summary rather than an input-error status.
- Detailed hard-difference lines normally stop after the first 25 counted
  failures unless verbose is nonzero. Native-trap lines follow their own
  early-stop rule above. Category totals can overlap; do not sum them as
  distinct failing runs.
- No semantic assertion is made from the table header's printed ABI/counts;
  source/header compatibility and record provenance still matter. Same-PC
  programs may have different images. The “best” diagnostic is raw coverage,
  not proof that an arbitrary partially matching program should execute.
- JRT output is model-observed coverage of sampled invocations only. An empty
  list can mean the record never reached the jumping fight programs. The
  scanner intentionally continues past checker failures; inspect its replay
  summary before claiming a complete scan.
- Native==model on those inputs cannot prove correct inputs, hardware-model
  semantics, primitive assembly, pixels or launcher behavior. UN5 retained
  broken extra layers after the reported 8,000-run VU1 comparison.

## VU0 mode (2.4)

Added by OPUS for Yu Yu Hakusho Forever (SLPS25499) at CARBON's request (radio #271/#277: the owner wants VU0 checked as well as VU1),
in place rather than as a copy. `vu1diff.sh --vu0 LIFTDIR RECORD [max] [verbose]` links the lift's VU0 table (`vu0_native.c`,
`vu0n_*.c`) and replays a `NIMBUS_PS2_VU0_RECORD` file (`runtime/nimbus-ps2-hle/src/ps2_vu1.c`, dev builds only; magic `NVU0REC1`;
per run: start, sizeof(Vu1), 0, 0, the Vu1 state `ps2_vu0_micro` prepared, VU0 micro memory 4 KB, VU0 data memory 4 KB). The record
magic selects the path; VU1 records behave exactly as before.

- The model addresses VU1 memory, so the 4 KB VU0 images are mirrored four times into it (the generator's own `--vu0` method). A model
  write outside the first copy (past VU0's 0xFF quadword wrap) is reported and the run left out.
- The native side runs on the real VU0 mapping, in the EE thread's floating-point mode, or with `VU1DIFF_VU0_FP=gs` in the VU1
  worker's (toward zero, FTZ, DAZ).
- Unlike the VU1 path it also counts runs that differ only in low bits ("differ only in low bits"); a differing run is one beyond the
  float tolerance or with any integer, pc or data difference.
- `NIMBUS_TREE` overrides the source root (default `~/nimbus`, as before).

First result (2026-11-28, YYH lift y8, 20,000 fight runs): 0 differing runs in both modes; low-bit differences in 79 % of runs in the
EE thread's mode and 6 % in the VU mode. Hence the opt-in `kVu024` host row (`ps2_vu0_set_fp`) that runs YYH's VU0 programs in the
VU mode.

## Status

documented from reading the source on 2026-11-14; the tool was not run.


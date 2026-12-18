# vu1pairtrace.py: find the first differing VU1 pair snapshot

## Why it exists

Naruto Ultimate Ninja 5 (Nimbus 2.2, SLES-55605) taught this tool. End-of-run
`vu1diff` differences did not identify the hair bug: a pair-by-pair trace showed
where a changed register first appeared. UN5's recorded starts had become
labels inside other programs, changing flag timing and later loop counts.

This tool makes that diagnostic method repeatable across games. It does not
change a generator, runtime, gate or shared checker. It reads the current
`vu1diff.c` when invoked, rather than shipping a stale fork of ORCH's checker.

## What it does

Live mode, only on an authorized build machine:

1. Read a stable snapshot of `TREE/MASTER-TOOL-MIRROR/tools/ps2recomp/vu1diff.c`, print its SHA256,
   and find the interpreter function, pair loop, main function, record-run
   increment and native-trap early-break guard by source patterns. Missing,
   ambiguous or already-instrumented patterns cause a clear refusal before
   creating any temporary directory. No source line numbers are used.
2. Create a unique private directory below `--temp-parent` (system temporary
   directory by default). Copy the lift's `vu1_native.c`, `vu1n_*.c` and `*.h`;
   write the instrumented checker snapshot there. Inputs stay unchanged.
3. In the copied checker, add global `g_trace`; read `TR`; set tracing when the
   1-based record-run counter matches it. At the top of the model pair loop,
   before synchronization/instruction work, print PC, q/p, vi1..15 and
   vf1..31.xyzw as hex bits. Defer the existing native-trap early break until
   the target run, retaining its original numeric threshold.
4. Instrument only the named copied native program, before every generated
   `/* XXX: 16-hex-word ... */` pair comment. Print the same fields from locals:
   `vi[k]`, `vn_f2bits(vf[k][lane])`, `vn_f2bits(q)` and `vn_f2bits(p)`.
   The current generator uses float locals for both q and p.
5. Compile all copied native program files plus the checker and dispatcher,
   then link with `-lm`, like the supplied `vu1diff-tree.sh`. Read all flags
   from `TREE/runtime/nimbus-cpu-ps2/determinism.flags`. Defaults are `clang-20`,
   `-std=gnu11 -O1 -g -w`, the runtime/HLE include paths and the private include
   folder, and `NIMBUS_PS2_VU1_MODEL_ID="diff"`.
6. Run the private checker with `TR=RUN_INDEX`, max runs `RUN_INDEX`, verbose
   zero and JR-target logging disabled. Capture filtered output in private
   `trace.log`. Checker exits 0 or 1 are analyzed; other exits stop with an error.
7. Align the two PC sequences and report the first differing aligned snapshot:
   register names, model/native hex values, trace indices, and each side's
   previous six PCs. A control-flow difference or unequal remaining length is
   reported explicitly. Private artifacts remain for inspection; nothing is
   automatically deleted.

The native program must have the usual full-local `VN_ENTER` layout. Selective
fast forms with a pushed `VN_ENTER` macro are refused: unused locals may not be
initialized, so printing every register would not give a valid snapshot.

`--dry-run` validates the available checker snapshot and flags, instruments
available native source in memory, then prints the plan. It creates no folder,
changes no file, and runs no compiler or checker. If the lift does not exist,
native-pattern validation and the full program list are explicitly deferred.
The printed `vu1n_<each-other>.c` placeholder stands for remaining program files;
it is not a command to execute verbatim.

## How to use it

All paths are arguments. An illustrative UN5 configuration, **not executed**;
replace `PROGRAM` with the actual `vu1n_*.c` basename for the selected run:

```sh
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1pairtrace.py \
  --tree /path/to/tree --lift /work/SLES55605/lift-a7 \
  --record /work/SLES55605/rec1.vrec --run-index 16 \
  --program vu1n_PROGRAM.c --temp-parent /work/tmp --dry-run
```

`--run-index` is one-based, matching the checker after its `runs++`, in
`1..2147483647`. It is an index in the record file, not a game frame or the
original VU1 invocation number. `--program` accepts a basename only. The lift,
record and live temporary parent must be outside the source tree. Use a stable
lift; the checker snapshot's file identity, size and modification time are
checked before/after its read. The shared checker may change after that read;
the private build uses the snapshot whose hash was printed.

`--cc` selects one compiler executable. The private directory is retained even
on build/comparison failure. A live invocation of this tool performs builds and
a record replay; do that only when separately authorized on the build machine.
The current lane did not perform either operation.

Analyze an existing filtered trace without building or replaying anything:

```sh
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1pairtrace.py --analyze /work/trace.log
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1pairtrace.py --analyze -
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1pairtrace.py --help
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/tests/test_vu1pairtrace.py
```

Trace rows start with `VPT I pc=...` for the model and `VPT N pc=...` for native,
followed by all 141 `name=hex` register fields. Other output is ignored; missing,
duplicate, unknown or out-of-range fields fail. Lines containing `relay_key`
are removed before saving, printing or parsing. The tool does not echo raw
malformed rows in errors.

The synthetic vi10 regression expects:

```text
First differing aligned pair: pc=04a, model[10], native[10] (indices zero-based).
  vi10: model=000000c0 native=000000d0
Previous 6 PCs (model): 044 045 046 047 048 049
Previous 6 PCs (native): 044 045 046 047 048 049
```

## Things to know

- Alignment chooses the earliest common PC within the first 64 rows on each
  side, minimizing skipped rows with a deterministic tie-break. Skipped
  prefixes are explicit partial coverage and never produce an equal verdict.
  After that alignment it compares execution order, preserving repeated PC
  visits; it never resynchronizes past a control-flow divergence. If initial
  prefixes differ, matching a PC does not establish which loop iteration it
  was: inspect the context.
- Return 0 means only that both complete supplied sequences have equal listed
  register snapshots with no skipped prefix. Return 1 means differing registers,
  control flow, length or skipped prefixes. Return 2 means an input, source-shape,
  build or trace error. A missing native trace can mean the selected program
  did not execute for that run; it is not an equal comparison.
- Values are exact hex bits, including NaNs and signed zero. This is stricter
  than the checker's end-state float tolerance. Snapshots are taken before
  each pair's synchronization/promotions; generated code can defer work.
  A raw q/p difference alone is diagnostic evidence, not proof of an observable
  error. MAC/status/clip, ACC, memory and kick sequences are not traced here.
- Every live invocation re-reads the checker and flags. Changed source patterns
  cause refusal, not a guessed insertion or a line-number fallback. Pattern
  checks and synthetic tests do not establish that patched C compiles.
- Plain Python 3, standard library only, runnable with `python3 -I`; no new
  packages, third-party source, GPL/LGPL code, or PCSX2/PPSSPP source was used.

## Status

2026-11-14, CODEX lane, tool 3. Ran on the laptop:

- `python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/tests/test_vu1pairtrace.py`: **18 synthetic
  tests**, `Ran 18 tests in 0.015s`, `OK`. They cover register differences,
  previous-six context, repeated visits, prefix alignment, control flow,
  truncation, malformed rows, source-pattern refusal/insertion, argv flags,
  offline CLI analysis and dry-run no-write/no-execution guards. No fixture
  files, compiler calls or record replays were created or run.
- `python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1pairtrace.py --help`: exit 0.
- `python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1pairtrace.py --tree . --lift /synthetic/lift
  --record /synthetic/input.vrec --run-index 16 --program vu1n_synthetic.c
  --temp-parent /synthetic/tmp --dry-run`: exit 0. All five checker patterns
  matched snapshot SHA256
  `f80a6f4367cfe130962a58b25d93f5c97f464a6607bec02963cd4de19ad10c2d`.
  Compiler/link/replay commands were only printed. The synthetic lift was
  absent, so real native-pattern checks and enumeration were explicitly deferred.

**NOT VERIFIED:** generated C compilation/linking, real native-source
instrumentation, a real record replay, real pair divergence results, runtime
tracing overhead, VU1 exactness, game pictures, gameplay or launcher behavior.
No builds, games, network, ssh or device actions ran. Stopped before tool 4.

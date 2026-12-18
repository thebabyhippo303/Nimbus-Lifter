# lift.py: R5900 ELF to native C translation units

## Why it exists

The header describes PS2 recompilation into C11 against the shared runtime:
seed discovery, delay-slot-aware control flow, explicit budget/MMIO behavior,
and manifests/reports for building. Game that taught the original lifter:
**not stated**. The source names BT3-specific 2.1 and UN5/SLES55605 2.2 opt-ins;
these are scoped options, not evidence for other games.

## What it does

Reads a 32-bit little-endian ELF, load segments and executable PROGBITS sections.
Starts from the ELF entry, supplied seeds and discovered call/code addresses,
walks functions/CFGs with r5900, and emits TUs, ps2_lift.h and dispatch.c.
Unknown/unsupported reached instructions become explicit trap sites. --strict
fails before the output-writing stage for the unsupported/delay-slot-branch
conditions checked by main; discovery problems are also reported separately.

Writes MANIFEST.txt, SOURCE.sha256 and LIFT-REPORT.json. Optional modes add
FUNCTIONS.tsv, HY-FACTS.tsv/hy_bind.c/hy_src, profiling or overlay metadata.
SOURCE.sha256 covers the emitted files collected in the generator's files map;
FUNCTIONS.tsv/HY-FACTS.tsv/report sidecars are not that same hash scope.

The tool generates sources, not a compiled core or a VU capture. Native VU
generation and [build_lifted.sh](build_lifted.md) are separate. The core gate
requires boot.elf in a prepared lift folder; it is not one of this main's
normal emitted files.

## How to use it

Example for a separately authorized lift machine; not executed here:

```sh
python3 -I MASTER-TOOL-MIRROR/tools/ps2recomp/lift.py --elf /work/boot.elf \
  --game-id GAME --seeds /work/SEEDS.tsv --out /work/lift --strict
```

| Option | Source meaning |
| --- | --- |
| --elf / --out | Required input ELF and game-derived output directory. |
| --game-id | Module/game label; default SLUS21842, so supply the correct ID. |
| --tus | Requested TU count, default 64, bounded by emitted function count. |
| --seeds | Repeatable TSV; first field is hex address, blank/comments ignored, invalid numeric entries skipped. |
| --code | Repeatable hex LO:HI overrides the executable-section code ranges. |
| --strict | Stop for the unsupported/delay-slot cases main checks. |
| --funcs | Known-function TSV: hex start/size and optional name; help also names an image column. Seeds extents/interior entries and writes FUNCTIONS.tsv. |
| --iop | Linked irxlink image, IOP memory/runtime names and iopfn prefix. |
| --overlay | One raw FILE:BASE:CODE_END image with a guarded overlay entry table. |
| --overlay-set | Repeatable same-base raw images FILE:BASE:CODE_END, optionally :LO-HI[,LO-HI] extra code ranges; separate overlay tables/runtime selection. |
| --io-kseg1 | SLES55605 opt-in for 0xB... I/O handling; EE only. |
| --spin-skip HEAD:BRANCH | 2.4 opt-in (SLPS25499), repeatable: a reviewed pure poll loop (loads, ALU, branches only; what it reads changes only at a scheduling point) charges its remaining identical iterations at once at the back edge. The lifter stops on an impure or never-emitted site; absent, output is byte-identical. |
| --icache-hook | Inline FlushCache calls icache-flush hook when a0 is 2. |
| --prof | Development call/exclusive-cycle counters and exported profile table. |
| --hand | SLUS21678 hand-native TSV, lifted twins retained; see schema below. |
| --bt3-view-hooks / --bt3-session-hooks | Exact USA BT3 image/hash only; versioned hooks, new source identity. |
| --flushcache-syscall | Older FlushCache syscall/resume path. |
| --vu0-call | Older out-of-line COP2/MMI runtime-decoded path rather than folded helpers. |
| --cop0-generic | Older generic Status/ei/di path. |
| --no-ram-prov | Disable RAM provenance through register copies. |
| --syscall-resume | Older whitelisted-syscall resume-label/PC recheck behavior. |

--overlay-set rejects --overlay/--iop/--hand/--prof/BT3 hooks. IOP rejects
--hand and the EE-only combinations listed in main. BT3 hooks additionally
require game ID SLUS21678 and the exact image SHA constant, plus expected
lifted entries. --hand accepts only that game and source-validated leaf shapes.

Hand TSV fields are `addr kind state name source [synth [owner]]`; addr is hex,
kind must be hand, state on/off, duplicates/invalid source-name characters are
rejected, and off rows are skipped. The source also checks forbidden body/source
constructs before binding. No native contract or gate is relaxed by this doc.

For IOP input preparation see [irxlink.md](irxlink.md). MWo3 header stripping and
extra island bounds are separate [mwo3.py](mwo3.md)/[islands.py](islands.md) work;
this lifter does not discover the right game-specific ranges for the caller.

## Things to know

- The source refuses output paths starting with resolved ~/nimbus. Existing
  output .c/.h and named manifests/reports are deleted before regeneration;
  --hand also removes prior hy_src. Use an owned work folder outside the tree,
  with the owner's backups/hard-link separation already arranged. Relifting
  can remove earlier generated VU source in that folder.
- The code sets PYTHONHASHSEED=0 and re-execs with `[sys.executable] + sys.argv`
  when needed. That reconstruction does not carry interpreter flags such as
  -I; this reading did not verify isolation or determinism of a real lift.
- --io-kseg1 with --iop is rejected after the output cleanup in this source.
  Do not rely on every invalid combination failing before writes.
- Overlay identity and runtime dispatch are generated guards, not proof that a
  game reaches every overlay correctly. Code generation/report presence is not
  a build, gameplay, picture or launcher verification.

## --spin-skip (2.4)

Taught by Yu Yu Hakusho Forever (OPUS, 2026-11-28). The game waits for VBlank in fn 0x480280 by spinning on INTC_STAT bit 2 and a
local flag with interrupts off (loop 0x4802D0..0x4802E4, 7 cycles a pass); in a fight that was about 530,000 MMIO reads a frame and
half the EE thread (hy_perf.sh). Every pass is identical until the slice budget runs out, because INTC_STAT and RAM change only when
the scheduler runs; the emitted back edge therefore charges the remaining whole passes at once and leaves the remainder the loop
would leave (`if (c->budget > K) { n = (c->budget - 1) / K; c->budget -= n * K; }`, K = the loop's own block costs). Proof for YYH:
equal digest series every 100 fields from boot (fight path 130/130) and from a fight state (30/30); wall 223 s -> 101 s on the fight
path. Not for loops that read a timer, write anything, call, or make a syscall: the lifter refuses those bodies; the reviewer still
owns the "changes only at a scheduling point" claim for the values read. Infinite World's earlier idle-spin lever was rejected because
its hot PC was not a spin (ps2-research-and-levers.md): measure first.

## Status

documented from reading the source on 2026-11-14; the tool was not run.

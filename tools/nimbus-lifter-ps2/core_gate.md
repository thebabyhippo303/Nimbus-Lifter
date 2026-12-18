# core_gate.py: PS2 core pre/post source and binary checks

## Why it exists

The header requires a PS2 core to follow Infinite World, before compilation
and after linking. Game that taught it: **not stated**; Infinite World is the
explicit reference path. This is documentation of the current gate, not a
change to any requirement or exception.

## What it does

`pre LIFTDIR HLE_SRC DETFLAGS` checks generated native VU1 files against
MANIFEST.txt, rejects vu1_aot.c, requires the native table spelling, and scans
boot.elf MPG chains. Every retained block pair must appear in native debug
tables, exactly or under the source's low-11-bit comparison. Empty coverage or
missing pairs fail. For SLES55605 only, the owner-commented path omits MPG
look-alikes whose header addresses occur as lifted VU0I instructions.

It then checks -ffp-contract=off, raw-GIF function/call text, the generator's
reach/extra-start rules, and the runtime's full-memory capture-key pattern.
These are textual/source checks, not program execution or full semantic proof.

`post CORE` scans for named interpreter/fast-path byte strings. Windows MZ
files are checked for the ps2_vu1_kick import. Other binaries must import that
symbol and have a recognized disassembly call/jump site to it. LLVM tools are
searched as name-20, then unversioned name.

## How to use it

Source interfaces, not executed here:

```sh
python3 -I MASTER-TOOL-MIRROR/tools/ps2recomp/core_gate.py pre /work/lift /tree/runtime/nimbus-ps2-hle/src /tree/runtime/nimbus-cpu-ps2/determinism.flags
python3 -I MASTER-TOOL-MIRROR/tools/ps2recomp/core_gate.py post /work/build/libGAME.so
```

[build_lifted.sh](build_lifted.sh) calls both phases. The builder deletes a
linked library on post failure; core_gate.py itself reports failure through
SystemExit. See [build_lifted.md](build_lifted.md) and the existing
[VU0 note](vu0native.md) for the scoped look-alike context.

## Things to know

- Pre needs boot.elf, dispatch.c, the manifest/native source and the named HLE
  source files. This doc does not produce any of them or narrow their checks.
- Array layouts, native table formatting, generator code and capture-loop text
  are matched by specific patterns. Source refactors can fail those patterns.
- Windows post checks the import table, whereas the non-Windows branch also
  counts recognized call sites. No cross-platform result was measured here.
- Gate success does not establish a representative runtime sweep, visual
  correctness, gameplay, or a launcher path. See [fight_gate.md](fight_gate.md)
  and [vu1sweep.md](vu1sweep.md) for separate source-described checks.

## Status

documented from reading the source on 2026-11-14; the tool was not run.

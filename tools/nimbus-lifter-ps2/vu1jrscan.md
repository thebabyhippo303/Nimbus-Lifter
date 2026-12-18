# vu1jrscan.sh: the real VU1 dynamic jump targets, in one pass

## Why it exists
`vu1native.py` compiles a VU1 program with a dynamic jump (JR / JALR) only to the targets listed in `<dump>/extra_starts.txt`. A jump
anywhere else traps at run time with "VU1 jump outside the compiled program", and that trap names ONE target per capture round, as
`pc = target * 8` (the generator's switch default, `vu1native.py` dyn_switch), so the pc must be divided by 8. Finding targets that way
costs a whole capture round each. Filling the file with guesses or resume points is worse: every listed start becomes a label in each
program with a JR, and labels reset the generated code's static flag / Q timing (the hair bug; Super DBZ 1.9, and Naruto Ultimate
Ninja 5 in 2.2). Only targets the game really jumps to belong in the file.

## What it does
Builds `vu1diff` (the existing exactness checker) with the opt-in `VU1DIFF_JR_TARGETS=1` (2.2 addition to `vu1diff.c`), runs a VU1
record through the exact model (`ps2_vu1_model.h`), and collects every JR / JALR target the model takes, with the jumping pc and
the count. Optionally merges them into an `extra_starts.txt`. The vu1diff result line is printed too, so the same run says whether the
native code matches the model on that record.

## How to use it
```
NIMBUS_PS2_VU1_RECORD=rec.vrec NIMBUS_PS2_VU1_RECORD_EVERY=3 NIMBUS_PS2_VU1_RECORD_MAX=8000 <host run of the scenes with the jumps>
MASTER-TOOL-MIRROR/tools/ps2recomp/vu1jrscan.sh LIFTDIR rec.vrec                       # print the targets
MASTER-TOOL-MIRROR/tools/ps2recomp/vu1jrscan.sh LIFTDIR rec.vrec <dump>/extra_starts.txt   # and merge them in, then regenerate with vu1native.py
```
`NIMBUS_TREE` overrides the tree (default: the tree the script is in). `CC` overrides `clang-20`.

## Things to know
- The record must contain runs of the programs that jump. UN5's menu record (rec2, 1,500 runs) has none: the jumping programs run
  in fights.
- A record holds every EVERY-th run, up to MAX; a target used by rare runs needs a small EVERY.
- Without `VU1DIFF_JR_TARGETS` the output of `vu1diff.c` is unchanged (2026-11-14: old and new built against the same lift, same
  record, verbose output compared with `cmp`: identical).

## Status
Written 2026-11-14 by ORCH for Nimbus 2.2 (Naruto Ultimate Ninja 5, SLES-55605). Checked on UN5's rec2: builds, runs, reports
0 targets and vu1diff 1,500 runs / 0 differ. First use on a fight record: see `TTT/UN5_2_2/PLAN-2.2.md`.

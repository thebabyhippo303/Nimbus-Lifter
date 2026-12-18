# raw_gif_gate.py: inspect the raw-GIF source path

## Why it exists

The header calls raw GIF delivery from VU1 XGKICK and EE PATH3 a prerequisite
for the Infinite World path. Game that taught it: **not stated**; Infinite
World is the explicit reference path in the header.

## What it does

Reads ps2_gs.c, ps2_gsq.c and ps2_vu1.c below the supplied HLE source folder.
Checks for text naming gif_feed, ps2_gs_gif_run, ps2_gs_path3, ps2_gif_path1 and
ps2_gsq_gif call/function patterns. Separately requires the literal
`ps2_gif_path1(m, qaddr)` in ps2_vu1.c and ps2_vu1_kick text in ps2_vu1_model.h.
Missing checks exit with RAW GIF GATE FAILED; otherwise prints `raw GIF gate: pass`.

## How to use it

Source interface, not executed here:

```sh
python3 -I MASTER-TOOL-MIRROR/tools/ps2recomp/raw_gif_gate.py /tree/runtime/nimbus-ps2-hle/src
```

It reads source text only and has no output file or argument parser. The
[core gate](core_gate.md) contains overlapping checks.

## Things to know

- These are textual-presence checks, not packet decoding or a rendered-picture
  test. They cannot establish runtime routing or visual correctness alone.
- The header says build_lifted.sh runs this helper. The read builder actually
  invokes core_gate.py, whose pre phase implements raw-GIF checks directly;
  no direct call to raw_gif_gate.py appears in that builder. This doc records
  both facts and does not wire in or change a gate.
- Files must exist at the names above. No indexed tool was run for this note.

## Status

documented from reading the source on 2026-11-14; the tool was not run.

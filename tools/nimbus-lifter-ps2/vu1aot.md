# vu1aot.py: model-handler-backed VU1 AOT generator

## Why it exists

The header describes an older generator from captured VU1 micro memory to C
using the host model's inline handlers. Game that taught it: **not stated**.
Its generated comment hard-codes SLUS-21842; this is not input-game detection.
The module also exports decoding/reachability helpers imported by other tools.

## What it does

Reads programs.txt lines `KEY START_HEX` and each KEY.imem capture. Computes
reachable pairs, follows constant control flow/delay slots/E bits, and merges
compatible overlapping upload variants, including patched B/BAL immediates.
Emits model-handler calls, runtime word checks, a dispatcher and a selfcheck
that re-decodes stored FPair fields. Uncovered/deep/dynamic control-flow cases
can bail back to the host fast path with pending loop state, as the source says.

Writes/replaces vu1_aot.c and appends its name to MANIFEST.txt if missing. It
does not compile a core. Current [core_gate.py](core_gate.md) explicitly rejects
vu1_aot.c in that manifest: this document does not authorize using the older
bail path in a product or bypassing the native-only gate. The current native
generator is a separate tool; its documentation is owned by ORCH.

## How to use it

Source interface only, not executed here:

```sh
python3 -I MASTER-TOOL-MIRROR/tools/ps2recomp/vu1aot.py --dump /work/vu1cap --out /work/lift \
  --local-state 1
```

--dump and --out are required. --local-state defaults to 1: a local Vu1 copy is
written back at each exit; 0 uses the pointer directly (the code tests truth).
--model-id is accepted with default empty string, but its parsed value is not
referenced by the read generator. Generated code uses NIMBUS_PS2_VU1_MODEL_ID,
provided externally by the build. Standard-library Python only.

## Things to know

- The generated C and captures contain game microcode: keep them outside the
  source tree. Existing vu1_aot.c/manifest may be modified by a real invocation.
- This entry point does not use static_programs.txt or a --discover argument.
  Capture coverage and successful selfcheck are not representative runtime or
  picture proof. No generated C was compiled or run for this guide.
- Header claims about generated selfcheck and handler matching describe the
  algorithm. The legacy entry point and the shared decoder helpers should not
  be confused with the current straight-line native generator's gate status.

## Status

documented from reading the source on 2026-11-14; the tool was not run.

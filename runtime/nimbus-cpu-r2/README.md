<!-- Copyright (c) 2026 The Nimbus Project. All rights reserved. -->
# nimbus-cpu r2

The Nimbus CPU runtime: guest CPU state, guest memory access, and the helpers recompiled GameCube/Wii code calls.
r2 replaces the first nimbus-cpu (`~/nimbus/runtime/nimbus-cpu`, kept unchanged). The ABI is the same, and every
result is bit-identical to the first nimbus-cpu and to the runtime it replaced. The names are Nimbus names, and the
code is rewritten from the hardware definitions (IBM 750CL User's Manual; PowerPC Programming Environments).

## Files

| Path | What |
|---|---|
| `include/nimbus_cpu.h` | the interface: `NimbusCPU`, `nimbus_mem_*`, `nimbus_ppc_*`, `NIMBUS_*`; inline fast paths |
| `include/nimbus_types.h` | `u8`..`f64`, `nimbus_bswap*`, `nimbus_sign_extend`, `nimbus_load_be*` / `nimbus_store_be*` |
| `include/nimbus_prelude.h` | Muse's prelude for generated files; includes `nimbus_cpu.h` (and the legacy names unless `NIMBUS_NO_LEGACY_NAMES`) |
| `include/nimbus_fp_inline.h` | Muse's value-based paired-single helpers, now on the shared rules in `nimbus_cpu.h` |
| `include/cpu/cpu.h` | **legacy shim**: maps every older name (`CPUState`, `ppc_*`, `PPC_*`, `mem_*`, `GC_*`, `SAGAS_*` ...) onto the header. Old trees and the current emitter build through it. It goes away once nothing includes it. |
| `include/cpu/nimbus_types.h`, `include/common/types.h` | legacy paths and names for the scalar helpers |
| `src/nimbus_cpu.c` | the out-of-line half |
| `src/nimbus_estimates.inc` | the fres/frsqrte segment data (measured; see below) |
| `tests/` | `difftest.c` (bit-exact harness), `wrap.c`, `abi_layout.c`, `gen_estimates.c`, `host_syms.c`, `test_ps_pairs.c` (two-lane paired singles against the lane-by-lane rules), `test_lcache.c`, `test_cold_helpers.c` (a rare helper keeps the full 256-bit registers of its caller), prelude tests |

The full rename map is `~/nimbus/notes/nimbus-cpu-rename-map.json`, generated from the shim, which implements it.

## Interface notes

- **ABI.** `NimbusCPU` has the same layout as the old state struct: 54 fields, 3,544 bytes. `tests/abi_layout.c`
  prints every offset and size; built against both headers, the two outputs must be identical.
- **Link names.** A core built on r2 exports `nimbus_ppc_*`. Nimbus Host host-n4 and later look up `nimbus_ppc_X`
  first and `ppc_X` second, so older cores keep working.
- **Host-shared symbols** keep their names: `sagas_gp_buf`, `sagas_gp_n`, `sagas_gp_direct`, `sagas_vmem`,
  `sagas_lcache` (the locked cache as flat memory; NULL sends those accesses to the MMIO hooks), `sagas_fm_dep` and the `cg_extable` section. The fastmem asm contract (`NIMBUS_FM_LOAD` / `NIMBUS_FM_STORE`
  operands `[v] [b] [a]`, label `slow`) is unchanged.
- **Changed signature:** `nimbus_psq_quantize(value, type, scale)` returns the element bits. The older bounds form
  is `nimbus_psq_saturate(value, lo, hi, scale)`, which the legacy alias `sagas_psq_quantize` maps to.
- **Reference behaviours kept on purpose:**
  - The estimate units test for zero with a host compare. Under the host's denormals-are-zero mode (FPSCR[NI]), a
    denormal therefore counts as zero and returns its bits with the exponent set, as the replaced runtime did.
  - The inexact status of fres/frsqrte/fctiw and of special fused results sits in FPSCR bits 17/18.
  - Values are classified from their bits through `nimbus_f64_raw` / `nimbus_f32_raw`. These are optimiser barriers:
    without them, a compiler may turn a bit test into a floating compare that denormals-are-zero mode answers
    differently.

## Estimate tables

`src/nimbus_estimates.inc` holds the fres/frsqrte estimate at the first and last input of each of the 32 segments
per unit. `tests/gen_estimates.c` measured these values from the reference runtime's two estimate entry points; it
never reads table text. To reproduce:

    cc -O2 -rdynamic -o gen_est tests/gen_estimates.c tests/host_syms.c -ldl
    ./gen_est ~/sagas-gpu-test/nimbus-cpu-diff/libref.so | diff - <(tail -n +2 src/nimbus_estimates.inc)   # no output

They are the hardware's estimate table sampled at its segment ends: facts any bit-exact implementation reproduces.
Whether that provenance is enough is owner decision G4.

## Verification

- `~/sagas-gpu-test/nimbus-cpu-diff/r2/rebuild_r2.sh [CASES] [SEED] [REF]` rebuilds `libnimbus-r2.so` and runs one
  difftest pass. `run_r2.sh [CASES]` runs four seeds against the replaced runtime (`libref.so`) and four against
  the first nimbus-cpu (`libnimbus.so`). Every case compares the whole CPU state, guest memory windows, the gather
  pipe, the host FPU control state, every hook call in order, and the return values.
- License: `~/nimbus/tools/license-sweep/runtime_audit.py --ours <files> --ref <trees>` uses the recomp license
  gate's tokenizer, 12-token windows and 40-token run threshold, with an inverted index so that whole trees fit.
- Cores: `~/sagas-gpu-test/nimbus-cpu-diff/build_c18p4.sh` builds c18p3 on r2, through the shim. Gate it on the mini.

## Build flags

The same flags as before: `-O2 -std=gnu11 -fPIC -march=x86-64-v3 -fno-strict-aliasing -ffp-contract=off
-fno-fast-math -fexcess-precision=standard`. `-ffp-contract=off` is required: contraction changes results.

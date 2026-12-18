# build_lifted.sh: compile a lifted PS2 core

## Why it exists

The header describes a fail-fast PS2 builder adapted from the PSP builder,
with provenance. Game that taught it: **not stated**. A source comment requires
the Infinite World core path through core_gate.py; that is a stated reference
path, not a documented origin of the builder.

## What it does

Accepts LIFTDIR, an optimization argument, and OUTDIR. Loads determinism.flags
beside the required runtime include directory, checks -ffp-contract=off, and
runs core_gate.py pre. Hashes ps2_vu1_model.h for a generated model-ID header.
Compiles MANIFEST.txt members in parallel, optionally adds IOP objects/link
tables, links a shared library, then runs core_gate.py post. Failures prevent
or remove the linked library as shown in the script. Success writes summary.txt
and CORE-PROVENANCE.txt, including source/flags/core identities.

## How to use it

Example for a separately authorized build machine, not executed here:

```sh
NIMBUS_PS2_INCLUDE=/tree/runtime/nimbus-cpu-ps2/include \
  bash MASTER-TOOL-MIRROR/tools/ps2recomp/build_lifted.sh /work/lift -O1 /work/build-candidate
```

| Setting | Source behavior |
| --- | --- |
| NIMBUS_PS2_INCLUDE | Required runtime include path; determinism.flags is its ../ sibling. |
| CC | Compiler executable; default clang-20. Header names Android/Windows cross-compilers. |
| JOBS | Parallel compile count; default 16. |
| SONAME | Shared-library filename; default libSLUS21842.so. |
| XFLAGS / LINKX | Additional compile/link arguments. |
| LTO | Default 1: thin LTO and lld; other values disable that branch. |
| IOPDIR | Optional lifted IOP folder with MANIFEST.txt and ../iop_link.c. |
| BT3_SESSION_CORE | 0 normally; 1 invokes session_source_id.py and includes an identity header; other values fail. |

The build list and SOURCE.sha256 come from the prepared lift. Generated native
VU source must already be present as required by the gate. See [lift.md](lift.md),
[core_gate.md](core_gate.md), [irxlink.md](irxlink.md), and
[session_source_id.md](session_source_id.md).

## Things to know

- OUTDIR is reused: initial cleanup removes named logs, objects and the selected
  library. Compile failure removes objects; link/post failure removes the library.
  Use an owned candidate directory, with backups arranged before a real build.
- Logs include times.txt, compile-errors.txt, build headers, summary.txt and
  CORE-PROVENANCE.txt. It relies on xargs, /usr/bin/time, hashing tools and the
  selected compiler/linker; the Python gates may call LLVM inspection tools.
- The pre gate contains raw-GIF checks; this builder does not directly invoke
  raw_gif_gate.py, despite that helper's header wording.
- Source comments about LTO/determinism describe intended behavior. This reading
  did not compile, compare digests or verify a launcher/user flow.

## Status

documented from reading the source on 2026-11-14; the tool was not run.

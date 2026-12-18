# session_source_id.py: identify final BT3 session-core inputs

## Why it exists

The header describes a portable identity for final EE/VU/IOP source inputs to
the opt-in BT3 session core. Game that taught it: **not stated**; the helper is
explicitly scoped to Budokai Tenkaichi 3 (BT3), not a generic core hash.

## What it does

Requires dispatch.c to contain nimbus_ps2_bt3_hooks_v1 and MANIFEST.txt to exist.
Hashes a fixed version prefix, each source label, little-endian 64-bit file size
and contents. Includes EE MANIFEST.txt and sorted recursive .c/.h files outside
the output directory, optional IOP manifest/.c/.h plus its ../iop_link.c, and the
determinism flags file. Prints one SHA256 hex identity; writes no files.

## How to use it

Example interface, not executed here:

```sh
python3 -I MASTER-TOOL-MIRROR/tools/ps2recomp/session_source_id.py \
  --lift /work/lift --out /work/build \
  --determinism /tree/runtime/nimbus-cpu-ps2/determinism.flags \
  --iop /work/iop/lift
```

--lift, --out and --determinism are required; --iop is optional. `--out` is an
exclusion path, not a file to write. [build_lifted.sh](build_lifted.sh) invokes
it when BT3_SESSION_CORE=1 and uses the printed value in an identity header.

## Things to know

- The output directory may not contain the lift source directory. Source file
  symlinks/outside-root references and absolute/parent-traversal manifest
  members are rejected by the shown checks.
- All .c/.h files under each source root are hashed, not only manifest-listed
  files. Extra source/header files can therefore change the identity.
- Relative EE/IOP labels support relocation, while exact file bytes and sizes
  still matter. This is a source identity, not the compiled binary's hash or a
  validation of the hook's runtime behavior.

## Status

documented from reading the source on 2026-11-14; the tool was not run.

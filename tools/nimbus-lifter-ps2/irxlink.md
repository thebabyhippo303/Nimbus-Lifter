# irxlink.py: fixed-address IOP IRX link image

## Why it exists

The header moves IOP loadcore's module placement, relocation and import binding
into a deterministic build-time step for the lifter's --iop mode. Game that
taught it: **not stated**. It consumes separate IRX modules, not a packed
container; [irxsplit.md](irxsplit.md) describes the separate unpacking tool.

## What it does

Reads IRX ELF files of type 0xFF80, their .iopmod metadata and sections. Places
modules in argument order, starting at a hex base, with 256-byte alignment.
Copies allocated sections into a zeroed image, including zero-filled NOBITS
space. Handles NONE, R_MIPS_32, R_MIPS_26 and paired HI16/LO16 relocations;
unsupported types or unpaired HI16 records stop with an error.

Scans module text for export/import tables. A resolved import becomes a jump
to its exported function with a nop delay slot; unresolved imports retain the
jr-ra stub and get a numbered syscall delay slot for runtime HLE. Collects
entry/export/code-pointer/import-stub seeds. The module label is the filename
before its first dot, uppercased, as in Module.file.

Writes iop.elf (one loadable linked image and executable section per module),
iop_seeds.tsv, IOP-LINK.json and iop_link.c. The C file holds metadata/import
IDs/module hashes/addresses, not the image bytes. The ELF contains game data.

## How to use it

Example interface, not executed here:

```sh
python3 -I MASTER-TOOL-MIRROR/tools/ps2recomp/irxlink.py --out /work/iop --base 40000 \
  /work/modules/first.IRX /work/modules/second.IRX
```

--out is required, --base defaults to hex 40000, and one or more IRX arguments
are required. Order is significant. Python standard library only.

The source-described next step is a separate [lift.py --iop](lift.md) invocation
on iop.elf using iop_seeds.tsv. The builder's IOPDIR is that lifted folder and
expects ../iop_link.c; see [build_lifted.md](build_lifted.md).

## Things to know

- The output folder is created/reused and named files are overwritten. Keep all
  game-derived output outside the source tree, in an owned work folder.
- Expected ELF sections/tables must exist. This is not a general system linker
  or a substitute for the IOP runtime's unresolved-import implementations.
- No library compatibility or successful sound/game run follows from producing
  an image or metadata. Neither relocation behavior nor a runtime was tested
  for this documentation pass.

## Status

documented from reading the source on 2026-11-14; the tool was not run.

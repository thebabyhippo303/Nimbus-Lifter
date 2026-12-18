# elfmpg.py: collect VIF1 MPG upload chains

## Why it exists

Its header describes a way to collect microprogram uploads from a PS2 boot ELF
for downstream static VU1 work. Game that taught it: **not stated**. The
[mkstatic_entries method](../../NIMBUS-PS2-RESEARCH/tools/mkstatic_entries.md)
uses its chains, but does not attribute the scanner's origin to a game.

## What it does

Reads the file as little-endian 32-bit words using numpy, scans for the VIF1
MPG opcode pattern, and checks load address/count against 2048 VU1 pairs.
A zero count byte means 256 pairs. Payload begins at the next aligned word pair.
Uploads whose payload does not fit are skipped. Adjacent uploads with a gap
of at most 48 bytes are grouped into a chain; only chains containing a pair
with the upper-word end bit are retained.

Prints block/pair/chain counts, unique blocks, file span and up to 12 chain
summaries, then pickles a list of chains. Each block tuple is:
`(header_file_offset, VU1_pair_address, pair_count, payload_file_offset, bytes)`.

## How to use it

Example interface, not executed here:

```sh
python3 -I MASTER-TOOL-MIRROR/tools/ps2recomp/elfmpg.py /work/boot.elf /work/chains.pkl
```

Numpy is imported by the source. OUT.pkl is opened for writing and may replace
an existing file; its parent must exist. The pickle includes game microcode,
so keep it outside the source tree. [mkstatic_entries.py](mkstatic_entries.py)
and [vu1cover.py](vu1cover.py) consume this chain shape.

## Things to know

- The implementation scans the whole byte file; it does not parse ELF segment
  or section boundaries to restrict the candidate search.
- This is a static upload-pattern scan, not proof that the game executed every
  candidate block or that a native program matches at runtime.
- The span print calls min() on retained chains without an empty-list guard.
  A no-chain input is therefore not handled by that source path; not exercised
  for this documentation pass. No fix or gate change was made.

## Status

documented from reading the source on 2026-11-14; the tool was not run.

# vu1cover.py: report native-table coverage of ELF chains

## Why it exists

The file has no leading purpose header. Its code/report statements compare
compiled native VU1 tables with a chains pickle and print coverage gaps.
Game that taught it: **not stated**.

## What it does

Parses `vnd_pcs_N` / `vnd_raw_N` arrays from the supplied native C, collecting raw words at each PC.
For each chain block/pair it accepts an exact match or a match after clearing
the low 11 bits of both words. Counts fully/partly/not-covered blocks, unique
blocks by `(load address, bytes)`, unique pair totals and covered percentage.
Prints up to 12 largest gaps as missing count, size, ELF file offset and load
address. Duplicate blocks affect all-block classifications, while pair totals
are accumulated only for unique blocks.

## How to use it

The two positional arguments are consumed directly from sys.argv. Example,
not executed here:

```sh
python3 -I MASTER-TOOL-MIRROR/tools/ps2recomp/vu1cover.py /work/lift/vu1_native.c /work/chains.pkl
```

The pickle is the [elfmpg.py](elfmpg.md) chain shape. Output is printed only;
there is no output-file option, argument parser or --help implementation.
This script imports standard-library modules only.

## Things to know

- The array spellings/format are matched with regexes. It reports pair presence,
  not whether the actual dispatcher selects a compatible complete program.
- Its blanket low-11-bit matching is not the opcode-specific immediate rule
  in [vu1sweep.py](vu1sweep.md). Do not treat the two printed percentages as
  interchangeable gate evidence.
- Percentage calculation divides by total unique pairs without a zero guard.
  Empty chains/tables were not exercised here; no code fix was made.

## Status

documented from reading the source on 2026-11-14; the tool was not run.

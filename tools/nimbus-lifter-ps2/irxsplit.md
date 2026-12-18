# irxsplit.py

Splits a packed IOP module container into one IRX per module, named by the module's own `.iopmod` name and cut to the module's real ELF size.

The working copy is `MASTER-TOOL-MIRROR/tools/ps2recomp/irxsplit.py`. Plain Python 3, stdlib only, run with `python3 -I`.

## Why it exists

Most PS2 games ship each IOP module as a loose `.IRX` file (Budokai Tenkaichi 3: 17 of them in `MODULES/`). Naruto Ultimate Ninja 5 (SLES-55605) packs nine of them back to back in one file, `MODULES/MODULES.BIN` (315,392 bytes), and loads them with `sceSifLoadModuleBuffer`. A packed module has no file name and no size, so everything downstream that wants one module (`irxlink.py` for the lifted sound stack, the runtime's LOADFILE 6 path in `ps2_iop.c` that names a module by its `.iopmod` name) needs it cut out first. ORCH did it once by hand with a hard-coded offset list; this tool finds the modules itself, so the next packed container needs no new script.

## What it does

- Scans the container for IOP ELF images: magic `7F 45 4C 46`, little endian, `e_type` 0xFF80 (the IRX type), machine MIPS, a sane section table. After each module the scan resumes at the end of its extent, so nothing inside a module is reported twice.
- For each module computes the **ELF extent**: the largest of the ELF header, the program header table, the section header table and the end of every section that is not NOBITS. That is the byte count a loose IRX of the same module has (proof below).
- Reads the name and version from the `.iopmod` section (type 0x70000080: moduleinfo, entry, gp, text, data, bss as u32, then `u16 version`, then `char name[]`).
- Writes `<index>-<name>.irx` to `--out`, one file per module, cut to the extent.
- `--match DIR...` says which loose `*.IRX` file (searched recursively) each module equals byte for byte.
- `--extent FILE.IRX...` checks a loose IRX: computed extent against the file size. This is how the "extent equals the file size" claim is proven on any game.

## How to use it

```
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/irxsplit.py MODULES.BIN                       # list
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/irxsplit.py MODULES.BIN --out DIR             # list and write
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/irxsplit.py MODULES.BIN --match DIR1 DIR2     # compare with other games' loose IRX
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/irxsplit.py --extent DIR/*.IRX                 # extent vs file size
```

The output files are game data: write them outside `~/nimbus` (UN5 uses the work folder, then `irxlink.py` takes them from there).

## Things to know

- Offsets are found, not configured. The container's own layout (UN5 packs on 0x800 boundaries) does not matter; `--align` (default 4) only changes the scan step.
- The `gap` column is the padding between a module's extent and the next module (or the end of the file); `modules cover X of Y bytes` sums the extents.
- The `seg` column is the end of the program-header segments. It is shown for information and does not set the extent (it is always smaller on the shipped modules).
- A module with no `.iopmod` section is written as `unnamed`. Names are made file-safe (anything but letters, digits, `-_.` becomes `_`).
- This tool does not decide that a module is the same as another game's; `--match` only compares bytes. Different builds of one library (UN5's and Infinite World's `sdr_driver` are the same size and differ in bytes) simply show as "no loose file equal".

## Status

Written for Nimbus 2.2 (lane TOOLS) from ORCH's scratch `split.py` / `iop.sh`, taught by Ultimate Ninja 5. Proven 2026-11-14 on the desktop (outputs under `~/tools22/irxsplit-un5`):

- UN5 `MODULES.BIN`: 9 modules found, written, covering 309,077 of 315,392 bytes: sio2man 6,641 (v3.01), padman 44,869 (v4.10), mcman 95,909 (v2.26), mcserv 7,417 (v2.10), Sound_Device_Library 28,661 (v3.03), sdr_driver 9,161 (v4.01), Midi_Sequencer_Module 21,941 (v2.02), SPU2_Synthesizer_Module 60,957 (v1.05), cdvd_st_driver 33,521 (v2.02).
- `Sound_Device_Library` equals BT3's `LIBSD.IRX` (and SDBZ's) byte for byte; `sdr_driver` equals BT3's `SDRDRV.IRX`; `Midi_Sequencer_Module` equals BT3's `MODMIDI.IRX`; `sio2man` equals BT3's and SDBZ's; `padman`, `mcman`, `mcserv` equal SDBZ's; `cdvd_st_driver` equals BT3's `CDVDSTM.IRX`. `SPU2_Synthesizer_Module` equals none (BT3's `MODHSYN.IRX` is 63,037 bytes, a different build).
- Extent equals file size for every loose IRX of BT3 (17 of 17), Infinite World (14 of 14) and Super DBZ (10 of 10). UN5's own loose `CRI_ADXI.IRX` is equal; its loose `SNDBASE.IRX` is 36,336 bytes against an extent of 36,335 (one trailing zero byte after the section name table).

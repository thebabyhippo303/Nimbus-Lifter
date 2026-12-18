# mwo3.py

Inspector for Metrowerks CodeWarrior "MWo3" code overlays: header fields, the REAL address the code is linked at, the static-initialiser islands after the data, the constructor table, the header-stripped raw file, and the exact `lift.py --overlay-set` argument.

The working copy is `MASTER-TOOL-MIRROR/tools/ps2recomp/mwo3.py`. Plain Python 3, stdlib only (it imports `r5900.py` from its own folder for the decode check), run with `python3 -I`.

## Why it exists

Naruto Ultimate Ninja 5 (SLES-55605) keeps most of its game in overlays: `PRG/BTL.BIN`, `ADV.BIN`, `ETC.BIN` (code, all loaded at one address in turn) and `TEXTENG/FRN/GER/ITA/SPA.BIN` (text). Each file is a 0x40-byte `MWo3` header, the code, then the data. The lifter needs four facts about each, and ORCH found each one by hand (`ovc2/3/4.py`, `jalchk2.py`):

1. The address the code is really linked at. The header says `load 0x6C6D00`, but the game maps the whole file there, header first, so code is at 0x6C6D40. With the base 0x40 too low every lift was wrong (calls landed in the middle of functions); a prologue count on intra-overlay calls showed it.
2. Where the code ends and the data begins.
3. The static-initialiser islands: Metrowerks puts the compiled static initialisers after the data (the main program's island at 0x5E3A00 is the same thing). They are code, called by the constructor walker (UN5 0x11A0EC) through the table the header points at. Without them the lift halts `NO_ENTRY` at the first constructor call.
4. A raw file without the header, for `lift.py --overlay-set FILE:BASE:CODE_END[:LO-HI]`.

## What it does

For each file:

1. **Header**: +0 `MWo3`, +4 id, +8 load address, +0xC code size, +0x10 data size, +0x14 bss size, +0x18 ctor table, +0x1C dtor table, +0x20 name. Checks file size == 0x40 + code + data. A file that is not MWo3 is reported with its first bytes and skipped; exit status 2.
2. **Code base**: every `jal` in the code whose target lies inside the file's address range is an intra-overlay call, and a function starts `addiu sp,sp,-N` (0x27BDxxxx with a negative immediate). It counts the targets that are prologues if the code is linked at the load address, and if it is linked at load + 0x40, and takes the larger. With fewer than 20 such calls (a text overlay) it assumes load + 0x40 and says so is UNVERIFIED for that file.
3. **Islands**: in the data section, from the first prologue to the last `jr ra` plus its delay slot (end exclusive). Every word of the run must decode with `r5900.decode`; it prints the words before the start, the first and last words, the zero padding after the end and the table that follows. `none` when the data holds no prologue / `jr ra` pair.
4. **ctor / dtor tables** from the header pointers: entry count, target range, and how many targets fall inside the island.
5. `--raw DIR` writes `<stem>.raw` (the file without its header) and the exact lift argument.

## How to use it

```
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/mwo3.py PRG/BTL.BIN PRG/ADV.BIN PRG/ETC.BIN --raw WORKDIR/ovl
```

It prints, per overlay, a line like `--overlay-set WORKDIR/ovl/BTL.raw:6c6d40:8ac880:8ea080-8ecde4` ready to pass to `lift.py`. The raw files are game data: keep them outside `~/nimbus`.

## Things to know

- The "linked at the load address" count uses the negative-immediate test. PLAN-2.2 quotes 586 / 653 / 3 for that side, which counted every `addiu sp,sp,imm` (positive ones are epilogues of a different kind); the tool prints both numbers. The count at load + 0x40 is the same either way (5457 / 7073 / 424).
- The island scan is a scan of the data section, not a trace of the game's loader. It prints the words at both bounds so a person can check them, and the lift's `--strict` refuses an unreadable delay slot. If a game's data section holds a stray `0x27BDxxxx` word before the real island the start would be early: the "words before the start" line (zeros on UN5) is the thing to look at.
- A zero-length table (ctor == dtor, ETC) is reported as outside the image.
- The tool reports; it never edits a lift. Only the owner/ORCH decide the `--overlay-set` arguments.

## Status

Written for Nimbus 2.2 (lane TOOLS) from ORCH's scratch `ovc2-4.py` and `jalchk2.py`, taught by Ultimate Ninja 5. Proven 2026-11-14 on the desktop (outputs `~/tools22/mwo3-un5`):

| File | prologue calls at load+0x40 | at load | real base | island | ctor entries |
|---|---|---|---|---|---|
| BTL.BIN | 5457 of 8153 | 548 (586 any `addiu sp`) | 0x6C6D40 | 0x8EA080-0x8ECDE4 | 9, all inside |
| ADV.BIN | 7073 of 10152 | 618 (653) | 0x6C6D40 | 0x8AA680-0x8BB378 | 11, all inside |
| ETC.BIN | 424 of 450 | 3 (3) | 0x6C6D40 | none | none |

The three raw files are byte for byte the ones ORCH made (`SLES55605/ovl/*.raw`). Run on BT3's `DBZP.BIN` (563,996 bytes) it reports "NOT a Metrowerks MWo3 overlay" (first bytes `3b00023c`, plain code with no header) and exits 2. On `TEXTENG.BIN` it reports the header (load 0x8F3D00, code 0xC0, data 0x30C00), finds 0 intra-overlay calls and assumes the same base, marked UNVERIFIED.

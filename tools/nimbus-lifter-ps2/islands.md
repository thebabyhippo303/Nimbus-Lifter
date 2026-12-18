# islands.py

Finds the code a PS2 program reaches OUTSIDE its declared text range, with exact bounds, and says whether each piece is run in place or copied somewhere else.

The working copy is `MASTER-TOOL-MIRROR/tools/ps2recomp/islands.py`. Plain Python 3, stdlib only (it imports `r5900.py` from its own folder), run with `python3 -I`. About 15 to 20 seconds on a 5 MB ELF.

## Why it exists

A census that decodes only the ELF's text range (`discover_*.py`: UN5 "main code 0x100000..0x3D5780") misses code the linker put inside the data area. UN5's first boot died on one such piece: `NO_ENTRY at 0x5E3A00 from 0x11A0E4`, the constructor walker calling a static initialiser. The census had also reported a second code-looking region (0x40F864..0x410D68) that must NOT be lifted at all, because the game only copies it into kernel RAM. ORCH separated the two by hand with five scratch scripts (`isl2/isl3/ref1/dis.py`). The questions are the same for the next game, so this tool answers them from the ELF.

## What it does

The text range is an input (the census, or `--lift-report LIFT-REPORT.json`, whose `code_sections` the lift already knows). Everything else loaded by the ELF is "outside".

1. **Reach evidence**, from the whole image: direct `jal`/`j` from the text into the outside; addresses formed in the text (`lui` plus the first `addiu`/`ori`/load/store that uses the register within 7 words); aligned pointer words anywhere that point into the outside. Runs of at least 3 consecutive pointer words whose entries (at least 3 of 4) sweep to a `jr ra` are pointer tables.
2. **Starts**: direct call targets, prologues (`addiu sp,sp,-N`), pointer table entries, and addresses formed right before a call to a copy loop, a syscall wrapper or an init walker. Plain loads and stores are data and never start an island.
3. **Sweep** from each start: words must decode (`r5900.decode`); it stops at an undecodable word, `0xFFFFFFFF`, four ASCII-looking words in a row, 64 zero words or the text range. It needs a `jr ra` whose delay slot decodes. An island is the first start to the last `jr ra` plus its delay slot (end exclusive). Runs closer than `--gap` (default 0x400) are one island, and the bytes between them are reported as data inside the island.
4. **Role**, with the evidence printed:
   - RUN IN PLACE: a pointer table into the island whose address the text forms and passes to a callee that loops over a load and a `jalr` (the init walker: it prints where the `jalr` is and where it returns), or direct calls into it;
   - COPIED ELSEWHERE: addresses of the island formed in the same window as a destination address and a size, passed to a callee that is a copy loop or a syscall wrapper (prints each lui site, destination, sizes, callee and syscall number);
   - otherwise "not decided", with the table facts. It never guesses.

## How to use it

```
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/islands.py ELF --text 100000:3d5780            # UN5: text range from the census
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/islands.py ELF --lift-report LIFT-REPORT.json  # text = the report's first code section
```
`--gap`, `--min-words` and `--maxfn` tune the grouping; `--all` also lists code-like runs nothing reaches. Output is a text report; copy the bounds into the lift (`--code LO:HI`) or leave the copied ones out.

## Things to know

- The sweep proves "decodes and returns", not "was compiled as code". The reach evidence is what makes an island real, and the role lines are what to read before lifting anything.
- Start bounds are exact only when something reaches the start. Words before the start are printed; check them (UN5 island 1 follows data `ffffffff 00000000 ffffffff 005c43e0`).
- A region that decodes but is only data (UN5 island 1 holds 24 words the decoder rejects: the descriptor tables of the copies) is part of the island's span; the count is printed.
- The same kernel patch island (5,408 bytes, same copy sites and destinations 0x80074000 / 0x80075000 / 0x80076000 / 0x00082000, syscalls 0x5A and 0x74) is in UN5, Super DBZ, BT3 and Infinite World: it is Sony library code in each game, never to be lifted.
- A table whose address is formed more than 7 words after its `lui`, or through `$gp`, is not matched to a walker: the role then says "not decided".
- Not checked: overlays. Overlay islands are `mwo3.py`'s.

## Status

Written for Nimbus 2.2 (lane TOOLS) from ORCH's scratch scripts, taught by Ultimate Ninja 5. Proven 2026-11-14 on the desktop (reports in `~/tools22/islands-out/`):

| ELF | Text range | Islands found |
|---|---|---|
| UN5 SLES_556.05 | 100000:3d5780 | 0x40F848..0x410D68 COPIED (lui sites 0x168434, 0x168460, 0x168F5C, 0x168F78, 0x169340; destinations 0x80074000/0x80075000/0x80076000/0x82000); 0x5E3A00..0x5E7204 RUN IN PLACE (table 0x5E7210, 19 entries, walker 0x11A0B0, jalr at 0x11A0E4 returning to 0x11A0EC) |
| Super DBZ SLUS_214.42 | 100000:42a400 | kernel patch island 0x461C38..0x463158 COPIED; 0x4DD500..0x4E6C8C by its 86-entry pointer table 0x4E6C90 (role not decided: no walker found; the Super DBZ lift already declares 0x4DD500 as code) |
| BT3 SLUS_216.78 | 100000:2bf6b0 | kernel patch island 0x2E9D64..0x2EAFD8 COPIED; nothing else |
| Infinite World SLUS_218.42 | lift report (100000:382000) | kernel patch island 0x40B6A8..0x40CBC8 COPIED; nothing else |

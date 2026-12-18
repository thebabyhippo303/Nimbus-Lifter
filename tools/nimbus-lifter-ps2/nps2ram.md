# nps2ram.py

Reads EE RAM (and the scratchpad and VU memory) out of an NPS2 save state, with a search, a file compare and a linked-list walker.

The working copy is `MASTER-TOOL-MIRROR/tools/ps2recomp/nps2ram.py`. Plain Python 3, stdlib only, run with `python3 -I`. It reads only; it never starts a game.

## Why it exists

A state saved by the native PS2 host (`--save-state`, `host-n6/nimbushost_ps2_state.c`) is the whole machine at one frame. It is the cheapest way to look at what the GAME itself has put in memory. During the UN5 bring-up three scratch scripts (`st.py`, `ovcmp.py`, `ovfind.py`) answered the questions that decided the overlay base: is the overlay loaded at 0x6C6D00 with its header, does RAM equal the file, are the game's tasks built. The tool makes those questions a command for the next game.

## The file

`NPS2` header (144 bytes): magic, u32 version (2), u32 flags (1 = body is zstd), u32 pad, u64 body bytes, u64 FNV-1a 64 of the uncompressed body, `char game_id[16]`, `char elf_sha256[72]`, u64 frame (offset 120), u64 now (cycles, offset 128), u32 entry count, u32 reserved. Then the body: chunks `tag[4] | u32 version | u64 bytes | bytes padded to 16`, in the order MACH RAM_ SPR_ VUM_ IOP_ GS__ VU1_ IPU_ CARD [GSVM]. `RAM_` is the 32 MB EE RAM; `SPR_` the 16 KB scratchpad (0x70000000); `VUM_` the 64 KB VU memory (0x11000000). The format is defined in `host-n6/nimbushost_ps2_state.h`.

## Commands

```
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/nps2ram.py STATE info [--verify]
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/nps2ram.py STATE dump 6c6d00:6c6d60 [-o FILE]
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/nps2ram.py STATE words 617c04 3
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/nps2ram.py STATE find --file PRG/BTL.BIN:0:32      # or --hex AABB.. or --ascii TEXT
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/nps2ram.py STATE cmp 6c6d00 PRG/BTL.BIN --offset 0 --length 0x40
python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/nps2ram.py STATE list --gp 617EF0 --start '[gp-748]' --skip-head --next 0 --fields 10:s16:id,16:u16:flags
```
`--space spr|vum` addresses the scratchpad or VU memory. Addresses are hex (`0x` optional); kseg0/kseg1 mirrors (`0x8xxxxxxx`, `0xAxxxxxxx`) are masked for RAM. `info --verify` also recomputes the body FNV (pure Python: about 10 s for 40 MB).

`list` walks a singly linked list: `--start` is a small expression (numbers, `gp`, `+`, `-`, `[expr]` = the 32-bit word at that address; numbers in an expression are decimal unless `0x`), `--skip-head` begins at the head node's next pointer, `--next` is the next-pointer offset, `--fields OFF:TYPE:NAME,...` prints fields (u8 u16 s16 u32 s32), `--reg NAME=VALUE` adds registers to the expression.

## Things to know

- zstd: it uses Python 3.14's `compression.zstd`, else the `zstandard` module, else the `zstd` command.
- gp is not decoded from the MACH chunk (a runtime struct); give it yourself: the value the game's crt0 loads (visible in the ELF's first instructions; UN5 0x617EF0).
- The state is the machine at the save point, not at boot: overlays loaded later, structures built by then are all visible; things freed again are not.
- A state from the 2.2 host carries `frame` at offset 120. ORCH's scratch `ovcmp.py` printed offset 128, which is `now` (cycles), not the frame.

## Status

Written for Nimbus 2.2 (lane TOOLS) from ORCH's `st.py`, `ovcmp.py`, `ovfind.py`, taught by Ultimate Ninja 5. Proven 2026-11-14 on the desktop:

- UN5 `~/un5-port/runs/h010/f2665.nps2` (read only): `info` gives game SLES55605, frame 2665, 9 chunks; `find --file BTL.BIN:0:32` gives exactly one hit, `0x006C6D00` (header `MWo3`, id 1, load 0x6C6D00, name `BTL_product.bin`; `find --ascii MWo3` gives 0x6C6D00 and 0x8F3D00, the text overlay); `cmp 6c6d00 BTL.BIN` over the 0x40 header bytes: 0 of 16 words differ; `list --gp 617EF0 --start '[gp-748]' --skip-head` walks the five tasks (ids 8..12, `0xB62FE0 -> 0xB63C50 -> 0xBD44A0 -> 0xBD42A0 -> 0xBD4500 -> 0`), identical field for field to ORCH's `st.py` output.
- BT3 `games/SLUS21678/quick-versus/start.nps2` (frame 3800): `info --verify` MATCH of the body FNV (eee5f4a6c01ca4d0); `cmp 100000 SLUS_216.78 --offset 0x1000 --length 0x20000`: RAM at 0x100000 equals the ELF's text, 0 of 32768 words differ. `info` also works on the Infinite World and Super DBZ start states.

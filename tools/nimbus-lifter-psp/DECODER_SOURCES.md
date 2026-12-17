# Decoder sources and licence record (psprecomp / allegrex.py)

Everything in allegrex.py, census.py and tests/ was written from scratch.

Consulted / relied on:
- MIPS32 Release 2 architecture manual knowledge (instruction formats, SPECIAL /
  REGIMM / SPECIAL3 / COP0 / COP1 layouts), recalled from general knowledge.
- LLVM 20.1.8 `llvm-mc` (Apache-2.0 with LLVM exception), used only as a runtime
  test oracle (`--disassemble` / `-show-encoding`). No LLVM source was read or copied.
- https://www.ppsspp.org/docs/psp-hardware/cpu/allegrex-overview (fetched
  2026-11-05). It contains no opcode encodings (VFPU is two sentences, page ends
  "To be continued..."), so nothing was taken from it beyond "Allegrex has a
  VFPU, the FPU is single precision".
- No uofw/upspd pages were fetched in this lane.

NOT consulted: PPSSPP source, pspdev binutils-gdb `mips-opc.c` or any other GPL file.

Provenance caveat for Allegrex-only integer encodings (no oracle available;
these are from the author's recollection of the public Allegrex ISA layout and
are covered only by hand vectors, plus the operand-shape cross-check below):
- SPECIAL funct 0x16/0x17 clz/clo, 0x1C/0x1D madd/maddu, 0x2E/0x2F msub/msubu
  (Allegrex puts these in SPECIAL, not MIPS32 SPECIAL2): cross-checked by
  re-encoding to the MIPS32 SPECIAL2 layout and disassembling with LLVM.
- SPECIAL funct 0x2C/0x2D max/min, SPECIAL3 BSHFL sa=3 wsbw, sa=0x14 bitrev,
  SPECIAL2 (0x1C) halt (0x70000000), mfic (funct 0x24), mtic (funct 0x26):
  hand vectors only. Opus: please confirm against the real binary / an
  independent allowed doc before trusting these.
- rotr/rotrv, ext, ins, seb, seh, wsbh are standard MIPS32r2 and LLVM-verified.

VFPU (superseded): the earlier skeleton paragraph below no longer applies; see the VFPU section at the end.
Original note: no allowed source available gave encodings, so all VFPU-space words
decode as UNKNOWN-VFPU (see VFPU_GAPS.tsv and README). Major-opcode slots that
cannot hold anything else (0x12 COP2, 0x18/19/1A/1B, 0x32/34/35/36/37, 0x3A,
0x3C/3D/3E/3F) are classified `kind="vfpu"` so the lifter can find and count
them. Slot hints for load/store (lwc2/ldc2/swc2/sdc2 positions) are recorded as
`slot_hint`, not asserted as mnemonics.

## VFPU (lane L2b)

- Encodings: https://pspdev.github.io/vfpu-docs (public documentation page,
  fetched 2026-11-05). The page's per-instruction bit-field diagrams are SVG; the
  fixed bits and field extents were extracted by script (label x-positions ->
  bit numbers) into `vfpu_table.py` (269 entries). Facts only; no prose or
  pseudocode copied.
- LICENCE FLAG for Opus: the GitHub repository behind that page (pspdev/vfpu-docs)
  reports a GPL-3.0 licence (GitHub API, 2026-11-05). The task allowed public
  documentation pages and forbade GPL *files*/source; the rendered page was read,
  the repository was not cloned or read. Opus must decide whether encoding facts
  taken from it are acceptable. `vfpu_table.py` is isolated so it can be replaced
  by a table re-derived purely from the binary (VFPU_EVIDENCE.md has the data to
  do it for the 87 confirmed mnemonics) if the answer is no.
- Register-field conventions (S/C/R/M/E naming, bit 5 = transposed, bit 6 = pair/trio
  start) follow the documentation page's register-set section; the `E{m}{start}{line}`
  naming is an extension by analogy (docs show only M in the matrix table).
- Operand typing of mixed-size ops is standard VFPU typing from general knowledge.
- Corrections found in the real binary: sv.q bit 1 is the `wb` flag (diagram shows 0).
- Not consulted: PPSSPP source, binutils mips-opc.c, any other GPL source.

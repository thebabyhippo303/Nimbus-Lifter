# psprecomp - Allegrex decoder (lane L2, Nimbus 1.6)

Python 3, stdlib only. Decoder for the PSP CPU (Allegrex): MIPS32r2 integer ISA,
single-precision COP1, Allegrex extensions, and the VFPU (decoded by `vfpu_table.py`: the main executable decodes 17,553 / 17,553 VFPU-slot words; the 11 overlays leave 1,322 words UNKNOWN-VFPU, all of them data inside executable sections: 1,148 x 0xffffffff padding, ASCII text, one float; see VFPU_HISTOGRAM.md).

## Usage
    from allegrex import decode, decode_blob, decode_vfpu
    i = decode(0x10220004, 0x08804000)   # -> Insn
    i.mnemonic, i.kind, i.text, i.target, i.delay_slot, i.likely, i.reads, i.writes
    for ins in decode_blob(bytes_le, base): ...

Insn fields: word pc mnemonic kind(alu|branch|jump|mem|fpu|vfpu|cop0|syscall|nop|unknown)
rs rt rd sa fs ft fd imm target delay_slot likely conditional is_call is_return
is_indirect mem_size is_load is_store reads writes (strings: r1..r31, f0..f31,
hi lo fcc fcr31 mem ic cop0:N; r0 never listed) text extra. `fallthrough` is the
address after the delay slot. Text uses `$N` / `$fN`, decimal immediates, absolute
hex branch/jump targets. Unknown words: kind "unknown", text `.word 0x...`.
Likely branches annul the delay slot when not taken. Branch targets are
pc+4+(simm<<2); `j/jal` regions come from (pc+4)&0xF0000000.
Decoder is strict about reserved (should-be-zero) fields -> `unknown`, except sync.

## Census
    python3 -I census.py BLOB --base 0x08804000 [--offset N --length N] [--gaps VFPU_GAPS.tsv]
    python3 -I census.py --synth 200000          # generated corpus
Prints class counts, mnemonic histogram, unknown-word list and VFPU histogram;
`--gaps` writes VFPU_GAPS.tsv (word, pc, count; first pc seen).

## Tests
    cd MASTER-TOOL-MIRROR/tools/psprecomp && python3 -I -m unittest discover -s tests
    ALLEGREX_TEST_N=20000 python3 -I -m unittest discover -s tests   # bigger corpus
Needs llvm-mc (/usr/lib/llvm-20/bin/llvm-mc); skipped if absent. Prints stats at the end.

## Files
allegrex.py, census.py, tests/{test_allegrex.py,llvm_oracle.py}, DECODER_SOURCES.md, VFPU_GAPS.tsv (header only until real binary).

## PROGRESS
- [x] Integer ISA (alu, shifts, rotr, mult/div, madd family, branches incl. likely/link, jumps, loads/stores, traps, sync/synci/cache/pref)
- [x] COP0 mfc0/mtc0/ei/di/eret, Allegrex halt/mfic/mtic
- [x] COP1 single: arithmetic, round/trunc/ceil/floor/cvt, compares, moves, bc1*
- [x] clz/clo, ext/ins, seb/seh, wsbh/wsbw, bitrev, movz/movn, max/min
- [x] LLVM differential (see test stats), branch/jump semantics tests, census tool
- [ ] VFPU: all sub-encodings (needs an allowed source; currently UNKNOWN-VFPU)
- [ ] Allegrex-only encodings confirmed against the real decrypted binary
- [ ] Run census on ~/ttt-intake/decrypted/ on the mini PC and populate VFPU_GAPS.tsv
- [ ] IR shape (Opus decision)

VFPU: `vfpu_table.py` + `allegrex.py` decode every VFPU word of the main executable (17,553 / 17,553); the 11 overlays leave 1,322 UNKNOWN-VFPU words that are data inside executable sections (see VFPU_EVIDENCE.md, VFPU_HISTOGRAM.md). Tools: `extract_code.py` (code ranges from EBOOT + overlays), `census_all.py`, `vfpu_evidence.py`. Tests: `python3 -m unittest discover -s tests`.

## Release core pipeline (fixa3c, review F1/F3; details NOTES-COREPERF.md, games/ULUS10537/ADR-4)
One canonical seed list, one lift, one split, one set of flags, on every platform (the identity hash folds the entry count, so cores from different lifts refuse each other).
1. Seeds: `seeds/ULUS10537.tsv` (address, region, kind, note). `python3 -I lift.py ... --seeds seeds/ULUS10537.tsv --seeds-only` validates it and prints the resolved list and count without lifting. New runtime NO_ENTRY traps are appended by `seeds_from_log.py SEEDS BOOT.log...` (or `relift_loop.sh`).
2. Lift + split: `lift.py --main ... --iso ... --overlays-tsv ... --out DIR --tus 64 --seeds seeds/ULUS10537.tsv` writes `DIR/split` with `MANIFEST.txt` and `SOURCE.sha256`.
3. Build: `NIMBUS_PSP_INCLUDE=runtime/nimbus-cpu-psp/include build_lifted.sh SPLIT -O2 OUT` compiles with ALL flags in `runtime/nimbus-cpu-psp/determinism.flags`, exits 1 on any compile or link error (no binary is left behind), and writes `OUT/CORE-PROVENANCE.txt` (split SOURCE.sha256, seed sha256, flags, core sha256).
4. PGO (optional; -O2 without it is the fallback): `pgo_core.sh train` then `pgo_core.sh build`. Release training (RELIFT-C2): menu/1v1/2v2 plus the MODES-A Customize script with `PGO_CUSTOMIZE_SEED=<unlocked save dir> PGO_CUSTOMIZE_DIGEST=43fdf5fc3dfd3adc` (must reach its `# END` field with 0 LOUD TRAP); `build` appends the profdata sha256 and its PGO.txt hash to CORE-PROVENANCE.txt. `build` refuses a profile that is not recorded in a `PGO*.txt` next to it or was trained on a different split `SOURCE.sha256`, and fails on out-of-date profile warnings. If the seeded core changes the menu/1v1/2v2 digests, re-baseline `pgo_core.sh` and NOTES-COREPERF.md together.
5. `host-n6/psp_tools/relift_loop.sh` and `relift_modes.sh` are dev bring-up loops: their cores never ship (they exit 2 under RELEASE=1).

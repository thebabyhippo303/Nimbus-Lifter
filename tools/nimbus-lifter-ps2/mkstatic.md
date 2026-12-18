# mkstatic.py: cover ELF microcode missing from generated arrays

## Why it exists

Infinite World (Nimbus 1.8, SLUS21842) taught the coverage approach: replay
ELF microcode uploads and find starts for code not represented by the generated
VU1 diagnostic arrays. UN5 (2.2) reused it after real-start discovery. The
[static-entry guide](../../NIMBUS-PS2-RESEARCH/tools/mkstatic_entries.md) and
[round driver](vu1round.md) describe that lineage.

It complements [mkstatic_entries.py](../../NIMBUS-PS2-RESEARCH/tools/mkstatic_entries.md):
real captured/block starts and a coarse cover of remaining words answer
different questions. This script is not an execution/exactness test.

## What it does

Standard-library Python 3; imports sibling `vu1aot.py` from its own folder
(`mkstatic.py:1`–`:3`, the 2.2 path fix). Four positional arguments:

| Position | Input/output |
|---|---|
| 1 `CHAINS.pkl` | Trusted pipeline pickle from `elfmpg.py`: upload chains whose records contain offset, VU address, pair count, metadata and payload bytes. |
| 2 `SOURCE_DUMP` | Existing dump directory copied in full into the output. |
| 3 `COVER_DUMP` | Output directory: **removed recursively if it already exists**, then replaced with a copy of SOURCE_DUMP. |
| 4 `NATIVE_C` | Generated `vu1_native.c` text whose `vnd_pcs_N[]` / `vnd_raw_N[]` arrays are parsed. |

The entire script is positional top-level code. It has no argparse interface,
help option, dry-run, game selector, same-path check or refuse-existing guard.

Source algorithm (`mkstatic.py:6`–`:28`):

1. Parse those diagnostic PC/raw arrays. At each PC, collect represented words
   with the **low 11 bits cleared for every pair**, not just patched branches.
2. Start a blank 16 KB micro-memory image per chain; apply its block uploads
   in order. A block needs cover if any uploaded pair is absent from that PC's
   masked-word set.
3. Deduplicate uncovered blocks by upload address plus payload hash. Snapshot
   the micro image and name it with the first 16 hex digits of SHA256; write
   each newly encountered image as `COVER_DUMP/KEY.imem`.
4. Greedily take the smallest remaining uncovered PC as a start; subtract all
   PCs statically reachable from it; repeat until that block's uncovered PCs
   have been covered.
5. **Overwrite** `COVER_DUMP/static_programs.txt` with the resulting
   `KEY HEX_START[,HEX_START...]` lines. Print `unique uncovered blocks`,
   `images`, and `total starts`.

The copied recorded `programs.txt` stays a recorded list. The copied static
list does not survive step 5; preserve any original static rows through the
round driver's subsequent `cover-entries` merge before final generation.

## How to use it

The following is an **unexecuted** example for an authorized build machine.
All game data and generated work are outside the source tree. `COVER_DUMP`
must be a fresh, separate path from SOURCE_DUMP, NATIVE_C and the lift; nothing
valuable may already live there. The script itself does not enforce that.

```sh
python3 -I "$TREE/MASTER-TOOL-MIRROR/tools/ps2recomp/mkstatic.py" \
  "$CHAINS" "$SOURCE_DUMP" "$COVER_DUMP" "$LIFT/vu1_native.c"
```

Before this step, generate preliminary native code from the real/static
starts so argument 4 has the expected arrays. Afterward:

1. Preserve original source static rows in the cover static list; the
   [round driver's `cover-entries` stage](vu1round.md) performs that merge.
2. Generate from COVER_DUMP with the game's selected flags. For UN5, own
   entries splits multi-start cover lines into individual programs:

   ```sh
   python3 -I "$TREE/MASTER-TOOL-MIRROR/tools/ps2recomp/vu1native.py" \
     --dump "$COVER_DUMP" --out "$LIFT" \
     --efu-zero --own-entries --carry
   ```

3. Build/check only under separate run authorization. Coarse static cover
   does not prove a runtime match, complete scene coverage or model equality.

The pipeline order, including discovery before cover, is in the
[exactness playbook](../../NIMBUS-PS2-RESEARCH/tools/VU1-EXACTNESS-PLAYBOOK.md).
Use an actual game ELF's chain file; UN5's plan identifies `chains-real.pkl`
as its input rather than ad-hoc static rows (`TTT/UN5_2_2/PLAN-2.2.md:121`).

## Things to know

- Existing overwrite behavior is intentional shipped-tool behavior; this
  guide does not change it. ORCH declined a refuse-existing change. The round
  driver adds its own fresh-cover guard on its side (`vu1round.md`).
- SOURCE_DUMP==COVER_DUMP would remove the source before copying it. A nested
  destination/source can likewise be destructive or invalid. Keep separate
  external work paths and the owner's backups for existing work products.
- Array parsing depends on the generator's textual format. There is no
  explicit “no arrays parsed” refusal: an empty represented set produces
  broader cover. Verify source versions/counts before interpreting the result.
- Clearing 11 bits is a **coarse coverage rule**. Counts are not strict
  pair-by-pair equality, a successful dispatcher selection, or evidence that
  any generated program was executed.
- The script does not implement mkstatic_entries.py's loaded-reach rejection
  or provenance report. It does not prove the snapshots equal a real runtime
  image. Full-program matching may still reject a static program whose reach
  includes code not resident in the real upload sequence.
- Multi-start cover lines can union several reaches when generated without
  own entries; with `--own-entries` each listed start gets its own program.
  Neither choice makes invented starts into recorded evidence.
- Keep static cover in `static_programs.txt`, never append it to recorded
  `programs.txt`. `extra_starts.txt` contains observed JR/JALR pair targets,
  not cover starts, resume points or guesses. See
  [vu1native.md](vu1native.md) and [vu1jrscan.md](vu1jrscan.md).
- Game-derived images, chains and generated C belong in external work areas;
  no such input is needed merely to read this guide.

## Status

documented from reading the source on 2026-11-14; the tool was not run.


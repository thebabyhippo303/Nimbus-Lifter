# vu1native.py: VU microcode to native C

## Why it exists

Infinite World (Nimbus 1.8, SLUS21842) taught the native VU1 path: compile the
microprograms the game uploads into straight-line SIMD C, with uncompiled code
reported loudly. Budokai Tenkaichi 3 taught the optional fast forms. Naruto
Ultimate Ninja 5 (2.2, SLES55605) exposed entry-label and loop timing problems
and added VU0 micro generation. Origins are in `vu1native.py:3`, `:18`, `:609`.

This guide describes the source read on 2026-11-14. It does not certify a
particular generated program, core or picture. See the
[exactness playbook](../../NIMBUS-PS2-RESEARCH/tools/VU1-EXACTNESS-PLAYBOOK.md).

## What it does

Standard-library Python 3, importing sibling `vu1aot.py` from its own tool
folder; invoke with `python3 -I`. It generates C and updates work-folder lists;
it does not compile or run the generated C.

1. Read recorded image/start pairs and optional static starts/jump targets.
   `--discover` first adds new recorded programs from other capture folders.
2. Walk reachable instruction pairs. Compatible runtime-patched B/BAL variants
   may share a program, with patched targets read from micro memory. Different
   code reaches stay separate (`vu1native.py:571`).
3. Generate local vf/vi/ACC/Q/P/I/R/flag state, pair operations, branches/delay
   slots and exits. Q/P latency, flags and register interlocks are resolved
   during generation, not by a runtime cycle counter (`:8`, `:115`, `:188`).
4. Emit a dispatcher that checks every reachable pair under its mask; cached
   candidates are checked again against the current uploaded micro memory.
   No matching program returns 3 for the host's loud missing-program path.
5. With own entries, a dynamic jump commits/writes back state and returns 4;
   generated `native_run` re-dispatches at the saved target. Its loop permits
   at most 4,096 dispatch hops before a loud trap/return 1. A jump in an E-bit
   delay situation has its own loud trap (`:434`, `:816`).

Required `DUMP/programs.txt` contains two whitespace-separated fields per
nonblank line: `IMAGE_KEY HEX_START`. `DUMP/IMAGE_KEY.imem` contains the uploaded
micro image. There is no comment grammar for these recorded rows. The same
start PC under another image can be another program.

Optional inputs:

- `DUMP/static_programs.txt`: `IMAGE_KEY HEX_START[,HEX_START...]`. These are
  static inputs, not recorded invocations. With own entries, comma lists are
  split into separate starts. Without it, one line initially forms a union of
  reaches; identical static reaches may collect additional single-start
  entries (`:677`).
- `DUMP/extra_starts.txt`: whitespace-separated hexadecimal **pair PCs**, used
  for dynamic JR/JALR targets. Valid VU1 pair PCs are 0..0x7ff. Only observed
  dynamic targets belong here; a recorded MSCNT resume point is not evidence
  of a JR target. The parser reads values, not a provenance certificate.

Output unit prefix `V` is `vu1` normally, `vu0` with `--vu0`:

| Work-folder output | Meaning |
|---|---|
| `Vn_*.c` | One generated translation unit per program; suffixes disambiguate identical code with different entry sets. |
| `V_native_common.h` | Shared macros/includes for the generated functions. |
| `V_native.c` | Function declarations, diagnostic arrays, selection/dispatch and ABI-2 AOT table. |
| `V_programs.log` | Recorded-program hashes, reaches, entries and input keys; written before static inputs are added. |
| `MANIFEST.txt` | Existing unrelated entries retained; unit's old generated entries replaced by new ones. |
| `vu1_fast.h` | Copied beside outputs when `--fast` is selected. |

Generation removes existing `Vn_*.c` files in `--out` before writing the new
set. It overwrites the unit's common header, dispatcher and log and rewrites
the manifest. It may leave partial outputs on failure. Use authorized,
backed-up work products outside the source tree (`:675`, `:718`, `:840`).

## How to use it

All examples are **unexecuted**, for a separately authorized build machine.
`TREE` is the chosen source snapshot; DUMP, captures, lift and generated files
live in its external work area. Keep input snapshots before discovery.

```sh
python3 -I "$TREE/MASTER-TOOL-MIRROR/tools/ps2recomp/vu1native.py" \
  --dump "$DUMP" --out "$LIFT"

python3 -I "$TREE/MASTER-TOOL-MIRROR/tools/ps2recomp/vu1native.py" \
  --dump "$DUMP" --discover "$CAPTURE_1" --discover "$CAPTURE_2" \
  --out "$LIFT"
```

Every CLI option (`vu1native.py:605`–`:617`):

| Option | Source behavior / default |
|---|---|
| `--dump DIR` | Required. Main image/start input folder; also the destination modified by discovery. |
| `--out DIR` | Required. Generated-source/lift folder, created if needed; existing generated files are replaced as above. |
| `--discover DIR` | Repeatable, empty by default. Read another folder's recorded rows/images, deduplicate by reachable code **and start**, copy new images into `--dump` and append its `programs.txt`. It does not merge that capture's static list automatically. |
| `--baseline DIR` | Empty by default. Read image keys from its recorded `programs.txt`. These identify baseline-derived recorded programs for recorded-entry sharing; later-only programs keep their own discovered entries. Intended to preserve the proven set's entry behavior. It is not a saved-C restore and does not enable own entries or carry. |
| `--fast DIR` | Empty by default. Select programs whose input keys match `.imem` basenames in DIR for the BT3 fast-header route; an empty selection directory is refused. The code selects by keys, not a game-ID argument. It also uses range/ masked-pair coverage with early failure in the dispatcher. |
| `--fast-header FILE` | Empty by default. Only used with `--fast`; otherwise the tree's `games/SLUS21678/natives/vu1/vu1_fast.h` is used. Missing header is an error; the header is copied into `--out`. |
| `--efu-zero` | Off by default. For reciprocal EFU forms ERSADD 0x71, ERLENG 0x73, ERSQRT 0x79 and ERCPR 0x7a, emit zero when the tested squared-length/scalar argument is zero, matching the model instead of evaluating reciprocal zero (`:415`). It does not implement general saturation or all exceptional-float rules. |
| `--own-entries` | Off by default. Each distinct code/start is its own program. Recorded entries are not offered to other containing programs; variant merging requires equal entry sets; static code/start identity stays separate. Listed dynamic targets present in a jumping image become programs of their own. JR/JALR leaves with return 4 and native_run re-dispatches; missing target programs still return 3. |
| `--carry` | Off by default. Preserve in-flight state at control-flow labels using state-specialised code copies, as detailed below. |
| `--vu0` | Off by default. Require recorded images of exactly 4 KB; mirror them for the reach walk, then refuse recorded reaches/start PCs outside 512 VU0 pairs. Rewrite generated memory bases to VU0 micro 0x11000000/data 0x11004000 and data wrapping to 256 quadwords; use `vu0` filenames/export. XGKICK/XTOP/XITOP become loud traps. Cannot combine with `--fast`. This is generation, not a VU0 execution proof. |
| `-h`, `--help` | Argparse usage/options; no generation. No `--dry-run` option exists. |

UN5-style selected opt-ins, not a default for every game:

```sh
python3 -I "$TREE/MASTER-TOOL-MIRROR/tools/ps2recomp/vu1native.py" \
  --dump "$COVER_DUMP" --out "$LIFT" \
  --efu-zero --own-entries --carry

python3 -I "$TREE/MASTER-TOOL-MIRROR/tools/ps2recomp/vu1native.py" \
  --vu0 --dump "$VU0_DUMP" --out "$LIFT" \
  --own-entries --carry
```

VU0 generation has its own flag selection; running the VU1 command with carry
does not pass carry to a later VU0 invocation. Other games' proven inputs/options
remain unchanged until a separately chosen change is validated.

## Things to know

- **Carry is per distinct in-flight state, not only equal incoming edges.**
  `rel_sig()` describes pending Q/P visibility, pending flag snapshots and
  register-ready interlocks relative to the current cycle. Each new signature
  at label L gets its own code copy and carry variables. Matching signatures
  reuse that copy; nothing pending uses the plain label. `CARRY_COPIES=6`
  bounds specialised copies per label. Further distinct states commit pending
  results and use the ordinary form (`:152`–`:181`). The current help text's
  older wording about differing states does not fully describe this code.
- Read `carry: ... state-specialised label copies, ... edges kept the commit
  form`. A nonzero fallback count needs investigation on representative input,
  not an assumption that carry made every join exact. These printed totals are
  accumulated in the non-fast emission branch (`:749`–`:768`).
- Without own entries, baseline image keys govern the global recorded-entry
  expansion. Static starts are excluded from that expansion. A baseline does
  not guarantee byte identity on its own: measure it on unchanged snapshots
  (`:724`–`:732`).
- Fast forms trim state loads/stores and may use lazy flag variants. Programs
  reading MAC/STATUS retain the reference form. `--fast` is the BT3 opt-in
  described by the source, not a general exactness repair (`:744`–`:767`).
- Both own-entry dynamic re-dispatch and normal label exits can commit state;
  neither option by itself proves all program/control-flow shapes. Preserve
  jump targets discovered from records and re-run discovery after entry sets
  change. Programs that used to be labels can now be genuine missing programs.
- The generated `native_selfcheck` returns zero; it is not a semantic test of
  emitted code (`:833`). The generated provenance comment still names
  SLUS-21842 even for other inputs; this is a comment, not a game-ID selector.
- The summary's “dumped runs” is the input image/start count, including added
  target inputs with own entries; it is not the host's invocation count or a
  measured scene/frame span (`:666`, `:845`).
- Generated code depends on the runtime headers/model/build flags and thread
  FP environment. The current native helper default is `VN_SATURATE=0`, despite
  the generator header's general saturation description
  (`runtime/nimbus-ps2-hle/src/ps2_vu1_native.h:18`). Do not infer hardware
  correctness, strict whole-state equality or a correct picture from a
  successful generation or [vu1diff](vu1diff.md) exit alone.
- The default-unchanged comparison needs a full copy of the tool folder for
  each candidate, including sibling imports, identical inputs and a file-byte
  comparison. The playbook describes that method; it was not run for this doc.

## Status

documented from reading the source on 2026-11-14; the tool was not run.


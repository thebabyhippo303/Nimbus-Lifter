# shotsheet.py: one contact sheet for host PAM and oracle PNG shots

## Why it exists

Naruto Ultimate Ninja 5 (Nimbus 2.2, SLES-55605) taught this tool. The host used
`TTT/UN5_2_2/codex-src/sheet.py` for PAM shots; the oracle used `osheet.py` for
PNG window captures. Both use Pillow. This tool combines their readers/crop
method with reusable selection, columns, scaling and labels. It has no game or
machine paths in its implementation. Neither source script was changed.

## What it does

Reads files, quoted globs or nonrecursive shot folders, selecting `.pam` and
`.png` case-insensitively. Paths are resolved, deduplicated and naturally sorted
by their full paths, so `f2` precedes `f10` within a folder. Selection order is
**natural sort -> every Nth starting with the first -> last N of that result**.
For example, f1/f2/f3/f10/f20 with every 2 and last 2 selects f3/f20.

PAM input is one binary P7 image with positive WIDTH/HEIGHT, DEPTH 3 (RGB) or 4
(RGB_ALPHA), and MAXVAL 255. TUPLTYPE must match if supplied; otherwise it is
inferred from depth. Header comments, CRLF and reordered fields are accepted.
The header is read line by line, so binary payload bytes that resemble ENDHDR
are harmless. Duplicate/unsupported header fields, unsupported depths/16-bit
samples, and truncated or trailing payload are refused.

PNG input is decoded by Pillow. PNG crop modes:

| Mode | Action |
| --- | --- |
| `oracle` (default) | Crop to `--png-box`, clamped to the actual image bounds, then trim the non-black bounding box. Default box is `(0, 22, 1050, 640)`, directly from `osheet.py` to exclude that window's menu/status bars. |
| `nonblack` | Trim non-black bounds of the whole image; no window-box crop. |
| `none` | Keep the whole image, useful for already-cropped frames. |

An all-black crop keeps its region rather than failing. An oracle box that
does not intersect the image is an error. Invisible RGBA pixels are composited
on black for bounding-box detection. PAM is never cropped by PNG options.

Each selected image is scaled, preserving aspect ratio; dimensions are
`max(1, floor(original * scale))`. Cell width/height are the largest scaled
image dimensions. Images are placed at the top left of cells. Remaining space
and empty cells use RGB `(32,32,32)`. Alpha is preserved while reading/scaling,
then composited on that background. Output is RGB PNG.

Labels use a 14-pixel strip above each image, with yellow default-font text
clipped to the cell width. `--label name` uses the basename including extension;
`stem` omits the extension; `index` is a one-based selected-shot index, not a
game frame number; `none` removes both text and strip.

## How to use it

Pillow is required, as in both source scripts. Numpy is not used. Run with
`python3 -I`; `-B` also prevents bytecode files during these lane checks.

Illustrative UN5 paths, **not executed on game pictures**. Use an existing
output folder outside the source tree for real captures:

```sh
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/shotsheet.py \
  --output /work/SLES55605/sheets/host-candidate.png \
  --columns 6 --scale .5 --label name --every 3 --last 24 \
  '/work/SLES55605/runs/w014/shots/f*.pam'

python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/shotsheet.py \
  --output /work/SLES55605/sheets/oracle-candidate.png \
  --columns 4 --scale .5 --label stem --png-crop oracle \
  --png-box 0 22 1050 640 '/work/SLES55605/oracle/window*.png'
```

For already-cropped PNG frames, use `--png-crop none`. For a different window
layout, supply its bounds as `--png-box LEFT TOP RIGHT BOTTOM` or choose another
crop mode. The default box is a configurable lesson from the supplied script,
not automatic menu/status-bar detection.

`--columns`, `--every`, `--last` must be positive integers. Scale must be positive
and finite. Default columns 6, scale 1, label name, every 1, no last limit.
Folders are scanned one level only; a glob/path with no matches is an error.
A matching folder must contain PAM/PNG files. An existing output (including a
symlink) is refused, and the parent must already exist. Saving uses exclusive
creation, so a sheet never overwrites an input or an earlier sheet.

```sh
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/shotsheet.py --help
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/shotsheet.py --output /work/preview.png \
  --every 5 --last 12 --dry-run '/work/shots/f*.pam'
```

Dry-run checks selection/options and prints paths; it reads no image pixels
and writes no output. Return 0 means a sheet was saved or a preview completed;
return 2 means invalid arguments, input, decode or output handling.

Tests create only synthetic solid colors and rectangles in private temporary
folders beside the test, then remove their own folders. To append every
synthetic file creation/deletion to this lane's existing ledger, as done here:

```sh
shotsheet_test_stamp=$(date -Iseconds)
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/tests/test_shotsheet.py \
  --ledger TTT/UN5_2_2/CODEX-EDITS.tsv --ledger-time "$shotsheet_test_stamp"
```

The optional audit arguments belong to the test only; they require an existing
ledger and a supplied run timestamp. Without them, tests still clean up their
synthetic files but do not write an audit ledger. The production tool never
hard-codes a lane ledger or creates scratch directories.

## Things to know

- Real shots/contact sheets are game pictures and belong outside this source
  tree. This lane used only explicitly authorized synthetic test images, all
  deleted by the tests. Do not point at discs, extracted data or textures.
- Non-black trimming follows `osheet.py`. Dark scenes and non-black window
  furniture can make its bounds unsuitable; inspect the result and adjust the
  crop settings. No current game/window crop was verified by this lane.
- Mixed image dimensions are padded rather than distorted to one size. Long
  labels are clipped rather than widening cells. Re-running with the same
  output path refuses; choose a new path.
- Pillow loads selected images and the full sheet into memory. Choose scale,
  sampling and columns appropriate to the capture set; no large-sheet or
  performance measurement was run here.
- No GPL/LGPL or third-party source was copied. The only extra library used was
  the already available Pillow, which both read-only source scripts use.

## Status

2026-11-14, CODEX lane, tool 4. Pillow on the laptop: **12.1.1**. Ran only light
checks with synthetic image files:

- The ledger-enabled test command above ran twice: initially 22 passed with two
  Pillow getdata deprecation warnings in test assertions. After a `cp -p`
  backup, those two assertions were changed to getpixel; final run:
  **22 tests**, `Ran 22 tests in 0.030s`, `OK`, no warnings displayed.
- Each run reported `Synthetic scratch files: created=41, deleted=41; temp
  folders removed=True; ledger=appended`. Across both runs all **82 files**
  have creation/deletion rows and no fixture or temporary folder remains.
- Checks covered RGB/RGBA PAM pixels, header validation, oracle/non-black/none
  PNG crops, alpha-aware bounds/composition, natural selection order, scaling,
  labels/padding, real synthetic PNG output, overwrite refusal, errors and
  dry-run no-read/no-write behavior through the tool's main entry function.
  The CLI entry function saved a synthetic 8x2 PNG and its dimensions/colors
  were read back. That file was deleted by the test.
- `python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/shotsheet.py --help`: exit 0, usage printed.
- A separate read-only inventory check confirmed 82 created/deleted ledger
  paths, zero remaining files and zero synthetic temporary folders.

**NOT VERIFIED:** real host/oracle pictures, current oracle-window crop bounds,
large sheets, image quality by visual inspection, games or launcher behavior.
No build, game, emulator, network, ssh or device operation ran. No game data or
game pictures were created. Stopped before tool 5.

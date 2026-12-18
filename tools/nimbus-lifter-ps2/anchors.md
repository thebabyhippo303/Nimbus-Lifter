# anchors.sh: shipped-game regression reports

## Why it exists

The header calls for these anchors after shared lifter/runtime/host edits,
comparing shipped PSP/PS2 paths with the 2.0 baseline. Game that taught it:
**not stated**. The source covers Infinite World, Super DBZ, Tag Team, Another
Road, Shin Budokai and Ridge Racer 2; coverage is not an origin attribution.

## What it does

Takes one new OUTDIR, creates ps2/psp subfolders, records binary identities in
BINARIES.txt, and launches headless host checks concurrently. PS2 checks compare
return code, final RAM digest, periodic-series hash and traps. Two start-state
builders run as well. PSP checks compare final/periodic digests and loud lines.
Comparisons append `equal` or `different` rows to RESULTS.txt, then print a
sorted report, SUMMARY counts, date and ANCHORS-DONE.

QUICK=1 skips the two long PS2 fight series; the other checks still run. The
script contains fixed expected values and desktop input paths from its named
baseline. It is a development report with no renderer/window, not launcher proof.

## How to use it

Only on the separately authorized desktop WSL, with a fresh work directory:

```sh
bash MASTER-TOOL-MIRROR/tools/ps2recomp/anchors.sh /work/anchors-candidate
QUICK=1 bash MASTER-TOOL-MIRROR/tools/ps2recomp/anchors.sh /work/anchors-quick-candidate
```

Header overrides: PS2_HOST, PSP_HOST, CORES and CORE_<game ID> for the six cores.
The code also reads ME (PSP ME component) and ART (PSP asset). Remaining disc,
input, stick/save and frozen-tree paths are embedded in the script; OUTDIR is
its only positional argument. It uses Bash, host/build inputs and the shell
utilities named in the source. No command above was executed for this doc.

## Things to know

- An existing OUTDIR is refused. The script writes run artifacts below the new
  folder and removes the per-run cards/sticks it creates there.
- It launches several checks in the background and waits; QUICK is a subset,
  not an equivalent full run.
- A `different` comparison is written to the report, not converted into a
  failing process status. Inspect RESULTS.txt/SUMMARY; exit 0 alone is no pass.
- Header notes that rebuilt host/core identities can change start-state bytes;
  RAM digests are then the anchor. This doc does not change expected values.
- It builds start states and runs games; no such work is authorized here.

## Status

documented from reading the source on 2026-11-14; the tool was not run.

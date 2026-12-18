# vu1round.py: one VU1 discovery round

## Why it exists

Naruto Ultimate Ninja 5 (Nimbus 2.2, SLES-55605) taught this tool. ORCH's
`TTT/UN5_2_2/codex-src/round.sh` repeats the Super Dragon Ball Z method from
`mkstatic_entries.py` and the Infinite World coverage method from `mkstatic.py`.
Captures supply real entries; static entries stay in `static_programs.txt`.
Only observed dynamic jump targets belong in `extra_starts.txt`.

UN5 resumes programs mid-way. Treating resume points as labels in other programs
can change flag/Q timing (the hair bug). A jump-outside trap reports its target
in bytes: `pc=0x58` means pair `0xb`, not pair `0x58`. This driver keeps that
conversion and the documented generation order in one place. It changes no
launcher, runtime, renderer, gate, existing tool, or per-game configuration.

## What it does

Standard-library Python 3; run with `python3 -I`. Paths and wrapper commands come
from arguments or JSON, with no game or machine paths in the implementation.
The stages, also the exact names accepted by `--from`, are:

| Stage | Action |
| --- | --- |
| `capture` | Create fresh VU1/VU0 capture folders and run the supplied capture command with `NIMBUS_PS2_VU1_AOT_DUMP` / `NIMBUS_PS2_VU0_AOT_DUMP`. |
| `jump-targets` | Read only the capture log's `VU1 jump outside the compiled program` trap lines and (2.4, `--own-entries` re-dispatch) `VU1 jump target not compiled (native core)` lines; divide hexadecimal byte PCs by 8; merge sorted unique targets into `<dump>/extra_starts.txt`. Reject unaligned, missing or out-of-range PCs. |
| `static-entries` | Run `mkstatic_entries.py CHAINS DUMP CAPTURE...`. |
| `discover` | Run `vu1native.py FLAGS --dump DUMP --discover CAPTURE... --out LIFT`. |
| `cover` | Run `mkstatic.py CHAINS DUMP COVER_DUMP LIFT/vu1_native.c`. Refuse an existing cover destination before starting the round. |
| `cover-entries` | Append missing source `static_programs.txt` lines to the cover dump's list, preserving cover lines and source order. |
| `generate` | Run `vu1native.py FLAGS --dump COVER_DUMP --out LIFT`. |
| `vu0` | Merge current/historical VU0 captures into `vu0_dump`, including its previous list; copy only referenced 4 KB images, refuse conflicting image contents, then run `vu1native.py VU0_FLAGS --vu0 --dump VU0_DUMP --out LIFT`. |
| `build` | Run the supplied build command. |
| `check` | Run the supplied check command. |
| `summary` | Show printed trap-line counts and up to six groups from each log, and the check report's `total traps` lines. A printed-line count is not a total: hosts may limit repeated trap messages. |

`--from STEP` runs that stage and every following stage, inclusively. Prerequisite
files must already exist when resuming. Any failed child command or failed
internal operation stops the round; later stages do not run. Child output goes
to the console with every line containing `relay_key` removed. Summary inputs
are filtered the same way. Command status is not an exactness or launcher proof.

## How to use it

Start by reading the options and previewing your own config:

```sh
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1round.py --help
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1round.py --config ROUND.json --dry-run
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1round.py --config ROUND.json --from static-entries --dry-run
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/tests/test_vu1round.py
```

`--config -` reads JSON from stdin. Every JSON field also has a CLI argument;
CLI values replace the corresponding config value, including lists. Repeat
`--capture-glob`, `--vu0-capture-glob`, `--generator-flag`, or `--vu0-flag` for
lists. For flags beginning with `--`, use `--generator-flag=--own-entries`.
Managed arguments (`--dump`, `--out`, `--discover`, `--vu0`) cannot be passed as
extra generator flags. `--python` selects the executable for existing Python
tools; it defaults to the current interpreter. `frames` must be positive.

`tree` and `work` resolve relative to the invocation directory. All other path
fields and relative capture globs resolve relative to `work`. Tildes in these
path fields are expanded. JSON file location does not change that base.

The three command fields accept argv arrays (preferred) or quoted strings,
split with `shlex.split` **before** template substitution. Tokens stay intact,
including paths with spaces. No shell is invoked. Shell syntax such as `>`, `|`,
`&&` or a bare environment assignment is not interpreted; put those operations
in your wrapper, or use an explicit `env` executable for assignments.

Available template names are every path field in the example below plus
`{frames}`. The optional `variables` object adds string substitutions;
`--var NAME=VALUE` adds or overrides them. Built-in names are reserved. Custom
variable strings are substituted literally, not expanded as paths or templates.
Capture/build/check commands run with cwd `work`; the tool knows none of their
host flags. The wrapper must write the files named by `capture_log`, `check_log`
and `check_report`. This tool does not guess or redirect those locations.

A UN5 example, **not executed**, adapted from ORCH's `round.sh`. Keep this config
in the authorized build machine's work folder, not `games/`. Replace the current
core and candidate names, choose valid capture globs, and review wrapper flags.
ORCH has fixed `mkstatic.py` to import from its own folder (2026-11-14).
Its existing overwrite behavior remains by ORCH decision; this driver keeps
its own refusal of an existing cover destination.

```json
{
  "tree": "~/un5-port/tree",
  "work": "~/un5-port",
  "lift": "../Games/PS2/SLES55605/lift-a7",
  "dump": "../Games/PS2/SLES55605/vu/dump3",
  "cover_dump": "../Games/PS2/SLES55605/vu/dump4-candidate-01",
  "chains": "../Games/PS2/SLES55605/vu/chains-real.pkl",
  "vu0_dump": "../Games/PS2/SLES55605/vu/vu0all",
  "vu1_capture": "vu1cap-candidate-01",
  "vu0_capture": "vu0cap-candidate-01",
  "capture_globs": ["vu1cap1", "vu1cap-*"],
  "vu0_capture_globs": ["vu0cap1", "vu0cap-*"],
  "capture_log": "runs/cap-candidate-01/err.txt",
  "check_log": "runs/chk-candidate-01/err.txt",
  "check_report": "runs/chk-candidate-01/out.txt",
  "pad": "pads/menu3.pad",
  "frames": 9000,
  "generator_flags": ["--efu-zero", "--own-entries"],
  "vu0_flags": [],
  "capture_command": [
    "env", "CORE={work}/build-a18/libSLES55605.so", "TMO=1200",
    "{work}/run.sh", "cap-candidate-01", "{frames}",
    "--no-live-pad", "--pad-script", "{pad}",
    "--memcard-seed", "{work}/../Games/PS2/SLES55605/save/BESLES-55605NARUTO5"
  ],
  "build_command": [
    "env", "JOBS=14", "{work}/build-core.sh", "-O1",
    "{work}/build-candidate-01", "{lift}"
  ],
  "check_command": [
    "env", "CORE={work}/build-candidate-01/libSLES55605.so", "TMO=1200",
    "{work}/run.sh", "chk-candidate-01", "{frames}",
    "--no-live-pad", "--pad-script", "{pad}",
    "--memcard-seed", "{work}/../Games/PS2/SLES55605/save/BESLES-55605NARUTO5"
  ]
}
```

## Things to know

- `--dry-run` prints all remaining external commands with substituted paths and
  descriptions of internal operations. It executes no child commands, creates
  no folders, writes no files, and does not require game data. Capture globs are
  expanded against existing directories. An unmatched glob is shown literally
  in the preview because a future capture may create a matching directory.
  Those literal wildcard arguments are previews, not commands to copy verbatim.
- In a live round, globs are expanded after capture; unmatched patterns and
  non-directories are ignored. The current capture is always included first;
  historical matches are sorted and deduplicated. Match only valid capture
  folders: a matching directory without `programs.txt` causes a failure.
- Existing jump targets are preserved, not certified. The tool cannot determine
  whether an old target was a guess. Start with an audited dump. Resume and
  entry-outside traps never add targets. `vu1jrscan.sh` remains the stronger
  target-discovery route on an appropriately sampled record.
- `dump` must already contain its recorded `programs.txt` and images; `chains`
  must already exist; `lift` and wrapper working inputs must be prepared.
  This tool does not extract game data or discover ELF chains. Trust the chains
  pickle only if you trust its source: the existing generators load it.
- Live work/game paths and capture globs must be outside `tree`. Work folders
  can contain a separate source-tree subfolder, as in the UN5 example.
  Capture paths must be fresh. Cover must be separate from dump/lift and fresh;
  `mkstatic.py` removes its destination. No capture or cover is cleaned up or
  reused automatically. External wrappers remain responsible for their own
  path handling and behavior.
- `--from generate` skips cover creation/entry merging and requires a ready
  cover dump; `--from cover` still requires a fresh cover destination.
  Partial failures leave their work for inspection. Choose a new destination
  or resume at the appropriate later stage; this tool never deletes folders.
- Live generation updates work-folder lists and generated source. Arrange the
  owner's backups and hard-link separation for those work products before an
  authorized live run. No live run is authorized by this hand-back.
- Generator flags are opt-in, shared between discovery and cover generation.
  VU0 flags are separate. No existing gate or generator is changed or bypassed.
  A successful build or zero printed trap lines never proves gameplay,
  exactness on a representative record, completeness, or launcher behavior.
- The lane used Bash/coreutils, ripgrep, and Python 3 standard-library tools
  only. No third-party source, GPL/LGPL code, PCSX2/PPSSPP source, credentials,
  game binaries, game images, network, ssh, or helper agents were used.

## Status

2026-11-14, CODEX lane, tool 1 only. Ran on this laptop:

- `python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/tests/test_vu1round.py`: 10 synthetic tests,
  `Ran 10 tests in 0.021s`, `OK`. They exercise dry-run order, paths with spaces,
  every resume stage, CLI/config overrides, capture-glob ordering, jump units,
  invalid inputs, mocked failure stopping, existing-cover refusal, and output
  filtering. All host/build/generator execution is absent or mocked. No fixtures
  or bytecode are written.
- `python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1round.py --help`: exit 0, usage/options printed.
- `python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1round.py --config - --dry-run` with the
  synthetic JSON recorded in `TTT/UN5_2_2/CODEX-LOG.md`: exit 0, all 11 stages and 8 external-command previews
  printed. Those external commands were not executed.

**NOT VERIFIED:** real capture, image merging, generation, cover generation,
build, check run, real trap reporting, game pictures, gameplay, VU1 exactness,
launcher paths, installations, or release readiness. No build/run, ssh, network,
or device action happened. Stopped before tool 2.

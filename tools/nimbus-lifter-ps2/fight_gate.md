# fight_gate.py: bind fight evidence to one core

## Why it exists

The header distinguishes static ELF coverage from complete real-fight evidence
and requires each proof to name an exact core. Game that taught it:
**not stated**. Platform-specific proof files were added in the source's 1.9 note.

## What it does

`record` reads each RUN_DIR's out.txt, err.txt, frames.txt and fight.ok. It needs
an end-of-run traps/frame line, zero traps/no loud or missing-program messages,
at least the requested frames, and no nearby HALTED text. fight.ok must exist;
the header says it is written only after a real 3D fight picture was examined.
The tool checks the marker's existence, not an image or the marker's contents.

It records core/native-source SHA256 values, save name and run summaries under
`~/nimbus-builds-proof/GAME.txt`, or GAME-PLATFORM.txt with --platform.
`check` loads that proof and checks that it contains the supplied core's hash.
It does not rerun the host or recheck original run files in check mode.

## How to use it

Interfaces for a separately authorized evidence workflow; not executed here:

```sh
python3 -I MASTER-TOOL-MIRROR/tools/ps2recomp/fight_gate.py record GAME /work/core.so /work/lift/vu1_native.c /work/save/BASGAME /work/run1 --platform linux
python3 -I MASTER-TOOL-MIRROR/tools/ps2recomp/fight_gate.py check GAME /work/core.so --platform linux
```

--platform accepts linux, windows or android. Omitting it selects the original
GAME.txt naming. Windows check may fall back to an existing unqualified GAME.txt
for the first older proof, but still checks the exact core hash.

## Things to know

- Save validation in this source rejects the basename `seed`, requires a
  basename beginning `BAS`, and requires a nonempty folder. It is not a general
  regional-save-name validator; a BES-prefixed folder does not pass this check.
- Recording creates/reuses the fixed home proof directory and writes/replaces
  the selected proof file. That destination has no CLI override in this source.
- Existence of fight.ok alone is not independent visual evidence. The header's
  confirmation requirement and the owner's current user-verification boundary
  still apply; this doc does not authorize a run or manufacturing a marker.
- Proof presence/pass output is not proof that a launcher flow works.

## Status

documented from reading the source on 2026-11-14; the tool was not run.

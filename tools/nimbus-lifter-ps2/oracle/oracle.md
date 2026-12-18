# oracle.sh

One PCSX2 black-box oracle script for any disc, on the mini PC.

The working copy is `MASTER-TOOL-MIRROR/tools/ps2recomp/oracle/oracle.sh`. Bash plus Xvfb, ImageMagick (`import`), `xdotool` and `bc` (all on the mini PC already). It starts PCSX2 v2.8.2 from `~/pcsx2-oracle/app`, so it runs on the mini PC; copy it into `~/pcsx2-oracle/` there.

## Why it exists

The oracle (PCSX2 as a black box: pictures, dumps and logs only, never its source) is how a bring-up gets reference pictures and a texture cross-check. In 2.1 BT3 had `oracle21-minipc.sh` (no input) and `oracle21-pad.sh` (pad script as key presses), each with the disc hard-wired; 2.2 made disc-argument copies (`TTT/UN5_2_2/oracle/oracle22-minipc.sh`, `oracle22-pad.sh`). The two differed in more than input: the no-input script rewrote the SHARED `cfg` ini on every run, the pad script made its own settings copy; the pad script's comment said "software renderer" but it set Vulkan; the texture dumps were left inside the run's `cfg` folder. This script is both, with those fixed.

## Usage

```
oracle.sh NAME ISO [-r sw|vk] [-t SECONDS] [-e EVERY] [-p PADFILE] [-o OFFSET_S] [-s SEED_DIR] [-c CARD.ps2] [-n]
```

| Argument | Meaning |
|---|---|
| NAME | run folder `~/pcsx2-oracle/run/NAME`; the script refuses a name that exists |
| ISO | the disc image |
| `-r sw\|vk` | `sw` = GS software renderer (Renderer 13, PCSX2's most exact GS, no texture dumps); `vk` = hardware Vulkan on the machine's GPU (Renderer 14, the only one where GS "Dump Textures" works). Default `vk` with `-p` (as the pad script), else `sw` (as the no-input script) |
| `-t`, `-e` | run seconds (default 600, with `-p` 300) and screenshot interval (default 5, with `-p` 2) |
| `-p PAD` | a host run's pad file (`<frame> <active-low buttons hex>` lines, Sony paddata order, `host-n6/nimbushost-ps2.c` `pad_script_step`), played as key presses with `xdotool` inside the private Xvfb only, at frame / 59.94 s + `-o` seconds (default 1.5) after PCSX2 starts. Keys are the `[Pad1]` bindings of the oracle ini (Return Start, K Cross, L Circle, J Square, I Triangle, arrows) |
| `-s DIR` (or env `SEED`) | a save FOLDER copied onto the fresh folder memory card first (UN5: `~/pcsx2-oracle/saves/BESLES-55605NARUTO5`) |
| `-c CARD.ps2` | a raw 8 MB card file made by `mkcard.py` (formatted, save folders inside), copied in as slot 1 `Mcd001.ps2`. Use this when the game needs a save: PCSX2's own new card file is erased flash (all 0xFF, unformatted), which UN5 reads as "no data" even for New Game (measured, un5-route4) |
| `-n` | dry run: prints what would be done, which files would be written, checks nothing exists; creates and starts nothing |

What it always does: makes its own copy of `cfg-master` in the run folder (so no other run's settings change under it), sets the renderer, a FRESH formatted folder memory card, a private Xvfb on the first free display from :57, runs `pcsx2-v2.8.2.AppImage -batch -fastboot -- ISO`, takes a screenshot of that display every EVERY seconds, and at the end kills only the PIDs it started. Texture dumps (`cfg/PCSX2/textures/<serial>/dumps/*.png`) are copied into `run/NAME/texdumps/<serial>/` and counted in `run.log`. Output files: `tNNNN.png`, `run.log`, `pcsx2.log`, `xvfb.log`, with `-p` also `events.txt` and `keys.log`. Game pictures and dumps stay on the mini PC; never put them under `~/nimbus`.

## Things to know

- It sends NO input unless `-p` is given, and even then only inside its private display, so it never touches anyone's screen or keyboard.
- One run at a time is the mini PC's habit (it has crashed under load); the script only avoids display-number clashes, it does not check what else is running.
- `cfg-master` must have the key bindings (for `-p`) and `DumpReplaceableTextures = true` (for dumps); the script checks both and says so.
- The pad events are made by the same Python as the 2.2 pad script.

## Status

2026-11-14 (ORCH): `-c` added with `mkcard.py` (see `mkcard.md`); the folder-card `-s` path stays UNVERIFIED.

Written for Nimbus 2.2 (lane TOOLS), merged from `oracle22-minipc.sh` and `oracle22-pad.sh`. NOT RUN on PCSX2 (the brief forbids it: the mini PC may be in use). Checked 2026-11-14: `bash -n` clean; `-n` dry runs for a no-input BT3-style call and a UN5-style `-r vk -p mash1.pad -s seed` call print the steps and create nothing; the key-event Python, run on `mash1.pad` with offset 1.5, produces an `events.txt` byte for byte equal to the one the 2.2 pad script wrote in `~/pcsx2-oracle/run/un5-pad2` (224 lines).

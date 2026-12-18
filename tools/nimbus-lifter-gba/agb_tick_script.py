#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""agb_tick_script.py: an input script timed on the oracle, re-keyed to the game's own frame counter (REIGAN 2.4, BZME01).

The native machine and the SkyEmu oracle do not share timing: the native one models EEPROM write busy time and its own bus costs, so a
game falls behind or ahead at different moments, and a script of video frames written on the oracle presses its keys at other game
moments on the native host (The Minish Cap: 11 ticks behind after boot, ~110 more after the first save write; the script never leaves
Link's house). Most games count their processed frames in RAM (The Minish Cap: gMain.ticks, 0x0300100c). This tool runs the oracle once
(tools/agb/agb_step.c) to read that counter at every frame the script names, and writes the same script with those counter values
(unwrapped past 65535) in place of the frames. The native dev host replays it with NIMBUS_AGB_INPUT_CLOCK=ADDR
(standalone/azle01 d97d1576e), pressing every key at the same game moment.

  agb_tick_script.py AGB_STEP ROM SAVE SCRIPT OUT --counter ADDR [--work DIR]

AGB_STEP: a built agb_step. SAVE: the save the oracle starts from (as for agb_step). ADDR: hex address of a 16-bit counter in IWRAM/EWRAM.
"""
import argparse
import subprocess
import sys
import tempfile
from pathlib import Path


def lines(path):
    for raw in Path(path).read_text().splitlines():
        w = raw.split()
        if raw.startswith("#") or len(w) < 3:
            continue
        yield int(w[0]), int(w[1]), w[2]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("agb_step"); ap.add_argument("rom"); ap.add_argument("save"); ap.add_argument("script"); ap.add_argument("out")
    ap.add_argument("--counter", required=True, help="hex address of the game's 16-bit frame counter")
    ap.add_argument("--work", help="folder for agb_step's state and pictures (default: a temporary folder)")
    a = ap.parse_args()
    rows = list(lines(a.script))
    if not rows:
        sys.exit(f"{a.script}: no script lines")
    frames = sorted({f for r in rows for f in r[:2]})
    if frames[0] < 1:
        sys.exit("a script line starts at frame 0; the counter is read after a frame, so the first line must start at 1 or later")
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(a.work or tmp); work.mkdir(parents=True, exist_ok=True)
        addr = "%x" % int(a.counter, 16)
        r = subprocess.run([a.agb_step, a.rom, a.save, a.script, str(work), "--to", str(frames[-1]), "--shots", ",".join(map(str, frames)),
                            "--peek16", addr], capture_output=True, text=True)
        if r.returncode:
            sys.exit(f"agb_step failed ({r.returncode}): {r.stderr.strip()[-400:]}")
        for p in work.glob("shot-*.ppm"):
            p.unlink()
    ticks, hi, last = {}, 0, 0
    for raw in r.stdout.splitlines():   # "frame F 0300100c=XXXX", in frame order
        w = raw.split()
        if len(w) < 3 or w[0] != "frame" or "=" not in w[2]:
            continue
        v = int(w[2].split("=")[1], 16)
        if v + 0x8000 < last:
            hi += 0x10000
        last = v; ticks[int(w[1])] = hi + v
    missing = [f for f in frames if f not in ticks]
    if missing:
        sys.exit(f"no counter value for frames {missing[:5]}...")
    out = [f"# {Path(a.script).name} keyed to the game counter at {int(a.counter, 16):08x} (unwrapped) as the oracle read it at each frame;\n",
           f"# replay on the native dev host with NIMBUS_AGB_INPUT_CLOCK={int(a.counter, 16):08x} (agb_tick_script.py)\n"]
    out += [f"{ticks[f0]} {ticks[f1]} {k}\n" for f0, f1, k in rows]
    Path(a.out).write_text("".join(out))
    print(f"{a.out}: {len(rows)} lines, counter {ticks[frames[0]]}..{ticks[frames[-1]]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

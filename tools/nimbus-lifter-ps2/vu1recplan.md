# vu1recplan.py: size a VU1 record for a frame window

## Why it exists

Naruto Ultimate Ninja 5 (Nimbus 2.2, SLES-55605) taught this tool. A record
made from boot with EVERY 7 / MAX 1,500 ended long before the menu or fight.
A clean comparison of that record says nothing about later scenes.

A frame count alone cannot size the record: VIF1 can start or continue hundreds
of VU1 programs in each frame. This tool turns the host's command counters into
a rate estimate, then prints recording settings for a requested window.
It is a planner only; it neither captures a record nor runs the game.

## What it does

Reads one host text report's `vif1 cmds:` line and these arguments:

| Argument | Meaning |
| --- | --- |
| `REPORT` | Text report path, or `-` to read stdin. |
| `--run-frames` | Positive frame count of the run that produced the report. |
| `--start-frame` | First wanted frame, zero-based and nonnegative. |
| `--frames` | Positive number of wanted frames. |
| `--max-records` | Positive budget for record entries; selected MAX may be smaller. |

The window is `[start-frame, start-frame + frames)` and must fit within
`run-frames`. All frame numbers use the same host counter; seconds and display
refresh rate are not involved.

VU1 runs are the decimal counts of hexadecimal VIF1 opcodes **14 (MSCAL) +
15 (MSCALF) + 17 (MSCNT)**. Missing opcodes count as zero. Other commands,
XGKICKs, AOT runs, misses, and the trailing `vu1 runs` field are not added.
Multiple `vif1 cmds:` lines are rejected instead of mixing runs or summing
cumulative snapshots. Select one run report. Duplicate opcodes, malformed
counts and a zero VU1 run count are errors.

The calculation uses integer arithmetic. With `R` total VU1 runs, `F` measured
frames, `S` start frame, `W` wanted frames and `B` record budget:

```text
rate        = R / F
SKIP        = floor(R * S / F)
window_runs = ceil(R * W / F)
EVERY       = max(1, ceil(window_runs / B))
MAX         = ceil(window_runs / EVERY)
```

Thus `1 <= MAX <= B`. A sparse enough EVERY spans the requested estimated
window within the budget; reducing MAX to the required count avoids filling
the entire budget when that would continue far beyond the wanted window.

Output includes `NIMBUS_PS2_VU1_RECORD_SKIP`, `_EVERY`, `_MAX`, the individual
opcode counts, estimated rate, rounded window run count, and a nominal span
`EVERY * MAX / rate`. The nominal end is `(SKIP + EVERY * MAX) / rate`.
Decimal display rounds half up; the plan itself does not use floating point.

## How to use it

A UN5 example using the supplied text sample (this command was run):

```sh
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1recplan.py \
  TTT/UN5_2_2/codex-src/w014-out-sample.txt \
  --run-frames 12000 --start-frame 6000 --frames 1900 --max-records 8000
```

Output:

```text
ASSUMPTION: VU1 runs are spread evenly over the supplied run frames; estimates only.
VIF1 runs: 14(MSCAL)=1453207 + 15(MSCALF)=0 + 17(MSCNT)=3579403 = 5032610
Rate: 419.384167 VU1 runs/frame (5032610 / 12000).
Wanted frames: [6000, 7900) (1900 frames, zero-based).
Estimated window runs: 796830 (rounded up).
Record budget: 8000; planned records: 7969.
NIMBUS_PS2_VU1_RECORD_SKIP=2516305
NIMBUS_PS2_VU1_RECORD_EVERY=100
NIMBUS_PS2_VU1_RECORD_MAX=7969
Nominal span: 1900.167 frames; nominal end: 7900.167.
NOT VERIFIED: these estimates do not prove that a record reaches the wanted scenes.
```

Read a different game's host report by changing the input path and measured
frame count; the tool has no game-specific paths or defaults. It can also read
a report on stdin. It writes no files and invokes no subprocesses. Plain Python
3, standard library only; no added packages are required.

```sh
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1recplan.py --help
python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/tests/test_vu1recplan.py
```

Copy only the three assignment lines into an authorized host run's environment
and supply `NIMBUS_PS2_VU1_RECORD` separately, pointing outside the source tree.
The whole output includes explanatory text and is not a shell script. No
capture or live run is authorized or performed by this tool hand-back.

## Things to know

- **Assumption: VU1 runs are spread evenly over the supplied frames.** Real
  boot, loading, menus and fights can have very different rates. These settings
  estimate placement; they do not prove which scenes a record contains.
- SKIP rounds down and window runs round up. The nominal span can extend
  slightly beyond the requested end because sampling uses whole runs.
  Nominal span describes recording capacity, not exact first/last captured
  sample timestamps or the host's boundary convention.
- Supply the actual completed frame count for the selected report. The tool
  does not infer it from unrelated report lines or silently extrapolate beyond
  the measured run. A frame window includes no game data in this source tree.
- The supplied sample gives `5,032,610 / 12,000 = 419.384167` runs/frame.
  At that rate EVERY 7 / MAX 1,500 has a nominal span of **25.037 frames**,
  not the brief's approximate 36. That arithmetic discrepancy is recorded for
  ORCH in the lane log; it does not affect the lesson that boot sampling missed
  the intended scenes.
- Lines containing `relay_key` are ignored. Report contents are not echoed
  in errors. A malformed or ambiguous report exits 2 through argparse.
- No existing runtime, generator, host, gate, plan or game file was changed.
  No GPL/LGPL code or third-party source was used.

## Status

2026-11-14, CODEX lane, tool 2. On the laptop, ran:

- `python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/tests/test_vu1recplan.py`: 14 sample/synthetic
  tests, `Ran 14 tests in 0.002s`, `OK`. Coverage includes the supplied sample,
  all three opcodes, budget/rounding invariants, missing/invalid/ambiguous input,
  stdin, zero-based bounds, large integers, output filtering and the boot-span
  arithmetic. No fixture files, bytecode or subprocesses were created.
- `python3 -I -B MASTER-TOOL-MIRROR/tools/ps2recomp/vu1recplan.py --help`: exit 0; usage printed.
- The supplied-sample command above: exit 0; output shown above.

**NOT VERIFIED:** a real record using these settings, scene coverage, VU1
exactness, capture timing, builds, game pictures, gameplay, or launcher behavior.
No capture, generator, build, game run, ssh, network or device operation ran.

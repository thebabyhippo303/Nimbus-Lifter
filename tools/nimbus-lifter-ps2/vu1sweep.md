# vu1sweep.py: VU1 coverage records and their plan/pad inputs

## Why it exists

The header produces source-bound VU1 sweep records for gate20's vu1_addresses
rule, combining static pairs, actual capture images and finished host runs.
Game that taught the overall tool: **not stated**. Its GAMES table explicitly
supports Infinite World (SLUS21842) and Super Dragon Ball Z (SLUS21442); comments
attribute SDBZ roster/stage generators to the 1.9 lab and plan grammar to the
1.8 CORE sweep driver. No other game choice is implemented in this read source.

## What it does

Parses native C program arrays, masks, entry lists and plain vn_pick dispatcher
cases; checks their formatting/counts. Compares ELF-chain words using compiled
masks and the opcode-specific immediate rule. It reports the earlier blanket
low-11-bit rule separately. Runtime dump images/entries are checked against the
replicated picker, and program arrays must occur byte-for-byte in the core.

`run` starts the real host headlessly with capture enabled, pad scripts, fresh
per-run card and source-selected save/start-state inputs. It records identities,
logs and run.json. A clean run needs rc 0, end/traps lines, enough frames, no
traps/loud/HALTED text; Quick Play also needs a loaded/non-refused start state.
Draw counts are recorded, not a launcher or independent visual confirmation.

`record` re-reads logs and verifies core/host/pad identities, static coverage,
runtime misses and core binding. Existing source logic can list words present
in matched dump images on no compiled program's executed path; this doc does
not create or change that rule. It writes counters, the listed evidence and a
record digest, then exits 1 on incomplete/unclean/partial results. A failed
record can still have an output file: its existence is not a pass.

## How to use it

These are source interfaces, not commands run for this documentation:

| Subcommand | Arguments / action |
| --- | --- |
| games | Print table/default paths and scenario counts; reads scenario inputs. |
| devhost | --tree TREE --out DIR: copy a development host source subset, disable RELEASE, build/copy a dev host and build.log. |
| run | --game ID --work W --tree TREE --core C --host H; optional --iso overrides table default; actually runs scenarios. |
| all | Same run arguments, then attempt record even if run reports failure. |
| record | --game ID --work W --core C; optional --tree for host.conf check, --out FILE or candidate-root environment defaults described below. |
| selftest | --game ID --work W; requires existing clean capture runs, optional --core/--core-other check; changes checker data in memory, not native files. |
| staticgen | --game ID --into DIR [--native C]: append static-program lines/images for lenient-only unmatched words from ELF chains. DIR must already exist. |
| synth | --game ID --lines FILE --dir DUMP --template RECORD --vu1diff EXE --work W; optional --native C --prev-native C --runs 2000 --seed 20261110. Writes random-state records, invokes vu1diff, deletes those records afterward. |

The parser accepts shared options for run/record/all/selftest: --jobs (default
3), --only comma-separated names, --list, repeatable --evidence/--env/--hostarg,
--out, --allow-partial, --shots and --core-other. Their effects are in the
subcommands that read them, not every command. Use a positive job count.

- --only filters scenario names. Subset runs are not a whole sweep.
- `run --list` creates --work before printing; it is not a no-write dry run.
- --env NAME=VALUE overrides host environment; @ becomes the scenario folder.
- --hostarg splits each supplied string on whitespace, then replaces @; it
  does not preserve internal shell quoting as shlex would.
- --shots is comma-separated frame numbers passed as host --shot paths.
- --evidence dump directories affect only the existing unexecuted-word check.
- --allow-partial requires explicit --out, always marks partial/returns 1, and
  must never be supplied to a product gate as complete evidence.

record/selftest use the table's native/ELF paths. --native overrides exist for
staticgen/synth only, and there is no general --elf override. If --out is not
given for a record, NIMBUS_CAND or NIMBUS_CANDIDATE, else ~/plumb20/cand, supplies
the candidate root, then build/<table record name>. There is **no --cand CLI
argument** in the read parser, despite the header's usage line.

### Plan format (source parser plus supplied plans)

Files below vu1sweep/iw/plans/ contain commands, with # comments/blank lines
ignored. Frame counts/durations below are decimal integers, not seconds;
button names are case-sensitive and + combines them. The parser maintains one
frame cursor, per-port pressed masks and per-port held masks.

| Command | Implemented effect |
| --- | --- |
| boot | Append the fixed load-menu sequence at frames 0/8900/8906/9200/9206/9300/9306; set cursor to 9800. The comment describes disc boot/title/Load Game with the bundled card; it is not generic menu detection. |
| include NAME [until N] | Recursively load NAME.plan, append each port's events with frame strictly below N (default included plan end), set cursor to N. Default loader is always iw/plans/. |
| start N | Set frame cursor and append neutral events on both ports; when prior port-0 events exist N must equal current cursor. |
| w N | Advance cursor by N frames. |
| p BUTTONS [H] / p2 BUTTONS [H] | Tap on port 0/1, OR held buttons, hold H frames (default 6), restore held state, then advance another 6. |
| hold BUTTONS / hold2 BUTTONS | OR into that port's held mask and emit it at current frame. |
| rel / rel2 | Clear that port's held mask and emit neutral at current frame. |
| a LX LY RX RY N / a2 ... | Emit the four supplied axis tokens with held buttons, advance N, recenter to 80 80 80 80, then advance 6. Tokens are passed through as text. |
| end N | Add N frames to the cursor; it is not an absolute end-frame setter. |
| shot NAME | Appears in supplied plans, e.g. r4-dm1.plan, but has **no handler** in compile_events: ignored, with no screenshot scheduled. |

Any other unrecognized command also falls through without a rejection. Includes
have no explicit recursion-cycle check. They append events but do not restore
the child's held-mask state into the caller's held variables. This describes
the current code, not a suggested new plan grammar.

A supplied header such as `include r5-dmm until 35000` followed by `start 35000`
is an example of existing include/cursor use. Plan shot labels do not activate
--shots: the latter is a separate run CLI option.

### Pad format

compile_plan returns port-0 text, port-1 text and final cursor. Each emitted
line is `FRAME BUTTONS_HEX` or `FRAME BUTTONS_HEX LX LY RX RY`. Digital masks
are active low: `ffff XOR pressed_bits`; neutral is `ffff`. The supplied pad
files begin with rows such as `0 ffff` and `10600 ffbf`. Axis neutral is four
`80` tokens in generated analog-release events.

The source B map is:

| Buttons | Pressed bit values (hex; before active-low conversion) |
| --- | --- |
| L2 R2 L1 R1 | 0001 0002 0004 0008 |
| TRI O X SQ | 0010 0020 0040 0080 |
| SELECT L3 R3 START | 0100 0200 0400 0800 |
| UP RIGHT DOWN LEFT | 1000 2000 4000 8000 |

Scenario construction reads paired qp-*-1.pad/qp-*-2.pad inputs as Quick Play
port scripts; SDBZ also has p3.pad and generated roster/stage/menu scenarios.
IW plan scenarios get a 60-frame tail; paired pads use their last event plus
100 frames. These are source timings, not observed gameplay results here.

## Things to know

- All host runs are headless development checks. No user-facing launcher path,
  visible gameplay or release readiness is proven by this guide or record alone.
- Native-table regexes assume specific emitted source shapes. A generator
  refactor can be refused; compatibility was not exercised in this pass.
- devhost replaces its src folder; run replaces selected scenario folders and
  a Quick Play copy; record replaces its destination; staticgen writes images
  and appends lines; synth creates/deletes records. Use fresh owned work folders
  outside the source tree. No such operations were run here.
- The run loop polls every two seconds and has no implemented timeout. Game
  choices/default paths/fixed boot steps are a table, not automatic discovery.
- Selftest/synth are real operations; reading their names is not evidence that
  they passed. No gate, required coverage, exception list or native code was
  changed by this documentation.

## Yu Yu Hakusho Forever (2.4)

Added by OPUS at CARBON's request (radio #305, Rule 2: the sweep lives here, not in a private script). `GAMES['SLPS25499']` (lift y9; 2.4 later: lift y14, the --fast form of the y14 core, plus its VU0 file,
tag YYH, card seed `games/SLPS25499/quick-versus/memcard/BISLPS-25499-sys` = the provided save: 20 fighters, 8 stages) and 21 boot
scenarios: `fight1` (vu1sweep/yyh/fight1.pad: Gachinko Fight, Taiman, Yusuke vs COM Kuwabara, First Arena) and 20 `pair-...` ones from
`yyh_roster_pad`: every grid cell once as 1P and once as COM (its right-hand neighbour, so never a mirror pick, which the game refuses
without a costume change), stage index k mod 8, attacks mashed to field 14000. The menu timings were watched live on the laptop
(2026-11-28): the Character Select takes input from about field 6600, the Map Select about 550 fields after the COM pick. A coverage
run adds `--env NIMBUS_PS2_VU1_HARVEST=@/harv` (and a VU1 record) the usual way. Other games' tables are unchanged.

### The VU0 row (2.4, OWNER 2026-11-25 "VU0 too ... we do both")

A game whose table row names `vu0_native` (YYH: `lift-y14/vu0_native.c`) gets a second block in its record: `vu0_native_file`,
`vu0_native_sha256`, `vu0_core_binds_native` (the core holds the VU0 program arrays byte for byte; an all-ones `msk` array is folded out by the
compiler and is not looked for), `vu0_micro_calls_total`, `vu0_micro_native_total` and `vu0_misses`. They come from a line that a host with the
2.4 VU0 counters prints in its trap report, and only when VU0 micro code ran: `vu0 micro calls N native N miss N` (ps2_kernel.c). A VU0 miss is
also a loud trap, so it counts in `traps` too. The record fails when the core does not bind the VU0 file, when any VU0 call missed, or when no run
printed a VU0 call (a host without the counters, or a game that never ran VU0 micro code). Checked 2026-11-28: the YYH y13 and y14 cores bind the
VU0 file; the UN5 core does not (`pcs_0`, `raw_0` missing).

## Status

documented from reading the source on 2026-11-14; the tool was not run.

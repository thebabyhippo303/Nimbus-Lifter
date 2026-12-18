# PS2 recompilation tools index

Inventory updated 2026-11-14T14:32:54-06:00. Sources: tool headers, argument parsing, relevant code/comments and available documentation. Status entries are attributed source/doc reports; the thirteen tool-6 guides record source reading only, with no tool execution. `not stated` means attribution/result is not supplied; supported games and directory names do not silently establish which game taught a tool.

Scope: **33 source tools/helpers**, **106 sweep inputs** (83 plans, 23 pad files), and **25 local Markdown guides** = **164 files besides this index**. Oracle is [oracle/](oracle/) below this folder. Backups containing `.bak-` and every `__pycache__` path are excluded. No indexed program or test was run for the index or new guides.

`NO DOC` means no standalone Markdown guide for the entry or named mode. Embedded usage was still read. Related mentions are labeled context. The external dedicated mkstatic_entries.md, parent docs naming tests, and the shared sweep plan/pad guide count as documentation.

## Tools and helpers

| File | What it does | Doc | Game / stated attribution | Status reported by header/doc |
| --- | --- | --- | --- | --- |
| [anchors.sh](anchors.sh) | Compare shipped PSP/PS2 regression anchors against the 2.0 baseline; headless development checks. | [anchors.md](anchors.md) | not stated | documented from reading the source on 2026-11-14; the tool was not run. |
| [build_lifted.sh](build_lifted.sh) | Build lifted PS2 cores with fail-fast compilation/provenance and optional lifted IOP linkage. | [build_lifted.md](build_lifted.md) | not stated | documented from reading the source on 2026-11-14; the tool was not run. |
| [core_gate.py](core_gate.py) | Pre/post build gate requiring the Infinite World core path. | [core_gate.md](core_gate.md) | not stated; reference path is Infinite World | documented from reading the source on 2026-11-14; the tool was not run. |
| [elfmpg.py](elfmpg.py) | Find VIF1 MPG upload blocks in a PS2 boot ELF and pickle end-marker-containing chains. | [elfmpg.md](elfmpg.md) | not stated | documented from reading the source on 2026-11-14; the tool was not run. |
| [fight_gate.py](fight_gate.py) | Record/check exact-core fight proof from complete zero-trap runs and fight.ok confirmation, optionally per platform. | [fight_gate.md](fight_gate.md) | not stated | documented from reading the source on 2026-11-14; the tool was not run. |
| [irxlink.py](irxlink.py) | Relocate fixed-address IOP IRX modules, bind exports/import stubs, emit image/link metadata and seeds. | [irxlink.md](irxlink.md) | not stated | documented from reading the source on 2026-11-14; the tool was not run. |
| [irxsplit.py](irxsplit.py) | Split packed IOP module containers using ELF extents and .iopmod names; compare loose modules. | [irxsplit.md](irxsplit.md) | Naruto Ultimate Ninja 5 | Doc reports 9 UN5 modules; loose-IRX extents checked on BT3 17/17, IW 14/14, SDBZ 10/10; one trailing-byte UN5 exception stated. |
| [islands.py](islands.py) | Find reached code outside declared text and report run-in-place/copied/undecided evidence. | [islands.md](islands.md) | Naruto Ultimate Ninja 5 | Doc reports desktop UN5/SDBZ/BT3/IW cases; some roles undecided; overlays not checked. |
| [lift.py](lift.py) | Lift R5900 ELF functions/CFGs to C11 translation units, dispatch and manifests; strict traps for unsupported code. | [lift.md](lift.md) | not stated | documented from reading the source on 2026-11-14; the tool was not run. |
| [mkstatic.py](mkstatic.py) | Produce cover images/static starts for ELF-chain pairs absent from native tables; copies/replaces cover dump. | **NO DOC** (context: [vu1round.md](vu1round.md) and [mkstatic_entries method](../../NIMBUS-PS2-RESEARCH/tools/mkstatic_entries.md)) | Infinite World (named in related method/round docs) | not stated |
| [mkstatic_entries.py](mkstatic_entries.py) | Generate one static VU1 program per real start from ELF chains; optional read-only capture provenance. | [mkstatic_entries.md (research tree)](../../NIMBUS-PS2-RESEARCH/tools/mkstatic_entries.md) | Super Dragon Ball Z; UN5 taught the provenance option | Doc reports SDBZ 655 new programs from 19 starts/124 dropped reaches and provenance UN5 76/76, SDBZ 380/380 ELF; trap-reduction benefit not measured there. |
| [mwo3.py](mwo3.py) | Inspect MWo3 overlay headers, linked base and initializer islands; optionally write header-stripped files/lift arguments. | [mwo3.md](mwo3.md) | Naruto Ultimate Ninja 5 | Doc reports UN5 BTL/ADV/ETC and matching raw outputs; BT3 rejected; TEXTENG base explicitly UNVERIFIED. |
| [nps2ram.py](nps2ram.py) | Inspect/search/compare EE RAM, scratchpad/VU memory and linked lists from NPS2 states. | [nps2ram.md](nps2ram.md) | Naruto Ultimate Ninja 5 | Doc reports UN5 frame-2665 RAM/list checks, BT3 FNV/text comparisons, and IW/SDBZ info reads. |
| [oracle/mkcard.py](oracle/mkcard.py) | Write/list formatted 8 MB raw PS2 cards with save folders and self-consistency/ECC readback. | [oracle/mkcard.md](oracle/mkcard.md) | Naruto Ultimate Ninja 5 | Doc reports synthetic 4-file and EU 7-file readbacks with 0 ECC errors; game save acceptance not stated (points to PLAN). |
| [oracle/oracle.sh](oracle/oracle.sh) | Run a black-box PCSX2 oracle in a private mini-PC display with optional pad input, saves and texture copies. | [oracle/oracle.md](oracle/oracle.md) | BT3 2.1 scripts; UN5 2.2 consolidation (doc history) | Doc: bash -n/dry runs checked and 224 key events matched; merged script NOT RUN on PCSX2; folder-card -s UNVERIFIED. |
| [r5900.py](r5900.py) | Clean-room R5900/MMI/COP0/1/2 VU0-macro decoder from the named SLEIGH/hardware references. | [r5900.md](r5900.md) | not stated | documented from reading the source on 2026-11-14; the tool was not run. |
| [raw_gif_gate.py](raw_gif_gate.py) | Check that VU1 XGKICK/EE PATH3 raw GIF paths reach the GIF stage before a build. | [raw_gif_gate.md](raw_gif_gate.md) | not stated; reference path is Infinite World | documented from reading the source on 2026-11-14; the tool was not run. |
| [session_source_id.py](session_source_id.py) | Hash final BT3 EE/VU/IOP inputs for opt-in session identity, excluding output; no builds or writes. | [session_source_id.md](session_source_id.md) | not stated; explicitly scoped to BT3 | documented from reading the source on 2026-11-14; the tool was not run. |
| [shotsheet.py](shotsheet.py) | Pillow PAM/PNG contact sheets with configurable crop, selection, scale, labels and new-file-only output. | [shotsheet.md](shotsheet.md) | Naruto Ultimate Ninja 5 | Doc reports 22 final synthetic tests, help and cleanup of 82 files over two runs; real pictures/crop bounds NOT VERIFIED. |
| [tests/test_shotsheet.py](tests/test_shotsheet.py) | Synthetic PAM/PNG/crop/layout/CLI checks with private temp cleanup and optional scratch ledger. | [shotsheet.md — tests/status](shotsheet.md#status) | not stated (test header gives synthetic scope only) | Parent doc reports 22 final tests OK, all 82 scratch files removed over two runs; not rerun for index. |
| [tests/test_vu1pairtrace.py](tests/test_vu1pairtrace.py) | Synthetic trace alignment/register/context and source-pattern/dry-run checks. | [vu1pairtrace.md — tests/status](vu1pairtrace.md#status) | UN5 (repeated-PC / vi10 header attribution) | Parent doc reports 18 tests OK; no compiler/replay; not rerun for index. |
| [tests/test_vu1recplan.py](tests/test_vu1recplan.py) | UN5 text-sample/synthetic record-plan checks without fixture writes or subprocesses. | [vu1recplan.md — tests/status](vu1recplan.md#status) | UN5 text sample named in header | Parent doc reports 14 tests OK; not rerun for index. |
| [tests/test_vu1round.py](tests/test_vu1round.py) | Synthetic round dry-run checks without captures, generators, builds or fixture files. | [vu1round.md — tests/status](vu1round.md#status) | UN5 (trap PC / 8 header attribution) | Parent doc reports 10 tests OK; not rerun for index. |
| [vu1aot.py](vu1aot.py) | Generate model-handler-backed VU1 AOT C from dumps, with selfcheck and stated runtime bail path. | [vu1aot.md](vu1aot.md) | not stated | documented from reading the source on 2026-11-14; the tool was not run. |
| [vu1cover.py](vu1cover.py) | Report exact/masked native-table coverage of ELF-chain pairs and largest gaps (printed-report statements). | [vu1cover.md](vu1cover.md) | not stated | documented from reading the source on 2026-11-14; the tool was not run. |
| [vu1diff.c](vu1diff.c) | Compare native VU1 with the exact model on recorded inputs; report first differing run/registers. | **NO DOC** for base checker (JR-mode context: [vu1jrscan.md](vu1jrscan.md); temporary tracing: [vu1pairtrace.md](vu1pairtrace.md)) | not stated | not stated |
| [vu1diff.sh](vu1diff.sh) | Build/run vu1diff against a lift and record, with max-runs/verbosity arguments. | **NO DOC** | not stated | not stated |
| [vu1jrscan.sh](vu1jrscan.sh) | Collect actual model JR/JALR targets from a VU1 record and optionally merge extra_starts.txt. | [vu1jrscan.md](vu1jrscan.md) | Naruto Ultimate Ninja 5; doc also cites Super DBZ hair-bug lesson | Doc reports rec2: 0 targets, 1,500 runs/0 differ; fight-record result not stated there. |
| [vu1native.py](vu1native.py) | Generate straight-line native VU1 SIMD C; opt-in BT3 fast forms and VU0 micro mode. | [vu0native.md — --vu0 only](vu0native.md); **NO DOC** dedicated to base VU1 mode | Base origin not stated; BT3 --fast header; UN5 --vu0 doc | Header reports BT3 fast bit-identical results; VU0 reading-note cites prior UN5 capture and 1,720/1,720 unchanged files, with no note-time run and cross-platform checks absent. |
| [vu1pairtrace.py](vu1pairtrace.py) | Instrument runtime checker/private lift copies, trace one record run and locate first aligned register/control-flow difference. | [vu1pairtrace.md](vu1pairtrace.md) | Naruto Ultimate Ninja 5 | Doc reports 18 synthetic tests/help/dry-run; real native patterns, patched C build and replay NOT VERIFIED. |
| [vu1recplan.py](vu1recplan.py) | Estimate SKIP/EVERY/MAX from VIF1 counts and a frame window, assuming evenly distributed runs. | [vu1recplan.md](vu1recplan.md) | Naruto Ultimate Ninja 5 | Doc reports 14 sample/synthetic tests/help and sample SKIP 2516305 / EVERY 100 / MAX 7969; real record NOT VERIFIED. |
| [vu1round.py](vu1round.py) | Drive capture/jump targets/static entries/discovery/cover/VU0/build/check via command templates; supports dry-run/resume. | [vu1round.md](vu1round.md) | Naruto Ultimate Ninja 5; Super DBZ entries and Infinite World cover methods | Doc reports 10 synthetic tests/help/dry-run; live round NOT VERIFIED. |
| [vu1sweep.py](vu1sweep.py) | Build/run/check source-bound VU1 sweep records; table supports IW/SDBZ, and run paths are headless development checks. | [vu1sweep.md](vu1sweep.md) | not stated | documented from reading the source on 2026-11-14; the tool was not run. |

## Sweep support files

These are text inputs consumed by [vu1sweep.py](vu1sweep.py), not extra executables. Every file's first five lines were read. `iw`/`sdbz` group names are retained as paths; the input headers have no game attribution or run status, so those fields remain `not stated`. The shared vu1sweep.md guide now documents their format; per-input origin and run status remain not stated.

### iw/plans — 83 event plans

| File | What it does / literal header | Doc | Game / stated attribution | Status |
| --- | --- | --- | --- | --- |
| [vu1sweep/iw/plans/r4-d12.plan](vu1sweep/iw/plans/r4-d12.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-d1c.plan](vu1sweep/iw/plans/r4-d1c.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dc2.plan](vu1sweep/iw/plans/r4-dc2.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dc2b.plan](vu1sweep/iw/plans/r4-dc2b.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dcc.plan](vu1sweep/iw/plans/r4-dcc.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dm.plan](vu1sweep/iw/plans/r4-dm.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dm1.plan](vu1sweep/iw/plans/r4-dm1.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dm2.plan](vu1sweep/iw/plans/r4-dm2.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmaD.plan](vu1sweep/iw/plans/r4-dmaD.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmaL.plan](vu1sweep/iw/plans/r4-dmaL.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmaU.plan](vu1sweep/iw/plans/r4-dmaU.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmbDR.plan](vu1sweep/iw/plans/r4-dmbDR.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmbR2.plan](vu1sweep/iw/plans/r4-dmbR2.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmbUL.plan](vu1sweep/iw/plans/r4-dmbUL.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmbUR.plan](vu1sweep/iw/plans/r4-dmbUR.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmc1.plan](vu1sweep/iw/plans/r4-dmc1.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmc2.plan](vu1sweep/iw/plans/r4-dmc2.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmc3.plan](vu1sweep/iw/plans/r4-dmc3.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmc4.plan](vu1sweep/iw/plans/r4-dmc4.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmc5.plan](vu1sweep/iw/plans/r4-dmc5.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmc6.plan](vu1sweep/iw/plans/r4-dmc6.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmfD.plan](vu1sweep/iw/plans/r4-dmfD.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmfL.plan](vu1sweep/iw/plans/r4-dmfL.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmfR.plan](vu1sweep/iw/plans/r4-dmfR.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmg.plan](vu1sweep/iw/plans/r4-dmg.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dms.plan](vu1sweep/iw/plans/r4-dms.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dms2.plan](vu1sweep/iw/plans/r4-dms2.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmv1.plan](vu1sweep/iw/plans/r4-dmv1.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmv2.plan](vu1sweep/iw/plans/r4-dmv2.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmv3.plan](vu1sweep/iw/plans/r4-dmv3.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmv4.plan](vu1sweep/iw/plans/r4-dmv4.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-dmv5.plan](vu1sweep/iw/plans/r4-dmv5.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-fr.plan](vu1sweep/iw/plans/r4-fr.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-fr2.plan](vu1sweep/iw/plans/r4-fr2.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-opt.plan](vu1sweep/iw/plans/r4-opt.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-osv.plan](vu1sweep/iw/plans/r4-osv.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-osv2.plan](vu1sweep/iw/plans/r4-osv2.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-tour.plan](vu1sweep/iw/plans/r4-tour.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-wr.plan](vu1sweep/iw/plans/r4-wr.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-wr2.plan](vu1sweep/iw/plans/r4-wr2.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-wt.plan](vu1sweep/iw/plans/r4-wt.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r4-wt2.plan](vu1sweep/iw/plans/r4-wt2.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-cs.plan](vu1sweep/iw/plans/r5-cs.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-cs2.plan](vu1sweep/iw/plans/r5-cs2.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-d2p.plan](vu1sweep/iw/plans/r5-d2p.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmg5.plan](vu1sweep/iw/plans/r5-dmg5.plan) | Sweep event plan; begins `include r5-dmstate until 15428; start 15428`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmm.plan](vu1sweep/iw/plans/r5-dmm.plan) | Sweep event plan; begins `include r5-dmstate until 15428; start 15428`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmstate.plan](vu1sweep/iw/plans/r5-dmstate.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmsv.plan](vu1sweep/iw/plans/r5-dmsv.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmv_DL.plan](vu1sweep/iw/plans/r5-dmv_DL.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmv_DR.plan](vu1sweep/iw/plans/r5-dmv_DR.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmv_DR2.plan](vu1sweep/iw/plans/r5-dmv_DR2.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmv_UL.plan](vu1sweep/iw/plans/r5-dmv_UL.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmv_UR.plan](vu1sweep/iw/plans/r5-dmv_UR.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmw_D.plan](vu1sweep/iw/plans/r5-dmw_D.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmw_L.plan](vu1sweep/iw/plans/r5-dmw_L.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmw_R.plan](vu1sweep/iw/plans/r5-dmw_R.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmw_U.plan](vu1sweep/iw/plans/r5-dmw_U.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmz_D.plan](vu1sweep/iw/plans/r5-dmz_D.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmz_L.plan](vu1sweep/iw/plans/r5-dmz_L.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmz_R.plan](vu1sweep/iw/plans/r5-dmz_R.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-dmz_U.plan](vu1sweep/iw/plans/r5-dmz_U.plan) | Sweep event plan; begins `include r5-dmm until 35000; start 35000`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-du1.plan](vu1sweep/iw/plans/r5-du1.plan) | Sweep event plan; begins `include r5-cs until 10478; start 10478`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-du2.plan](vu1sweep/iw/plans/r5-du2.plan) | Sweep event plan; begins `include r5-cs until 10478; start 10478`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-du3.plan](vu1sweep/iw/plans/r5-du3.plan) | Sweep event plan; begins `include r5-cs until 10478; start 10478`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-du4.plan](vu1sweep/iw/plans/r5-du4.plan) | Sweep event plan; begins `include r5-cs until 10478; start 10478`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-du5.plan](vu1sweep/iw/plans/r5-du5.plan) | Sweep event plan; begins `include r5-cs until 10478; start 10478`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-mm.plan](vu1sweep/iw/plans/r5-mm.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-os2.plan](vu1sweep/iw/plans/r5-os2.plan) | Sweep event plan; begins `include r5-mm until 9802; start 9802`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-os3.plan](vu1sweep/iw/plans/r5-os3.plan) | Sweep event plan; begins `include r5-mm until 9802; start 9802`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-os4.plan](vu1sweep/iw/plans/r5-os4.plan) | Sweep event plan; begins `include r5-mm until 9802; start 9802`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-os5.plan](vu1sweep/iw/plans/r5-os5.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-osave.plan](vu1sweep/iw/plans/r5-osave.plan) | Sweep event plan; begins `include r5-mm until 9802; start 9802`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-oscr.plan](vu1sweep/iw/plans/r5-oscr.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-v1.plan](vu1sweep/iw/plans/r5-v1.plan) | Sweep event plan; begins `include r5-cs until 10478; start 10478`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-v2.plan](vu1sweep/iw/plans/r5-v2.plan) | Sweep event plan; begins `include r5-cs until 10478; start 10478`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-v3.plan](vu1sweep/iw/plans/r5-v3.plan) | Sweep event plan; begins `include r5-cs until 10478; start 10478`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-v4.plan](vu1sweep/iw/plans/r5-v4.plan) | Sweep event plan; begins `include r5-cs until 10478; start 10478`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-vib1.plan](vu1sweep/iw/plans/r5-vib1.plan) | Sweep event plan; begins `boot; w 2`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-vib2.plan](vu1sweep/iw/plans/r5-vib2.plan) | Sweep event plan; begins `include r5-mm until 9802; start 9802`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-vib3.plan](vu1sweep/iw/plans/r5-vib3.plan) | Sweep event plan; begins `include r5-mm until 9802; start 9802`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-vib4.plan](vu1sweep/iw/plans/r5-vib4.plan) | Sweep event plan; begins `include r5-mm until 9802; start 9802`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/plans/r5-vib5.plan](vu1sweep/iw/plans/r5-vib5.plan) | Sweep event plan; begins `include r5-mm until 9802; start 9802`. | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |

### iw — 6 pad scripts

| File | What it does / literal header | Doc | Game / stated attribution | Status |
| --- | --- | --- | --- | --- |
| [vu1sweep/iw/qp-A-1.pad](vu1sweep/iw/qp-A-1.pad) | Pad-state input; begins `0 ffff; 10600 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/qp-A-2.pad](vu1sweep/iw/qp-A-2.pad) | Pad-state input; begins `0 ffff; 10630 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/qp-B-1.pad](vu1sweep/iw/qp-B-1.pad) | Pad-state input; begins `0 ffff; 10600 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/qp-B-2.pad](vu1sweep/iw/qp-B-2.pad) | Pad-state input; begins `0 ffff; 10630 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/qp-C-1.pad](vu1sweep/iw/qp-C-1.pad) | Pad-state input; begins `0 ffff; 10600 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/iw/qp-C-2.pad](vu1sweep/iw/qp-C-2.pad) | Pad-state input; begins `0 ffff; 10630 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |

### sdbz — 17 pad scripts

| File | What it does / literal header | Doc | Game / stated attribution | Status |
| --- | --- | --- | --- | --- |
| [vu1sweep/sdbz/p3.pad](vu1sweep/sdbz/p3.pad) | Pad-state input; begins `0 ffff; 400 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-A-1.pad](vu1sweep/sdbz/qp-A-1.pad) | Pad-state input; begins `0 ffff; 9000 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-A-2.pad](vu1sweep/sdbz/qp-A-2.pad) | Pad-state input; begins `0 ffff; 9000 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-B-1.pad](vu1sweep/sdbz/qp-B-1.pad) | Pad-state input; begins `0 ffff; 9000 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-B-2.pad](vu1sweep/sdbz/qp-B-2.pad) | Pad-state input; begins `0 ffff; 9000 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-C-1.pad](vu1sweep/sdbz/qp-C-1.pad) | Pad-state input; begins `0 ffff; 9000 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-C-2.pad](vu1sweep/sdbz/qp-C-2.pad) | Pad-state input; begins `0 ffff; 9000 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-E-1.pad](vu1sweep/sdbz/qp-E-1.pad) | Pad-state input; begins `0 ffff; 8950 dfff` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-E-2.pad](vu1sweep/sdbz/qp-E-2.pad) | Pad-state input; begins `0 ffff; 8950 7fff` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-G-1.pad](vu1sweep/sdbz/qp-G-1.pad) | Pad-state input; begins `0 ffff; 0 ffff` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-G-2.pad](vu1sweep/sdbz/qp-G-2.pad) | Pad-state input; begins `0 ffff; 0 ffff` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-R-1.pad](vu1sweep/sdbz/qp-R-1.pad) | Pad-state input; begins `0 ffff; 9000 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-R-2.pad](vu1sweep/sdbz/qp-R-2.pad) | Pad-state input; begins `0 ffff; 9000 ffbf` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-T-1.pad](vu1sweep/sdbz/qp-T-1.pad) | Pad-state input; begins `0 ffff; 0 ffff` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-T-2.pad](vu1sweep/sdbz/qp-T-2.pad) | Pad-state input; begins `0 ffff; 0 ffff` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-V-1.pad](vu1sweep/sdbz/qp-V-1.pad) | Pad-state input; begins `0 ffff; 8950 dfff` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |
| [vu1sweep/sdbz/qp-V-2.pad](vu1sweep/sdbz/qp-V-2.pad) | Pad-state input; begins `0 ffff; 8950 7fff` (frame/hex states). | [vu1sweep.md — shared plan/pad format](vu1sweep.md) | not stated | not stated |

## Documentation-only files mapped to their tools

All 25 local guides are mapped below, plus the external method note. vu0native.md describes a mode of vu1native.py, not a separate same-named executable. The sweep guide covers the 106 plan/pad inputs above without inventing per-input game provenance or run results.

| Document | Tool / mode | What it documents |
| --- | --- | --- |
| [mkstatic_entries.md — outside this folder](../../NIMBUS-PS2-RESEARCH/tools/mkstatic_entries.md) | [mkstatic_entries.py](mkstatic_entries.py) | Dedicated method/provenance/status doc in the research tree; not one of the 12 local pages. |
| [anchors.md](anchors.md) | [anchors.sh](anchors.sh) | Anchor inputs/overrides, printed comparisons, headless scope and exit-status limit. |
| [build_lifted.md](build_lifted.md) | [build_lifted.sh](build_lifted.sh) | Build arguments/environment, pre/post gate calls, IOP/LTO/session identity and output cleanup. |
| [core_gate.md](core_gate.md) | [core_gate.py](core_gate.py) | Current pre/post coverage, raw-GIF, source-pattern and binary checks; no gate changes. |
| [elfmpg.md](elfmpg.md) | [elfmpg.py](elfmpg.py) | Upload scan, chain tuple/pickle format, numpy dependency and empty-chain limitation. |
| [fight_gate.md](fight_gate.md) | [fight_gate.py](fight_gate.py) | Proof record/check interfaces, platform files, marker/hash checks and BAS-prefix limitation. |
| [irxlink.md](irxlink.md) | [irxlink.py](irxlink.py) | IRX relocation/import binding, order/base, IOP ELF/metadata outputs and next-step layout. |
| [irxsplit.md](irxsplit.md) | [irxsplit.py](irxsplit.py) | Packed IOP splitting, ELF extent rule, comparisons and reported runs. |
| [islands.md](islands.md) | [islands.py](islands.py) | Outside-text code islands, role evidence, usage and reported runs. |
| [lift.md](lift.md) | [lift.py](lift.py) | Lifter inputs/outputs/flags, TSV/overlay modes, cleanup and source-only limits. |
| [mwo3.md](mwo3.md) | [mwo3.py](mwo3.py) | MWo3 headers/base/islands/raw output and reported UN5 checks. |
| [nps2ram.md](nps2ram.md) | [nps2ram.py](nps2ram.py) | NPS2 format, memory/list commands and reported state checks. |
| [oracle/mkcard.md](oracle/mkcard.md) | [oracle/mkcard.py](oracle/mkcard.py) | Formatted card writer/listing, ECC self-consistency and stated acceptance limits. |
| [oracle/oracle.md](oracle/oracle.md) | [oracle/oracle.sh](oracle/oracle.sh) | Oracle options, private-display behavior and stated dry-run-only validation. |
| [r5900.md](r5900.md) | [r5900.py](r5900.py) | Decoder dataclass/APIs, unknown/trailing-byte handling and standalone self-test entry. |
| [raw_gif_gate.md](raw_gif_gate.md) | [raw_gif_gate.py](raw_gif_gate.py) | Textual raw-GIF checks and the actual builder/core-gate call relationship. |
| [session_source_id.md](session_source_id.md) | [session_source_id.py](session_source_id.py) | BT3 source identity inputs/hash scope, exclusion paths and source validation. |
| [shotsheet.md](shotsheet.md) | [shotsheet.py](shotsheet.py) | PAM/PNG selection/crop/layout, test_shotsheet.py and synthetic-only status. |
| [vu0native.md](vu0native.md) | [vu1native.py](vu1native.py) `--vu0` | --vu0 mode plus capture/runtime/host/core-gate context; no vu0native.py exists in this tree. |
| [vu1aot.md](vu1aot.md) | [vu1aot.py](vu1aot.py) | Older model-backed generator entry, shared helpers, accepted options and native-gate rejection. |
| [vu1cover.md](vu1cover.md) | [vu1cover.py](vu1cover.py) | Native/ELF pair coverage report, duplicate/mask rules and zero-denominator limitation. |
| [vu1jrscan.md](vu1jrscan.md) | [vu1jrscan.sh](vu1jrscan.sh) | Real JR/JALR target collection, usage and rec2-only result. |
| [vu1pairtrace.md](vu1pairtrace.md) | [vu1pairtrace.py](vu1pairtrace.py) | Private trace instrumentation/alignment, test_vu1pairtrace.py and synthetic-only status. |
| [vu1recplan.md](vu1recplan.md) | [vu1recplan.py](vu1recplan.py) | Record-plan formula, assumptions, test_vu1recplan.py and sample-only status. |
| [vu1round.md](vu1round.md) | [vu1round.py](vu1round.py) | Round order/configuration, test_vu1round.py and dry-run-only status. |
| [vu1sweep.md](vu1sweep.md) | [vu1sweep.py](vu1sweep.py) | Subcommands/evidence, actual plan/pad grammar and ignored shot/unknown commands. |

## Index checks and limits

All 164 non-backup/non-cache files besides this index have primary entries above. Coverage and local link targets are checked with light read-only Python, without importing or executing any indexed tool. The thirteen new guides have the five required sections and source-reading-only Status. Historical counts elsewhere retain their earlier scope. Real tool behavior, builds, oracle sessions, pictures, games and launcher workflows remain NOT VERIFIED by this documentation pass.

## NO DOC gaps for ORCH

The thirteen authorized guides and shared sweep format close their previous gaps. These four base-tool guides remain ORCH-owned and were not written or edited in tool 6:

- **NO DOC** — [mkstatic.py](mkstatic.py): dedicated guide missing; existing overwrite behavior is retained by ORCH decision.
- **NO DOC** — [vu1diff.c](vu1diff.c): dedicated base checker guide missing; JR/tracing context remains linked in its row.
- **NO DOC** — [vu1diff.sh](vu1diff.sh): dedicated wrapper guide missing.
- **NO DOC** — [vu1native.py](vu1native.py): dedicated base VU1 guide missing; --vu0 already has vu0native.md.

Existing [oracle/oracle.md](oracle/oracle.md) and [oracle/mkcard.md](oracle/mkcard.md) also remain ORCH-owned; no oracle file was changed. Additional source-only gap proposals are recorded in [HAND-BACK 6](../../TTT/UN5_2_2/CODEX-LOG.md).
- `vdump_plot.py`: reads `[vd]` lines from `NIMBUS_PS2_VDUMP=<start>:<vblank>` (dev host, ps2_vu1.c) and rebuilds the GS primitives one VU1 program kicked in one vblank (PRIM resets, strips/fans/lists as ps2_gs.c add_vertex, ADC skips); prints prim counts, alpha histogram and the longest/thinnest triangles (rays), draws the outlines. 2.2 UN5 rays/shade (Muse FIX-PLAN 2.4).

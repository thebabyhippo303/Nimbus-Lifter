# VU0 micro mode: capture, generator, runtime (2.2)

How a PS2 game's VU0 microprograms (started from the EE with `vcallms` / `vcallmsr`) are compiled ahead of time and run natively, exactly as the VU1 programs are. Read the code, document only: nothing in this note changes any code. It sits next to `mkstatic_entries.md`'s method note because the loop is the same loop.

Taught by Naruto Ultimate Ninja 5 (SLES-55605, 2.2, ORCH). No shipped game has a table for it: a core without `nimbus_ps2_vu0_aot` behaves exactly as before.

## Why it exists

The EE can run VU0 two ways: macro mode (COP2 instructions, `qmtc2`, `vaddx`... executed one at a time: the lifter folds these inline as `VU0I(c, word, pc)`) and micro mode, where the EE hands VU0 a whole program with `vcallms imm15` or `vcallmsr` (start address from CMSAR0, `ctc2 vi27`) and VU0 runs it. UN5 uses micro mode (40 calls in one 3,600-frame run, one program: image `4622a1babd190b83`, start 0x01F). The shipped games never do. The runtime owner rule is the same as for VU1: native code or a loud trap, no interpreter, no fallback.

## The four pieces

1. **Capture** (dev builds only): `runtime/nimbus-ps2-hle/src/ps2_kernel.c`. `nimbus_ps2_trap` (line ~109) receives the lifted code's trap for a COP2 word whose opcode bits say `vcallms` (0x38) or `vcallmsr` (0x39): `VU0I()` -> `nimbus_ps2_vu0_body` default case (`runtime/nimbus-cpu-ps2/include/nimbus_ps2_vu0_impl.h:169`) -> `nimvu0_trap`. It first tries `ps2_vu0_micro` (below); if no compiled program matches it calls `vu0_dump` (lines 89-107) and then falls through to the normal loud trap (`total traps` in the end-of-run report counts it). `vu0_dump` is active only when `NIMBUS_PS2_VU0_AOT_DUMP=<dir>` is set, read through `PS2_DEVENV`, which is NULL in a `NIMBUS_PS2_RELEASE` build: release cores cannot capture. For every distinct (4 KB micro memory, start) pair it writes `<dir>/<key>.imem` (the whole 4 KB at guest `0x11000000`, key = FNV-1a 64 of the 4 KB) and appends `<key> <start pair, hex>` to `<dir>/programs.txt`, and logs `VU0 capture: image ... start ... (pc ...)`. Start = `imm15 & 0x1FF` for `vcallms`, `CMSAR0 & 0x1FF` for `vcallmsr` (VU0 micro memory is 512 pairs). At most 256 distinct images per run.
2. **Generator**: `MASTER-TOOL-MIRROR/tools/ps2recomp/vu1native.py --vu0` (flag at line 557, `vu0_text` at line 539, input checks at lines 591-597, manifest at line 746). The dump folder holds 4 KB images. Each is mirrored four times (`imem * 4`) so the existing VU1 reachability and code generation, which walk 2048 pairs, see VU0's wrap at 512 pairs. A program whose start or reachable pairs reach past 0x200 is refused (`reaches past VU0 micro memory`); an image that is not 4096 bytes is refused. The generated text is the VU1 text with `vu0_text` applied: memory bases (VU1 micro `0x11008000` -> VU0 micro `0x11000000`, data `0x1100C000` -> `0x11004000`, data wrap `& 0x3FF` -> `& 0x0FF`, 4 KB each), `XGKICK`, `XTOP`, `XITOP` become loud traps (VU0 has no GS path and no VIF1), and the names change (`vu0n_*.c`, `vu0_native.c`, `vu0_native_common.h`, table function `nimbus_ps2_vu0_aot`). Without `--vu0` the output is byte for byte what the tool wrote before (ORCH's proof in PLAN-2.2: 1,720 of 1,720 VU1 files equal). `--vu0` and `--fast` do not combine.
3. **Runtime**: `runtime/nimbus-ps2-hle/src/ps2_vu1.c:213-238` (declared `ps2_hle.h:158-159`). `ps2_vu0_set_aot` checks the table like the VU1 one (ABI 2, model id equal to the host's, `selfcheck`) and logs `[vu0] NATIVE: N programs, M pairs (...)`. `ps2_vu0_micro(m, regs, start)`: no table -> returns 3 (the caller traps loudly); otherwise copies the EE's VU0 registers (`c->vu0`) into a `Vu1` register file, forces vf0 = (0,0,0,1) and vi0 = 0, runs the compiled program matching VU0 micro memory (the generated dispatcher compares the code in memory with what was compiled, as for VU1) and, if it returns 0, writes the registers back except `cmsar0` and `vpu_stat`. Data memory is not copied: the program works on the machine's VU0 data memory at `0x11004000` directly. Any non-zero return (3 = no compiled program matches) sends the caller to the capture and the loud trap.
4. **Host lookup**: `host-n6/nimbushost-ps2.c:458-459` looks the symbol `nimbus_ps2_vu0_aot` up in the core library (after `nimbus_ps2_vu1_aot`) and passes it to `ps2_vu0_set_aot`. Absent in every shipped core: nothing printed, nothing changed.

Also: `MASTER-TOOL-MIRROR/tools/ps2recomp/core_gate.py` (lines ~49-62, SLES55605 only, owner 2026-11-14 "Skip lifted CPU code") does not count a VIF1 MPG look-alike block in the ELF when the lifter emitted its header address as a `VU0I(c, word, addr)` instruction: that is the game's own CPU (VU0 macro) code, not microcode. The other games are still counted as before.

## How to use it for the next game (the loop UN5 used)

Paths relative to the game's work folder.

1. Build the native dev core and run the game (dev host, not a release core) with the capture on and a run that exercises the game (a real fight, not a menu: see the standing no-menu-proof rule):
   ```
   NIMBUS_PS2_VU0_AOT_DUMP=$PWD/vu0cap1 <host> ... (the usual run)
   cat vu0cap1/programs.txt
   ```
   Each distinct program appears once. UN5's run of 3,600 frames gave one line (image 4622a1babd190b83, start 01f).
2. Generate into the lift folder (the lift's `MANIFEST.txt` is extended, the VU1 files are untouched):
   ```
   python3 -I ~/nimbus/MASTER-TOOL-MIRROR/tools/ps2recomp/vu1native.py --vu0 --dump vu0cap1 --out lift-aN
   ```
   It writes `vu0n_*.c`, `vu0_native.c` and `vu0_native_common.h` and appends the `.c` names (not the header) to `MANIFEST.txt` (UN5's `lift-a6`: `vu0_native.c` and one `vu0n_fc7c8a897d55.c`).
3. Build the core through `build_lifted.sh` as usual (`core_gate.py` still runs). The host log then shows `[vu0] NATIVE: ...`.
4. Run again with the capture on. A new `VU0 capture:` line, or `VU0` entries in the trap report, means a program or start was missing: add the new capture folder and generate again. Repeat until a full-length run is quiet.

## Things to know

- Only micro programs the run actually called are covered, the same limit as VU1 ("it only knows what was captured"). A dynamic jump inside a program is handled as for VU1 through `<dump>/extra_starts.txt`.
- `vcallms` imm15 is a pair address; the VU0 micro memory is 4 KB, so only addresses below 0x200 exist.
- Not checked in this note (it is a reading, no run): the `--discover` option of `vu1native.py` together with `--vu0` (UN5 passed the capture folder as `--dump` directly), and the Windows and Android builds of the VU0 path.
- Releases: the capture is a dev tool (`PS2_DEVENV`); the lookup and the runtime path are in the host for every platform and do nothing without the table.

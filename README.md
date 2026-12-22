# Nimbus Lifter

Nimbus Lifter translates GameCube PowerPC, GBA ARM/Thumb, PSP Allegrex and PS2 EE, IOP and VU programs to C. You supply a binary and, when needed, data describing its layout. No title registration is required.

The deliverable is the `source/` directory. You can copy it to another directory or machine and compile it without the input binary, a running game, a renderer or the lifter. A port supplies the device, timing, memory, system-service and override behavior at execution time. The kit includes CPU support and interface declarations. It contains no game assets, game profiles, trained code layouts or release configuration.

## First run

Use Linux, Python 3.12 or newer, GNU coreutils, GNU patch and make. For the compile check use Clang 20 and Linux development headers. GBA discovery uses Capstone 5. The optional PS2 ELF upload scan uses NumPy. Nothing downloads dependencies or executes a configuration script.

```sh
./nimbus-lift --verify
./nimbus-lift --target gc  --input /path/to/main.dol --out ../ppc
./nimbus-lift --target gba --input /path/to/game.gba --out ../arm
./nimbus-lift --target psp --input /path/to/BOOT.BIN --out ../allegrex
./nimbus-lift --target ps2 --input /path/to/main.elf --out ../ee
```

Choose a new output directory outside the kit for each run. The GBA interpreter can be selected with `--gba-python`, then `NIMBUS_GBA_PYTHON`, then the environment at `$XDG_DATA_HOME/nimbus-lifter/venv/bin/python` (default data home `~/.local/share`). The system interpreter is the fallback. A caller-supplied accepted instruction file skips Capstone.

### Build the emitted source

```sh
cd ../ppc/source
sha256sum --check --strict --quiet SOURCE-SHA256SUMS
make -j4 CC=clang-20
make -j4 CC=clang-20 shared
```

The default target builds `lifted.o`, a relocatable object. The second command builds `lifted.so`. The original source of a ROM, mounted ISO, port or platform service is never needed to compile. Unresolved system, bus and timing callbacks in a relocatable object or shared library are interfaces for a downstream host. Nothing supplies fake answers to them. Use `SOURCES.txt` to select compilation units and `build.json` for include paths, required semantics and exports. The output may also contain combined C listings, so avoid compiling every C file recursively.

To check a translation in one invocation, add `--compile --jobs 4`. This builds `native/<id>.so` and checks exports. `--units` sets the desired MIPS translation unit count. The existing `--cc` and `--opt` switches affect this optional compile check only. Port-specific compiler tuning, profiling, binary optimization and shipping are outside this tool.

### Inspect results

* `result.json` records status, kit identity, input digests, counts and the source manifest digest. A failed run is not usable output.
* `source/SOURCE-SHA256SUMS` covers the C, headers, includes and portable build files. Verify the manifest itself against `result.json` when transferring a build.
* `media/` holds locally extracted inputs and relocation artifacts. Keep both inputs and generated code private.
* Reached unsupported instructions fail translation. Data, unresolved indirect transfers and uncertain discovery candidates are distinct. Inspect the discovery reports. A clean build proves the selected code compiles. It gives no completeness or gameplay guarantee.

## Profiles

```sh
./nimbus-lift --profile examples/neutral.json --input /path/to/BOOT.BIN --out ../example
```

Profiles are JSON. Supply a target and input by profile or CLI. A CLI input overrides the profile path and still must match the supplied hash. Relative paths resolve from the profile folder. The optional top-level `sha256` pins the input. `options.image_sha256` pins the extracted executable. Module IDs default to an input digest. A supplied GC ID must be six uppercase letters or digits. Numeric options accept integers or strings such as `"0x80001000"`. Ranges are half open. Unknown or conflicting options fail.

### GameCube

Input can be a DOL, an ISO/GCM with a DOL, or a REL with `options.rel_base`. `options.rel_bss` places the REL's BSS where the game's `OSLink` puts it (default: right after the image). A REL can import peers via `rel_imports` entries with `file` and `base`. For DOL discovery, supply `map` or `ranges` to specify boundaries, `threshold` for discovery scoring, or `signatures` for exact symbol naming.

The default `--pipeline chain` uses the Nimbus emitter and its chain-form C printer. It runs the original source transformations for direct calls, leaf inlining, register allocation, loop budgets, condition flags, gather stores, call protocol, FPSCR, system calls, copies, stack stores, floating-point guards, downcount, per-callee thunks, indirect caches and interrupt exits. The emitter uses its typed IR printer for forms whose operands cannot safely be represented by a template. The existing plain emitter is available via `--pipeline plain`. Supplying an explicit list of `passes` selects the separate typed IR interface. It cannot be combined with the chain preset.

The default configuration is empty. Optional data interfaces include

* `yield_points`, an array of addresses, or `chain`, the path to an existing descriptor. Only its hexadecimal `yield` list is consumed. Call data is derived from the current module.
* `mmio_profile`, a text file with rows of the form `func_XXXXXXXX 12` for a measured MMIO function or loop.
* `gx_profile`, an existing Direct GX descriptor containing `gx_lib`, `GXBegin`, `GXBegin_sth` and `gxdata`. Its paths and matched-C settings are ignored. The graphics backend stays external.
  Optional: `GXBegin_count_reg`, the register `GXBegin` keeps the vertex count in when it stores the header (default 30, as in Sagas; Beyblade uses 31), and `GXBegin_external: true` for a REL that opens its draws through the main executable's `GXBegin`, and `own_draws: true` with it for a game that has no `GXBegin` and writes the headers of its draws itself (`dgx_game.py --no-reference` finds that out).
* `images`, more GameCube images in the same native module, for a game that links REL modules at run time. Each entry has `profile` (that image's own GameCube profile, e.g. its `rel_base`, `rel_bss` and `gx_profile`), `prefix` (lower-case letters and digits ending in `_`, e.g. `rel5_`) and either `member` (a file on the main input's disc, e.g. `menu.rel`) or `file`. Every image is lifted on its own (`images/<prefix>/source`) and linked into the main `.so` with each symbol it defines renamed `prefix + name`. Images that load at the same address therefore coexist, each with its own runtime state; a host selects one through its prefix (`rel5_nimbus_get_module`). `result.json` lists the images with their inputs and source digests. With `"relocatable": true` the image's profile gives no `rel_base` and no `rel_bss`, and the image runs wherever the game links it: the host sets `<prefix>nimbus_rel_delta` and `<prefix>nimbus_rel_bss_delta` to the distance from where it was lifted, which is in `<prefix>nimbus_rel_place` (file address, file size, BSS address, BSS size). `result.json` gives each image's `place` as `ID:ADDRESS:BSS:PREFIX`, or `ID:any:ADDRESS:PREFIX` when it is relocatable.
* `modules`, `"all"`: every REL module on the disc goes into the same native module, without naming one of them. The kit searches the whole disc, also inside archives and Yaz0 and LZSS compressed files (`python3 tools/nimbus-lifter/modules.py DISC` lists what it finds). Each becomes a relocatable image with the prefix `m<ID>_`. The input has to be a disc.
* `known_stops`, an array of `"ADDR:WORD"` strings (hexadecimal), for words the console itself stops on, such as a stripped callee left as a zero word (`_exit` in some GCC-built games). The walk checks that the word at each address is exactly that word, emits it as a trap (a loud stop at run time, as on the console) and refuses a known stop that is never reached. A word whose primary opcode the processor does not have, such as an all-zero word, needs no entry: it is always an illegal instruction, so it is written as a trap and named in a note. Any other word the walk cannot decode still fails the lift.
* `ps_fast` (default `true`) runs `chain/cg/psfast.py` on the finished chain tree: paired-single arithmetic and `psq_l`/`psq_st` work on host locals inside straight-line regions, with one FP-available check per region, and `cg_ps.h` is shipped beside the functions. Results equal the runtime helpers' value for value.
* `direct_calls` (default `true`) links the native module with `-Bsymbolic`, so calls from lifted code to the runtime helpers are direct instead of going through PLT stubs. The host must not override a helper by symbol.
* With `ps_fast: false` and `direct_calls: false`, the source and the module are byte-identical to the previous Lifter's.
* For an override, a port can use `NimbusCPU.host_call` and register the guest address with `sagas_dispatch_no_direct` before executing the module. Use `sagas_dispatch_direct_calls(0)` for a port that cannot enumerate its intercepted addresses. The replacement table starts empty.

While it works, `nimbus-lift` writes `progress pass I/TOTAL NAME` to stderr as each chain pass starts and `progress compile DONE/TOTAL` after each compiled unit, for a front end's progress bar. `source/passes.json` records the tools that actually ran. `tools/nimbus-lifter-gc/chain/PASS-SOURCES.json` identifies original pass files and, for scripts combining generic work with port-specific steps, the exact source sections packaged. The packaged launch code binds those sections to local paths and optional inputs. No per-game native bodies, reference game trees or matched-C bridge implementations are required. The common dc-site runtime delta is applied with zero patch fuzz. Individual transformation scripts remain in the source repository.

### GBA

Input can be a raw cartridge or a single-cartridge ZIP. Use `entries` (bit zero selects Thumb), `entries_file`, `code_ranges`, `pointer_scan`, `literal_entries`, `rule_seeds` and `block_size` for discovery. Optional `trace` files and `accepted` files contain a hexadecimal PC, decimal Thumb bit and hexadecimal opcode per row. Cartridge opcodes are checked against the ROM.

For RAM code supply `ram_copies` rows of source, destination, length and Thumb bit, or set `infer_ram` with an existing RAM trace to use Nimbus's RAM-copy tool. Ambiguous copies stop with a report. Use `lz77` pairs of source and destination for compressed images, and `ram_seed_check` for RAM seeds. The native emitter and splitter keep multiple instruction variants. Inspect `discovery.json` and `unsupported.json`.

### PSP

Input can be a plain MIPS ELF, a relocatable PRX or a PSP ISO containing a plain BOOT.BIN. For an ISO with no plain executable, supply `executable` and `image_sha256`. PRX relocation accepts `prx_base`. Use `imports` and `seeds` to supply an existing import map and a list of seed TSVs. The reader also writes `imports.tsv` from the executable. `reg_cache` and `vfpu_inline` are enabled by default. `fpu_policy` selects `native` or `fcr31`.

* For a packed overlay container, supply the ISO member path as `pack_member`. The existing scanner reads its ELF members. If program headers do not prove the slot boundaries, provide `overlay_region`. To supply an existing table, use `overlays`, `overlay_region`, `pack_extent` in sectors and the input ISO or `iso`.
* For MWo3 set `overlay_format` to `mwo3` and provide `archive` or `archive_member`. The intake checks archive metadata against the main ELF. A single bank needs `overlay_bank_bytes`. An explicit existing report can be supplied with `overlays`, `overlay_region`, `overlay_bank_bytes` and `overlay_members`.

### PS2

The default processor is EE. Supply a 32-bit little-endian MIPS ELF or an ISO with a BOOT2 entry in SYSTEM.CNF. Use `code_ranges`, `seeds` (a TSV list), `functions`, `io_kseg1`, `icache_hook` or `spin_skip` for caller-supplied configuration. An `overlay` or `overlays` array uses `file`, `base` and `end`. A set can add `extra_code`. ISO inputs can select a `member` with optional `skip` and `sha256`. For an MWo3 image use `format` set to `mwo3`. Supply a measured `base` when ambiguous. The lifter rejects reached unknown words or unsupported delay slots.

```sh
./nimbus-lift --target ps2 --processor iop --input /path/to/module.irx --out ../iop
./nimbus-lift --target ps2 --processor vu0 --input /path/to/vu0.imem --out ../vu0
./nimbus-lift --target ps2 --processor vu1 --input /path/to/vu1.imem --out ../vu1
```

For an existing linked IOP ELF choose `--processor iop` or `options.iop`. To add modules to an EE build, supply `irx.modules` as a list of objects with `file` or ISO `member`. Packed containers take `indices` from the IRX splitter. The linker supplies relocations, seeds and import IDs. An optional `irx.base` controls placement.

VU0 takes 4,096 bytes of micro memory and VU1 takes 16,384 bytes. Entries are pair indices, defaulting to zero. Supply `options.vu0` or `options.vu1` with `entries` for a raw vector image. An EE companion takes `image` and `entries`, or `images` as a list of objects with `file` and `entries`. The original generator also accepts `extra_starts`, `own_entries`, `carry` and `efu_zero`.

For static VU1 discovery opt in with `"vu1": {"elf_uploads": true}`. The ELF scan is heuristic. An MPG word pattern alone cannot establish a transfer. Overlapping candidates, declared EE code and isolated patterns are reported separately. Use `mpg_offsets` to confirm standalone MPG headers by file offset, or supply an explicit micro image. Programs with missing uploaded words cannot be compiled from the ELF alone. The tool never captures game data. Unknown operations in selected programs fail.

## Optional CPU entry probe

`nimbus-probe --out ../output --input /path/to/original` checks an already compiled, trusted main CPU module. It repeats a bounded entry run and stops at the first unsupported host service or device boundary. The probe does not implement the port's machine. IOP-only, VU-only and REL inputs are outside its scope. Source emission and object compilation never require the probe.

## First use

First use of Nimbus Lifter Kit 07: [UNI-PSP-RECOMP-DEEPSEEK1217](https://github.com/thebabyhippo303/UNI-PSP-RECOMP-DEEPSEEK1217) — a Linux static recomp test port of *Naruto Shippuden: Ultimate Ninja Impact* (PSP, ULUS10582), lifted and brought up on 2026-12-17 by DeepSeek 1217 (DeepSeek V4.1 Flash).

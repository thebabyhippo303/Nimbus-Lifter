# GameCube intake, codegen, optimization and texture extraction

These tools accompany the [GameCube compiler](../recomp/README.md). `bin/new_port.sh` reads a user-provided disc, emits `INTAKE.txt` and `FILES.tsv`, extracts `main.dol`, and creates the game profile from the template here. The DOL map and naming commands are `bin/dtk_to_hymap.py`, `bin/sig_name.py`, `bin/strref_name.py`, and `bin/name_game.sh`. `name_game.sh` reads the [Ghidra profile](../nimbus-naming/env.sh).

`chain/` holds the codegen and build recipes described in the Alpha 2.0 source review, including the stage passes, the C19 build driver, the x86-64 base and Android ARM overlays, profile builds, and the BOLT workflow. `bin/nimbus` selects this copy. Remote C19 and BOLT entry points capture their builder and comparison scripts before dispatch. Build plans, compiled cores, logs, profiles, and ARM overrides stay in the existing product and game work directories.

Run `PYTHONPATH=gc-opt python3 -m gcopt --help` from this directory for static optimizer entry points. Run `python3 -m gxtex games` to list the registered texture decoder plug-ins. This captured checkout lists Sagas (`GZEE70`). `bin/nimbus textures GAME extract` uses it for Sagas and selects the [reviewed extractor](../upscale-review/README.md) for Budokai and Budokai 2. [GX texture key and decoder notes](gxtex/README.md)

The top-level kit comes from the laptop. `variants/desktop/` keeps the separately observed desktop copy. The per-peer [source receipts](SOURCE.tsv) identify each original path and checksum. The desktop also supplied `gxtex` and the [archived hybrid emitter](../../third_party/dolrecomp-hybrid/linux-x86_64/ORIGIN.md).

The laptop's older `tools/nimbus-static-optimizer` and `tools/nimbus-texture-tools` paths now point into the mirror. The old texture alias targeted a missing directory. `tools/scripts` and `tools/nimbus-codegen` still resolve through their workspace entry points to preserve companion data and build paths. The original `tools/dolrecomp` Git checkout is recorded alongside its source archive.

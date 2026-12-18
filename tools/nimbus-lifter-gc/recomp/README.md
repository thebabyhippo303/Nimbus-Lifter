# GameCube recompilation

The tools here cover Budokai (`GD7E70`), Budokai 2 (`GZ3E70`), and Sagas (`GZEE70`). Run `python3 -m recomp --help` from a Nimbus product checkout. From a separate tools checkout, put the mirror's `tools` directory on `PYTHONPATH` and set `NIMBUS_SOURCE_ROOT` to the Nimbus product source. The module uses its local game configurations, runtime contracts, replacement registry, and hand-code sources.

- `python3 -m recomp discover` reads DOL code and identifies function ranges. `python3 -m recomp emit` lifts DOL or linked REL code into buildable C. `python3 -m recomp build` compiles the generated tree against the owned PowerPC runtime.
- `bin/nimbus recomp [--sync INPUT] [--mem SIZE] -- COMMAND ...` snapshots the compiler tree and submits the command to the remote runner. The gaming desktop is the default worker. The immutable toolset lives under `work/recomp/toolsets` in the product checkout.
- `../nimbus-recompile/funcscan.py DOL OUT.map` reads boundaries for the earlier GameCube workflow. The `plain.sh` driver uses the captured `hy_emit` or the explicit `NIMBUS_HY_EMIT` executable. The `plain_core.py` step takes the emitted C tree and writes a core to a job directory.

DOLs, RELs, discs, maps derived from those images, profile runs, and generated cores belong to the game workspace. The product owns the runtime at `runtime/nimbus-cpu-r2` and the GameCube host at `host-n6`. The GameCube notes in the Alpha 2.0 source review document the earlier DolRecomp, naming, codegen, and Direct GX stages that accompany these entry points.

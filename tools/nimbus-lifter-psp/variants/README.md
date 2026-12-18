# Mini PC PSP builder variants

The [source records](sources.json) map six Mini PC workspace paths to five builder programs. The NPOV and Another Road workspaces share builder bytes and have separate seed tables. The arguments remain `SPLITDIR OPT OUTDIR`. Select the runtime include path with `NIMBUS_PSP_INCLUDE` and the matching seed table with `NIMBUS_PSP_SEEDS` where the recorded version accepts it.

The Tag Team relift script at `~/ttt-work/relift-c2/tree/host-n6/psp_tools/relift_modes.sh` calls the builder in that freeze. Core compilation and the separate host build loop retain their respective commands and inputs. The source records identify each intact frozen tree and the variants observed in ongoing workspaces.

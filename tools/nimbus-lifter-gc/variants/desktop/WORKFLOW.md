# How we run a port (the short version)

1. `~/gc-port-kit/bin/new_port.sh GAMEID disc.iso` -> `~/ports/GAMEID/` (intake, hashes, file types, main.dol, profile sheet).
2. Tell Claude "port GAMEID" (or "continue the GAMEID port"): the `nimbus-port` skill loads PLAYBOOK.md, LESSONS.md and
   the rules, and Claude works the current phase to its gate, reporting at each gate.
3. Bring-up (phases 1-4) is hands-on: recompile, boot, renderer, baseline harness and the Dolphin reference.
4. Optimisation (phases 5-7): profile -> leads -> exact fast paths. Several leads at once go through the saved
   workflow `nimbus-lead-loop` (implementer + one adversarial verifier per lead), the rest Claude does directly.
5. When every lead is folded, Claude asks before the release pipeline; you play the instrumented build for PGO
   (it also dumps textures), then CSPGO, O2/O3 A/B and BOLT recorded while you play - once.
6. Release: one-file .run, A/B vs the previous core and Dolphin, Drive upload; textures via gxtex + upscale pack.

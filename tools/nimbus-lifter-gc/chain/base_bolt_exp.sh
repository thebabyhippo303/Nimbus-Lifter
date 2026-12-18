#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# base_bolt_exp.sh GAME NAME: EXPERIMENT, nothing it makes is wired or shipped. Does BOLT apply to a base (x86-64-v2) core?
# bolt_game.sh (perf LBR over the REFS recordings on the BASE core itself, perf2bolt, llvm-bolt with the release flags,
# jt_boundary.py on input and output) -> games/GAME/core/NAME-bolt-exp/GAME.so; then
#   - extable_check.py on the result: does the output still carry a valid cg_extable (the host resumes plain-mov faults through
#     it; BOLT moves code)?  "no cg_extable section" or bad entries = BOLT cannot be used on a base core with the current host.
#   - a replay of the first recording on it: RAM hash and checkpoints equal to REFS, fastmem faults 0, and the speed against the
#     plain base core (uncapped wall, indicative) - the gain BOLT would give if the table survived.
# Even a clean result here does not make the core shippable: the gates never fault, so the table is never exercised. A forced-fault
# run (an access the core did not expect to miss) would be needed first. Output: core/NAME-bolt-exp/exp.log.
set -uo pipefail
GAME=$1; NAME=$2; N=$HOME/nimbus; G=$N/games/$GAME; K=${NIMBUS_TOOL_ROOT:-$N/MASTER-TOOL-MIRROR}/tools/gamecube-kit/chain; B=$G/core/$NAME/$GAME.so; O=$G/core/$NAME-bolt-exp
export DISPLAY=${BASE_DISPLAY:-:94} MESA_VK_WSI_DEBUG=sw SAGAS_NO_PRESENT=1
[ -S "/tmp/.X11-unix/X${DISPLAY#:}" ] || { echo "no display $DISPLAY (start: Xvfb $DISPLAY -screen 0 1280x1024x24 -nolisten tcp &)"; exit 1; }
[ -f "$B" ] || { echo "no $B"; exit 1; }; mkdir -p "$O"
log(){ echo "[$(date +%T)] $*" | tee -a "$O/exp.log"; }
log "BOLT experiment on $B ($(stat -c %s "$B") bytes)"
"$N/MASTER-TOOL-MIRROR/tools/nimbus-bench/gameslot.sh" "$K/bolt_game.sh" "$GAME" "$B" "$O" > "$O/bolt_game.out" 2>&1; log "bolt_game.sh exit $?: $(tail -3 "$O/bolt_game.out" | tr '\n' ' ' | cut -c1-400)"
[ -s "$O/$GAME.so" ] || { log "no BOLT output"; exit 1; }
python3 -I "$K/extable_check.py" "$O/$GAME.so" > "$O/extable.txt" 2>&1; log "extable_check (BOLT output): $(tail -2 "$O/extable.txt" | tr '\n' ' ')"
python3 -I "$N/MASTER-TOOL-MIRROR/tools/nimbus-release/isa_scan.py" "$O/$GAME.so" > "$O/isa-scan.txt" 2>&1; log "isa_scan (BOLT output): $(head -1 "$O/isa-scan.txt" | sed 's|^[^:]*: ||')"
"$K/base_checks_game.sh" "$GAME" "$NAME-bolt-exp" "$B" "$(grep -v '^#' "$G/replay/REFS" | awk 'NR==1{print $1}')" 2>&1 | tail -8 | tee -a "$O/exp.log"

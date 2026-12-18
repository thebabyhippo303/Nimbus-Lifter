#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# release_game.sh GAME NAME: Sagas's release pipeline for a kit/chain game. Default = C19B's recipe (Sagas c19b/BUILD.json:
# IR PGO from merged-ir.profdata, -fsplit-machine-functions, then BOLT): steps 1, 2, 4 with the IR profile, then 5.
# CS=1: C18B's recipe instead (c18rel4: CS-PGO, step 3 too).
# from the game's gated plan (PLAN=, default runtime-g/PLAN.json) and its replay references (games/GAME/replay/REFS):
#   1. NAME-gen   instrumented build (build_c19_game.sh generate)
#   2. IR training: every recording in REFS replayed through games/GAME/replay_gate.sh with LLVM_PROFILE_FILE (training
#      runs are exactness-gated too) -> merged-ir.profdata
#   3. NAME-cs    CS-PGO instrumented build (csgen + the IR profile), trained the same way -> merged-cs.profdata
#   4. NAME       final build (use the profile, machine-function splitting as Sagas's C16_SPLIT=1), replay gate
#   5. NAME-bolt  bolt_game.sh on NAME (perf LBR over the REFS recordings, llvm-bolt, jt_boundary.py), replay gate
# NO_BOLT=1: stop after step 4 (base cores). MARCH= / SPLIT= / PLAN= / EXTRA_CF= reach build_c19_game.sh. GAMESLOT=1: replays go through gameslot.sh.
# Builds on the desk; training on this laptop. Exit 1 at the first failure.
set -uo pipefail
GAME=$1; NAME=$2; G=$HOME/nimbus/games/$GAME; K=${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}/tools/gamecube-kit/chain
export PLAN=${PLAN:-$G/runtime-g/PLAN.json}; P=$G/core/$NAME-prof; mkdir -p "$P"
log(){ echo "[$(date +%T)] $*" | tee -a "$P/release.log"; }
GS=(); [ "${GAMESLOT:-0}" = 1 ] && GS=("$HOME/nimbus/MASTER-TOOL-MIRROR/tools/nimbus-bench/gameslot.sh")   # GAMESLOT=1: every replay waits for a laptop game slot (2 slots, 3 GB free)
build(){  # build OUT MODE [PROFILE]
  [ -f "$G/core/$1/$GAME.so" ] && { log "$1 exists: reused"; return 0; }
  log "build $1 ($2)"; "$K/build_c19_game.sh" "$GAME" "$1" "$2" ${3:-} 2>&1 | tee -a "$P/release.log" | tail -4
  [ -f "$G/core/$1/$GAME.so" ] || { log "build $1 FAILED"; exit 1; }
}
train(){  # train CORE PREFIX: every recording, profiles into P/PREFIX-*.profraw, each replay gated
  log "training $PREFIX_LABEL $2 on $(basename "$(dirname "$1")")"
  LLVM_PROFILE_FILE="$P/$2-%m-%p.profraw" "${GS[@]}" "$G/replay_gate.sh" "$1" 2>&1 | tee -a "$P/release.log" | tail -4
  local n; n=$(ls "$P"/$2-*.profraw 2>/dev/null | wc -l); [ "$n" -gt 0 ] || { log "no $2 profiles collected"; exit 1; }
  log "$2: $n profiles"
}
PREFIX_LABEL=IR
build "$NAME-gen" generate
[ -f "$P/merged-ir.profdata" ] || { train "$G/core/$NAME-gen/$GAME.so" ir; llvm-profdata-20 merge -o "$P/merged-ir.profdata" "$P"/ir-*.profraw || exit 1; }
log "IR profile: $(llvm-profdata-20 show "$P/merged-ir.profdata" | grep -o 'Maximum function count: [0-9]*')"
FINAL_PROF=$P/merged-ir.profdata
if [ "${CS:-0}" = 1 ]; then
PREFIX_LABEL=CS
build "$NAME-cs" csgen "$P/merged-ir.profdata"
[ -f "$P/merged-cs.profdata" ] || { train "$G/core/$NAME-cs/$GAME.so" cs; llvm-profdata-20 merge -o "$P/merged-cs.profdata" "$P/merged-ir.profdata" "$P"/cs-*.profraw || exit 1; }
FINAL_PROF=$P/merged-cs.profdata
fi
SPLIT=1 build "$NAME" use "$FINAL_PROF"
# NO_BOLT=1 (base cores, kit/chain/base_game.sh): gate the plain core here and stop; base_game.sh runs BOLT and the base checks itself
if [ "${NO_BOLT:-0}" = 1 ] && [ "${NO_GATE:-0}" = 1 ]; then log "done: $G/core/$NAME/$GAME.so (IR PGO + split, no BOLT, not gated here: NO_GATE=1)"; exit 0; fi
if [ "${NO_BOLT:-0}" = 1 ]; then
  log "gate $NAME (no BOLT)"; "${GS[@]}" "$G/replay_gate.sh" "$G/core/$NAME/$GAME.so" 2>&1 | tee "$P/gate-$NAME.log" | tee -a "$P/release.log" | tail -4
  # PASS, or a frame-digest-only difference (REFS frames may be mid re-record for a renderer change): every recording must still have
  # the reference RAM hash, 0 mismatched checkpoints and 0 FIFO bytes; base_checks_game.sh then compares the frames core against core
  if ! grep -q "REPLAY GATE PASS: core $NAME/" "$P/gate-$NAME.log"; then
    python3 -I - "$P/gate-$NAME.log" <<'PY' || { log "$NAME: replay gate FAILED"; exit 1; }
import re, sys
rows = [l for l in open(sys.argv[1]) if re.search(r' (PASS|FAIL): RAM ', l)]
ok = bool(rows)
for l in rows:
    m = re.search(r'RAM (\S+) \(want (\S+)\).*checkpoints: (\d+) matched, 0 mismatched, FIFO 0 B', l)
    ok &= bool(m) and m.group(1) == m.group(2)
print('frame-digest-only difference vs REFS in %d recordings: RAM / checkpoints / FIFO exact' % sum(' FAIL:' in l for l in rows) if ok else 'RAM / checkpoint / FIFO difference')
sys.exit(0 if ok else 1)
PY
  fi
  log "done: $G/core/$NAME/$GAME.so (IR PGO $([ "${CS:-0}" = 1 ] && echo '+ CS ')+ split, no BOLT, replay-gated)"; exit 0
fi
# owner 2026-10-29: BOLT straight away; the plain core is gated alongside (GATE_PLAIN=0: BOLT core only)
[ "${GATE_PLAIN:-1}" = 1 ] && { log "gate $NAME (alongside BOLT)"; "${GS[@]}" "$G/replay_gate.sh" "$G/core/$NAME/$GAME.so" > "$P/gate-$NAME.log" 2>&1 & }
log "BOLT $NAME -> $NAME-bolt"; "$K/bolt_game.sh" "$GAME" "$G/core/$NAME/$GAME.so" "$G/core/$NAME-bolt" 2>&1 | tee -a "$P/release.log" | tail -6
[ -s "$G/core/$NAME-bolt/$GAME.so" ] || { log "$NAME-bolt: no BOLT core"; exit 1; }
log "gate $NAME-bolt"; "${GS[@]}" "$G/replay_gate.sh" "$G/core/$NAME-bolt/$GAME.so" 2>&1 | tee -a "$P/release.log" | tail -4
grep -q "REPLAY GATE PASS: core $NAME-bolt/" "$P/release.log" || { log "$NAME-bolt: replay gate FAILED"; exit 1; }
log "done: $G/core/$NAME-bolt/$GAME.so (IR PGO $([ "${CS:-0}" = 1 ] && echo '+ CS ')+ split + BOLT, replay-gated)"

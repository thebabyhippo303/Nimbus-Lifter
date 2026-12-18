#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# base_game.sh GAME NAME [REL]: the BASE variant of a kit/chain game's C19 release core - for CPUs without AVX2 / BMI2 / MOVBE
# (the owner's AMD FX; the launcher loads the base core when /proc/cpuinfo lacks avx2, fma, bmi2 or movbe). Same tree, runtime and
# flags as the release; only the target ISA changes. REL = the release core dir it mirrors (default: game.env RELEASE_CORE's dir
# without "-bolt", e.g. c19r2); its BUILD.json names the plan, tree and flags (checked below).
#   -march=x86-64-v2 (SSE4.2, POPCNT, CMPXCHG16B; no AVX, FMA, BMI, LZCNT, F16C, MOVBE), generic tuning, as Sagas's base core.
#   -DNIMBUS_FM_NAKED_PLAIN (nimbus_cpu.h, opt-in 2026-10-30): the naked fastmem accesses of the movbe cores as plain mov + bswap.
#       The fault handler of the host decodes them (host-n6/nimbus-host-ee.basefm; HOSTBIN_OVERRIDE=<that binary> is REQUIRED until it
#       is the live host: the live one crashes on a fault in such a core). Without a slow label the CFG is the release core's, so no
#       cg_extable exists, and BOLT is safe.
#   Flow (all through the release's own scripts): NAME-gen (instrumented) -> IR training on EVERY recording of games/GAME/replay/REFS
#   (each replay exactness-gated; faults must be 0 first) -> NAME-prof/merged-ir.profdata -> NAME (use + SPLIT=1) -> replay gate ->
#   base_checks_game.sh NAME -> bolt_game.sh (perf LBR over the same recordings on the BASE core, jt_boundary.py in/out) -> NAME-bolt ->
#   base_checks_game.sh NAME-bolt.
# BASE_HOST_READY=<file>: wait for this marker before the first replay (the gen build does not need the host, so it starts at once).
# Builds on the desk (rbuild), replays / training / BOLT on this laptop through gameslot.sh. Never run without the owner's go.
set -uo pipefail
GAME=$1; NAME=$2; N=$HOME/nimbus; G=$N/games/$GAME; K=${NIMBUS_TOOL_ROOT:-$N/MASTER-TOOL-MIRROR}/tools/gamecube-kit/chain
# no game window on the user's display: replays run on a private Xvfb (start it once: Xvfb :94 -screen 0 1280x1024x24 -nolisten tcp &), as rerecord_refs.sh
export DISPLAY=${BASE_DISPLAY:-:94} MESA_VK_WSI_DEBUG=sw SAGAS_NO_PRESENT=1
[ -S "/tmp/.X11-unix/X${DISPLAY#:}" ] || { echo "no display $DISPLAY (start: Xvfb $DISPLAY -screen 0 1280x1024x24 -nolisten tcp &)"; exit 1; }
{ [ -n "${HOSTBIN_OVERRIDE:-}" ] && { [ -x "${HOSTBIN_OVERRIDE}" ] || [ -n "${BASE_HOST_READY:-}" ]; }; } || [ "${HOST_HAS_PLAIN:-0}" = 1 ] || { echo "HOSTBIN_OVERRIDE=<nimbus-host-ee.basefm> is required (or HOST_HAS_PLAIN=1 once the live host decodes the plain forms)"; exit 1; }
export HOSTBIN_OVERRIDE
REL=${3:-$(set -a; . "$G/game.env"; basename "$(dirname "$RELEASE_CORE")" | sed 's/-bolt$//')}
[ -f "$G/core/$REL/BUILD.json" ] || { echo "no $G/core/$REL/BUILD.json (the release's plain core)"; exit 1; }
[ -e "$G/core/$NAME" ] && { echo "exists: $G/core/$NAME"; exit 1; }
PLAN=$(python3 -I -c 'import json,sys; print(json.load(open(sys.argv[1]))["plan"])' "$G/core/$REL/BUILD.json"); export PLAN
python3 -I - "$G/core/$REL/BUILD.json" <<'PY' || exit 1
import json, sys
d = json.load(open(sys.argv[1])); f = d['compile_flags']
assert d['pgo'] == 'use' and '-fsplit-machine-functions' in f, 'the release core is not a PGO + split build'
for need in ('-ffp-contract=off', '-fno-fast-math', '-fexcess-precision=standard', '-DNIMBUS_FM_NAKED'):
    assert need in f, f'release flags lack {need}'
print('release', sys.argv[1], '-', d['tree'], d['tree_functions'], 'functions;', next(x for x in f if x.startswith('-march')))
PY
echo "base core $NAME of $GAME: plan $PLAN, release $REL, host ${HOSTBIN_OVERRIDE:-live}"
# the desk's Windows C: guard (node_gate.sh does this while it runs; it is not always running): >= 40 GB free, as the pool rule
NIMBUS_DESK_WIN=${NIMBUS_DESK_WIN:-charl@100.73.170.28} "${NIMBUS_TOOL_ROOT:-$N/MASTER-TOOL-MIRROR}/tools/nimbus-remote/win_busy.sh"; rc=$?
[ $rc = 1 ] && { echo "desk C: has less than 40 GB free: not building"; exit 1; }
[ $rc = 2 ] && echo "note: desk Windows side unreachable, C: free space not checked"
export MARCH=x86-64-v2 EXTRA_CF="-DNIMBUS_FM_NAKED_PLAIN${EXTRA_CF:+ $EXTRA_CF}"
mkdir -p "$G/core/$NAME-prof"
# 1. the instrumented build first (desk; no host needed), then wait for the host candidate
[ -f "$G/core/$NAME-gen/$GAME.so" ] || "$K/build_c19_game.sh" "$GAME" "$NAME-gen" generate 2>&1 | tee -a "$G/core/$NAME-prof/release.log" | tail -4
[ -f "$G/core/$NAME-gen/$GAME.so" ] || { echo "$NAME-gen build failed"; exit 1; }
if [ -n "${BASE_HOST_READY:-}" ]; then while [ ! -e "$BASE_HOST_READY" ]; do sleep 30; done; echo "host marker $BASE_HOST_READY present"; fi
[ -z "${HOSTBIN_OVERRIDE:-}" ] || [ -x "$HOSTBIN_OVERRIDE" ] || { echo "host $HOSTBIN_OVERRIDE missing"; exit 1; }
# 2. IR training on the MINI (GPU-independent: RAM hash, checkpoints, faults, profile counts; the laptop's game slots are kept for the frame digests):
#    every recording of REFS, each exactness-gated (RAM = REFS, all checkpoints matched, fastmem faults 0 first), then the merge
P=$G/core/$NAME-prof
if [ ! -f "$P/merged-ir.profdata" ]; then
  ok=1; rm -f "$P"/mini-*.profraw; nrec=$(grep -v '^[[:space:]]*#' "$G/replay/REFS" | awk 'NF' | wc -l)
  while read -r rec want_ram _ want_ck; do   # mini_replay.sh (ssh) must not read this loop's stdin: it ate the rest of REFS once
    r=$("$K/mini_replay.sh" "$GAME" "$G/core/$NAME-gen/$GAME.so" "$rec" "$P" < /dev/null | grep '^MR:' | tail -1); echo "train $rec: $r" | tee -a "$P/release.log"
    [[ "$r" == *"RAM $want_ram "* && "$r" == *"ckpt $want_ck/0 "* && "$r" == *"faults 0 0 "* ]] || { echo "training replay $rec is not exact / not fault-free: stop"; ok=0; break; }
  done < <(grep -v '^[[:space:]]*#' "$G/replay/REFS" | awk 'NF')
  [ $ok = 1 ] || exit 1
  [ "$(ls "$P"/mini-*.profraw 2>/dev/null | wc -l)" = "$nrec" ] || { echo "expected $nrec training profiles (one per REFS recording), found $(ls "$P"/mini-*.profraw 2>/dev/null | wc -l)"; exit 1; }
  llvm-profdata-20 merge -o "$P/merged-ir.profdata" "$P"/mini-*.profraw || exit 1
  echo "IR profile: $(llvm-profdata-20 show "$P/merged-ir.profdata" | grep -o 'Maximum function count: [0-9]*') from $(ls "$P"/mini-*.profraw | wc -l) runs" | tee -a "$P/release.log"
fi
# 3. use build + split (release_game.sh with NO_BOLT NO_GATE: the build is its result; base_checks_game.sh is the gate)
NO_BOLT=1 NO_GATE=1 GAMESLOT=1 "$K/release_game.sh" "$GAME" "$NAME" || exit 1
V3=$(set -a; . "$G/game.env"; echo "$RELEASE_CORE")
FAILED=0
"$K/base_checks_game.sh" "$GAME" "$NAME" "$V3" || { echo "base checks of $NAME FAILED (see $G/core/$NAME-checks/checks.log): BOLT goes on, the failing recordings are rerun after"; FAILED=1; }
export BOLT_REMOTE=${BOLT_REMOTE:-desk}   # LBR sampling here, perf2bolt / llvm-bolt / jump-table checks on the desk
# 4. BOLT on the base core itself (its own LBR profile) and the same checks
"$N/MASTER-TOOL-MIRROR/tools/nimbus-bench/gameslot.sh" "$K/bolt_game.sh" "$GAME" "$G/core/$NAME/$GAME.so" "$G/core/$NAME-bolt" 2>&1 | tee -a "$G/core/$NAME-prof/release.log" | tail -8
[ -s "$G/core/$NAME-bolt/$GAME.so" ] || { echo "no BOLT core"; exit 1; }
"$K/base_checks_game.sh" "$GAME" "$NAME-bolt" "$V3" || { echo "base checks of $NAME-bolt FAILED"; FAILED=1; }
[ $FAILED = 0 ] || { echo "BASE CORES BUILT, CHECKS FAILED: see the checks.log files"; exit 1; }
echo "BASE CORES DONE: $G/core/$NAME/$GAME.so and $G/core/$NAME-bolt/$GAME.so"

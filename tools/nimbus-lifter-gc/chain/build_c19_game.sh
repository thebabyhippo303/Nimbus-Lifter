#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# build_c19_game.sh GAME OUT [plain|generate|use PROFILE]: a C19-lineage core for a game made with kit/chain - the plain
# build is Sagas's c18l1p recipe (nimbus-cpu-diff/build_c18i.sh with EXTRA_CF=-DNIMBUS_FM_NAKED): O2, x86-64-v3,
# ThinLTO, nimbus-cpu r2 fast header, the legacy-header overlay, -I the C16 tree's funcs and the Direct GX header dir,
# naked fastmem; then the same include audit. Builds on the desk through rbuild.py --plan (sync, build, pull).
# Inputs: ~/nimbus/games/GAME/runtime/PLAN.json (kit/chain/game_runtime.py; PLAN=FILE for another) and the trees it names.
# Output: ~/nimbus/games/GAME/core/OUT/GAME.so (gcov: also the .gcno notes and batch sources, for llvm-cov gcov).
# Env: PLAN= another plan; SPLIT=1; EXTRA_CF= extra compiler flags; MARCH= target ISA (default x86-64-v3; x86-64-v2 = the base core).
#      TARGET=aarch64-linux-android30 (2026-10-31, notes/ANDROID_RP5_STATUS.md): the ARM64 Android core with the NDK clang, MARCH defaults to armv8-a,
#      the game's ARM overlay (work/android/arm/GAME/overlay-arm.yaml: plain-C copies of the hand-folded x86 sources) and the arm64
#      Boost.Context archive are added, DET_ID (kit/chain/det_id.py GAME, computed here when unset) is emitted into the core.
# Never run without the owner's go.
set -uo pipefail
GAME=$1; OUT=$2; MODE=${3:-plain}; PROF=${4:-}   # MODE plain | generate | csgen | use | gcov (csgen/use take PROFILE)
G=$HOME/nimbus/games/$GAME; L=$HOME/sagas-gpu-test/llvm-core-20261022; O=$L/c16-inline-overlay
RT=$HOME/nimbus/runtime/nimbus-cpu-r2; HDR=$RT/include/cpu/cpu.h; PLAN=${PLAN:-$G/runtime/PLAN.json}; D=$G/core/$OUT  # PLAN=: another runtime dir (e.g. runtime-m)
export NIMBUS_BUILD_HOST=${NIMBUS_BUILD_HOST:-desk}
[ -f "$PLAN" ] || { echo "no $PLAN (kit/chain/game_runtime.py)"; exit 1; }
[ -e "$D" ] && { echo "out exists: $D"; exit 1; }
C16=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["tree"].rsplit("/",1)[0])' "$PLAN")/c16g2/funcs
[ -d "$C16" ] || { echo "no $C16"; exit 1; }
CF="-ivfsoverlay $O/overlay-c18p4-legacy-r2.yaml -I$C16 -I$HOME/nimbus/renderer/base/native/sagas -DNIMBUS_FM_NAKED${EXTRA_CF:+ $EXTRA_CF}"
PA=(); { [ "$MODE" = use ] || [ "$MODE" = csgen ]; } && PA=(--profile "$PROF"); [ "${SPLIT:-0}" = 1 ] && PA+=(--split)   # SPLIT=1: machine-function splitting
[ -n "${MARCH:-}" ] && PA+=(--march "$MARCH")   # MARCH=x86-64-v2: the base core for CPUs without AVX2 / BMI2 / MOVBE (kit/chain/base_game.sh); unset = build_game.py's x86-64-v3
if [ -n "${TARGET:-}" ]; then   # ARM64 Android: NDK target, ARM ISA baseline, the ARM overlay, the arm64 boost archive, the determinism id
  ARM=$HOME/nimbus/work/android/arm; AOV=$ARM/$GAME/${ARM_OVERLAY:-overlay-arm.yaml}; [ -f "$AOV" ] || { echo "no $AOV (kit/chain/arm_fold.py)"; exit 1; }
  [ -f "$ARM/libboost_context-aarch64.a" ] || { echo "no $ARM/libboost_context-aarch64.a (work/android/arm/build_boost_context.sh)"; exit 1; }
  # the id stays pinned while the ARM recipe evolves: these cores must stay the same guest machine as the unrebuilt x86 ones
  DET_ID=${DET_ID:-$(cat "$ARM/$GAME/det_id" 2>/dev/null || ${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}/tools/gamecube-kit/chain/det_id.py "$GAME" | cut -d' ' -f1)}; [ -n "$DET_ID" ] || { echo "no determinism id"; exit 1; }
  PA+=(--target "$TARGET" --boost-archive "$ARM/libboost_context-aarch64.a" --det-id "$DET_ID"); [ -n "${MARCH:-}" ] || PA+=(--march armv8-a)
  CF="$CF -ivfsoverlay $AOV -I$ARM -I$ARM/include -include $ARM/nimbus_arm_force.h -DNIMBUS_FM_NAKED_A64 -DNIMBUS_FM_PRESERVE_STORE"   # -I$ARM: rbuild.py syncs the directory (the archive travels with the overlay copies); include/: the fcontext declarations (no Boost in the NDK)
  PA+=(--compile-root "${COMPILE_ROOT:-$G/core/compile-arm}"); OPT=${OPT:-O3}   # the compile root keeps static functions' profile keys equal between generate and use
fi
mkdir -p "$G/core"
echo "$GAME $OUT: $MODE, plan $PLAN, on $NIMBUS_BUILD_HOST"
for st in native batches link; do
  ${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}/tools/nimbus-remote/rbuild.py -- --plan "$PLAN" --mode "$MODE" "${PA[@]}" --stage $st --cpu-header "$HDR" --out "$D" --opt "${OPT:-O2}" "--cflags=$CF" \
    > "$D-$st.log" 2>&1 || { echo "FAIL $st"; tail -15 "$D-$st.log"; exit 1; }
  echo "$OUT $st $(grep -o 'build ok in [0-9]*s' "$D-$st.log")"
done
if [ "$MODE" = gcov ]; then  # the coverage notes and the batch sources they name stay on the build host: pull them next to the objects
  SSHC=$(cd ${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}/tools/nimbus-remote && python3 -c "import rbuild,shlex;print(shlex.join(rbuild.ssh_for('$NIMBUS_BUILD_HOST')))")
  RHOST=$(cd ${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}/tools/nimbus-remote && python3 -c "import rbuild;print(rbuild.POOL['$NIMBUS_BUILD_HOST']['host'])")
  rsync -a -e "$SSHC" --include="*/" --include="*.gcno" --include="compile_sources/**" --exclude="*" "$RHOST:nimbus-build/mirror$D/" "$D/" \
    && echo "$OUT gcov notes: $(find "$D" -name "*.gcno" | wc -l) .gcno files pulled" || { echo "FAIL pulling .gcno"; exit 1; }
fi
A=$HOME/sagas-gpu-test/nimbus-cpu-diff/r2/include_audit.sh
${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}/tools/nimbus-remote/rrun.py --sync $A -- bash -c "$A $D" 2>&1 | grep -v -i 'quantum\|store now\|upgraded\|^\[rbuild\|^\[rrun' > "$D-include-audit.txt"
grep -q '^INCLUDE AUDIT PASS' "$D-include-audit.txt" || { echo "$OUT: old CPU headers still reached"; tail -5 "$D-include-audit.txt"; exit 1; }
echo "$OUT built: $(sha256sum "$D/$GAME.so" | cut -c1-16)"

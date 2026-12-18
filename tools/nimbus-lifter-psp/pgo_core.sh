#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# PGO build of the lifted core (COREPERF, Nimbus 1.6; see games/ULUS10537/NOTES-COREPERF.md). Bit-exactness: PGO only changes
# layout/inlining/branch decisions; the C semantics are fixed by determinism.flags (-ffp-contract=off ...), and the three
# script digests were checked identical on x86-64 Linux, Windows (llvm-mingw), RP5 and RG Slide (arm64, NDK r29 clang 21
# reading this LLVM-20 profile).
#
# usage: pgo_core.sh train SPLITDIR WORKDIR HOST ISO EXE PSP_TOOLS_DIR   -> WORKDIR/core.profdata (+ PGO.txt: sha256, inputs, digests)
#        pgo_core.sh build SPLITDIR PROFDATA OUTDIR [OPT=-O2]           -> OUTDIR/<SONAME> (build_lifted.sh with -fprofile-use)
# env:   CC (training build: a host-native clang, default clang-20; build: any clang >= the profile's LLVM version), PROFDATA_TOOL
#        (llvm-profdata-20), PGO_CUSTOMIZE_SEED/_INPUT/_DIGEST (train: optional Customize run, see below), NIMBUS_PSP_INCLUDE (runtime/nimbus-cpu-psp/include, as build_lifted.sh), JOBS, SONAME, LINKX (as build_lifted.sh).
#        PGO_HOST_ARGS (train, 2.0 COREOPT): host arguments used INSTEAD of `--exe EXE` in every training run, split on spaces, e.g. Ridge Racer 2:
#        PGO_HOST_ARGS="--exe-from-iso --rtc-base fixed" (pass any word as EXE; export NIMBUS_PSP_AT3P_ME for a game that needs the ME component
#        and give each PGO_RUNS line its SEED_DIR). Unset = `--exe EXE`, the Tag Team path, unchanged.
# The profile is a build input: keep it next to the release inputs on the mini PC and record its sha256 with the core's.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
# 2.0 (CORE): the core name follows GAME_ID the way build_lifted.sh does (default ULUS10537 = libpsp_ulus10537.so); both are exported so the
# build_lifted.sh calls below name the core and pick the seeds the same way. Another game must bring its own training runs (PGO_RUNS).
GAME_ID=${GAME_ID:-ULUS10537}; : "${SONAME:=libpsp_$(echo "$GAME_ID" | tr 'A-Z' 'a-z').so}"; export GAME_ID SONAME
mode=${1:?usage: pgo_core.sh train|build ...}; shift
case $mode in
train)
  S=$1; W=$2; HOST=$3; ISO=$4; EXE=$5; P=$6; mkdir -p "$W/raw"; rm -f "$W"/raw/*.profraw
  LINKX="${LINKX:-} -fprofile-instr-generate" bash "$HERE/build_lifted.sh" "$S" "-O2 -fprofile-instr-generate" "$W/gen" >/dev/null
  grep -q "link rc=0" "$W/gen/summary.txt" || { echo "pgo_core.sh: instrumented build failed ($W/gen/summary.txt)" >&2; exit 1; }
  : > "$W/PGO.txt"
  # 1.7: PGO_RUNS=FILE replaces the three Tag Team runs: one run per line "NAME FIELDS INPUT EXPECTED_DIGEST [SEED_DIR]" (INPUT relative to
  # PSP_TOOLS_DIR unless absolute; SEED_DIR = memory-stick contents copied into the run's stick; '#' lines ignored). Unset = Tag Team's runs.
  RUNS=("menu 2600 input-bootosk.txt 2297b5616024567b" "1v1 8200 input-battle.txt 91a20992e46d3591" "2v2 8300 input-battle-2v2.txt 2fa01a2b2e630162")
  if [ -n "${PGO_RUNS:-}" ]; then RUNS=(); while read -r l; do case "$l" in ""|\#*) continue;; esac; RUNS+=("$l"); done < "$PGO_RUNS"; fi
  [ -n "${PGO_RUNS:-}" ] || [ "$GAME_ID" = ULUS10537 ] || { echo "pgo_core.sh: GAME_ID $GAME_ID needs its own training runs (PGO_RUNS); the default runs are Tag Team's" >&2; exit 1; }
  HARGS=(--exe "$EXE"); if [ -n "${PGO_HOST_ARGS:-}" ]; then read -r -a HARGS <<< "$PGO_HOST_ARGS"; fi   # 2.0 COREOPT: see PGO_HOST_ARGS above
  for t in "${RUNS[@]}"; do
    set -- $t; rm -rf "$W/ms"; [ -n "${5:-}" ] && cp -r "$5" "$W/ms"
    case "$3" in /*) IN=$3;; *) IN=$P/$3;; esac
    LLVM_PROFILE_FILE="$W/raw/$1-%p.profraw" "$HOST" --core "$W/gen/$SONAME" --iso "$ISO" "${HARGS[@]}" --work "$W/ms" \
      --stop-field "$2" --log "$W/train-$1.log" --input "$IN" >/dev/null 2>&1
    d=$(grep -m1 "final digest" "$W/train-$1.log" | awk '{print $3}')
    echo "train $1 fields $2 input $(basename "$IN") sha256 $(sha256sum "$IN" | cut -c1-16)${5:+ seed $(basename "$5")} digest $d (expected $4)" | tee -a "$W/PGO.txt"
    [ "$d" = "$4" ] || { echo "pgo_core.sh: training run $1 digest mismatch" >&2; exit 1; }
  done
  rm -rf "$W/ms"
  # RELIFT-C2 (review F1): optional 4th training run = the MODES-A Customize script on the unlocked save (the path run5 trapped in).
  # PGO_CUSTOMIZE_SEED = save dir holding PSP/SAVEDATA/ULUS10537 (copied into the run's memory stick); PGO_CUSTOMIZE_INPUT (default
  # $P/inputs/modes-customize.txt, stop field = its '# END n' line); PGO_CUSTOMIZE_DIGEST = expected final digest (optional).
  # The run must stop by FIELD at END with 0 LOUD TRAP lines, else training fails.
  if [ -n "${PGO_CUSTOMIZE_SEED:-}" ]; then
    IN=${PGO_CUSTOMIZE_INPUT:-$P/inputs/modes-customize.txt}; END=$(sed -n 's/^# END //p' "$IN"); want=${PGO_CUSTOMIZE_DIGEST:-}
    [ -n "$END" ] && [ -d "$PGO_CUSTOMIZE_SEED/PSP/SAVEDATA" ] || { echo "pgo_core.sh: customize run needs '# END n' in $IN and PSP/SAVEDATA in $PGO_CUSTOMIZE_SEED" >&2; exit 1; }
    rm -rf "$W/ms"; cp -r "$PGO_CUSTOMIZE_SEED" "$W/ms"
    LLVM_PROFILE_FILE="$W/raw/customize-%p.profraw" "$HOST" --core "$W/gen/$SONAME" --iso "$ISO" "${HARGS[@]}" --work "$W/ms" \
      --stop-field "$END" --log "$W/train-customize.log" --input "$IN" >/dev/null 2>&1 || true
    d=$(grep -m1 "final digest" "$W/train-customize.log" | awk '{print $3}'); tr=$(grep -c "LOUD TRAP" "$W/train-customize.log" || true)
    echo "train customize fields $END input $(basename "$IN") sha256 $(sha256sum "$IN" | cut -c1-16) digest $d (expected ${want:-not pinned}) traps $tr" | tee -a "$W/PGO.txt"
    grep -q "^stop: FIELD after field $END " "$W/train-customize.log" || { echo "pgo_core.sh: customize training run did not reach field $END" >&2; exit 1; }
    [ "$tr" = 0 ] || { echo "pgo_core.sh: customize training run hit $tr LOUD TRAP line(s)" >&2; exit 1; }
    [ -z "$want" ] || [ "$d" = "$want" ] || { echo "pgo_core.sh: customize training run digest mismatch" >&2; exit 1; }
    rm -rf "$W/ms"
  fi
  ${PROFDATA_TOOL:-llvm-profdata-20} merge -o "$W/core.profdata" "$W"/raw/*.profraw
  { echo "split SOURCE.sha256: $(head -1 "$S/SOURCE.sha256" 2>/dev/null)"; echo "profdata sha256: $(sha256sum "$W/core.profdata" | cut -d' ' -f1)"; echo "tool: $(${PROFDATA_TOOL:-llvm-profdata-20} --version | grep -m1 version)"; } | tee -a "$W/PGO.txt" ;;
build)
  S=$1; PD=$(cd "$(dirname "$2")" && pwd)/$(basename "$2"); O=$3; OPT=${4:--O2}
  # F3 (fixa3c): the profile must have been trained on THIS split. PGO.txt (written by 'train', next to the profile or named by PGO_TXT)
  # records the split SOURCE.sha256 and the profdata sha256; any mismatch refuses the build (a stale profile must never apply silently).
  [ -f "$S/SOURCE.sha256" ] || { echo "pgo_core.sh: $S/SOURCE.sha256 missing (split with split_tu.py)" >&2; exit 1; }
  want=$(cut -d' ' -f1 "$S/SOURCE.sha256" | head -1); pdsha=$(sha256sum "$PD" | cut -d' ' -f1); PT=""
  for c in ${PGO_TXT:-} "$(dirname "$PD")"/PGO.txt "$(dirname "$PD")"/PGO-*.txt; do
    [ -f "$c" ] && grep -q "^profdata sha256: $pdsha" "$c" && { PT=$c; break; }
  done
  [ -n "$PT" ] || { echo "pgo_core.sh: no PGO*.txt next to $PD (or PGO_TXT) records profdata sha256 $pdsha: refusing an unrecorded profile" >&2; exit 1; }
  got=$(sed -n 's/^split SOURCE.sha256: \([0-9A-Za-z]*\).*/\1/p' "$PT" | tail -1)
  [ "$got" = "$want" ] || { echo "pgo_core.sh: STALE PROFILE: $PT was trained on split source ${got:-?}, this split is $want. Re-run 'pgo_core.sh train' on this split (or ship -O2 without PGO)." >&2; exit 1; }
  echo "pgo_core.sh: profile $(basename "$PD") ($pdsha) matches split SOURCE.sha256 $want"
  # no -Wno-profile-* here: out-of-date warnings are collected below and fail the build; 'unprofiled' (no data for a file) is only counted.
  bash "$HERE/build_lifted.sh" "$S" "$OPT -fprofile-use=$PD" "$O"
  cat "$O/summary.txt"
  if [ -s "$O/compile-errors.txt" ]; then
    echo "pgo_core.sh: compiler messages in $O/compile-errors.txt" >&2; head -5 "$O/compile-errors.txt" >&2
    if grep -qE "profile-instr-out-of-date|hash mismatch|Function control flow change" "$O/compile-errors.txt"; then
      echo "pgo_core.sh: out-of-date profile data detected; removing the core" >&2; rm -f "$O/$SONAME"; exit 1
    fi
    echo "unprofiled/other compiler messages: $(grep -c "profile-instr-unprofiled" "$O/compile-errors.txt" || true) unprofiled" >> "$O/summary.txt"
  fi
  echo "profdata sha256 $pdsha" >> "$O/summary.txt"
  # RELIFT-C2 (review F1 fix 3): the profile is a build input: record it next to the core with the split and seed hashes
  echo "profdata sha256 $pdsha (trained on split $want, record $(basename "$PT") sha256 $(sha256sum "$PT" | cut -d' ' -f1))" >> "$O/CORE-PROVENANCE.txt"
  echo "split SOURCE.sha256 $want" >> "$O/summary.txt" ;;
*) echo "usage: pgo_core.sh train|build ..." >&2; exit 2;;
esac

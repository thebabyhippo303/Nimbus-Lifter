#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# xarch_gate.sh GAME CORE.so [REC...]: the cross-architecture replay-digest gate (plan C4) ON THE ANDROID DEVICE (adb): replays
# recordings headless with the ARM64 host (work/android/host/nimbus-host-android, pushed to /data/local/tmp/nimbus/bin) and the
# given ARM64 core, and compares the end RAM hash with the x86 references:
#   - the gate scenes of work/multiplayer/gate-refs-*.txt (GZEE70 bench/flowtest seg-002, GZ3E70 bench/lookout-duel, GD7E70 bench/raditz):
#     these start from a saved state (.sgs) - they load only once the ARM host maps the x86 state layout (notes/ANDROID_RP5_STATUS.md);
#   - from-boot recordings with a reference: games/GAME/replay/REFS (name hash ...), the Sagas hgate set (gate 5b772406f43b022b,
#     train-rec2 732e5ca3f4d7f090, heavy-fight 6682bfe9a1479e08 in ~/sagas-gpu-test/bench-recordings).
# REC: a recording directory (with seg-NNN.nimrec + .card.zst + .sync [+ .sgs]) or NAME of games/GAME/recordings; default: every
# REFS recording. Prints one line per recording: XG: GAME REC RAM <hash> ref <hash> PASS|FAIL faults <n> emu <s> wall <s>; exit 0 only
# when every replay PASSed. Device files live under /data/local/tmp/nimbus/GAME (disc.iso, host.conf, rec/NAME/, core/); the disc
# is pushed once (1.3-1.5 GB). Env: ADB (the adb binary), XG_WALL (replay wall limit, default 1800 s), XG_KEEP=1 (keep logs on the device).
set -uo pipefail
GAME=$1; CORE=$(readlink -f "$2"); shift 2
N=$HOME/nimbus; ADB=${ADB:-$HOME/sagas-gpu-test/codex-android-20261023/probe/adb}; D=/data/local/tmp/nimbus/$GAME
# XG_HOST: the headless host to test with, normally the same build as the app under test. ANDROID_SERIAL picks the device: the Slide unless told otherwise.
slide_serial() { "$ADB" devices -l 2>/dev/null | awk -v m="model:${SLIDE_MODEL:-RG_Slide}" '$0 ~ m && $2 == "device" {print $1; exit}'; }
ANDROID_SERIAL=${ANDROID_SERIAL:-$(slide_serial)}; export ANDROID_SERIAL=${ANDROID_SERIAL:-RGSLD005751453}
# A cable swap drops adb and the replay keeps running: wait for the Slide before asking it anything.
adb_wait() { local s t0=$SECONDS; until [ "$("$ADB" get-state 2>/dev/null)" = device ]; do s=$(slide_serial); [ -n "$s" ] && { export ANDROID_SERIAL=$s; break; }; [ $((SECONDS - t0)) -gt 1800 ] && break; sleep 5; done; }
HOSTB=${XG_HOST:-$N/work/android/modular-build/nimbus-host-android}; LAYOUTB=${XG_LAYOUT:-$HOSTB.layout}; DISP=$N/work/slide/dispatch-refs.tsv
[ -f "$LAYOUTB" ] || python3 -I "$N/work/android/tools/arm_state_layout.py" "$HOSTB" "$LAYOUTB" > /dev/null
set -a; . "$N/games/$GAME/game.env"; set +a
[ -f "$CORE" ] && [ -f "$HOSTB" ] && [ -f "$DISC" ] || { echo "xarch_gate: missing core / host / disc"; exit 2; }
"$ADB" get-state > /dev/null 2>&1 || { echo "xarch_gate: no device (adb)"; exit 2; }
recs=("$@"); refs=()
if [ ${#recs[@]} = 0 ]; then
  while read -r rec want _; do recs+=("$rec"); refs+=("$want"); done < <(grep -hv '^[[:space:]]*#' "$N/games/$GAME/replay/REFS" "$N/games/$GAME/replay/REFS-arm" 2>/dev/null | awk 'NF')
  if [ "$GAME" = GZEE70 ] && [ ${#recs[@]} = 0 ]; then recs=(gate train-rec2 heavy-fight); refs=(5b772406f43b022b 732e5ca3f4d7f090 6682bfe9a1479e08); fi
fi
"$ADB" shell "mkdir -p $D/core $D/rec $D/out" > /dev/null
CT=$(basename "$(dirname "$CORE")"); "$ADB" push "$CORE" "$D/core/$GAME-$CT.so" > /dev/null || exit 2
"$ADB" push "$HOSTB" /data/local/tmp/nimbus/bin/nimbus-host-android > /dev/null; "$ADB" shell "chmod +x /data/local/tmp/nimbus/bin/nimbus-host-android"
[ "$("$ADB" shell "stat -L -c %s $D/disc.iso 2>/dev/null")" = "$(stat -c %s "$DISC")" ] || { echo "[xarch_gate] pushing the disc ($(stat -c %s "$DISC") bytes)"; "$ADB" push "$DISC" "$D/disc.iso" > /dev/null || exit 2; }
"$ADB" push "$N/games/$GAME/host.conf" "$D/host.conf" > /dev/null
# state-started scenes: the x86 saving build's state layout and this host's own (host-n6/state_layout.py --save), mapped by name
"$ADB" push "$N/host-n6/state_layout.ref" /data/local/tmp/nimbus/bin/state_layout.ref > /dev/null; "$ADB" push "$LAYOUTB" /data/local/tmp/nimbus/bin/nimbus-host-android.layout > /dev/null
LAYOUT_ENV="NIMBUS_STATE_LAYOUT_REF=/data/local/tmp/nimbus/bin/state_layout.ref NIMBUS_STATE_LAYOUT_OWN=/data/local/tmp/nimbus/bin/nimbus-host-android.layout"
rc=0
for i in "${!recs[@]}"; do
  rec=${recs[$i]}; want=${refs[$i]:-}
  case $rec in /*) RD=$rec;; scene:*) RD=$N/games/$GAME/bench/${rec#scene:};; *) RD=$N/games/$GAME/recordings/$rec
     for alt in "$HOME/sagas-gpu-test/bench-recordings/$rec" "$N/games/$GAME/training/recordings/$rec" "$N/builds/releases/dev-20261025-c17b-gpu/nimbus-reports/recordings/$rec" "$N/games/$GAME/bench/$rec"; do [ -d "$RD" ] || RD=$alt; done;; esac
  seg=$(ls "$RD"/seg-*.nimrec 2>/dev/null | head -1); [ -n "$seg" ] || { echo "XG: $GAME $rec: no recording in $RD"; rc=1; continue; }
  name=$(basename "$RD"); segn=$(basename "$seg" .nimrec)
  if [ -z "$want" ]; then  # a REFS recording named explicitly: its REFS hash; a scene: the newest gate-refs line; else the recording's own .hash
    want=$(grep -hv '^[[:space:]]*#' "$N/games/$GAME/replay/REFS" "$N/games/$GAME/replay/REFS-arm" 2>/dev/null | awk -v r="$name" '$1 == r {print $2}' | head -1)
    case "$rec" in scene:*) want=$(grep -h "^$GAME " "$N"/work/multiplayer/gate-refs-*.txt 2>/dev/null | tail -1 | awk '{print $2}');; esac
    if [ -z "$want" ] && [ "$GAME" = GZEE70 ]; then case "$name" in gate) want=5b772406f43b022b;; train-rec2) want=732e5ca3f4d7f090;; heavy-fight) want=6682bfe9a1479e08;; esac; fi   # the hgate set
    [ -n "$want" ] || want=$(grep -oE '[0-9a-f]{16}' "$RD/$segn.hash" 2>/dev/null | tail -1); fi
  "$ADB" shell "mkdir -p $D/rec/$name" > /dev/null; "$ADB" push $(ls "$RD"/$segn.* | grep -vE '\.perf$|\.frames$') "$D/rec/$name/" > /dev/null
  LOG=$D/out/$name-$CT.log
  "$ADB" shell "cd $D && rm -f $LOG && (NIMBUS_FM_DIAG=1 $LAYOUT_ENV nohup setsid ../bin/nimbus-host-android --module core/$GAME-$CT.so --iso disc.iso --profile host.conf --uncapped --replay rec/$name/$segn.nimrec --out out -v > $LOG 2>&1 &)" > /dev/null
  t0=$(date +%s)
  while :; do sleep 10; adb_wait; l=$("$ADB" shell "tail -c 400 $LOG" 2>/dev/null)
    grep -qE '\[host\] stopped|\[state\].*(corrupt|differs|cannot)|dlopen failed|Segmentation|Aborted|FATAL' <<< "$l" && break
    [ $(( $(date +%s) - t0 )) -gt "${XG_WALL:-1800}" ] && { "$ADB" shell "pkill -f \"core/$GAME-$CT.so\"" > /dev/null 2>&1; echo "[xarch_gate] $name: wall limit"; break; }
    "$ADB" shell "pgrep -f \"core/$GAME-$CT.so\"" > /dev/null 2>&1 || { sleep 2; break; }
  done
  adb_wait; "$ADB" pull "$LOG" "$N/work/android/logs/xg-$GAME-$name-$CT.log" > /dev/null 2>&1; L=$N/work/android/logs/xg-$GAME-$name-$CT.log
  got=$(grep -oE '\[replay\] field [0-9]+ RAM hash [0-9a-f]{16}' "$L" | tail -1 | awk '{print $6}'); endf=$(sed -nE 's/.*ends at field ([0-9]+).*/\1/p' "$L" | tail -1); gotf=$(grep -oE '\[replay\] field [0-9]+ RAM hash' "$L" | tail -1 | awk '{print $3}')
  fl=$(grep -oE 'fastmem: [0-9]+ faults' "$L" | tail -1 | awk '{print $2}'); es=$(grep -oE 'stopped: emulated [0-9.]+s in [0-9.]+s' "$L" | tail -1 | awk '{print $3, $5}')
  ck=$(grep -oE 'checkpoints: [0-9]+ matched, [0-9]+ mismatched' "$L" | tail -1 | awk '{print $2"/"$4}'); err=$(grep -oE '\[state\].*|dlopen failed.*|FATAL.*' "$L" | head -1)
  v=FAIL; [ -n "$got" ] && [ "$got" = "$want" ] && [ "$gotf" = "$endf" ] && v=PASS
  case "$ck" in */0|"") ;; *) v=FAIL;; esac   # a mismatched checkpoint is a failure even when the end hash agrees
  dp=$(grep -oE '[0-9]+ dispatches' "$L" | tail -1 | cut -d' ' -f1); dref=$(awk -v g="$GAME" -v r="$name" '$1 == g && $2 == r {print $3}' "$DISP" 2>/dev/null | head -1)
  # dispatch counts are the cheap early signal that cycle charges still agree. The first passing replay of a recording sets the reference.
  if [ -n "$dp" ] && [ -n "$dref" ] && [ "$dp" != "$dref" ]; then v=FAIL; elif [ -n "$dp" ] && [ -z "$dref" ] && [ $v = PASS ]; then printf '%s\t%s\t%s\n' "$GAME" "$name" "$dp" >> "$DISP"; fi
  [ $v = PASS ] || rc=1
  echo "XG: $GAME $name RAM ${got:-none}@${gotf:-?}/${endf:-?} ref ${want:-?} $v ckpt ${ck:-none} faults ${fl:-?} dispatches ${dp:-?}${dref:+ ref $dref} emu/wall ${es:-?} ${err:+err: $err}"
done
exit $rc

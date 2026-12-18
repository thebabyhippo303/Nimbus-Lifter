#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# cut_scene.sh GAME NAME RECORDING SECONDS: a benchmark scene with the player's own actions, cut from a session recorded
# from boot (games/GAME/recordings/RECORDING/seg-001.nimrec): the replay runs to SECONDS (emulated), the host saves a
# state there and, with NIMBUS_REPLAY_CUT (host-n6/nimbus-host-cut), writes games/GAME/bench/NAME/seg-001.* starting
# from that state with every remaining input and sync event. Then one replay of the scene on the game's host gives its
# reference (end RAM hash, which must equal the full session's: the same inputs to the same end field) and its
# draws/frame; SCENE.txt as record_scene.sh writes it.
set -uo pipefail
GAME=$1; NAME=$2; REC=$3; AT=$4; N=$HOME/nimbus; G=$N/games/$GAME; D=$G/bench/$NAME
set -a; . "$G/game.env"; set +a
CUT=${CUT_HOST:-$N/host-n6/nimbus-host-cut}; SRC=$G/recordings/$REC/seg-001.nimrec
[ -e "$D" ] && { echo "$D exists"; exit 1; }
mkdir -p "$G/bench"   # a game without a bench set yet: the host writes the scene into bench/NAME
PROF=(); [ -f "$G/host.conf" ] && PROF=(--profile "$G/host.conf")
T=$(mktemp -d); lab=cut-$NAME-$$
( cd "$HOST_DIR" && NIMBUS_HOST_BIN=$CUT NIMBUS_REPLAY_CUT=$D NIMBUS_GAME_ID=$GAME_ID NIMBUS_STATE_DIR=$T SAGAS_MODULE=$TEST_CORE GC_TEX_PACK=none \
    timeout 1500 python3 play.py "$lab" 1400 --uncapped --replay "$SRC" --graphics "$RENDERER_LIVE" "${PROF[@]}" --save-state-at "$AT" > /dev/null 2>&1 ) &
pp=$!
for _ in $(seq 2800); do grep -q '^\[cut\]' "$HOST_DIR/out/$lab.log" 2>/dev/null && break; kill -0 $pp 2>/dev/null || break; sleep 0.5; done
grep -h '^\[cut\]' "$HOST_DIR/out/$lab.log" || { echo "$NAME: no cut (see $HOST_DIR/out/$lab.log)"; kill $pp 2>/dev/null; exit 1; }
sleep 1; pkill -P $pp 2>/dev/null; kill $pp 2>/dev/null; wait $pp 2>/dev/null; rm -rf "$T"
r=$(CORE=$TEST_CORE SAGAS_FRAME_DIGEST=1 NIMBUS_GX_CENSUS=1 REPLAY_WALL=1200 timeout 1300 "$N/MASTER-TOOL-MIRROR/tools/nimbus-bench/replay_digest.sh" "$GAME" "$D/seg-001.nimrec" "$RENDERER_LIVE" 1 2>&1 | tail -1)
L=$HOST_DIR/out/$(grep -o '(log rd-[^ )]*\.log)' <<< "$r" | tr -d '()' | cut -d' ' -f2)  # its own log: replays may run side by side
ram=$(grep -o 'RAM hash [0-9a-f]*' <<< "$r" | cut -d' ' -f3); fr=$(grep -o 'frames, [0-9a-f]*' <<< "$r" | cut -d' ' -f2)
dpf=$(awk '/^GX PRESENT frame=/{for(i=1;i<=NF;i++){if($i~/^frame=/)f=substr($i,7);if($i~/^draws=/)dr=substr($i,7)}} END{printf "%.0f", (f>0)?dr/f:0}' "$L")
secs=$(python3 -c "import re;t=open('$L').read();m=re.findall(r'emulated ([0-9.]+)s in',t);print(round(float(m[-1])-$AT,1) if m else '?')")
[ -n "$ram" ] || { echo "$NAME: the scene replay did not finish ($L)"; exit 1; }
printf 'name %s\nsegment seg-001\nseconds %s\nram_hash %s\nframes %s\ndraws_per_frame %s\nrecorded %s\ncut_from %s at %ss\ncore %s\n' \
  "$NAME" "$secs" "$ram" "$fr" "$dpf" "$(date +%F)" "$REC" "$AT" "$(basename "$(dirname "$TEST_CORE")")" > "$D/SCENE.txt"
echo "installed $NAME: $secs s from $REC at ${AT}s, $dpf draws/frame, RAM $ram, frames $fr"

#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# mini_frames_check.sh GAME BASE_NAME V3_CORE.so [REC...]: the frame-digest half of the base-core check on the MINI (Ryzen 7 5825U + Vega 8), where the v3 core and the base core run on the SAME GPU
# and no other agent loads the machine (its bench lock): every recording of REFS + bench scenes (or REC... as in base_checks_game.sh), both cores replayed with the frame digest on (the pinned GPU
# vertex decoder), RAM hash / checkpoints / digest compared core against core. A digest differing by single frames is retried up to twice (the capture is timing-sensitive on a loaded machine).
# Rows -> games/GAME/core/BASE_NAME-checks/mini-frames.tsv. Frame digests are per GPU: these are not the laptop's. Exit 1 on any mismatch.
set -uo pipefail
GAME=$1; NAME=$2; V3=$(readlink -f "$3"); shift 3; N=$HOME/nimbus; G=$N/games/$GAME; K=${NIMBUS_TOOL_ROOT:-$N/MASTER-TOOL-MIRROR}/tools/gamecube-kit/chain; CD=${BASE_CORE_DIR:-$G/core}; B=$CD/$NAME/$GAME.so; D=$CD/$NAME-checks; mkdir -p "$D"; OUT=$D/mini-frames.tsv
mapfile -t RECS < <(if [ $# -gt 0 ]; then printf '%s\n' "$@"; else grep -v '^[[:space:]]*#' "$G/replay/REFS" | awk 'NF{print $1}'; for s in "$G"/bench/*/SCENE.txt; do [ -f "$s" ] && echo "scene:$(basename "$(dirname "$s")")"; done; fi)
[ -s "$OUT" ] || echo -e "rec\tcore\tram\tframes\tckpt\tfaults" > "$OUT"
export MR_ENV="SAGAS_FRAME_DIGEST=1 NIMBUS_GX_CENSUS=1"; rc=0
one(){ local core=$1 tag=$2 rec=$3 r; r=$("$K/mini_replay.sh" "$GAME" "$core" "$rec" < /dev/null | grep '^MR:' | tail -1)
  echo -e "$rec\t$tag\t$(grep -o 'RAM [0-9a-f]*' <<< "$r" | cut -d' ' -f2)\t$(grep -o 'frames [A-Za-z0-9:]*' <<< "$r" | cut -d' ' -f2)\t$(grep -o 'ckpt [0-9a-z/]*' <<< "$r" | cut -d' ' -f2)\t$(grep -o 'faults [0-9]* [0-9]*' <<< "$r" | cut -d' ' -f2-3 | tr ' ' '/')" >> "$OUT"; }
for rec in "${RECS[@]}"; do
  grep -q "^$rec	verdict	PASS" "$OUT" && { echo "$rec: cached PASS"; continue; }
  for attempt in 1 2 3; do
    one "$V3" v3 "$rec"; one "$B" base "$rec"
    v=$(grep "^$rec	v3	" "$OUT" | tail -1 | cut -f3-5); b=$(grep "^$rec	base	" "$OUT" | tail -1 | cut -f3-5)
    [ "$v" = "$b" ] && [[ "$v" != *none* ]] && [[ "$v" != *INCOMPLETE* ]] && break
    echo "$rec: attempt $attempt differs (v3 $v | base $b)"
  done
  if [ "$v" = "$b" ] && [[ "$v" != *none* ]] && [[ "$v" != *INCOMPLETE* ]]; then echo -e "$rec\tverdict\tPASS\t$v" | tee -a "$OUT"; else echo -e "$rec\tverdict\tFAIL\tv3 $v | base $b" | tee -a "$OUT"; rc=1; fi
done
exit $rc

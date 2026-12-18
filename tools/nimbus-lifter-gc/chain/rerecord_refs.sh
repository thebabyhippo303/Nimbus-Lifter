#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# rerecord_refs.sh GAME CORE.so [RENDERER.so]: re-record the frame digests in games/GAME/replay/REFS on a renderer (default:
# game.env's RENDERER_LIVE, the shared one), for when the renderer's pictures changed on purpose (a fix) and the core's did not.
# Every recording in REFS is replayed uncapped on CORE; a result counts only when the replay's RAM hash and checkpoint count
# are the ones REFS already has (the core and the guest are unchanged: only pixels may differ) and the frame digest is
# COMPLETE (all frames captured: the capture sometimes drops the last frame at exit). A new reference needs two complete
# runs with the same digest (up to 4 tries). REFS is replaced atomically; the old one is kept as REFS.bak-<stamp>.
# Replays run on a private display (RR_DISPLAY, default :92: start it with Xvfb), so no game window opens on the laptop.
set -uo pipefail
GAME=$1; CORE=$(readlink -f "$2"); G=$HOME/nimbus/games/$GAME; N=$HOME/nimbus; export N
SO=${3:-$(set -a; . "$G/game.env"; echo "$RENDERER_LIVE")}; HOST_DIR=$(set -a; . "$G/game.env"; echo "$HOST_DIR")
export DISPLAY=${RR_DISPLAY:-:92} MESA_VK_WSI_DEBUG=sw SAGAS_NO_PRESENT=1
[ -S "/tmp/.X11-unix/X${DISPLAY#:}" ] || { echo "no display $DISPLAY (start: Xvfb $DISPLAY -screen 0 1280x1024x24 -nolisten tcp &)"; exit 1; }
[ -f "$CORE" ] && [ -f "$SO" ] || { echo "missing $CORE or $SO"; exit 1; }
REFS=$G/replay/REFS; TMP=$(mktemp -d); WALL=${REPLAY_WALL:-2400}
mapfile -t RECS < <(grep -v '^#' "$REFS" | awk 'NF{print $1}')
one() {  # one REC: two equal complete results, else FAILED
  local rec=$1 got=() a r L ram fl n m h ck
  for a in 1 2 3 4; do
    r=$(GC_LOCK=/tmp/rr-$GAME-$rec.lock CORE=$CORE SAGAS_FRAME_DIGEST=1 NIMBUS_GX_CENSUS=1 REPLAY_WALL=$WALL timeout $((WALL + 60)) \
        "$N/MASTER-TOOL-MIRROR/tools/nimbus-bench/replay_digest.sh" "$GAME" "$G/recordings/$rec/seg-001.nimrec" "$SO" 1 2>&1 | tail -1)
    L=$HOST_DIR/out/$(grep -o 'rd-[^ )]*\.log' <<< "$r" | head -1)
    ram=$(grep -o 'RAM hash [0-9a-f]*' <<< "$r" | cut -d' ' -f3)
    fl=$(grep -o 'frame digest: [0-9]* of [0-9]* frames, [0-9a-f]*' "$L" 2>/dev/null | tail -1)
    n=$(awk '{print $3}' <<< "$fl"); m=$(awk '{print $5}' <<< "$fl"); h=$(awk '{print $7}' <<< "$fl")
    ck=$(grep -o 'checkpoints: [0-9]* matched, 0 mismatched' "$L" 2>/dev/null | tail -1 | awk '{print $2}')
    if [ -n "$ram" ] && [ -n "$h" ] && [ -n "$ck" ] && [ "$n" = "$m" ]; then got+=("$ram $h $ck"); echo "$rec try $a: complete ($n frames) $h" >&2
    else echo "$rec try $a: not usable (ram=${ram:-none} frames=${n:-?}/${m:-?} ckpt=${ck:-none})" >&2; fi
    if [ ${#got[@]} -ge 2 ] && [ "${got[-1]}" = "${got[-2]}" ]; then echo "$rec ${got[-1]}" > "$TMP/$rec"; return; fi
  done
  echo "$rec FAILED ${got[*]:-}" > "$TMP/$rec"
}
for rec in "${RECS[@]}"; do one "$rec" & done; wait
rc=0; NEW=$TMP/REFS.new; { grep '^#' "$REFS"; echo "# $(date +%F\ %H:%M) frame digests re-recorded by kit/chain/rerecord_refs.sh on $(basename "$SO" .so) (core $(basename "$(dirname "$CORE")")); previous: REFS.bak-*"; } > "$NEW"
for rec in "${RECS[@]}"; do
  read -r _ oram _ ock < <(grep "^$rec " "$REFS"); read -r _ nram nfr nck < "$TMP/$rec"
  if [ "${nram:-}" = FAILED ] || [ "$nram" != "$oram" ] || [ "$nck" != "$ock" ]; then echo "$rec: NOT re-recorded ($(cat "$TMP/$rec"); had RAM $oram, $ock checkpoints)"; rc=1; continue; fi
  echo "$rec $nram $nfr $nck" >> "$NEW"; echo "$rec: frames $(awk -v r="$rec" '$1==r{print $3}' "$REFS") -> $nfr (RAM $nram, $nck checkpoints, unchanged)"
done
if [ $rc = 0 ]; then B=$REFS.bak-$(date +%Y%m%d-%H%M); cp -p "$REFS" "$B"; mv "$NEW" "$REFS"; echo "REFS updated ($REFS); old kept as $B"
else echo "REFS NOT changed: a recording failed (see above)"; fi
rm -rf "$TMP"; exit $rc

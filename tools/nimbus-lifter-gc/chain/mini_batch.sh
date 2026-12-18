#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# mini_batch.sh JOBS.tsv [PAR]: replay jobs on the MINI PC, PAR (default 3) at a time inside ONE rrun job (a build slot, NOT the bench lock: these are exactness runs, not timing runs).
# JOBS.tsv lines (tab separated): TAG  GAME  CORE.so  REC  where REC = recording name | scene:NAME | path:/abs/seg-001.nimrec. Each job is replay_digest.sh with the frame digest, the checkpoints and
# NIMBUS_FM_DIAG on (its own GC_LOCK, so the jobs really run side by side), host = HOSTBIN_OVERRIDE (default game.env's), renderer = game.env's RENDERER_LIVE.
# Prints one line per job to stdout:  MR: TAG  RAM h  frames d  ckpt n/m  faults n e  emu/wall s s  host sha8   (the same fields as mini_replay.sh). The frame digest is the mini GPU's (Vega 8):
# compare it between cores on the mini, never with the laptop's REFS. Several machines' worth of replays at once: the mini has 16 threads and 30 GB; PAR 3 was approved by the owner.
set -uo pipefail
JOBS=$(readlink -f "$1"); PAR=${2:-3}; N=$HOME/nimbus
[ -s "$JOBS" ] || { echo "no jobs in $JOBS"; exit 2; }
LIST=$(mktemp /tmp/mini-batch-list.XXXXXX); NJ=$(mktemp /tmp/mini-batch-jobs.XXXXXX); trap 'rm -f "$LIST" "$NJ"' EXIT
games=$(cut -f2 "$JOBS" | sort -u)
{ for g in $games; do G=$N/games/$g; ( set -a; . "$G/game.env"; echo "$G/game.env"; echo "$G/host.conf"; echo "$DISC"; readlink -f "$RENDERER_LIVE"; readlink -f "${HOSTBIN_OVERRIDE:-$NIMBUS_HOST_BIN}" ); done
  printf '%s\n' "$N/package/run.sh" "$N/package/play.py" "$N/MASTER-TOOL-MIRROR/tools/nimbus-bench/replay_digest.sh" "$N/MASTER-TOOL-MIRROR/tools/nimbus-bench/rec_closed.py"; [ -f "$N/package/wincap.py" ] && echo "$N/package/wincap.py"
  while IFS=$'\t' read -r tag game core rec; do
    readlink -f "$core"; G=$N/games/$game
    case $rec in scene:*) rp=$G/bench/${rec#scene:}/seg-001.nimrec;; path:*) rp=${rec#path:};; *) rp=$G/recordings/$rec/seg-001.nimrec;; esac
    [ -f "$rp" ] || { echo "missing $rp" >&2; exit 2; }; find "$(dirname "$rp")" -maxdepth 1 -type f ! -name '*.perf' ! -name '*.frames'
    printf '%s\t%s\t%s\t%s\n' "$tag" "$game" "$(readlink -f "$core")" "$rp" >> "$NJ"
  done < "$JOBS"; } | sort -u | python3 -I -c 'import json,sys; print(json.dumps([l.strip() for l in sys.stdin if l.strip()]))' > "$LIST"
REMOTE='set -uo pipefail; export N=$HOME/nimbus; PAR=$1; JOBS=$2; HB=$3; shift 3
export DISPLAY=:91 MESA_VK_WSI_DEBUG=sw SAGAS_NO_PRESENT=1 NIMBUS_FM_DIAG=1 SAGAS_FRAME_DIGEST=1 NIMBUS_GX_CENSUS=1 REPLAY_WALL=2400
job() { tag=$1; game=$2; core=$3; rp=$4; HB=$5
  export CORE=$core GC_LOCK=/tmp/mb-$tag.lock; [ -n "$HB" ] && export HOSTBIN_OVERRIDE=$HB
  SO=$(set -a; . $N/games/$game/game.env; readlink -f $RENDERER_LIVE)
  r=$(cd $N/package && $N/MASTER-TOOL-MIRROR/tools/nimbus-bench/replay_digest.sh $game $rp $SO 1 2>&1 | tail -1); L=$N/package/out/$(grep -o "rd-[^ )]*\.log" <<< "$r" | head -1)
  ram=$(grep -o "RAM hash [0-9a-f]*" <<< "$r" | cut -d" " -f3); ck=$(grep -o "checkpoints: [0-9]* matched, [0-9]* mismatched" "$L" 2>/dev/null | tail -1 | awk "{print \$2\"/\"\$4}")
  fr=$(grep -o "frame digest: [0-9]* of [0-9]* frames, [0-9a-f]*" "$L" 2>/dev/null | tail -1 | awk "{print (\$3==\$5?\"\":\"INCOMPLETE:\") \$7}")
  fl=$(grep -o "fastmem: [0-9]* faults (slow-path accesses), [0-9]* emulated" "$L" 2>/dev/null | tail -1 | awk "{print \$2, \$6}"); es=$(grep -o "stopped: emulated [0-9.]*s in [0-9.]*s" "$L" 2>/dev/null | tail -1 | tr -dc "0-9. " | awk "{print \$1, \$2}")
  echo "MR: $tag RAM ${ram:-none} frames ${fr:-none} ckpt ${ck:-none} faults ${fl:-?} emu/wall ${es:-?} host $(sha256sum ${HOSTBIN_OVERRIDE:-/dev/null} 2>/dev/null | cut -c1-8)"; }
export -f job
mkdir -p $N/work; while IFS=$(printf "\t") read -r tag game core rp; do printf "%s\0%s\0%s\0%s\0%s\0" "$tag" "$game" "$core" "$rp" "$HB"; done < $JOBS | xargs -0 -n 5 -P $PAR bash -c "job \"\$@\"" _'
HB=$(readlink -f "${HOSTBIN_OVERRIDE:-$(set -a; . "$N/games/$(echo $games | cut -d' ' -f1)/game.env"; echo $NIMBUS_HOST_BIN)}")
JB=$N/work/mini-batch-jobs-$$.tsv; cp "$NJ" "$JB"; python3 -I -c 'import json,sys; l=json.load(open(sys.argv[1])); l.append(sys.argv[2]); print(json.dumps(l))' "$LIST" "$JB" > "$LIST.2" && mv "$LIST.2" "$LIST"
NIMBUS_BUILD_HOST=100.116.136.95 "${NIMBUS_TOOL_ROOT:-$N/MASTER-TOOL-MIRROR}/tools/nimbus-remote/rrun.py" --sync-list "$LIST" -- bash -c "$REMOTE" mini_batch "$PAR" "$JB" "$HB" 2>&1 | grep -E '^MR:|rrun:|Traceback|Error'
rm -f "$JB"; ssh -o BatchMode=yes -o ConnectTimeout=15 100.116.136.95 "rm -f nimbus-build/mirror$JB" 2>/dev/null

#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# mini_replay.sh GAME CORE.so REC [PROFDIR]: one uncapped replay of a recording on the MINI PC (Ryzen 7 5825U; rrun.py --bench: its bench lock, builds
# frozen meanwhile) for results that do not depend on the GPU: the end RAM hash, the recording's checkpoints, the fastmem fault summary
# (NIMBUS_FM_DIAG=1) and the IR-PGO profile counts. NOT for frame digests (those are per GPU: laptop only). REC = a recording name of
# games/GAME/recordings, scene:NAME of games/GAME/bench, or path:/abs/seg-001.nimrec. PROFDIR (under the mirrored trees): LLVM_PROFILE_FILE=
# PROFDIR/mini-%m-%p.profraw on the mini, pulled back to the same path here after the run (training: an instrumented core).
# Env: HOSTBIN_OVERRIDE (a candidate host binary, synced and sha256-checked; default game.env's), RENDERER (default game.env RENDERER_LIVE),
#      MR_WALL (replay wall limit, default 2400 s), MR_ENV ("K=V K=V" more environment for the game). The mini's private display :91 (Mesa
#      software present, nothing on any user display) is used. Prints: MR: <rec> RAM <hash> frames <digest, only with MR_ENV="SAGAS_FRAME_DIGEST=1"> ckpt <n>/<m> faults <n> emulated <n> emu <s> wall <s> host <sha8>
#      and exits 0 only when the replay completed. Kill nothing on the mini by name: stop a run with its own PID only.
set -uo pipefail
GAME=$1; CORE=$(readlink -f "$2"); REC=$3; PROFDIR=${4:-}
N=$HOME/nimbus; G=$N/games/$GAME; set -a; . "$G/game.env"; set +a
case $REC in scene:*) RP=$G/bench/${REC#scene:}/seg-001.nimrec;; path:*) RP=${REC#path:};; *) RP=$G/recordings/$REC/seg-001.nimrec;; esac
RD=$(dirname "$RP"); SO=$(readlink -f "${RENDERER:-$RENDERER_LIVE}"); HB=$(readlink -f "${HOSTBIN_OVERRIDE:-$NIMBUS_HOST_BIN}")
for f in "$CORE" "$RP" "$SO" "$HB" "$DISC"; do [ -f "$f" ] || { echo "mini_replay: missing $f"; exit 2; }; done
LIST=$(mktemp /tmp/mini-replay-list.XXXXXX); trap 'rm -f "$LIST"' EXIT
{ printf '%s\n' "$CORE" "$SO" "$HB" "$DISC" "$G/game.env" "$G/host.conf" "$N/package/run.sh" "$N/package/play.py" "$N/MASTER-TOOL-MIRROR/tools/nimbus-bench/replay_digest.sh" "$N/MASTER-TOOL-MIRROR/tools/nimbus-bench/rec_closed.py"
  [ -f "$N/package/wincap.py" ] && echo "$N/package/wincap.py"
  find "$RD" -maxdepth 1 -type f ! -name '*.perf' ! -name '*.frames'; } | python3 -I -c 'import json,sys; print(json.dumps([l.strip() for l in sys.stdin if l.strip()]))' > "$LIST"
PULL=(); SUB=
if [ -n "$PROFDIR" ]; then   # a unique sub-directory per call: the mini's mirror keeps old files, and a pull would bring them back
  mkdir -p "$PROFDIR"; SUB=$(readlink -f "$PROFDIR")/.mr-$(date +%s)-$$; mkdir -p "$SUB"; PULL=(--pull "$SUB")
fi
REMOTE='set -uo pipefail; export N=$HOME/nimbus; GAME=$1; CORE=$2; RP=$3; SO=$4; HB=$5; PROFDIR=$6; WALL=$7; shift 7
set -a; . $N/games/$GAME/game.env; set +a
export DISPLAY=:91 MESA_VK_WSI_DEBUG=sw SAGAS_NO_PRESENT=1 GC_LOCK=/tmp/mini-replay-inner.lock NIMBUS_FM_DIAG=1 HOSTBIN_OVERRIDE=$HB CORE=$CORE REPLAY_WALL=$WALL
[ -n "$PROFDIR" ] && export LLVM_PROFILE_FILE=$PROFDIR/mini-%m-%p.profraw
for kv in "$@"; do export "$kv"; done
cd $N/package && r=$($N/MASTER-TOOL-MIRROR/tools/nimbus-bench/replay_digest.sh $GAME $RP $SO 1 2>&1 | tail -1); rc=$?
L=$N/package/out/$(grep -o "rd-[^ )]*\.log" <<< "$r" | head -1)
ram=$(grep -o "RAM hash [0-9a-f]*" <<< "$r" | cut -d" " -f3); ck=$(grep -o "checkpoints: [0-9]* matched, [0-9]* mismatched" "$L" 2>/dev/null | tail -1 | awk "{print \$2\"/\"\$4}")
fr=$(grep -o "frame digest: [0-9]* of [0-9]* frames, [0-9a-f]*" "$L" 2>/dev/null | tail -1 | awk "{print (\$3==\$5?\"\":\"INCOMPLETE:\") \$7}");
fl=$(grep -o "fastmem: [0-9]* faults (slow-path accesses), [0-9]* emulated" "$L" 2>/dev/null | tail -1 | awk "{print \$2, \$6}"); es=$(grep -o "stopped: emulated [0-9.]*s in [0-9.]*s" "$L" 2>/dev/null | tail -1 | tr -dc "0-9. " | awk "{print \$1, \$2}")
echo "MR: $(basename $(dirname $RP))/$(basename $RP) RAM ${ram:-none} frames ${fr:-none} ckpt ${ck:-none} faults ${fl:-?} emu/wall ${es:-?} host $(sha256sum $HB | cut -c1-8) $(grep -c "FAIL" <<< "$r") fail-lines: $r" | cut -c1-400
[ -n "$ram" ]'
NIMBUS_BUILD_HOST=100.116.136.95 "${NIMBUS_TOOL_ROOT:-$N/MASTER-TOOL-MIRROR}/tools/nimbus-remote/rrun.py" --bench --sync-list "$LIST" "${PULL[@]}" -- bash -c "$REMOTE" mini_replay "$GAME" "$CORE" "$RP" "$SO" "$HB" "$SUB" "${MR_WALL:-2400}" ${MR_ENV:-} 2>&1 | grep -E '^MR:|mini_replay|rrun:|exit [0-9]+$|Traceback|Error' | tail -5
rc=${PIPESTATUS[0]}
if [ -n "$SUB" ]; then   # the profiles of this call: move up to PROFDIR, drop the sub-directories here and on the mini
  mv "$SUB"/mini-*.profraw "$PROFDIR"/ 2>/dev/null; rmdir "$SUB" 2>/dev/null
  ssh -o BatchMode=yes -o ConnectTimeout=15 100.116.136.95 "rm -rf nimbus-build/mirror$SUB" 2>/dev/null
fi
exit "$rc"

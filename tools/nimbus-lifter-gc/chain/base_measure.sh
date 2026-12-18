#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# base_measure.sh GAME REC ROUNDS LABEL=CORE.so [LABEL=CORE.so ...]: the cost of cores on one recording, laptop. REC = a recording
# name of games/GAME/recordings or scene:NAME of games/GAME/bench. Each round replays the recording once per core, uncapped,
# exact (the RAM hash is printed and must be equal in every run), through gameslot.sh on the private display, and counts the
# CPU thread's (the host's main thread) user-space instructions and cycles with `sudo -n perf stat -t`. Rounds alternate the
# core order (ABBA) so a thermal drift does not favour one core; cool.sh runs before each replay. Reported per core (median of
# the rounds): instructions and cycles per emulated field (a field = 1/60 s), IPC, the host's "emulated Xs in Ys" speed ratio.
# Instructions are deterministic for an exact replay: they, not the speed, carry the comparison on a hot shared laptop.
# The renderer is game.env's RENDERER_LIVE (RENDERER= overrides), the host game.env's (HOSTBIN_OVERRIDE= overrides).
set -uo pipefail
GAME=$1; REC=$2; ROUNDS=$3; shift 3
N=$HOME/nimbus; G=$N/games/$GAME; set -a; . "$G/game.env"; set +a
export DISPLAY=${BASE_DISPLAY:-:94} MESA_VK_WSI_DEBUG=sw SAGAS_NO_PRESENT=1
[ -S "/tmp/.X11-unix/X${DISPLAY#:}" ] || { echo "no display $DISPLAY (start: Xvfb $DISPLAY -screen 0 1280x1024x24 -nolisten tcp &)"; exit 1; }
[ -n "${HOSTBIN_OVERRIDE:-}" ] && export NIMBUS_HOST_BIN="$HOSTBIN_OVERRIDE"
SO=${RENDERER:-$RENDERER_LIVE}; GS=$N/MASTER-TOOL-MIRROR/tools/nimbus-bench/gameslot.sh; OUT=${BASE_MEASURE_OUT:-$N/work/base/measure}; mkdir -p "$OUT"
case $REC in scene:*) RP=$G/bench/${REC#scene:}/seg-001.nimrec;; *) RP=$G/recordings/$REC/seg-001.nimrec;; esac
[ -f "$RP" ] || { echo "missing $RP"; exit 1; }
SCENE_SECONDS=; case $REC in scene:*) SCENE_SECONDS=$(awk '/^seconds /{print $2}' "$G/bench/${REC#scene:}/SCENE.txt");; esac
LABELS=(); declare -A CORE; for s in "$@"; do LABELS+=("${s%%=*}"); CORE[${s%%=*}]=$(readlink -f "${s#*=}"); done
host_under() {  # the newest nimbus-host process in PID's process tree
  ps -eo pid=,ppid=,comm= | awk -v r="$1" '{par[$1]=$2; c[$1]=$3} END{for(p in par){q=p; while(q!=""&&q!=0&&q!=1){if(q==r){if(c[p]=="sagas-host"||c[p]=="nimbus-host"||c[p]=="nimbus-host-ee")if(p+0>best+0)best=p; break} q=par[q]}} if(best!="")print best}'
}
run1() {  # run1 LABEL ROUND
  local l=$1 r=$2 tag=bm-$1-$2-$$ core=${CORE[$1]}
  local tc; tc=$("$N/MASTER-TOOL-MIRROR/tools/nimbus-bench/cool.sh" 2>&1 | tail -1)
  ( cd "$HOST_DIR" && SAGAS_GX_SCALE=1 GC_TEX_PACK=none SAGAS_GPU_DECODE=1 SAGAS_HUGETEXT=${SAGAS_HUGETEXT:-0} SAGAS_MODULE="$core" \
      timeout 1500 "$GS" python3 play.py "$tag" 1400 --uncapped --replay "$RP" --graphics "$SO" > /dev/null 2>&1 ) &
  local rp=$! pid="" i
  for i in $(seq 1200); do pid=$(host_under "$rp"); [ -n "$pid" ] && break; sleep 0.5; done   # includes the wait for a game slot
  [ -n "$pid" ] || { echo "$l r$r: game did not start" >&2; return 1; }
  sudo -n perf stat -x, -e instructions:u,cycles:u -t "$pid" -o "$OUT/$tag.perf" > /dev/null 2>&1
  wait "$rp"
  local log=$HOST_DIR/out/$tag.log
  local ins cyc emu wall ram
  ins=$(awk -F, '/instructions/ && $1+0>0 {s+=$1} END{printf "%.0f", s}' "$OUT/$tag.perf"); cyc=$(awk -F, '/cycles/ && $1+0>0 {s+=$1} END{printf "%.0f", s}' "$OUT/$tag.perf")
  read -r emu wall < <(grep -o 'stopped: emulated [0-9.]*s in [0-9.]*s' "$log" | tail -1 | tr -dc '0-9. ' | awk '{print $1, $2}')
  [ -n "${SCENE_SECONDS:-}" ] && emu=$SCENE_SECONDS   # a scene starts from a saved state: the host's emulated clock includes the state's own time
  ram=$(grep -o 'RAM hash [0-9a-f]*' "$log" | tail -1 | cut -d' ' -f3)
  echo -e "$l\t$r\t${ram:-none}\t${ins:-0}\t${cyc:-0}\t${emu:-0}\t${wall:-0}\t${tc:-?}" | tee -a "$OUT/rounds.tsv"
}
echo -e "label\tround\tram\tinstructions\tcycles\temu_s\twall_s\ttemp" | tee "$OUT/rounds.tsv" > /dev/null
for r in $(seq 1 "$ROUNDS"); do
  order=("${LABELS[@]}"); [ $((r % 2)) = 0 ] && { order=(); for ((k=${#LABELS[@]}-1; k>=0; k--)); do order+=("${LABELS[$k]}"); done; }
  for l in "${order[@]}"; do run1 "$l" "$r"; done
done
python3 -I - "$OUT/rounds.tsv" "${LABELS[@]}" <<'PY'
import statistics as st, sys
rows = [l.rstrip('\n').split('\t') for l in open(sys.argv[1])][1:]
rams = {r[2] for r in rows}
print('RAM hashes:', ', '.join(sorted(rams)), '(all equal)' if len(rams) == 1 else '(DIFFER: not exact)')
base = None
for lab in sys.argv[2:]:
    rs = [r for r in rows if r[0] == lab]
    if not rs: continue
    ins = st.median(float(r[3]) for r in rs); cyc = st.median(float(r[4]) for r in rs)
    emu = st.median(float(r[5]) for r in rs); wall = st.median(float(r[6]) for r in rs); fields = emu * 60
    out = f'{lab:18s} n={len(rs)}  instr/field {ins / fields / 1e6:8.3f} M   cycles/field {cyc / fields / 1e6:8.3f} M   IPC {ins / cyc:5.2f}   speed {emu / wall:5.2f}x ({emu:.1f}s in {wall:.1f}s)'
    if base is None: base = (ins, cyc, emu / wall)
    else: out += f'   vs first: instr {100 * (ins / base[0] - 1):+.1f}%  cycles {100 * (cyc / base[1] - 1):+.1f}%  speed {100 * ((emu / wall) / base[2] - 1):+.1f}%'
    print(out)
PY

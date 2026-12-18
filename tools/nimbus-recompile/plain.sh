#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# nimbus core ID plain [O1|O2] [fast]: a first Nimbus Core for a game from its DOL alone.
#   fast = the C15 core architecture (fast CPU header: fastmem, direct gather pipe, VMEM window, inline FP checks);
#          Budokai 2: -38% CPU-thread instructions vs plain. Then profile hardware-register faults once
#          (GC_FM_DIAG=1 headless run) and apply the mmio-io idiom (nimbus optimize ID run --io-sites LOG).
#   1. funcscan  DOL -> games/ID/map/funcscan.map           (function boundaries, no symbol map needed)
#   2. hy_emit   per-function DolRecomp C                    (in the luna-01 container, visibly, via luna-run)
#   3. plain_core.py -> games/ID/core/plain-<opt>/core.so    (Nimbus Host ABI, game-agnostic runtime)
# Then: gc-run --core games/ID/core/plain-<opt>/core.so --disc DISC [--headless --seconds 60 -v]
# Heavy step 3 takes the heavy-job lock and a memory cap.
set -euo pipefail
ID=$1; OPT=${2:-O1}; FAST=${3:-}; N=${NIMBUS_SOURCE_ROOT:-$HOME/nimbus}; G=$N/games/$ID
HERE=$(cd "$(dirname "$0")" && pwd)
FLAG=; SUF=; [ "$FAST" = fast ] && { FLAG=--fast; SUF=-fast; }
set -a; . "$G/game.env"; set +a
WS=$HOME/agentlab/luna-01-disk/workspace; CW=/workspace/nimbus-fixtures/$ID; HW=$WS/nimbus-fixtures/$ID
HY=/workspace/dbzsagas/experiments/dolrecomp_hybrid_20261019/bin/hy_emit
M=${NIMBUS_TOOL_ROOT:-$(cd "$HERE/../.." && pwd)}
LOCAL_HY=${NIMBUS_HY_EMIT:-$M/third_party/dolrecomp-hybrid/linux-x86_64/hy_emit}
if [ -x "$LOCAL_HY" ] && [ ! -d "$WS" ]; then HW=${NIMBUS_HY_WORK:-$N/work/gamecube/hy-emit/$ID}; fi
LOCK=${GC_LOCK:-$HOME/nimbus/work/bench.lock}
mkdir -p "$G/map" "$HW"
if [ -n "$FLAG" ]; then   # the fast header skips the store-side reservation clear: only valid without lwarx/stwcx.
  python3 - "$DOL" <<'PY' || { echo "fast core refused: the DOL uses lwarx/stwcx. (reservations); build without fast"; exit 1; }
import struct, sys
d = open(sys.argv[1], 'rb').read(); offs = struct.unpack('>18I', d[0:72]); sizes = struct.unpack('>18I', d[144:216])
n = sum(1 for i in range(7) for k in range(0, sizes[i], 4)
        if (lambda w: w >> 26 == 31 and ((w >> 1) & 0x3FF) in (20, 150))(struct.unpack('>I', d[offs[i] + k:offs[i] + k + 4])[0]))
print('fast-core precondition: %d lwarx/stwcx. in the DOL' % n); sys.exit(1 if n else 0)
PY
fi
echo "== 1/3 funcscan"
python3 "$HERE/funcscan.py" "$DOL" "$G/map/funcscan.map" --report "$G/map/funcscan.json" | grep -E '"functions"' || true
cp "$DOL" "$HW/main.dol"; cp "$G/map/funcscan.map" "$HW/funcscan.map"
rm -f "$HW/pf.log"
if [ ! -x "$LOCAL_HY" ] && [ -z "${NIMBUS_HY_EMIT:-}" ] && [ -x "$HOME/agentlab/bin/luna-run" ] && [ "${NIMBUS_HY_LOCAL:-0}" != 1 ]; then
  echo "== 2/3 hy_emit (container, tmux 'agent')"
  "$HOME/agentlab/bin/luna-run" "rm -rf $CW/pf && mkdir -p $CW/pf && $HY $CW/main.dol $CW/funcscan.map $CW/pf > $CW/pf.log 2>&1; echo EXIT \$? >> $CW/pf.log" >/dev/null
else   # no container on this machine (or NIMBUS_HY_LOCAL=1): hy_emit needs only libc, run it directly on the host paths
  echo "== 2/3 hy_emit (local)"
  HL=$LOCAL_HY
  if [ ! -x "$HL" ] && [ -z "${NIMBUS_HY_EMIT:-}" ]; then HL=$WS${HY#/workspace}; fi
  [ -x "$HL" ] || { echo "hy_emit is missing at $HL. Set NIMBUS_HY_EMIT to the local emitter." >&2; exit 1; }
  rm -rf "$HW/pf" && mkdir -p "$HW/pf"
  ( "$HL" "$HW/main.dol" "$HW/funcscan.map" "$HW/pf" > "$HW/pf.log" 2>&1; echo "EXIT $?" >> "$HW/pf.log" )
fi
for _ in $(seq 720); do grep -q '^EXIT' "$HW/pf.log" 2>/dev/null && break; sleep 5; done
grep -E 'hy_emit:|^EXIT' "$HW/pf.log" || { echo "hy_emit did not finish (see $HW/pf.log)"; exit 1; }
grep -q '^EXIT 0' "$HW/pf.log" || exit 1
echo "== 3/3 plain core ($OPT)"
flock "$LOCK" systemd-run --user --scope -q -p MemoryMax=5G nice -n 19 \
  NIMBUS_SOURCE_ROOT="$N" python3 "$HERE/plain_core.py" "$ID" "$HW/pf/generated" "$G/core/plain-${OPT,,}$SUF" --opt "$OPT" $FLAG --jobs "${JOBS:-4}"
echo "run: ~/gc-runtime/bin/gc-run --core $G/core/plain-${OPT,,}$SUF/core.so --disc \"$DISC\" --headless --seconds 60 -v   (GC_TRACE_DVD=1: files read)"

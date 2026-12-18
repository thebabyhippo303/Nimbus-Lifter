#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# fixed measurement conditions: native 1x internal resolution, no upscaled texture pack (the settings file and the
# auto-found pack must not change what is measured)
export SAGAS_GX_SCALE=${SAGAS_GX_SCALE:-1} GC_TEX_PACK=${GC_TEX_PACK:-none}
# validate_core.sh MODULE TAG: functional + profile check of a test core (run on a quiet machine).
#  1. screenshots at fixed frames (compare with the same run of the reference core: shots_diff.py)
#  2. dispatcher histogram (SAGAS_DISPATCH_HIST=1) over the scripted Raditz run
#  3. CPU-thread flat profile (10 s at emu ~70 s)
# fixed measurement conditions: native 1x internal resolution, no upscaled texture pack (settings.ini and the
# auto-found pack must not change what is measured)
export SAGAS_GX_SCALE=${SAGAS_GX_SCALE:-1} GC_TEX_PACK=${GC_TEX_PACK:-none}
set -u
S=${HOST_DIR:-$HOME/nimbus/package}; cd $S
M=$1; T=$2; SCRIPT="${BENCH_INPUT:-32:START,37:A,41:A,45:A,49:A,56:START,58:A,60:START,62:A}"
export SAGAS_HUGETEXT=0  # hugetext remaps the core's code; perf needs the original mapping for symbols
while pgrep -x 'nimbus-host|sagas-host' >/dev/null; do sleep 5; done
rm -f out/$T-shot-card.raw
SAGAS_HUD_CORE=$T SAGAS_MODULE=$M timeout 150 python3 play.py $T-shot 70 --shots 40,55,66 --memcard out/$T-shot-card.raw --input "$SCRIPT" > /dev/null 2>&1
echo "shots: $(grep -E 'stopped' out/$T-shot.log | cut -c1-100)"; grep -E "HLE off|vector stub|no native code|unimplemented" out/$T-shot.log | head -5
while pgrep -x 'nimbus-host|sagas-host' >/dev/null; do sleep 5; done
rm -f out/$T-prof-card.raw
SAGAS_DISPATCH_HIST=1 SAGAS_HUD_CORE=$T SAGAS_MODULE=$M timeout 140 python3 play.py $T-prof 95 --uncapped --memcard out/$T-prof-card.raw --input "$SCRIPT" --out $S/out/bench > /dev/null 2>&1 &
until grep -q "emu=7[0-9]" out/$T-prof.log 2>/dev/null; do sleep 1; done
pid=$(pgrep -n -x 'nimbus-host|sagas-host'); tid=$(ps -L -o tid=,pcpu= -p $pid | sort -k2 -rn | head -1 | awk '{print $1}')
sudo perf record -F 1999 -t $tid -o out/$T.perf -- sleep 10 > /dev/null 2>&1; sudo chown $USER out/$T.perf; wait
perf report -i out/$T.perf --no-children --sort symbol --stdio 2>/dev/null | grep -E "^ +[0-9]" | head -40 | sed -E 's/ +\[\.\] / /' > out/$T.top
echo "stopped: $(grep -E 'stopped' out/$T-prof.log | cut -c1-100)"
grep "\[dhist\]" out/$T-prof.log | head -24
echo "--- top"; head -25 out/$T.top

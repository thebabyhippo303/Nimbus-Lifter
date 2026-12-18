#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# fixed measurement conditions: native 1x internal resolution, no upscaled texture pack (the settings file and the
# auto-found pack must not change what is measured)
export SAGAS_GX_SCALE=${SAGAS_GX_SCALE:-1} GC_TEX_PACK=${GC_TEX_PACK:-none}
# usage: gameplay_ev.sh LABEL — like gameplay.sh, but counts front-end events on the CPU thread
# (cycles, instructions, iTLB walks, iTLB walk-pending cycles, icache stalls) over emulated ~70-88 s.
cd "${HOST_DIR:-$(dirname "$0")}"; label=$1; shift
rm -f out/$label-card.raw
mkdir -p out/bench; timeout 130 python3 play.py $label 92 --out $PWD/out/bench --memcard out/$label-card.raw --input "${BENCH_INPUT:-32:START,37:A,41:A,45:A,49:A,56:START,58:A,60:START,62:A}" "$@" >/dev/null 2>&1 &
sleep 70; pid=$(pgrep -n -x 'nimbus-host|sagas-host')
E=task-clock,cpu_core/cycles/u,cpu_core/instructions/u,cpu_core/itlb_misses.walk_completed/u,cpu_core/itlb_misses.walk_pending/u,cpu_core/icache_data.stalls/u,cpu_core/icache_tag.stalls/u
[ -n "$pid" ] && sudo perf stat -e $E -t $pid -x, -o out/$label.evstat -- sleep 18 >/dev/null 2>&1
wait
awk -F, '/task-clock/{printf "cpu_ms=%.0f ", $1} /cpu_core/{split($3,a,"/"); printf "%s=%.3gG ", a[2], $1/1e9} END{print ""}' out/$label.evstat

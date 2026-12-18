#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# fixed measurement conditions: native 1x internal resolution, no upscaled texture pack (the settings file and the
# auto-found pack must not change what is measured)
export SAGAS_GX_SCALE=${SAGAS_GX_SCALE:-1} GC_TEX_PACK=${GC_TEX_PACK:-none}
# usage: thread_ev.sh LABEL [env...] - paced gameplay; CPU time (ms) per thread name over emulated ~70-88 s
cd "${HOST_DIR:-$(dirname "$0")}"; label=$1; shift
rm -f out/$label-card.raw; mkdir -p out/bench
env "$@" timeout 130 python3 play.py $label 92 --out $PWD/out/bench --memcard out/$label-card.raw --input "${BENCH_INPUT:-32:START,37:A,41:A,45:A,49:A,56:START,58:A,60:START,62:A}" >/dev/null 2>&1 &
sleep 70; pid=$(pgrep -n -x 'nimbus-host|sagas-host')
[ -n "$pid" ] && sudo perf stat --per-thread -e task-clock,cpu_core/instructions/u,cpu_atom/instructions/u -p $pid -x, -o out/$label.istat -- sleep 18 >/dev/null 2>&1
wait
awk -F, '{split($1,a,"-"); n=a[1]; for(i=2;i<length(a);i++) n=n"-"a[i]; if($4 ~ /instructions/) ins[n]+=$2; else if($4 ~ /task-clock/) ms[n]+=$2} END{for(k in ins) if(ins[k]>1e8) printf "%s=%.2fG/%.0fms ", k, ins[k]/1e9, ms[k]; print ""}' out/$label.istat

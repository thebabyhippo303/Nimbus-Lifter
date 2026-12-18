#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# C15 (self-trained): tree-cg15 + inc-opt9 -> PGO gen -> scripted training (+ the user's Raditz C12S profile, which
# still matches every unchanged function) -> CSPGO -> final builds O2/O3 with split machine functions -> O2/O3 A/B ->
# long dense BOLT recording -> BOLT -> smoke. Each stage logs to $LOG; a failure stops the pipeline.
set -u
S=$HOME/nimbus/package; L=$HOME/sagas-gpu-test/llvm-core-20261022
X=$HOME/agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021
H=$X/inc-opt9/cpu/cpu.h; U=$X/tree-cg15/unity; P=$L/profiles-c15; mkdir -p $P
SCRIPT='32:START,37:A,41:A,45:A,49:A,56:START,58:A,60:START,62:A'
log(){ echo "[$(date +%T)] $*"; }
build(){  # build OUT MODE [extra build.py args...]
  local out=$1 mode=$2; shift 2
  for st in native batches link; do
    systemd-run --user --scope -q -p MemoryMax=9G python3 $L/build.py --mode $mode --stage $st --fast-header $H --unity $U \
      --cpu-header $H --generated-functions $L/opus-cg11-all.txt --out $L/$out --jobs 4 "$@" > $L/$out-$st.log 2>&1 \
      || { log "FAIL $out $st"; tail -n 5 $L/$out-$st.log; tail -n 5 $L/$out/link.log 2>/dev/null; exit 1; }
  done; log "built $out"; }
train(){  # train MODULE PREFIX RUNS
  for i in $(seq 1 $3); do rm -f $S/out/$2$i-card.raw
    SAGAS_HUD_CORE=$2$i SAGAS_MODULE=$1 LLVM_PROFILE_FILE="$P/$2-%m-%p.profraw" SAGAS_HUGETEXT=0 \
      timeout 300 python3 $S/play.py $2$i 200 --uncapped --memcard $S/out/$2$i-card.raw --input "$SCRIPT" --out $S/out/bench >/dev/null 2>&1
    log "trained $2$i: $(grep -E 'stopped' $S/out/$2$i.log | cut -c1-90)"; done; }
wait_quiet(){ while pgrep -x 'nimbus-host|sagas-host' >/dev/null; do sleep 10; done; }
cd $S
log "C15 start"
build c15-gen generate
wait_quiet; train $L/c15-gen/GZEE70.so pgo 2
llvm-profdata-20 merge -o $P/merged-pgo.profdata $P/pgo-*.profraw $L/profiles-c12s/play-*.profraw || exit 1; log "merged PGO (+ user Raditz)"
build c15-cs csgen --profile $P/merged-pgo.profdata
wait_quiet; train $L/c15-cs/GZEE70.so cs 2
llvm-profdata-20 merge -o $P/merged-cs.profdata $P/merged-pgo.profdata $P/cs-*.profraw || exit 1; log "merged CS-PGO"
build c15-o2 use --profile $P/merged-cs.profdata --opt O2 --split
build c15-o3 use --profile $P/merged-cs.profdata --opt O3 --split
cd $S; for v in o2 o3; do SAGAS_MODULE=$L/c15-$v/GZEE70.so timeout 60 ./run.sh --seconds 6 --uncapped --out out/smoke-c15$v > out/smoke-c15$v.log 2>&1; log "smoke c15-$v: $(grep -E 'stopped' out/smoke-c15$v.log | cut -c1-90)"; done
wait_quiet; ./build.sh > /dev/null 2>&1 && log "host rebuilt (-O3, best placement default)"
O2=0; O3=0; LB=0
for r in 1 2; do for v in o2 o3; do wait_quiet
  ms=$(SAGAS_HUD_CORE=C15-$v SAGAS_MODULE=$L/c15-$v/GZEE70.so ./cpu_ev.sh c15ab-$v$r 2>&1 | tail -n 1 | grep -oP 'cpu_ms=\K\d+')
  log "A/B c15-$v r$r cpu_ms=$ms"; case $v in o2) O2=$((O2+ms));; o3) O3=$((O3+ms));; lb) LB=$((LB+ms));; esac; done; done
W=o2; B2=$O2; [ $O3 -lt $B2 ] && { W=o3; B2=$O3; }; [ $LB -lt $B2 ] && { W=lb; B2=$LB; }; log "winner c15-$W (o2 $O2, o3 $O3, adaptive-budget $LB)"
B=$L/c15-bolt; mkdir -p $B; wait_quiet; rm -f out/c15bolt-card.raw
SAGAS_HUD_CORE=C15-bolt-profile SAGAS_MODULE=$L/c15-$W/GZEE70.so SAGAS_HUGETEXT=0 timeout 420 python3 play.py c15bolt 360 --uncapped --memcard out/c15bolt-card.raw --input "$SCRIPT" --out $PWD/out/bench >/dev/null 2>&1 &
until grep -q "emu=4[0-9]" out/c15bolt.log 2>/dev/null; do sleep 2; done
pid=$(pgrep -n -x 'nimbus-host|sagas-host'); tid=$(ps -L -o tid=,pcpu= -p $pid | sort -k2 -rn | head -1 | awk '{print $1}')
sudo perf record -e cycles:u -c 50000 -j any,u -t $tid -o $B/perf.data -- sleep 240 > /dev/null 2>&1; sudo chown $USER $B/perf.data; wait
log "BOLT data $(ls -la $B/perf.data | awk '{print $5}') bytes"
cd $B; systemd-run --user --scope -q -p MemoryMax=10G perf2bolt -p perf.data -o perf.fdata --lite --strict=0 $L/c15-$W/GZEE70.so 2>&1 | grep -E "WARNING.*samples|wrote" | head -3
llvm-bolt $L/c15-$W/GZEE70.so -o GZEE70.so -data=perf.fdata -reorder-blocks=ext-tsp -reorder-functions=cdsort -split-functions -split-all-cold -split-eh -icf=1 -dyno-stats 2>&1 | grep -E 'BOLT-ERROR|splitting separates' | head -3
cd $S; SAGAS_MODULE=$B/GZEE70.so timeout 60 ./run.sh --seconds 6 --uncapped --out out/smoke-c15b > out/smoke-c15b.log 2>&1; log "smoke c15-bolt: $(grep -E 'stopped|STRANDS' out/smoke-c15b.log | head -2 | tr '\n' ' ' | cut -c1-160)"
log "C15 DONE (winner $W)"

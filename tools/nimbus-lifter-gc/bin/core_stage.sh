#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# c15stage.sh OUT MODE [extra build.py args...]  - one full build (native, batches, link) for the C15 release pipeline
L=/home/charles-ruble/sagas-gpu-test/llvm-core-20261022; X=/home/charles-ruble/agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021; H=$X/inc-opt9/cpu/cpu.h; U=$X/tree-cg15/unity; out=$1; mode=$2; shift 2; t0=$(date +%s)
for st in native batches link; do
  systemd-run --user --scope -q -p MemoryMax=9G python3 $L/build.py --mode $mode --stage $st --fast-header $H --unity $U \
    --cpu-header $H --generated-functions $L/opus-cg11-all.txt --out $L/$out --jobs 4 "$@" > $L/$out-$st.log 2>&1 \
    || { echo "FAIL $out $st"; tail -n 5 $L/$out-$st.log; tail -n 5 $L/$out/link.log 2>/dev/null; exit 1; }
  echo "$(date +%T) $out $st done ($(( $(date +%s)-t0 ))s)"
done
ls -la $L/$out/GZEE70.so

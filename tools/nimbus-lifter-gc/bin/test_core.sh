#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# test core: tree-cg15 + inc-opt9, PGO-use with the existing C12S profile (unchanged functions still match)
out=$1; t0=$(date +%s)
for st in native batches link; do
  systemd-run --user --scope -q -p MemoryMax=6G nice -n 5 python3 /home/charles-ruble/sagas-gpu-test/llvm-core-20261022/build.py --mode use --profile /home/charles-ruble/sagas-gpu-test/llvm-core-20261022/profiles-c12s/merged.profdata --opt O2 --stage $st --fast-header /home/charles-ruble/agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021/inc-opt9/cpu/cpu.h --unity /home/charles-ruble/agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021/tree-cg15/unity \
    --cpu-header /home/charles-ruble/agentlab/luna-01-disk/workspace/dbzsagas/experiments/core-opt-20261021/inc-opt9/cpu/cpu.h --generated-functions /home/charles-ruble/sagas-gpu-test/llvm-core-20261022/opus-cg11-all.txt --out /home/charles-ruble/sagas-gpu-test/llvm-core-20261022/$out --jobs 3 > /home/charles-ruble/sagas-gpu-test/llvm-core-20261022/$out-$st.log 2>&1 || { echo "FAIL $st"; tail -5 /home/charles-ruble/sagas-gpu-test/llvm-core-20261022/$out-$st.log; tail -5 /home/charles-ruble/sagas-gpu-test/llvm-core-20261022/$out/link.log 2>/dev/null; exit 1; }
  echo "$st done $(( $(date +%s)-t0 ))s"
done
ls -la /home/charles-ruble/sagas-gpu-test/llvm-core-20261022/$out/GZEE70.so

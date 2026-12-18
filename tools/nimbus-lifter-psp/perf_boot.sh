#!/usr/bin/env bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# Lifter performance runs on the host (mini PC). Guest-code time is measured WITHOUT --digests/--hle-trace, because the
# per-field digest dominates a digest run (~95% of samples). Determinism is checked separately with boot-psp.sh digests.
# usage: perf_boot.sh CORE.so OUTDIR [REPEATS]
#   idle600  : FIELDS (default 600) fields, no input (title loop)
#   input600 : 600 fields with START at field 300 and CROSS at 400 (menus, overlay 1; stops at the savedata MISSING ~514)
set -uo pipefail
CORE=$1; OUT=$2; REP=${3:-3}
HOST=${HOST:-$HOME/ttt-work/host/tree/host-n6/nimbushost-psp}
ISO=${ISO:-$(ls $HOME/ttt-intake/iso/*.iso | head -1)}; EXE=${EXE:-$HOME/ttt-intake/decrypted/EBOOT.decrypted.bin}
mkdir -p "$OUT"
run() { # name args...
  local name=$1; shift
  for i in $(seq 1 "$REP"); do
    rm -rf "$OUT/$name-ms"
    /usr/bin/time -a -o "$OUT/$name.time" -f "$name wall %e s user %U s maxrss %M KB" \
      "$HOST" --core "$CORE" --iso "$ISO" --exe "$EXE" --work "$OUT/$name-ms" --stop-field "${FIELDS:-600}" --log "$OUT/$name.log" "$@" > /dev/null 2>&1
  done
  sort -t' ' -k3 -n "$OUT/$name.time" | head -1      # best of REP
  grep -m1 "stop:" "$OUT/$name.log"
}
rm -f "$OUT"/*.time
run idle600
run input600 --pad 300:0x8:2 --pad 400:0x4000:2

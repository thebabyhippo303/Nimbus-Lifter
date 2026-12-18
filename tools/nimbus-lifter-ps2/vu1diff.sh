#!/bin/bash
# build + run vu1diff against a lift dir's vu1_native.c and a record file: vu1diff.sh LIFTDIR RECORD [max] [verbose]
# 2.4 (OPUS, SLPS25499; CARBON radio #277): vu1diff.sh --vu0 LIFTDIR VU0RECORD [max] [verbose] links the lift's VU0 table (vu0_native.c,
# vu0n_*.c) instead and replays a NIMBUS_PS2_VU0_RECORD file. NIMBUS_TREE overrides the source root (default ~/nimbus, as before).
# VU1DIFF_CC overrides the compiler (2.4: an NDK aarch64 clang builds the checker for an Android device; default clang-20, as before);
# VU1DIFF_OUT=FILE copies the built checker there and runs nothing (run it on the device: vu1diff RECORD [max] [verbose]).
set -e
CC=${VU1DIFF_CC:-clang-20}
T=vu1; [ "${1:-}" = "--vu0" ] && { T=vu0; shift; }
N=${NIMBUS_TREE:-~/nimbus}; S=$1; REC=$2; O=${TMPDIR:-/tmp}/vu1diff.$$; mkdir -p "$O"
DET=$(cat $N/runtime/nimbus-cpu-ps2/determinism.flags)
INC="-I $N/runtime/nimbus-cpu-ps2/include -I $N/runtime/nimbus-cpu-ps2/src -I $N/runtime/nimbus-ps2-hle/src -I $S"
$CC -std=gnu11 -O1 -g -w $DET $INC -DNIMBUS_PS2_VU1_MODEL_ID='"diff"' -c "$S/${T}_native.c" -o "$O/native.o"
$CC -std=gnu11 -O1 -g -w $DET $INC -DNIMBUS_PS2_VU1_MODEL_ID='"diff"' -c "$N/MASTER-TOOL-MIRROR/tools/ps2recomp/vu1diff.c" -o "$O/diff.o"
ls "$S"/${T}n_*.c 2>/dev/null | xargs -r -P16 -I{} sh -c ''"$CC"' -std=gnu11 -O1 -g -w '"$DET"' '"$INC"' -DNIMBUS_PS2_VU1_MODEL_ID=\"diff\" -c "{}" -o "'"$O"'/$(basename "{}").o"'
$CC -o "$O/vu1diff" "$O/native.o" "$O/diff.o" $(ls "$O"/${T}n_*.o 2>/dev/null) -lm
[ -n "${VU1DIFF_OUT:-}" ] && { cp "$O/vu1diff" "$VU1DIFF_OUT"; rm -rf "$O"; exit 0; }
"$O/vu1diff" "$REC" "${3:-100000}" "${4:-0}"; rc=$?
rm -rf "$O"; exit $rc

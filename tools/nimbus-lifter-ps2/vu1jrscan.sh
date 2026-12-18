#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# vu1jrscan.sh (Nimbus 2.2, ORCH; taught by Naruto Ultimate Ninja 5): the REAL dynamic jump targets (JR / JALR) of a game's VU1 programs,
# taken from the exact model (ps2_vu1_model.h through vu1diff.c, VU1DIFF_JR_TARGETS=1) on a NIMBUS_PS2_VU1_RECORD file, in one pass.
# Why: vu1native.py can only compile a dynamic jump to targets listed in <dump>/extra_starts.txt. Finding them one trap at a time costs a
# whole capture round each (the trap "VU1 jump outside the compiled program" names one target, as pc = target * 8), and writing resume
# points or guesses into that file brings the hair bug back (every listed start becomes a label in programs with a JR). Only targets the
# model really jumps to belong there.
#
# usage: vu1jrscan.sh LIFTDIR RECORD [EXTRA_STARTS]
#   LIFTDIR       a lift folder with vu1_native.c + vu1n_*.c (only needed to link vu1diff; the targets come from the model, not from it)
#   RECORD        a VU1 record made with NIMBUS_PS2_VU1_RECORD (pick EVERY small enough that the scenes with jumps are in it)
#   EXTRA_STARTS  optional: merge the targets into this file (hex, one per line, sorted, unique); without it they are only printed
# Prints "JR targets: <n>" and one line per target with the jumping pc(s) and the count.
set -eu
[ $# -ge 2 ] || { sed -n '9,14p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
S=$1; REC=$2; OUTF=${3:-}
N=${NIMBUS_TREE:-$(cd "$(dirname "$0")/../.." && pwd)}
W=$(mktemp -d "${TMPDIR:-/tmp}/vu1jrscan.XXXXXX"); trap 'rm -rf "$W"' EXIT
DET=$(cat "$N/runtime/nimbus-cpu-ps2/determinism.flags")
INC="-I $N/runtime/nimbus-cpu-ps2/include -I $N/runtime/nimbus-cpu-ps2/src -I $N/runtime/nimbus-ps2-hle/src -I $S"
CC=${CC:-clang-20}
$CC -std=gnu11 -O1 -w $DET $INC -DNIMBUS_PS2_VU1_MODEL_ID='"diff"' -c "$S/vu1_native.c" -o "$W/native.o"
$CC -std=gnu11 -O1 -w $DET $INC -DNIMBUS_PS2_VU1_MODEL_ID='"diff"' -c "$N/MASTER-TOOL-MIRROR/tools/ps2recomp/vu1diff.c" -o "$W/diff.o"
ls "$S"/vu1n_*.c | xargs -r -P"$(nproc)" -I{} sh -c "$CC -std=gnu11 -O1 -w $DET $INC -DNIMBUS_PS2_VU1_MODEL_ID='\"diff\"' -c '{}' -o '$W/'\$(basename '{}').o"
$CC -o "$W/vu1diff" "$W/native.o" "$W/diff.o" "$W"/vu1n_*.o -lm
VU1DIFF_JR_TARGETS=1 "$W/vu1diff" "$REC" 100000000 0 2> "$W/log" || true
grep '^JRT ' "$W/log" | awk '{print $3, $2}' | sort | uniq -c | awk '{t[$2] = t[$2] " " $3 "x" $1} END {for (k in t) print k t[k]}' | sort > "$W/targets"
echo "JR targets: $(wc -l < "$W/targets")"; sed 's/^/  /' "$W/targets"
grep '^vu1diff:' "$W/log" || true
if [ -n "$OUTF" ]; then
  { [ -f "$OUTF" ] && cat "$OUTF"; awk '{sub(/^0+/, "", $1); print ($1 == "" ? "0" : $1)}' "$W/targets"; } | sort -u > "$W/merged"; cp "$W/merged" "$OUTF"
  echo "merged into $OUTF: $(tr '\n' ' ' < "$OUTF")"
fi

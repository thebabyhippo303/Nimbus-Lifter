#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# usage: build.sh SPLITDIR OPT OUTDIR   (compiles every TU in MANIFEST.txt with -j${JOBS:-8}, then links a shared object)
# env: CC (default clang-20; cross: NDK aarch64-linux-android29-clang or llvm-mingw x86_64-w64-mingw32-clang), JOBS, XFLAGS (extra compile flags),
#      LINKX (extra link flags, e.g. -L<dir> -lnimbus_psp_host for a Windows core: PE needs the host's import library), SONAME (output file name, default libpsp_ulus10537.so)
set -u
S=$1; OPT=$2; O=$3
mkdir -p "$O"; rm -f "$O"/times.txt "$O"/compile-errors.txt
# the runtime include dir must be named explicitly (review F8: no silent default tree); the determinism flags come from the one list next to it
INC=${NIMBUS_PSP_INCLUDE:?set NIMBUS_PSP_INCLUDE to runtime/nimbus-cpu-psp/include of the tree this core is built against}
DETF="$INC/../determinism.flags"
[ -f "$DETF" ] || { echo "build_lifted.sh: $DETF missing (sync runtime/nimbus-cpu-psp/determinism.flags with the include dir)" >&2; exit 2; }
DET=$(cat "$DETF")
CC=${CC:-clang-20}; JOBS=${JOBS:-8}; SONAME=${SONAME:-libpsp_ulus10537.so}
FLAGS="-std=c11 $OPT -fPIC -fvisibility=hidden $DET -Wno-unused-label -I$INC -I$S ${XFLAGS:-}"
start=$(date +%s.%N)
xargs -a "$S/MANIFEST.txt" -P$JOBS -I{} sh -c "/usr/bin/time -a -o '$O/times.txt' -f '{} %e s %M KB' $CC $FLAGS -c '$S/{}' -o '$O/{}.o' 2>>'$O/compile-errors.txt'"
rc=$?
end=$(date +%s.%N)
{
echo "compile rc=$rc wall=$(python3 -c "print(round($end-$start,1))") s objects=$(ls "$O"/*.o | wc -l)"
/usr/bin/time -f "link %e s %M KB" $CC -shared -o "$O/$SONAME" "$O"/*.o ${LINKX:-}; echo "link rc=$?"
sort -k4 -n -r "$O/times.txt" | head -3
grep " KB$" "$O/times.txt" | awk '{s+=$2; if($4>m)m=$4} END {print "sum of TU wall " s " s, max TU RSS " m " KB"}'
ls -la "$O/$SONAME"
} > "$O/summary.txt" 2>&1

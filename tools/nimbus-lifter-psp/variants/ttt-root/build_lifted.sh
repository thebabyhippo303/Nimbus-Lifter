#!/bin/bash
# usage: build.sh SPLITDIR OPT OUTDIR   (compiles every TU in MANIFEST.txt with -j8, then links a shared object)
set -u
S=$1; OPT=$2; O=$3
mkdir -p "$O"; rm -f "$O"/times.txt "$O"/compile-errors.txt
INC=${NIMBUS_PSP_INCLUDE:-$HOME/ttt-work/runtime-psp/include}
FLAGS="-std=c11 $OPT -fPIC -fvisibility=hidden -ffp-contract=off -fno-fast-math -fexcess-precision=standard -fwrapv -fno-strict-aliasing -fsigned-char -Wno-unused-label -I$INC -I$S"
start=$(date +%s.%N)
xargs -a "$S/MANIFEST.txt" -P8 -I{} sh -c "/usr/bin/time -a -o '$O/times.txt' -f '{} %e s %M KB' clang-20 $FLAGS -c '$S/{}' -o '$O/{}.o' 2>>'$O/compile-errors.txt'"
rc=$?
end=$(date +%s.%N)
{
echo "compile rc=$rc wall=$(python3 -c "print(round($end-$start,1))") s objects=$(ls "$O"/*.o | wc -l)"
/usr/bin/time -f "link %e s %M KB" clang-20 -shared -o "$O/libpsp_ulus10537.so" "$O"/*.o; echo "link rc=$?"
sort -k4 -n -r "$O/times.txt" | head -3
grep " KB$" "$O/times.txt" | awk '{s+=$2; if($4>m)m=$4} END {print "sum of TU wall " s " s, max TU RSS " m " KB"}'
ls -la "$O/libpsp_ulus10537.so"
} > "$O/summary.txt" 2>&1

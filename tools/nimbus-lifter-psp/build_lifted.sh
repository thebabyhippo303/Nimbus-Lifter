#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# usage: build.sh SPLITDIR OPT OUTDIR   (compiles every TU in MANIFEST.txt with -j${JOBS:-8}, then links a shared object)
# env: CC (default clang-20; cross: NDK aarch64-linux-android29-clang or llvm-mingw x86_64-w64-mingw32-clang), JOBS, XFLAGS (extra compile flags),
#      LINKX (extra link flags, e.g. -L<dir> -lnimbus_psp_host for a Windows core: PE needs the host's import library), SONAME (output file name, default libpsp_ulus10537.so)
#      GAME_ID (1.7: default ULUS10537) picks the default SONAME libpsp_<game id lower case>.so and seeds/<GAME_ID>.tsv
set -euo pipefail
S=$1; OPT=$2; O=$3
GAME_ID=${GAME_ID:-ULUS10537}; GID_LC=$(echo "$GAME_ID" | tr 'A-Z' 'a-z'); : "${SONAME:=libpsp_$GID_LC.so}"
# F3 (fixa3c): never link stale objects or leave a stale core behind: a failed compile exits 1 and leaves NO output binary
mkdir -p "$O"; rm -f "$O"/times.txt "$O"/compile-errors.txt "$O"/*.o "$O/${SONAME:-libpsp_ulus10537.so}" "$O"/summary.txt
# the runtime include dir must be named explicitly (review F8: no silent default tree); the determinism flags come from the one list next to it
INC=${NIMBUS_PSP_INCLUDE:?set NIMBUS_PSP_INCLUDE to runtime/nimbus-cpu-psp/include of the tree this core is built against}
DETF="$INC/../determinism.flags"
[ -f "$DETF" ] || { echo "build_lifted.sh: $DETF missing (sync runtime/nimbus-cpu-psp/determinism.flags with the include dir)" >&2; exit 2; }
DET=$(cat "$DETF")
CC=${CC:-clang-20}; JOBS=${JOBS:-8}; SONAME=${SONAME:-libpsp_ulus10537.so}
FLAGS="-std=c11 $OPT -fPIC -fvisibility=hidden $DET -Wno-unused-label -I$INC -I$S ${XFLAGS:-}"
# Native semantic adapters include the same ABI header as the optional catalog TU.
# With neither option set, historical compile flags stay byte-for-byte unchanged.
if [ -n "${NIMBUS_LOCALE_INCLUDE:-}" ] || [ -n "${NIMBUS_PSP_LOCALE_CATALOG:-}" ]; then
  LOCALE_INC=${NIMBUS_LOCALE_INCLUDE:-$INC/../../nimbus-localization/include}
  [ -f "$LOCALE_INC/nimbus_psp_text_adapter.h" ] || { echo 'native locale adapter include missing' >&2; exit 2; }
  FLAGS="$FLAGS -I$LOCALE_INC"
fi
start=$(date +%s.%N)
rc=0
xargs -a "$S/MANIFEST.txt" -P$JOBS -I{} sh -c "/usr/bin/time -a -o '$O/times.txt' -f '{} %e s %M KB' $CC $FLAGS -c '$S/{}' -o '$O/{}.o' 2>>'$O/compile-errors.txt'" || rc=$?
end=$(date +%s.%N)
nman=$(grep -c . "$S/MANIFEST.txt" || true); nobj=$(ls "$O"/*.o 2>/dev/null | wc -l || true)
if [ "$rc" -ne 0 ] || [ "$nobj" -ne "$nman" ]; then
  { echo "compile rc=$rc objects=$nobj of $nman: compile FAILED, nothing linked"; } > "$O/summary.txt"
  echo "build_lifted.sh: compile failed (rc=$rc, $nobj of $nman objects); see $O/compile-errors.txt" >&2; head -5 "$O/compile-errors.txt" >&2 || true
  exit 1
fi
# Optional built-in semantic catalog; no runtime language component or texture-pack argument.
if [ -n "${NIMBUS_PSP_LOCALE_CATALOG:-}" ]; then
  [ -f "$NIMBUS_PSP_LOCALE_CATALOG" ] || { echo 'built-in locale C source missing' >&2; exit 2; }
  LOCALE_INC=${NIMBUS_LOCALE_INCLUDE:-$INC/../../nimbus-localization/include}
  $CC $FLAGS -I"$LOCALE_INC" -c "$NIMBUS_PSP_LOCALE_CATALOG" -o "$O/nimbus_builtin_locale.c.o" 2>>"$O/compile-errors.txt" || {
    echo 'built-in locale compile failed; no core linked' >&2; exit 1;
  }
fi
lrc=0
{
echo "compile rc=$rc wall=$(python3 -c "print(round($end-$start,1))") s objects=$nobj of $nman"
/usr/bin/time -f "link %e s %M KB" $CC -shared -o "$O/$SONAME" "$O"/*.o ${LINKX:-} || lrc=$?; echo "link rc=$lrc"
{ sort -k4 -n -r "$O/times.txt" | head -3; } || true
grep " KB$" "$O/times.txt" | awk '{s+=$2; if($4>m)m=$4} END {print "sum of TU wall " s " s, max TU RSS " m " KB"}' || true
[ "$lrc" -ne 0 ] || ls -la "$O/$SONAME"
} > "$O/summary.txt" 2>&1
[ "$lrc" -eq 0 ] || { rm -f "$O/$SONAME"; echo "build_lifted.sh: link failed" >&2; exit 1; }
# F1 (fixa3c): provenance next to the core: which split, which seed list, which determinism flags built it (PACKAGE-BUILD checks the seed hash)
SEEDF=${NIMBUS_PSP_SEEDS:-$(cd "$(dirname "$0")" && pwd)/seeds/$GAME_ID.tsv}
{ echo "core $SONAME opt $OPT"; echo "split SOURCE.sha256 $(head -1 "$S/SOURCE.sha256" 2>/dev/null | cut -d' ' -f1)"
  echo "seeds $(basename "$SEEDF") sha256 $(sha256sum "$SEEDF" 2>/dev/null | cut -d' ' -f1)"
  echo "determinism.flags sha256 $(sha256sum "$DETF" | cut -d' ' -f1): $DET"
  if [ -n "${NIMBUS_PSP_LOCALE_CATALOG:-}" ]; then echo "builtin locale source sha256 $(sha256sum "$NIMBUS_PSP_LOCALE_CATALOG" | cut -d' ' -f1)"; fi
  echo "core sha256 $(sha256sum "$O/$SONAME" | cut -d' ' -f1)"; } > "$O/CORE-PROVENANCE.txt"

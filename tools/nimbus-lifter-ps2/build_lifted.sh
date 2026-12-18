#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# Nimbus 1.8 (lane CORE): build a lifted PS2 core. Adapted from MASTER-TOOL-MIRROR/tools/psprecomp/build_lifted.sh (fail-fast, provenance).
# usage: build_lifted.sh LIFTDIR OPT OUTDIR
# env: IOPDIR (optional, lane CORE G4): lifted IOP sound core (lift.py --iop output + irxlink's iop_link.c) linked into the same library
# env: CC (clang-20; cross: NDK aarch64-linux-android29-clang / llvm-mingw x86_64-w64-mingw32-clang), JOBS (16), XFLAGS, LINKX,
#      SONAME (libSLUS21842.so; per game: libSLUS21442.so, libSLUS21678.so, 2.2 libSLES55605.so, 2.4 libSLPS25499.so), NIMBUS_PS2_INCLUDE (required: runtime/nimbus-cpu-ps2/include of the tree the core is built against)
set -euo pipefail
S=$1; OPT=$2; O=$3
SONAME=${SONAME:-libSLUS21842.so}
mkdir -p "$O"; rm -f "$O"/times.txt "$O"/compile-errors.txt "$O"/*.o "$O/$SONAME" "$O"/summary.txt "$O"/CORE-PROVENANCE.txt
INC=${NIMBUS_PS2_INCLUDE:?set NIMBUS_PS2_INCLUDE to runtime/nimbus-cpu-ps2/include}
DETF="$INC/../determinism.flags"
[ -f "$DETF" ] || { echo "build_lifted.sh: $DETF missing" >&2; exit 2; }
DET=$(cat "$DETF")
case " $DET " in *" -ffp-contract=off "*) ;; *) echo "build_lifted.sh: determinism flags lack -ffp-contract=off" >&2; exit 2;; esac
CC=${CC:-clang-20}; JOBS=${JOBS:-16}
# ORCH (VU1 AOT + owner 2026-11-08 thin LTO): the generated vu1_aot.c (MASTER-TOOL-MIRROR/tools/ps2recomp/vu1aot.py) compiles the host's VU1 model header
# (runtime/nimbus-ps2-hle/src/ps2_vu1_model.h); its sha256-16 is the model id the host checks before using the AOT. LTO=1 (default)
# adds -flto=thin to every TU and links with lld; the determinism flags are unchanged, so results stay bit-identical (digests re-prove).
HLE=$INC/../../nimbus-ps2-hle/src
[ -f "$HLE/ps2_vu1_model.h" ] || { echo "build_lifted.sh: $HLE/ps2_vu1_model.h missing" >&2; exit 2; }
# owner 2026-11-08: a PS2 core cannot be compiled unless it follows Infinite World (core_gate.py)
python3 -I "$(dirname "$0")/core_gate.py" pre "$S" "$HLE" "$DETF" || exit 1
MODEL_ID=$(sha256sum "$HLE/ps2_vu1_model.h" | cut -c1-16)
printf '#define NIMBUS_PS2_VU1_MODEL_ID "%s"\n' "$MODEL_ID" > "$O/vu1_model_id.h"   # (a -D with quotes does not survive the xargs sh -c)
XFLAGS="${XFLAGS:-} -I$HLE -I$INC/../src -include $O/vu1_model_id.h"
# BT3 multiplayer opt-in: identify final sources after native/VU generators,
# including IOP. Normal core builds retain exactly their existing flags.
BT3_SOURCE_ID=""
case "${BT3_SESSION_CORE:-0}" in
  0) ;;
  1)
    BT3_ID_ARGS=(--lift "$S" --out "$O" --determinism "$DETF")
    if [ -n "${IOPDIR:-}" ]; then BT3_ID_ARGS+=(--iop "$IOPDIR"); fi
    BT3_SOURCE_ID=$(python3 -I "$(dirname "$0")/session_source_id.py" "${BT3_ID_ARGS[@]}")
    printf '#define NIMBUS_PS2_SESSION_SOURCE_ID "%s"\n' "$BT3_SOURCE_ID" > "$O/bt3_session_id.h"
    XFLAGS="$XFLAGS -include $O/bt3_session_id.h"
    ;;
  *) echo "BT3_SESSION_CORE must be 0 or 1" >&2; exit 2 ;;
esac
LTO=${LTO:-1}; if [ "$LTO" = 1 ]; then XFLAGS="$XFLAGS -flto=thin"; LINKX="${LINKX:-} -flto=thin -fuse-ld=lld"; fi
FLAGS="-std=gnu11 $OPT -fPIC -fvisibility=hidden $DET -Wno-unused-label -Wno-unused-variable -I$INC -I$S ${XFLAGS:-}"
start=$(date +%s.%N); rc=0
xargs -a "$S/MANIFEST.txt" -P"$JOBS" -I{} sh -c "/usr/bin/time -a -o '$O/times.txt' -f '{} %e s %M KB' $CC $FLAGS -c '$S/{}' -o '$O/{}.o' 2>>'$O/compile-errors.txt'" || rc=$?
if [ -n "${IOPDIR:-}" ]; then   # IOP TUs: their own ps2_lift.h (IOP memory map); objects prefixed iop_
  [ -f "$IOPDIR/MANIFEST.txt" ] && [ -f "$IOPDIR/../iop_link.c" ] || { echo "build_lifted.sh: IOPDIR needs MANIFEST.txt and ../iop_link.c" >&2; exit 2; }
  IFL="-std=gnu11 $OPT -fPIC -fvisibility=hidden $DET -Wno-unused-label -Wno-unused-variable -I$INC -I$IOPDIR ${XFLAGS:-}"
  xargs -a "$IOPDIR/MANIFEST.txt" -P"$JOBS" -I{} sh -c "$CC $IFL -c '$IOPDIR/{}' -o '$O/iop_{}.o' 2>>'$O/compile-errors.txt'" || rc=$?
  $CC $IFL -c "$IOPDIR/../iop_link.c" -o "$O/iop_link.o" 2>>"$O/compile-errors.txt" || rc=$?
  nman_iop=$(( $(grep -c . "$IOPDIR/MANIFEST.txt") + 1 ))
fi
end=$(date +%s.%N)
nman=$(( $(grep -c . "$S/MANIFEST.txt" || true) + ${nman_iop:-0} )); nobj=$(ls "$O"/*.o 2>/dev/null | wc -l || true)
if [ "$rc" -ne 0 ] || [ "$nobj" -ne "$nman" ]; then
  echo "compile rc=$rc objects=$nobj of $nman: compile FAILED, nothing linked" > "$O/summary.txt"
  echo "build_lifted.sh: compile failed (rc=$rc, $nobj of $nman objects); see $O/compile-errors.txt" >&2; head -5 "$O/compile-errors.txt" >&2 || true
  rm -f "$O"/*.o; exit 1
fi
lrc=0
$CC -shared -o "$O/$SONAME" "$O"/*.o ${LINKX:-} 2>>"$O/compile-errors.txt" || lrc=$?
[ "$lrc" -eq 0 ] || { rm -f "$O/$SONAME"; echo "build_lifted.sh: link failed" >&2; exit 1; }
python3 -I "$(dirname "$0")/core_gate.py" post "$O/$SONAME" || { rm -f "$O/$SONAME"; exit 1; }
{ echo "compile wall $(python3 -c "print(round($end-$start,1))") s, $nobj objects, opt $OPT, lto $LTO, vu1 model $MODEL_ID, cc $($CC --version | head -1)"; ls -la "$O/$SONAME"; } > "$O/summary.txt"
{ echo "core $SONAME opt $OPT"; echo "lift $(head -1 "$S/SOURCE.sha256")"
  echo "determinism.flags sha256 $(sha256sum "$DETF" | cut -d' ' -f1): $DET"
  echo "core sha256 $(sha256sum "$O/$SONAME" | cut -d' ' -f1)";
  if [ -n "$BT3_SOURCE_ID" ]; then echo "BT3 session source $BT3_SOURCE_ID"; fi; } > "$O/CORE-PROVENANCE.txt"
cat "$O/summary.txt"

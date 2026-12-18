#!/usr/bin/env bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# build_native_core.sh CONF OUTDIR [linux|windows|android]: a GBA game's native core (agb-native-r1) from its recorded inputs, every step in
# one place, so a standalone port (AZLE01 first, owner radio #988) or a shipped game rebuilds the same core from the same inputs.
# The recipe is the one the shipped natives were built with (~/nimbus-taiketsu/work/phase2-core-build.sh for BDBE70, the AZLE01 relift):
#   agb_discover (trace + entries + RAM copies, no pointer scan) -> accepted list (discovered records + the trace's RAM records, BIOS records
#   dropped) -> agb_native_recomp --pipeline-development (phase model 2) -> agb_native_split_tu -> compile the split units, the CPU runtime
#   (runtime/nimbus-cpu-agb/src, hidden) and runtime/nimbus-agb/core/agb_native_module.c -> one shared library exporting the core module.
# CONF is a bash file of plain assignments:
#   GAME=AZLE01  ROM=/path/rom.gba  ROM_SHA256=<64 hex>  TRACE="/path/cov_trace.txt [more ...]"  [ENTRIES=/path/entries.txt]  [RAM_COPIES="ROMADDR:RAMADDR:LEN:THUMB ..."]
#   [ACCEPTED=/path/accepted.txt: skip discovery and emit this list as it is]  [BLOCK_SIZE=64]  [CORE_VERSION=agb-native-r1]  [OPT=-O1]
#   [LZ77_IMAGES="ROMADDR:RAMADDR ...": BIOS LZ77 streams the game unpacks into RAM and runs; a RAM_COPIES source may then lie in RAM]
#   [RAM_SEED_CHECK=1: a copy variant is seeded only with trace entries whose recorded opcode matches it (two programs at one RAM address)]
#   (both unset: discovery runs exactly as before; ASOE78 taught them: its Tiny Chao Garden is an LZ77 program entered by SoftReset)
#   [LITERAL_ENTRIES=1: agb_discover --literal-entries: stored callbacks (odd ROM literals on a Thumb push-lr) seeded to a fixed point; unset: as before.
#    B8KE01 taught it: object-state functions reached only through pointers the code stores from literal pools]
#   [RULE_SEEDS="callbacks,tables,switches,lr-returns": agb_discover --rule-seeds: the TriBA recipe for code no branch reaches (stored callbacks,
#    Thumb function-pointer tables, compiler switch tables, ARM lr-call return sites), to a fixed point; unset: as before]
# TRACE may name several cov_trace files (e.g. one per mode): they are concatenated. Relative paths in CONF are relative to the CONF file. Runtime sources: NIMBUS_SOURCE_ROOT (default: the product checkout above this mirror).
# Output in OUTDIR: the core (linux libnimbus-agb-core-GAME.so, windows nimbus-agb-core-GAME.dll, android libnimbus-agb-core-GAME-arm64.so),
# accepted.txt, native.c, unsupported.json, SOURCE.txt (sha256 of every input, tool and output, the compiler). An unsupported record stops the
# build: nothing falls back to an interpreter. Discovery needs Python with Capstone 5.0.9 (PYTHON, default python3).
set -euo pipefail
(( $# >= 2 )) || { echo 'usage: build_native_core.sh CONF OUTDIR [linux|windows|android]' >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd); conf=$(realpath "$1"); O=$2; T=${3:-linux}; cd_conf=$(dirname "$conf")
GAME= ROM= ROM_SHA256= TRACE= ENTRIES= RAM_COPIES= LZ77_IMAGES= RAM_SEED_CHECK= LITERAL_ENTRIES= RULE_SEEDS= ACCEPTED= BLOCK_SIZE=64 CORE_VERSION=agb-native-r1 OPT=-O1
source "$conf"
abs() { [ -z "$1" ] && return 0; case $1 in /*) echo "$1";; *) echo "$cd_conf/$1";; esac; }
ROM=$(abs "$ROM"); TR=(); for t in $TRACE; do TR+=("$(abs "$t")"); done; ENTRIES=$(abs "$ENTRIES"); ACCEPTED=$(abs "$ACCEPTED")
[ -n "$GAME" ] && [ -s "$ROM" ] || { echo "CONF needs GAME and an existing ROM" >&2; exit 2; }
got=$(sha256sum "$ROM" | cut -d' ' -f1); [ "$got" = "$ROM_SHA256" ] || { echo "ROM sha256 $got is not the CONF's $ROM_SHA256" >&2; exit 1; }
S=${NIMBUS_SOURCE_ROOT:-$here/../../..}; S=$(realpath "$S"); PY=${PYTHON:-python3}
[ -d "$S/runtime/nimbus-cpu-agb/src" ] && [ -f "$S/runtime/nimbus-agb/core/agb_native_module.c" ] || { echo "no GBA runtime under $S (set NIMBUS_SOURCE_ROOT)" >&2; exit 2; }
case $T in
  linux)   CC=${CC:-clang-20}; LIB=libnimbus-agb-core-$GAME.so; LDF=(-shared) ;;
  windows) MW=${LLVM_MINGW:-$HOME/nimbus-toolchains/llvm-mingw-20250709-ucrt}; CC=$MW/bin/x86_64-w64-mingw32-clang; LIB=nimbus-agb-core-$GAME.dll
           LDF=(-shared -static -Wl,--no-insert-timestamp) ;;   # no build time in the PE header: the same inputs give the same DLL
  android) NDK=${ANDROID_NDK:-$HOME/nimbus-toolchains/android-ndk-r29}; CC=$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android33-clang
           LIB=libnimbus-agb-core-$GAME-arm64.so; LDF=(-shared -Wl,-z,max-page-size=16384) ;;
  *) echo "platform $T: linux|windows|android" >&2; exit 2 ;;
esac
command -v "$CC" > /dev/null || [ -x "$CC" ] || { echo "no compiler $CC for $T" >&2; exit 2; }
mkdir -p "$O"; O=$(realpath "$O"); W=$(mktemp -d "${TMPDIR:-/tmp}/agb-core-$GAME.XXXXXX"); trap 'rm -rf "$W"' EXIT
if [ -n "$ACCEPTED" ]; then cp "$ACCEPTED" "$O/accepted.txt"
else
  (( ${#TR[@]} )) || { echo "CONF needs TRACE (cov_trace output) or ACCEPTED" >&2; exit 2; }
  for t in "${TR[@]}"; do [ -s "$t" ] || { echo "no trace $t" >&2; exit 2; }; done; cat "${TR[@]}" > "$W/trace.txt"
  maps=(); for m in $RAM_COPIES; do maps+=(--ram-copy "$m"); done; for m in $LZ77_IMAGES; do maps+=(--lz77 "$m"); done; [ "$RAM_SEED_CHECK" = 1 ] && maps+=(--ram-seed-check); [ "$LITERAL_ENTRIES" = 1 ] && maps+=(--literal-entries); [ -n "$RULE_SEEDS" ] && maps+=(--rule-seeds "$RULE_SEEDS")
  ents=(); [ -n "$ENTRIES" ] && while read -r e _; do [ -n "$e" ] && [ "${e:0:1}" != "#" ] && ents+=(--entry "$e"); done < "$ENTRIES"
  "$PY" -I "$here/agb_discover.py" "$ROM" "$W/disc.cov" --audit "$W/disc.json" --trace "$W/trace.txt" --no-pointer-scan "${maps[@]}" "${ents[@]}" > "$W/discover.log"
  { echo "# $GAME accepted (build_native_core.sh: discovery + the trace's RAM records, no BIOS records)"
    awk '!/^#/ && substr($1,1,2) != "00" {print $1, $2, $3}' "$W/disc.cov" "$W/trace.txt" | LC_ALL=C sort -u; } > "$O/accepted.txt"
fi
python3 -I "$here/agb_native_recomp.py" "$O/accepted.txt" "$O/native.c" --unsupported "$O/unsupported.json" --game-id "$GAME" --rom "$ROM" \
  --block-size "$BLOCK_SIZE" --pipeline-development > "$W/recomp.log" || { echo "emit failed: $(head -c 400 "$O/unsupported.json")" >&2; exit 1; }
python3 -I "$here/agb_native_split_tu.py" "$O/native.c" "$W/split" > /dev/null
R=$S/runtime/nimbus-cpu-agb; CF=(-std=c11 "$OPT" -fPIC -fvisibility=hidden -w -I "$R/include" -ffile-prefix-map="$W"=. -ffile-prefix-map="$S"=.)
mkdir "$W/obj"; export CC W; export CFS="${CF[*]}"
sed "s|^|$W/split/|" "$W/split/MANIFEST.txt" | xargs -P"${JOBS:-$(nproc)}" -I{} sh -c '"$CC" $CFS -I "$W/split" -c "{}" -o "$W/obj/$(basename "{}" .c).o"'
for f in "$R"/src/*.c; do "$CC" "${CF[@]}" -c "$f" -o "$W/obj/rt_$(basename "$f" .c).o"; done   # the CPU helpers the generated code calls, hidden in the core
"$CC" "${CF[@]}" -DNIMBUS_AGB_CORE_GAME="\"$GAME\"" -DNIMBUS_AGB_CORE_VERSION="\"$CORE_VERSION\"" -c "$S/runtime/nimbus-agb/core/agb_native_module.c" -o "$W/obj/module.o"
"$CC" "${LDF[@]}" -o "$O/$LIB" $(ls "$W"/obj/*.o | LC_ALL=C sort)
{ echo "game $GAME core_version $CORE_VERSION platform $T opt $OPT block_size $BLOCK_SIZE"
  echo "compiler $("$CC" --version | head -1)"
  echo "records $(grep -vc '^#' "$O/accepted.txt")"
  cd "$here"; sha256sum agb_discover.py agb_native_recomp.py agb_native_split_tu.py build_native_core.sh
  cd "$S"; find runtime/nimbus-cpu-agb runtime/nimbus-agb/core -type f \( -name '*.c' -o -name '*.h' \) | LC_ALL=C sort | xargs sha256sum
  sha256sum "$conf" "$ROM" "${TR[@]}" ${ENTRIES:+"$ENTRIES"} "$O/accepted.txt" "$O/native.c" "$O/$LIB"; } > "$O/SOURCE.txt"
echo "built $O/$LIB ($T, $(grep -vc '^#' "$O/accepted.txt") records) $(sha256sum "$O/$LIB" | cut -c1-16)"

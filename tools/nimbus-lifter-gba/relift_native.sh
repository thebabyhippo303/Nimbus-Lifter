#!/usr/bin/env bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# relift_native.sh CONF HOST WORK [ROUNDS] [FRAMES] [-- HOST ARGS...]: the relift loop over build_native_core.sh (REIGAN 2.4; the AZLE01 relift
# relift-mini.sh made generic, BZME01 first). Each round builds the core from CONF, runs the native dev host headless on the CONF's scripts, and
# turns the stop "missing translation at ADDR" into a discovery entry (appended to the CONF's ENTRIES file); it ends on a run with no stop,
# a stop that is not a ROM translation (RAM code outside every RAM_COPIES line needs a copy line, a fault needs a person), or after ROUNDS.
# RAM code inside a RAM_COPIES line (e.g. an LZ77_IMAGES program) becomes an entry like ROM code.
#   CONF   build_native_core.sh conf; ENTRIES must name a file (created when missing). INPUT=script [INPUT2=script for a --link 2 run].
#   HOST   a dev nimbushost-agb-native (DEV_TOOLS=1). WORK: output folder (core/, run/, relift.log). FRAMES default 6000.
# The ARM/Thumb mode of a new entry is the one the stop line reports; a link stop line has none, so it is inferred from the code (ARM when at
# least 8 of 16 words carry the always condition), as relift-mini.sh did.
set -uo pipefail
(( $# >= 3 )) || { echo 'usage: relift_native.sh CONF HOST WORK [ROUNDS] [FRAMES] [-- HOST ARGS...]' >&2; exit 2; }
here=$(cd "$(dirname "$0")" && pwd); conf=$(realpath "$1"); host=$(realpath "$2"); W=$3; R=${4:-6}; F=${5:-6000}; shift $(( $# >= 5 ? 5 : $# ))
[ "${1:-}" = "--" ] && shift; extra=("$@")
cd_conf=$(dirname "$conf"); GAME= ROM= ENTRIES= INPUT= INPUT2= RAM_COPIES=; source "$conf"
abs() { [ -z "$1" ] && return 0; case $1 in /*) echo "$1";; *) echo "$cd_conf/$1";; esac; }
ROM=$(abs "$ROM"); ENTRIES=$(abs "$ENTRIES"); INPUT=$(abs "$INPUT"); INPUT2=$(abs "$INPUT2")
[ -n "$ENTRIES" ] && [ -n "$INPUT" ] || { echo "CONF needs ENTRIES and INPUT for a relift" >&2; exit 2; }
touch "$ENTRIES"; mkdir -p "$W"; W=$(realpath "$W")
mode_of() { python3 -I -c 'import sys; r=open(sys.argv[1],"rb").read(); o=int(sys.argv[2],16)&0x1ffffff; w=[int.from_bytes(r[o+i:o+i+4],"little") for i in range(0,64,4)]; print(0 if sum((x>>28)==0xE for x in w)>=8 else 1)' "$ROM" "$1"; }
for i in $(seq 1 "$R"); do
  if ! bash "$here/build_native_core.sh" "$conf" "$W/core" linux > "$W/build.log" 2>&1; then echo "round $i: build failed: $(tail -1 "$W/build.log")" | tee -a "$W/relift.log"; exit 1; fi
  core=$(ls "$W"/core/libnimbus-agb-core-*.so); rm -rf "$W/run"; mkdir -p "$W/run"
  args=(--rom "$ROM" --core "$core" --out "$W/run" --headless --input "$INPUT" --frames "$F"); [ -n "$INPUT2" ] && args+=(--link --input2 "$INPUT2")
  timeout 1800 "$host" "${args[@]}" "${extra[@]}" > "$W/run/out.txt" 2> "$W/run/err.txt"
  stop=$(grep -m1 "pair stopped\|machine stopped" "$W/run/err.txt")
  echo "round $i: $(grep -vc '^#' "$W/core/accepted.txt") records, core $(sha256sum "$core" | cut -c1-16); ${stop:-no stop in $F frames}" | tee -a "$W/relift.log"
  a=$(echo "$stop" | grep -o "missing translation at [0-9a-f]*" | head -1 | awk '{print $4}')
  [ -z "$a" ] && break
  t=$(echo "$stop" | grep -o "missing translation at $a (thumb [01])" | grep -o "[01])" | tr -d ')'); [ -z "$t" ] && t=$(mode_of "$a")
  case $a in 08*|09*|0a*|0b*|0c*|0d*) printf '%x\n' $(( 0x$a | t )) >> "$ENTRIES";;
    *) # RAM code: an entry when a RAM_COPIES line already maps that address (its bytes are known, e.g. inside an LZ77_IMAGES program);
       # otherwise the copy itself is missing and a person adds it (ASOE78 Tiny Chao Garden taught the first case).
       if python3 -I -c 'import sys; a=int(sys.argv[1],16); sys.exit(0 if any(int(d,16)<=a<int(d,16)+int(n,16) for _,d,n,_ in (c.split(":") for c in sys.argv[2].split())) else 1)' "$a" "$RAM_COPIES"; then
         printf '%x\n' $(( 0x$a | t )) >> "$ENTRIES"
       else echo "RAM code at $a (thumb $t): add its ROM -> RAM copy to RAM_COPIES" | tee -a "$W/relift.log"; break; fi;; esac
done

#!/usr/bin/env bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# Automatic relift loop (see seeds_from_log.py): boot -> NO_ENTRY traps -> seeds -> lift --seeds -> build -> boot ...
# usage: relift_loop.sh WORKDIR [MAX] [FIELDS] [extra boot args, e.g. --pad 300:0x8:2]
# every build reads ALL of runtime/nimbus-cpu-psp/determinism.flags (build_lifted.sh) and writes CORE-PROVENANCE.txt (split SOURCE.sha256, seed sha256, flags).
# env: GAME_ID (2.0: default ULUS10537; picks seeds/<GAME_ID>.tsv, lift.py --game-id and the core name libpsp_<game id lower case>.so),
#      SEEDS (default: this tool's seeds/<GAME_ID>.tsv), BOOT (host boot-psp.sh), CORE0 (first core; default: lift now),
#      LIFT_ARGS (2.0: lift.py input arguments as one string; default = Tag Team's ~/ttt-intake paths, required for any other GAME_ID)
set -uo pipefail
W=$1; MAX=${2:-6}; FIELDS=${3:-600}; shift; [ $# -gt 0 ] && shift; [ $# -gt 0 ] && shift
P=$(cd "$(dirname "$0")" && pwd)
GAME_ID=${GAME_ID:-ULUS10537}; GID_LC=$(echo "$GAME_ID" | tr 'A-Z' 'a-z'); export GAME_ID   # build_lifted.sh names the core from it
SEEDS=${SEEDS:-$P/seeds/$GAME_ID.tsv}; export NIMBUS_PSP_SEEDS=$SEEDS   # recorded in CORE-PROVENANCE.txt
export NIMBUS_PSP_INCLUDE=${NIMBUS_PSP_INCLUDE:-$(cd "${NIMBUS_SOURCE_ROOT:-$P/../../..}/runtime/nimbus-cpu-psp/include" && pwd)}   # build_lifted.sh requires it
BOOT=${BOOT:-$HOME/ttt-work/host/tree/host-n6/psp_tools/boot-psp.sh}
LIFTARGS=(--main "$HOME/ttt-intake/decrypted/EBOOT.decrypted.bin" --imports-tsv "$HOME/ttt-intake/decrypted/IMPORTS.tsv"
          --iso "$(ls $HOME/ttt-intake/iso/*.iso | head -1)" --overlays-tsv "$HOME/ttt-intake/decrypted/OVERLAYS.tsv")
if [ -n "${LIFT_ARGS:-}" ]; then read -ra LIFTARGS <<< "$LIFT_ARGS"; elif [ "$GAME_ID" != ULUS10537 ]; then echo "relift_loop.sh: GAME_ID $GAME_ID needs LIFT_ARGS (the default inputs are Tag Team's)" >&2; exit 2; fi
mkdir -p "$W"
build() { # $1 = iteration
  rm -rf "$W/lift-$1"
  python3 -I "$P/lift.py" "${LIFTARGS[@]}" --game-id "$GAME_ID" --out "$W/lift-$1" --tus 64 --seeds "$SEEDS" > "$W/lift-$1.out" 2>&1 || return 1
  "$P/build_lifted.sh" "$W/lift-$1/split" -O1 "$W/lift-$1/build-O1" && echo "$W/lift-$1/build-O1/libpsp_$GID_LC.so"
}
CORE=${CORE0:-$(build 0)} || { echo "initial lift/build failed"; exit 1; }
for it in $(seq 1 "$MAX"); do
  R=$W/boot-$it
  CORE=$CORE "$BOOT" "$R" "$FIELDS" "$@" > "$R.out" 2>&1
  grep -m1 "stop:" "$R/boot.log"
  python3 -I "$P/seeds_from_log.py" "$SEEDS" "$R/boot.log" || { echo "iteration $it: no new NO_ENTRY seeds: done"; break; }
  CORE=$(build "$it") || { echo "lift/build failed at iteration $it"; exit 1; }
done
echo "core: $CORE"; echo "seeds: $SEEDS"

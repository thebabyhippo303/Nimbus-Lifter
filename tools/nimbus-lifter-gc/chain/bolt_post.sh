#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# bolt_post.sh GAME CORE.so OUTDIR: steps 2-3 of bolt_game.sh / Sagas's bolt_replays.sh - everything after the LBR sampling, which needs no hardware LBR: perf2bolt on
# every OUTDIR/perf-N.data, merge-fdata, the jump-table check of the input (jt_boundary.py), llvm-bolt with the release flags, the jump-table check of the output.
# Output OUTDIR/GAME.so (+ perf-N.fdata, perf.fdata, bolt.log, jt-*.log, skip-jt.txt, perf2bolt-N.log, bolt_replays.log). The commands are those of the two scripts, character for
# character, without their laptop-only memory scopes (systemd-run MemoryMax 8G / 9G) and bench lock: it runs on the desk (BOLT_REMOTE=desk), which has 26 GB, in rrun's capped
# scope. Idempotent: an existing perf-N.fdata is kept.
set -uo pipefail
GAME=$1; CORE=$(readlink -f "$2"); OUT=$3; cd "$OUT" || exit 1
log(){ echo "[$(date +%T)] $*" | tee -a "$OUT/bolt_replays.log"; }
log "BOLT steps 2-3 on $(hostname) ($(llvm-bolt --version 2>&1 | head -n 1))"
for f in perf-*.data; do b=${f%.data}
  [ -s "$b.fdata" ] || perf2bolt -p "$f" -o "$b.fdata" --lite --strict=0 "$CORE" > "perf2bolt-${b#perf-}.log" 2>&1
  log "perf2bolt $b: $(grep -E 'samples' "perf2bolt-${b#perf-}.log" | head -1 | cut -c1-100)"
done
merge-fdata perf-*.fdata > perf.fdata 2> merge.log && log "merged $(ls perf-*.fdata | wc -l) profiles"
JT=${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}/tools/nimbus-bolt/jt_boundary.py
python3 -I "$JT" "$CORE" skip-jt.txt > jt-input.log 2>&1; rc=$?  # 3: an input entry already at padding (left out too)
[ $rc = 0 ] || [ $rc = 3 ] || { log "jump-table check of the input failed: $(tail -1 jt-input.log)"; exit 1; }
SKIP=(); [ -s skip-jt.txt ] && SKIP=("-skip-funcs=$(paste -sd, skip-jt.txt)")
log "jump tables (input): $(tail -1 jt-input.log | sed 's|^[^:]*: ||')${SKIP:+ - left out of BOLT: $(paste -sd' ' skip-jt.txt)}"
llvm-bolt "$CORE" -o $GAME.so -data=perf.fdata -reorder-blocks=ext-tsp \
  -reorder-functions=cdsort -split-functions -split-all-cold -split-eh -icf=1 -dyno-stats "${SKIP[@]}" > bolt.log 2>&1
log "BOLT core: $(ls -la $GAME.so 2>/dev/null | awk '{print $5}') bytes ($(grep -c BOLT-ERROR bolt.log) errors); $(grep -E 'skipped .* cold fragments|non-empty execution profile' bolt.log | tr '\n' ' ')"
[ -s $GAME.so ] || { log "no BOLT core written (bolt.log)"; exit 1; }
if ! python3 -I "$JT" $GAME.so --all > jt-output.log 2>&1; then
  mv $GAME.so $GAME.so.broken-jt; log "BOLT output has a BROKEN jump table: $(grep -m3 BROKEN jt-output.log | tr '\n' ' ')"; exit 1
fi
log "jump tables (output): $(tail -1 jt-output.log | sed 's|^[^:]*: ||')"

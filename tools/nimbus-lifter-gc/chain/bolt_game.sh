#!/bin/bash
# bolt_game.sh GAME CORE.so OUTDIR: kit/chain copy of Sagas's bolt_replays.sh for any game (recordings from
# games/GAME/replay/REFS, host / renderer / profile from its game.env and host.conf, output OUTDIR/GAME.so).
# Original header: BOLT a core without a player. Replays every gameplay recording (exact replays, uncapped)
# with LBR sampling of the CPU thread (the host's main thread), as bolt_play.sh does for real play, then perf2bolt per
# run, merge-fdata, and llvm-bolt with the release flags -> OUTDIR/GAME.so. The Arrival bench is left out of training
# so a BOLT A/B measured on Arrival is not fitted to it. Runs take the heavy lock one at a time.
# Why: BOLT skips functions that already have compiler-split .cold fragments (C15B bolt.log: "skipped 234 functions due
# to cold fragments"), and on Arrival those functions are 21% of the CPU thread, half of it inside the cold fragments.
# A core built without -fsplit-machine-functions lets BOLT lay them out from real branch samples.
# BOLT_REMOTE=desk: only the LBR sampling runs here (it needs this laptop's hardware); perf2bolt, merge-fdata, the jump-table checks and llvm-bolt run on the desk (kit/chain/bolt_remote.sh,
# bolt_post.sh: the same commands and flags, llvm-bolt 21.1.8 on both; proven equivalent 2026-10-31: same perf data -> identical code, data, symbols, 36 of 37 sections byte for byte; only the .note.bolt_info
# text differs). Default unchanged.
set -uo pipefail
GAME=$1; CORE=$(readlink -f "$2"); OUT=$(mkdir -p "$3" && cd "$3" && pwd)
N=$HOME/nimbus; export N; set -a; . $N/games/$GAME/game.env; set +a
[ -n "${HOSTBIN_OVERRIDE:-}" ] && export NIMBUS_HOST_BIN="$HOSTBIN_OVERRIDE" && echo "[bolt_game] host: $NIMBUS_HOST_BIN" >&2   # game.env sets NIMBUS_HOST_BIN: a candidate host (base cores need nimbus-host-ee.basefm or later) comes from HOSTBIN_OVERRIDE
PROF_ARGS=(); [ -f "$N/games/$GAME/host.conf" ] && PROF_ARGS=(--profile "$N/games/$GAME/host.conf")
LOCK=$HOME/nimbus/work/bench.lock; S=${TRAIN_GRAPHICS:-$RENDERER_LIVE}
log(){ echo "[$(date +%T)] $*" | tee -a "$OUT/bolt_replays.log"; }
host_under() {  # host_under PID: the newest sagas-host / nimbus-host process in PID's process tree
  ps -eo pid=,ppid=,comm= | awk -v r="$1" '{par[$1]=$2; c[$1]=$3} END{for(p in par){q=p; while(q!=""&&q!=0&&q!=1){if(q==r){if(c[p]=="sagas-host"||c[p]=="nimbus-host")if(p+0>best+0)best=p; break} q=par[q]}} if(best!="")print best}'
}
log "BOLT replays on $CORE"
# BOLT_FX=1: a second pass over the same recordings with every effect on (as train_replays.sh TRAIN_FX=1: out-fx
# renderer settings, HD texture pack, 16:9 cheat), so the layout covers both vanilla and effects play.
PASSES=vanilla; [ "${BOLT_FX:-0}" = 1 ] && PASSES="vanilla fx"
# The recordings come from the game's training manifest (TRAIN_RECORDINGS overrides); a listed file that is missing
# stops the run - a glob silently lost 9 of C17's 10 owner recordings when old dev builds moved to the vault (2026-10-26).
RECS=$N/games/$GAME/replay/REFS
mapfile -t RLIST < <(grep -v '^[[:space:]]*#' "$RECS" | awk -v d="$N/games/$GAME/recordings" 'NF{print d "/" $1 "/seg-001.nimrec"}')
[ ${#RLIST[@]} -gt 0 ] || { echo "no training recordings in $RECS"; exit 1; }
for R in "${RLIST[@]}"; do [ -f "$R" ] || { echo "training recording missing: $R (listed in $RECS)"; exit 1; }; done
i=0
for PASS in $PASSES; do
FXENV=(GC_TEX_PACK=none); [ "$PASS" = fx ] && FXENV=(SAGAS_PLAY_OUT="$HOST_DIR/out-fx" NIMBUS_REPLAY_SYNC=0)  # as train_replays.sh
for R in "${RLIST[@]}"; do
  i=$((i+1)); [ -s "$OUT/perf-$i.data" ] && { log "rec$i: already recorded"; continue; }
  python3 -I "$HOME/nimbus/MASTER-TOOL-MIRROR/tools/nimbus-bench/rec_closed.py" "$R" || { log "rec$i: skipped ($(basename "$(dirname "$R")") was not closed)"; continue; }
  [ -f "$OUT/perf-$i.hung" ] && { log "rec$i: hung before (GX watchdog) - skipped"; continue; }
  (
    exec 9>"$LOCK"; flock 9
    ( cd "$HOST_DIR" && env SAGAS_HUGETEXT=0 SAGAS_GX_SCALE=1 "${FXENV[@]}" SAGAS_MODULE="$CORE" \
        timeout 900 python3 play.py "bolt-rp-$i" 840 --uncapped --replay "$R" --graphics "$S" "${PROF_ARGS[@]}" > /dev/null 2>&1 ) &
    # the game process: the host under this replay's own process tree (by parent links, never by name alone: the
    # host may be sagas-host or nimbus-host, and the owner's own game may be running too)
    rp=$!; pid=""; for _ in $(seq 60); do pid=$(host_under "$rp") && [ -n "$pid" ] && break; sleep 0.5; done
    [ -n "$pid" ] || { echo "rec$i: game did not start"; exit 1; }
    sudo -n perf record -q -e cycles:u -c 2000000 -j any,u -t "$pid" -o "$OUT/perf-$i.data" > /dev/null 2>&1
    wait; sudo -n chown "$USER" "$OUT/perf-$i.data"
  )
  # a run in which the game's own GX watchdog fired sampled a stuck game: its samples are dropped (and the run is not
  # repeated on a resume). Seen in the all-effects pass: the 16:9 cheat makes DEV-SYNC replays diverge into a token wait.
  if grep -q -m1 'Graphics FIFO hang' "$HOST_DIR/out/bolt-rp-$i.log" 2>/dev/null; then
    rm -f "$OUT/perf-$i.data"; touch "$OUT/perf-$i.hung"; log "rec$i ($PASS) $(basename "$(dirname "$R")"): HUNG (game GX watchdog) - samples dropped"; continue
  fi
  log "rec$i ($PASS) $(basename "$(dirname "$R")"): $(du -h "$OUT/perf-$i.data" | cut -f1), $(grep -o 'RAM hash [0-9a-f]*' "$HOST_DIR/out/bolt-rp-$i.log" | tail -1)"
done
done
if [ "${BOLT_REMOTE:-}" = desk ]; then   # LBR sampling above needs this laptop's hardware; the rest (perf2bolt .. llvm-bolt .. jump-table checks) runs on the desk (26 GB, idle) and is pulled back
  log "BOLT steps 2-3 on the desk (BOLT_REMOTE=desk)"
  "${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}/tools/gamecube-kit/chain/bolt_remote.sh" "$GAME" "$CORE" "$OUT" > "$OUT/bolt_remote.log" 2>&1; rc=$?
  grep -E '^\[[0-9:]+\] ' "$OUT/bolt_remote.log" | sed 's/^/  [desk] /'
  [ $rc = 0 ] && [ -s "$OUT/$GAME.so" ] || { log "BOLT on the desk failed (exit $rc, bolt_remote.log)"; exit 1; }
  exit 0
fi
cd "$OUT" || exit 1
for f in perf-*.data; do b=${f%.data}
  [ -s "$b.fdata" ] || flock "$LOCK" systemd-run --user --scope -q -p MemoryMax=8G perf2bolt -p "$f" -o "$b.fdata" --lite --strict=0 "$CORE" > "perf2bolt-${b#perf-}.log" 2>&1
  log "perf2bolt $b: $(grep -E 'samples' "perf2bolt-${b#perf-}.log" | head -1 | cut -c1-100)"
done
merge-fdata perf-*.fdata > perf.fdata 2> merge.log && log "merged $(ls perf-*.fdata | wc -l) profiles"
# Jump tables at a hot/.cold boundary (2026-10-26, the frozen C17B crash in hy_80095318): llvm-bolt reads a hot-part
# jump-table entry that targets the first block of the adjacent compiler-split .cold as "one past the end" and leaves
# it pointing at padding. Functions at risk are left out of BOLT (-skip-funcs); the output is checked for a broken one.
JT=${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}/tools/nimbus-bolt/jt_boundary.py
python3 -I "$JT" "$CORE" skip-jt.txt > jt-input.log 2>&1; rc=$?  # 3: an input entry already at padding (left out too)
[ $rc = 0 ] || [ $rc = 3 ] || { log "jump-table check of the input failed: $(tail -1 jt-input.log)"; exit 1; }
SKIP=(); [ -s skip-jt.txt ] && SKIP=("-skip-funcs=$(paste -sd, skip-jt.txt)")
log "jump tables (input): $(tail -1 jt-input.log | sed 's|^[^:]*: ||')${SKIP:+ - left out of BOLT: $(paste -sd' ' skip-jt.txt)}"
flock "$LOCK" systemd-run --user --scope -q -p MemoryMax=9G llvm-bolt "$CORE" -o $GAME.so -data=perf.fdata -reorder-blocks=ext-tsp \
  -reorder-functions=cdsort -split-functions -split-all-cold -split-eh -icf=1 -dyno-stats "${SKIP[@]}" > bolt.log 2>&1
log "BOLT core: $(ls -la $GAME.so 2>/dev/null | awk '{print $5}') bytes ($(grep -c BOLT-ERROR bolt.log) errors); $(grep -E 'skipped .* cold fragments|non-empty execution profile' bolt.log | tr '\n' ' ')"
[ -s $GAME.so ] || { log "no BOLT core written (bolt.log)"; exit 1; }
if ! python3 -I "$JT" $GAME.so --all > jt-output.log 2>&1; then
  mv $GAME.so $GAME.so.broken-jt; log "BOLT output has a BROKEN jump table: $(grep -m3 BROKEN jt-output.log | tr '\n' ' ')"; exit 1
fi
log "jump tables (output): $(tail -1 jt-output.log | sed 's|^[^:]*: ||')"

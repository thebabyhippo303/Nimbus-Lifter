#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# name_game.sh ID: name a GameCube game's functions with existing reverse-engineering tools (dev-only; nothing
# here ships). Boundaries stay those of games/ID/map/symbols.txt (decomp-toolkit); the result is
#   games/ID/map/symbols-named.txt           the same symbols file with function names filled in
#   games/ID/map/symbols-named.sources.tsv   per function: name, sdk/game, confidence, score, tools, evidence
#   $NAMING_WORK/pairs/ID__PEER.pairs.tsv     function pairs with every peer game, with match scores
# Tools (no Dolphin or other GPL input): own-string names (kit/bin/strref_name.py), Ghidra 12.1.4
# headless with the GameCube loader: Function ID (fidb built from the reference game), BSim, Auto Version
# Tracking; the votes are merged by kit/bin/name_merge.py. See tools/nimbus-naming/README.md.
#
# env: REF_ID / REF_DOL / REF_SYMBOLS  named reference game (default: Sagas GZEE70 from the dbzsagas repo)
#      PEERS="GD7E70 ..."             peer games (default: every other games/* with orig/main.dol + map/symbols.txt)
#      REDO=1                          recompute the cached Ghidra results (bsim/vt/fid) for this game
# Run it again for a peer after this one: each game takes the other's names (round trips stop at the source tag).
set -euo pipefail
ID=${1:?usage: name_game.sh GAMEID}
. "${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}/tools/nimbus-naming/env.sh"
G=$HOME/nimbus/games; W=$NAMING_WORK; S=$NAMING_TOOLS/ghidra_scripts; KIT=${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}/tools/gamecube-kit/bin
REF_ID=${REF_ID:-GZEE70}
REF_DOL=${REF_DOL:-$HOME/agentlab/luna-01-disk/workspace/dbzsagas/private/orig/GZEE70/sys/main.dol}
REF_SYMBOLS=${REF_SYMBOLS:-$HOME/agentlab/luna-01-disk/workspace/dbzsagas/repo/config/GZEE70/symbols.txt}
[ -f $G/$ID/map/symbols.txt ] || { echo "no $G/$ID/map/symbols.txt (run decomp-toolkit first)"; exit 1; }
if [ -z "${PEERS+x}" ]; then
  PEERS=""; for d in $G/*/; do p=$(basename $d)
    [ "$p" != "$ID" ] && [ "$p" != "$REF_ID" ] && [ -f $d/orig/main.dol ] && [ -f $d/map/symbols.txt ] && PEERS="$PEERS $p"; done
fi
mkdir -p $W/{in,out,bsim,vt,fid,pairs,logs,merged}
cd $W
log(){ echo "[name_game $ID $(date +%H:%M:%S)] $*"; }
HL="nice -n 15 $GHIDRA/support/analyzeHeadless"
exec 9>$W/proj.lock; flock 9            # one Ghidra project; one run at a time

# 1. stage + import (Ghidra project programs are named GAME.dol; boundaries from the dtk symbols)
stage(){ local id=$1 dol=$2 sym=$3 mode=$4
  if ! cmp -s $dol in/$id.dol || ! cmp -s $sym in/$id.symbols.txt || [ ! -f in/$id.imported ]; then
    cp $dol in/$id.dol; cp $sym in/$id.symbols.txt
    python3 -c 'import re,sys
for l in open(sys.argv[1]):
    m=re.match(r"(\S+) = \.\S+:0x([0-9A-Fa-f]+); // type:function size:0x([0-9A-Fa-f]+)",l)
    if m: print(m.group(2).upper(), m.group(3).upper(), m.group(1))' in/$id.symbols.txt > in/$id.funcs
    log "import $id"
    $HL proj nimbus -import in/$id.dol -overwrite -noanalysis -loader-autoloadMaps false -scriptPath $S \
      -postScript ApplyDtkSymbols.java in/$id.symbols.txt $mode > logs/import-$id.log 2>&1
    grep -h 'ApplyDtkSymbols: ' logs/import-$id.log | sed 's/.*ApplyDtkSymbols: /  /; s/ (GhidraScript).*//'
    touch in/$id.imported; rm -f bsim/*$id*.tsv vt/*$id*.tsv out/$id.* ; [ $id = $REF_ID ] && rm -f fid/$REF_ID.fidb
  fi; return 0; }
stage $REF_ID $REF_DOL $REF_SYMBOLS names
stage $ID $G/$ID/orig/main.dol $G/$ID/map/symbols.txt neutral
for p in $PEERS; do stage $p $G/$p/orig/main.dol $G/$p/map/symbols.txt neutral; done
[ "${REDO:-0}" = 1 ] && rm -f bsim/${ID}__*.tsv vt/*__${ID}.vt.tsv out/$ID.fid.tsv

# 2. own diagnostic strings
log "strref";      python3 -I $KIT/strref_name.py in/$ID.dol in/$ID.symbols.txt out/$ID.strref.tsv

# 3. Function ID (fidb from the reference game's named functions)
if [ ! -f fid/$REF_ID.fidb ]; then log "build fidb $REF_ID"
  $HL proj nimbus -process $REF_ID.dol -noanalysis -readOnly -scriptPath $S -postScript BuildFid.java $W/fid/$REF_ID.fidb $REF_ID 1.0 > logs/fid-build.log 2>&1
  grep -h 'BuildFid: ' logs/fid-build.log | sed 's/.*BuildFid: /  /; s/ (GhidraScript).*//'; fi
if [ ! -f out/$ID.fid.tsv ]; then log "Function ID"
  $HL proj nimbus -process $ID.dol -noanalysis -readOnly -scriptPath $S -postScript ApplyFid.java $W/fid/$REF_ID.fidb $W/out/$ID.fid.tsv > logs/fid-$ID.log 2>&1
  grep -h 'ApplyFid: ' logs/fid-$ID.log | sed 's/.*ApplyFid: /  /; s/ (GhidraScript).*//'; fi

# 4. BSim: the target against the reference and every peer
need=""; for x in $REF_ID $PEERS; do [ -f bsim/${ID}__$x.bsim.tsv ] || need=1; done
if [ -n "$need" ]; then log "BSim vs $REF_ID $PEERS"
  $HL proj nimbus -process $ID.dol -noanalysis -readOnly -scriptPath $S -postScript BSimPairs.java $W/bsim medium_nosize \
    $ID.dol $REF_ID.dol $(for p in $PEERS; do echo $p.dol; done) > logs/bsim-$ID.log 2>&1
  grep -h 'BSimPairs: ' logs/bsim-$ID.log | sed 's/.*BSimPairs: /  /; s/ (GhidraScript).*//'; fi

# 5. Auto Version Tracking: reference -> target, peer -> target (scratch project copy: Auto VT marks up the target)
for x in $REF_ID $PEERS; do
  [ -f vt/${x}__$ID.vt.tsv ] && continue
  log "Version Tracking $x -> $ID"; P=$W/vt/proj-$x-$ID
  rm -rf $P; mkdir -p $P; cp -r proj/nimbus.rep proj/nimbus.gpr $P/; find $P -name '*.lock*' -delete
  $HL $P nimbus -process $ID.dol -noanalysis -scriptPath $S -postScript VTPairs.java $x.dol vt-$x-$ID $W/vt/${x}__$ID.vt.tsv > logs/vt-$x-$ID.log 2>&1
  grep -h 'VTPairs: wrote' logs/vt-$x-$ID.log | sed 's/.*VTPairs: /  /; s/ (GhidraScript).*//'; rm -rf $P
done
flock -u 9

# 6. merge the votes
args=()
for p in $PEERS; do
  src=$G/$p/map/symbols-named.sources.tsv; [ -f $src ] || src=$G/$p/map/symbols.txt
  args+=(--peer "$p:$src:$W/bsim/${ID}__$p.bsim.tsv:$W/vt/${p}__$ID.vt.tsv")
done
rep=$G/$ID/naming/naming-report.tsv
log "merge"
python3 -I $KIT/name_merge.py --id $ID --symbols in/$ID.symbols.txt --report $rep --fid out/$ID.fid.tsv \
  --strref out/$ID.strref.tsv --ref-id $REF_ID --ref-symbols in/$REF_ID.symbols.txt --ref-bsim bsim/${ID}__$REF_ID.bsim.tsv \
  --ref-vt vt/${REF_ID}__$ID.vt.tsv "${args[@]}" --out $G/$ID/map/symbols-named.txt \
  --sources $G/$ID/map/symbols-named.sources.tsv --pairs-dir $W/pairs --stats $W/merged/$ID.stats
log "wrote $G/$ID/map/symbols-named.txt + symbols-named.sources.tsv"

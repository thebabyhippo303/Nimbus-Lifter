#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# run_cf.sh GAME CG_TREE TREE_ROOT DGX_JSON: kit/chain stages C-F + the runtime for a game, from a stage-B (or cg12) tree:
# stage_c -> TREE_ROOT/c16g2, stage_d -> c17g-all2 / c18i / c18p / c18s, Direct GX mk_c18d / mk_c18e -> c18d7 / c18e1,
# stage_f -> c18f1 / c18h1 / c18i1 (its dl2 / dl3 runtime pieces into DGX_JSON's runtime_dir), yield_reach over c16g2,
# game_runtime -> runtime_dir (PLAN.json), then syntax_check.py: clang -fsyntax-only over every PLAN job with the C19 build's flags.
# Source transforms only; no build. TREE_ROOT's stage trees and runtime_dir must not exist yet.
set -euo pipefail
GAME=$1; CG=$(readlink -f "$2"); R=$(readlink -f "$3"); DGX=$(readlink -f "$4"); G=$HOME/nimbus/games/$GAME; K=${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}/tools/gamecube-kit/chain
RT=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["runtime_dir"])' "$DGX")
for t in c16g2 c17g-all2 c18i c18p c18s c18d7 c18e1 c18f1 c18h1 c18i1; do [ -e "$R/$t" ] && { echo "exists: $R/$t"; exit 1; }; done
[ -e "$RT" ] && { echo "exists: $RT"; exit 1; }
mkdir -p "$R"
echo "== stage C $(date +%T)"; nice -n 5 python3 $K/stage_c.py "$CG" "$R/c16g2" --config $G/chain.json --symbols $G/map/symbols.txt | tail -4
echo "== stage D $(date +%T)"; nice -n 5 python3 $K/stage_d.py "$R/c16g2" "$R" --symbols $G/map/symbols.txt | tail -3
echo "== stage E $(date +%T)"; NIMBUS_DGX_CONFIG=$DGX NGX_NATIVES=1 python3 $K/dgx/mk_c18d.py "$R/c18s" "$R/c18d7" | tail -1
NIMBUS_DGX_CONFIG=$DGX python3 $K/dgx/mk_c18e.py "$R/c18d7" "$R/c18e1" | tail -1
echo "== stage F $(date +%T)"; python3 $K/stage_f.py "$R/c18e1" "$R" --dgx "$DGX" | tail -3
echo "== runtime $(date +%T)"; mkdir -p "$RT"
python3 $K/yield_reach.py "$R/c16g2/funcs" $(python3 -c "import json,sys;print(' '.join(json.load(open(sys.argv[1]))['yield']))" "$DGX") --game $GAME > "$RT/dc_yield_reach.h"
python3 $K/game_runtime.py --game $GAME --dol "$(sed -n 's/^DOL="\(.*\)"/\1/p' $G/game.env)" --generated $G/tree/pf-dtk-20261029/generated \
  --tree "$R/c18i1" --chain $G/chain.json --out "$RT" | tail -2
echo "== syntax check of every job $(date +%T)"
# syntax_check.py runs each job as an argument list (through a shell the -D...="..." quotes would be lost)
L=$HOME/sagas-gpu-test/llvm-core-20261022
python3 $K/syntax_check.py "$RT/PLAN.json" --jobs 6 --cflags "-ivfsoverlay $L/c16-inline-overlay/overlay-c18p4-legacy-r2.yaml -I$R/c16g2/funcs -I$HOME/nimbus/renderer/base/native/sagas -DNIMBUS_FM_NAKED" | tail -12
echo "== done $(date +%T)"

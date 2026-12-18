#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# bolt_remote.sh GAME CORE.so OUTDIR: BOLT_REMOTE=desk. Copies CORE.so, OUTDIR/perf-*.data (recorded here: LBR sampling needs the laptop's hardware), bolt_post.sh and jt_boundary.py to
# the desk (rrun.py: the build machine's mirror, same absolute paths), runs bolt_post.sh there (perf2bolt, merge-fdata, jt check, llvm-bolt, jt check; the same llvm-bolt 21.1.8 as
# the laptop's) and pulls OUTDIR back with GAME.so and the logs. Exit status = the remote script's.
set -uo pipefail
GAME=$1; CORE=$(readlink -f "$2"); OUT=$(readlink -f "$3"); N=${NIMBUS_SOURCE_ROOT:-$HOME/nimbus}
M=${NIMBUS_TOOL_ROOT:-$N/MASTER-TOOL-MIRROR}
list=$(mktemp /tmp/bolt-remote-list.XXXXXX); trap 'rm -f "$list"' EXIT
post=tools/gamecube-kit/chain/bolt_post.sh
jump=tools/nimbus-bolt/jt_boundary.py
R=$(python3 -B "$M/bootstrap/snapshot.py" --destination "$N/work/bolt-remote/toolsets" \
  --mode-map "$M/catalog/gamecube-kit-files.json" "$post" "$jump") || exit 1
{ echo "$CORE"; [ -f "$OUT/bolt_replays.log" ] && echo "$OUT/bolt_replays.log"; ls "$OUT"/perf-*.data "$OUT"/perf-*.fdata 2> /dev/null; echo "$R/$post"; echo "$R/$jump"; } | python3 -I -c 'import json,sys; print(json.dumps([l.strip() for l in sys.stdin if l.strip()]))' > "$list"
NIMBUS_BUILD_HOST=${BOLT_REMOTE_HOST:-desk} "$M/MASTER-TOOL-MIRROR/tools/nimbus-remote/rrun.py" --sync-list "$list" --pull "$OUT" -- \
  env NIMBUS_TOOL_ROOT="$R" bash "$R/$post" "$GAME" "$CORE" "$OUT"

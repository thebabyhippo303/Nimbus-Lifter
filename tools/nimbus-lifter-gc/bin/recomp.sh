#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
set -euo pipefail
M=${NIMBUS_TOOL_ROOT:-$HOME/nimbus/MASTER-TOOL-MIRROR}
exec python3 -B "$M/tools/recomp/run_remote.py" "$@"

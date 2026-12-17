# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Product source and compiler source may be staged independently."""

import os
from pathlib import Path

PACKAGE_ROOT = Path(__file__).resolve().parent
# The package can be imported through either tools/recomp or the named backend.
TOOL_ROOT = PACKAGE_ROOT.parents[2] if PACKAGE_ROOT.parent.name == "nimbus-lifter-gc" else PACKAGE_ROOT.parents[1]
SOURCE_ROOT = Path(os.environ.get('NIMBUS_SOURCE_ROOT', TOOL_ROOT.parent)).expanduser().resolve()

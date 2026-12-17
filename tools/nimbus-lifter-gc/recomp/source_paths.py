# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Shared source-path classification for Nimbus inputs."""

from pathlib import Path


def source_suffix(path):
    """Return the normal pathlib suffix, treating a literal basename ``.c`` as C."""
    path = Path(path)
    return ".c" if path.name == ".c" else path.suffix

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Dispatch GameCube compiler commands with the selected compiler source pinned."""

import argparse
import json
import os
from pathlib import Path
import runpy
import subprocess
import sys

if __package__:
    from .workspace import SOURCE_ROOT
else:
    from workspace import SOURCE_ROOT


MIRROR = Path(__file__).resolve().parents[2]


def pin_compiler():
    modes = json.loads((MIRROR / 'catalog/gamecube-files.json').read_text(encoding='utf-8'))
    modes.update(json.loads((MIRROR / 'catalog/renderer-tools-files.json').read_text(encoding='utf-8')))
    sources = [path for path in modes if path.startswith(('tools/recomp/', 'tools/nimbus-recompile/',
                                                         'tools/license-sweep/', 'tools/nimbus-profiler/'))]
    snapshot = runpy.run_path(str(MIRROR / 'bootstrap/snapshot.py'))['snapshot']
    return snapshot(MIRROR, SOURCE_ROOT / 'work/recomp/toolsets', sources, modes)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sync', action='append', default=[], metavar='INPUT')
    parser.add_argument('--mem', default='20G', metavar='SIZE')
    parser.add_argument('command', nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.command[1:] if args.command[:1] == ['--'] else args.command
    tools = pin_compiler()
    inputs = [tools, SOURCE_ROOT / 'runtime/nimbus-cpu-r2', *args.sync]
    sync = [arg for path in inputs for arg in ('--sync', str(path))]
    env = dict(os.environ)
    env.setdefault('NIMBUS_BUILD_HOST', 'desk')
    result = subprocess.run([sys.executable, str(MIRROR / 'MASTER-TOOL-MIRROR/tools/nimbus-remote/rrun.py'),
                             *sync, '--mem', args.mem, '--', 'env',
                             f'PYTHONPATH={tools / "tools"}', f'NIMBUS_SOURCE_ROOT={SOURCE_ROOT}',
                             'python3', '-B', '-m', 'recomp', *(command or ['--help'])], env=env)
    return result.returncode


if __name__ == '__main__':
    sys.exit(main())

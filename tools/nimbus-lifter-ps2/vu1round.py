#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""One VU1 discovery round, taught by Naruto Ultimate Ninja 5 (Nimbus 2.2).

Why: make the documented Super DBZ entries / Infinite World cover method
repeatable without game paths, host flags, guessed labels, or deleted captures.
Does: capture, jump targets (trap pc / 8), entries, discover, cover, generate,
VU0 merge/generate, build, check, and a limited trap report; stops on failure.
Usage: python3 -I vu1round.py --config ROUND.json --dry-run [--from STEP]
Commands are argv templates, never shell programs. See vu1round.md. Live use
belongs on an authorized build machine, with game data outside the source tree.
"""
import argparse
from collections import Counter
import glob
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys


STEPS = ('capture', 'jump-targets', 'static-entries', 'discover', 'cover',
         'cover-entries', 'generate', 'vu0', 'build', 'check', 'summary')
PATHS = ('tree', 'work', 'lift', 'dump', 'cover_dump', 'chains', 'vu0_dump',
         'vu1_capture', 'vu0_capture', 'capture_log', 'check_log', 'check_report', 'pad')
LISTS = ('capture_globs', 'vu0_capture_globs', 'generator_flags', 'vu0_flags')
COMMANDS = ('capture_command', 'build_command', 'check_command')
JUMP = 'VU1 jump outside the compiled program'
# 2.4 (OPUS, SLPS25499): with --own-entries a JR leaves its program and the runtime re-dispatches at the target; an uncompiled
# target then traps in ps2_vu1.c with this text instead (same pc = target * 8). UN5's flags, so UN5-style rounds merged nothing.
JUMP_OWN = 'VU1 jump target not compiled (native core)'


def say(text):
    """Never display a line containing relay_key, including child output."""
    for line in str(text).splitlines():
        if 'relay_key' not in line:
            print(line, flush=True)


def lines(path):
    return [line for line in Path(path).read_text(encoding='utf-8', errors='replace').splitlines()
            if 'relay_key' not in line]


def strings(value, name):
    if not isinstance(value, list) or any(not isinstance(x, str) or not x for x in value):
        raise ValueError(name + ' must be an array of nonempty strings')
    return value


def settings(args):
    cfg = {}
    if args.config:
        if args.config == '-':
            cfg = json.load(sys.stdin)
        else:
            cfg = json.loads(Path(args.config).read_text(encoding='utf-8'))
    if not isinstance(cfg, dict):
        raise ValueError('config must be a JSON object')
    allowed = set(PATHS + LISTS + COMMANDS + ('frames', 'python', 'variables'))
    if set(cfg) - allowed:
        raise ValueError('unknown config keys: ' + ', '.join(sorted(set(cfg) - allowed)))
    cfg = dict(cfg)
    for name in PATHS + LISTS + COMMANDS + ('frames', 'python'):
        value = getattr(args, name)
        if value is not None:
            cfg[name] = value
    for name in PATHS + COMMANDS + ('frames',):
        if name not in cfg:
            raise ValueError('missing --' + name.replace('_', '-'))
    for name in PATHS:
        if not isinstance(cfg[name], str) or not cfg[name]:
            raise ValueError(name + ' must be a nonempty path')
    for name in ('tree', 'work'):
        cfg[name] = str(Path(cfg[name]).expanduser().resolve())
    for name in PATHS[2:]:
        path = Path(cfg[name]).expanduser()
        cfg[name] = str((path if path.is_absolute() else Path(cfg['work']) / path).resolve())
    if type(cfg['frames']) is not int or cfg['frames'] < 1:
        raise ValueError('frames must be a positive integer')
    for name in LISTS:
        cfg[name] = strings(cfg.get(name, []), name)
    for name in ('capture_globs', 'vu0_capture_globs'):
        cfg[name] = [str(Path(p).expanduser() if Path(p).expanduser().is_absolute()
                         else Path(cfg['work']) / Path(p).expanduser()) for p in cfg[name]]
    for name in ('generator_flags', 'vu0_flags'):
        managed = ('--dump', '--out', '--discover', '--vu0')
        if any(flag.split('=', 1)[0] in managed for flag in cfg[name]):
            raise ValueError(name + ': --dump / --out / --discover / --vu0 are managed by vu1round')
    cfg['python'] = cfg.get('python', sys.executable)
    if not isinstance(cfg['python'], str) or not cfg['python']:
        raise ValueError('python must name one executable')
    variables = cfg.get('variables', {})
    if not isinstance(variables, dict):
        raise ValueError('variables must be a JSON object of strings')
    variables = dict(variables)
    for item in args.var:
        key, sep, value = item.partition('=')
        if not sep:
            raise ValueError('--var needs NAME=VALUE')
        variables[key] = value
    for key, value in variables.items():
        if not re.fullmatch(r'[A-Za-z][A-Za-z0-9_]*', key) or key in allowed:
            raise ValueError('invalid or reserved variable: ' + key)
        if not isinstance(value, str):
            raise ValueError('variable values must be strings: ' + key)
    context = {name: str(cfg[name]) for name in PATHS + ('frames',)}
    context.update(variables)
    for name in COMMANDS:
        argv = shlex.split(cfg[name]) if isinstance(cfg[name], str) else cfg[name]
        strings(argv, name)
        if not argv:
            raise ValueError(name + ' must not be empty')
        try:
            cfg[name] = [arg.format_map(context) for arg in argv]
        except (KeyError, ValueError, AttributeError, IndexError) as exc:
            raise ValueError(name + ': invalid template: ' + str(exc)) from exc
    # mkstatic.py removes its destination. Never let it remove an input or work root.
    cover = Path(cfg['cover_dump'])
    for name in PATHS:
        if name == 'cover_dump':
            continue
        other = Path(cfg[name])
        if cover == other or cover in other.parents:
            raise ValueError('cover_dump must not contain or equal ' + name)
    if Path(cfg['dump']) in cover.parents or Path(cfg['lift']) in cover.parents:
        raise ValueError('cover_dump must be separate from dump and lift')
    return cfg


def captures(cfg, vu0=False, dry=False):
    """Expand after capture, always including the current capture, deterministically."""
    current = cfg['vu0_capture' if vu0 else 'vu1_capture']
    result = [current]
    for pattern in cfg['vu0_capture_globs' if vu0 else 'capture_globs']:
        matches = sorted(p for p in glob.glob(pattern) if Path(p).is_dir())
        result.extend(matches if matches else ([pattern] if dry else []))
    return list(dict.fromkeys(result))


def jump_targets(log_lines):
    targets = set()
    for line in log_lines:
        if 'relay_key' in line or (JUMP not in line and JUMP_OWN not in line):
            continue
        match = re.search(r'\bpc=0x([0-9a-fA-F]+)\b', line)
        if not match:
            raise ValueError('jump-outside trap has no hexadecimal pc')
        pc = int(match[1], 16)
        if pc % 8 or pc >= 16384:
            raise ValueError('jump-outside pc must be aligned and inside 16 KB VU1 memory')
        targets.add(pc // 8)
    return targets


def merge_targets(log, output):
    old = set()
    path = Path(output)
    if path.exists():
        old = {int(token, 16) for token in path.read_text(encoding='utf-8').split()}
        if any(target < 0 or target >= 2048 for target in old):
            raise ValueError('existing extra_starts.txt has an out-of-range target')
    new = jump_targets(lines(log))
    path.write_text(''.join(f'{pc:x}\n' for pc in sorted(old | new)), encoding='utf-8')
    say(f'extra_starts: {len(old | new)} targets, {len(new - old)} added (trap pc / 8)')


def merge_entries(source, dest):
    output = Path(dest)
    existing = [s.strip() for s in lines(output) if s.strip()]
    seen = set(existing)
    for line in lines(source):
        line = line.strip()
        if line and line not in seen:
            existing.append(line)
            seen.add(line)
    output.write_text(''.join(line + '\n' for line in existing), encoding='utf-8')
    say(f'cover entries: {len(existing)} unique lines')


def merge_vu0(folders, output):
    """Only listed 4 KB VU0 images; refuse conflicting images rather than overwrite."""
    output = Path(output)
    programs, images = set(), {}
    if (output / 'programs.txt').is_file():
        folders = [str(output)] + folders
    for folder in dict.fromkeys(folders):
        for line in lines(Path(folder) / 'programs.txt'):
            if not line.strip():
                continue
            fields = line.split()
            if len(fields) != 2 or not re.fullmatch(r'[0-9a-fA-F]+', fields[0]):
                raise ValueError('invalid VU0 programs.txt line')
            key, start = fields[0], int(fields[1], 16)
            if not 0 <= start < 512:
                raise ValueError('VU0 start must be inside 4 KB micro memory')
            image = Path(folder) / (key + '.imem')
            data = image.read_bytes()
            if len(data) != 4096:
                raise ValueError('VU0 image must be 4096 bytes: ' + str(image))
            if key in images and images[key][1] != data:
                raise ValueError('conflicting VU0 image: ' + key)
            dest = output / (key + '.imem')
            if dest.exists() and dest.read_bytes() != data:
                raise ValueError('conflicting existing VU0 image: ' + str(dest))
            images[key] = (image, data)
            programs.add(f'{key} {start:03x}')
    output.mkdir(parents=True, exist_ok=True)
    for key, (image, _) in images.items():
        dest = output / (key + '.imem')
        if not dest.exists():
            shutil.copyfile(image, dest)
    (output / 'programs.txt').write_text(''.join(s + '\n' for s in sorted(programs)), encoding='utf-8')
    say(f'VU0 merge: {len(programs)} programs, {len(images)} images')


def command(argv, cfg, dry, env=None):
    prefix = ['env'] + [key + '=' + value for key, value in sorted((env or {}).items())] if env else []
    say('$ ' + shlex.join(prefix + argv))
    if dry:
        return
    import os
    with subprocess.Popen(argv, cwd=cfg['work'], env=dict(os.environ, **(env or {})),
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          text=True, encoding='utf-8', errors='replace') as proc:
        for line in proc.stdout:
            say(line.rstrip('\n'))
        rc = proc.wait()
    if rc:
        raise subprocess.CalledProcessError(rc, argv)


def summary(cfg):
    for name in ('capture_log', 'check_log'):
        traps = [re.sub(r't=[0-9.]+s\s*', '', line) for line in lines(cfg[name]) if 'LOUD TRAP' in line]
        say(f'{name}: {len(traps)} printed LOUD TRAP lines (may be rate-limited)')
        for trap, count in Counter(traps).most_common(6):
            say(f'  {count} {trap}')
    totals = [line for line in lines(cfg['check_report']) if 'total traps' in line.lower()]
    say('\n'.join(totals) if totals else 'NO total traps line in check_report; a quiet log proves no trap total.')
    say('NOT VERIFIED: this report does not verify pictures, exactness, coverage, or a launcher workflow.')


def run(cfg, start='capture', dry=False):
    todo = STEPS[STEPS.index(start):]
    say(('DRY RUN: no commands executed; no files created or changed.' if dry else 'LIVE ROUND')
        + '\ncwd: ' + cfg['work'])
    if dry:
        say('Unmatched capture globs below are literal previews; live expansion happens after capture.')
    else:
        tree = Path(cfg['tree'])
        for name in PATHS[1:]:
            path = Path(cfg[name])
            if path == tree or tree in path.parents:
                raise ValueError('live work / game paths must be outside tree: ' + name)
        for pattern in cfg['capture_globs'] + cfg['vu0_capture_globs']:
            path = Path(pattern).resolve()
            if path == tree or tree in path.parents:
                raise ValueError('live capture glob must be outside tree')
        if 'cover' in todo and Path(cfg['cover_dump']).exists():
            raise ValueError('cover_dump exists; choose a fresh destination (mkstatic.py deletes it)')
        if 'capture' in todo and any(Path(cfg[name]).exists() for name in ('vu1_capture', 'vu0_capture')):
            raise ValueError('current capture folders exist; choose fresh folders or --from a later step')
    python = [cfg['python'], '-I']
    root = Path(os.environ.get('NIMBUS_TOOL_ROOT', Path(cfg['tree']) / 'MASTER-TOOL-MIRROR'))
    tools = root / 'tools' / 'ps2recomp'
    def tool(name, args):
        command(python + [str(tools / name)] + args, cfg, dry)
    for step in todo:
        say('[' + step + ']')
        if step == 'capture':
            say('mkdir (new only): ' + shlex.join([cfg['vu1_capture'], cfg['vu0_capture']]))
            if not dry:
                for name in ('vu1_capture', 'vu0_capture'):
                    Path(cfg[name]).mkdir(parents=True, exist_ok=False)
            command(cfg['capture_command'], cfg, dry, {
                'NIMBUS_PS2_VU1_AOT_DUMP': cfg['vu1_capture'],
                'NIMBUS_PS2_VU0_AOT_DUMP': cfg['vu0_capture']})
        elif step == 'jump-targets':
            say('merge jump-outside trap pc / 8 only: ' + cfg['capture_log']
                + ' -> ' + str(Path(cfg['dump']) / 'extra_starts.txt'))
            if not dry:
                merge_targets(cfg['capture_log'], Path(cfg['dump']) / 'extra_starts.txt')
        elif step == 'static-entries':
            tool('mkstatic_entries.py', [cfg['chains'], cfg['dump']] + captures(cfg, dry=dry))
        elif step == 'discover':
            args = cfg['generator_flags'] + ['--dump', cfg['dump']]
            for folder in captures(cfg, dry=dry):
                args += ['--discover', folder]
            tool('vu1native.py', args + ['--out', cfg['lift']])
        elif step == 'cover':
            tool('mkstatic.py', [cfg['chains'], cfg['dump'], cfg['cover_dump'],
                                 str(Path(cfg['lift']) / 'vu1_native.c')])
        elif step == 'cover-entries':
            source = Path(cfg['dump']) / 'static_programs.txt'
            dest = Path(cfg['cover_dump']) / 'static_programs.txt'
            say('append unique static entries: ' + str(source) + ' -> ' + str(dest))
            if not dry:
                merge_entries(source, dest)
        elif step == 'generate':
            tool('vu1native.py', cfg['generator_flags'] + ['--dump', cfg['cover_dump'], '--out', cfg['lift']])
        elif step == 'vu0':
            say('merge VU0 captures: ' + shlex.join(captures(cfg, vu0=True, dry=dry)) + ' -> ' + cfg['vu0_dump'])
            if not dry:
                merge_vu0(captures(cfg, vu0=True), cfg['vu0_dump'])
            tool('vu1native.py', cfg['vu0_flags'] + ['--vu0', '--dump', cfg['vu0_dump'], '--out', cfg['lift']])
        elif step in ('build', 'check'):
            command(cfg[step + '_command'], cfg, dry)
        elif step == 'summary':
            say('summarize (rate-limited trap lines + report total): '
                + shlex.join([cfg['capture_log'], cfg['check_log'], cfg['check_report']]))
            if not dry:
                summary(cfg)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--config', help='JSON config file, or - for stdin; CLI values override it')
    for name in PATHS:
        ap.add_argument('--' + name.replace('_', '-'), help='path; relative paths use --work (tree/work use cwd)')
    for name in LISTS:
        flag = {'capture_globs': '--capture-glob', 'vu0_capture_globs': '--vu0-capture-glob',
                'generator_flags': '--generator-flag', 'vu0_flags': '--vu0-flag'}[name]
        ap.add_argument(flag, dest=name, action='append', help='repeatable; use = for a value beginning with --')
    for name in COMMANDS:
        ap.add_argument('--' + name.replace('_', '-'), help='quoted argv template (no shell); JSON arrays in config also accepted')
    ap.add_argument('--frames', type=int)
    ap.add_argument('--python', help='Python executable for existing generators')
    ap.add_argument('--var', action='append', default=[], metavar='NAME=VALUE', help='extra command-template variable')
    ap.add_argument('--dry-run', action='store_true', help='print all remaining steps; execute/write nothing')
    ap.add_argument('--from', dest='start', choices=STEPS, default='capture', help='first step to execute (inclusive)')
    args = ap.parse_args(argv)
    try:
        cfg = settings(args)
    except (ValueError, OSError, TypeError) as exc:
        ap.error(str(exc))
    try:
        run(cfg, args.start, args.dry_run)
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        say('vu1round.py: stopped: ' + str(exc))
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())

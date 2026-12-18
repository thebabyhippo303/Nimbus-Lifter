#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Find the first differing VU1 pair snapshot (Nimbus 2.2, taught by UN5).

Why: UN5's hair bug needed pair-by-pair evidence, not only end-state differences.
Does: snapshot vu1diff.c at run time, instrument private copies by patterns,
build like vu1diff-tree.sh, trace one 1-based record run, align PCs and compare
q/p, vi1..15 and vf1..31.xyzw as exact hex bits. Never edits input sources.
Usage: python3 -I vu1pairtrace.py --tree TREE --lift LIFT --record RECORD
       --run-index 16 --program vu1n_NAME.c --dry-run
Offline: python3 -I vu1pairtrace.py --analyze TRACE.txt
Live mode builds/runs; use only on an authorized build machine, not this laptop.
"""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
import tempfile


REGISTERS = ('q', 'p') + tuple(f'vi{k}' for k in range(1, 16)) + tuple(
    f'vf{k}.{lane}' for k in range(1, 32) for lane in 'xyzw')


def clean_lines(text):
    return [line for line in text.splitlines() if 'relay_key' not in line]


def say(text):
    for line in clean_lines(str(text)):
        print(line, flush=True)


def mask_c(source):
    """Keep offsets/braces in code while masking comments and quoted literals."""
    pattern = r'/\*[\s\S]*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\''
    return re.sub(pattern, lambda m: ''.join('\n' if c == '\n' else ' ' for c in m[0]), source)


def unique(pattern, text, label):
    matches = list(re.finditer(pattern, text, re.MULTILINE))
    if len(matches) != 1:
        raise ValueError(f'cannot instrument {label}: expected one pattern match, found {len(matches)}; input sources unchanged')
    return matches[0]


def function_bounds(masked, signature, label):
    match = unique(signature, masked, label)
    depth = 1
    for pos in range(match.end(), len(masked)):
        if masked[pos] == '{':
            depth += 1
        elif masked[pos] == '}':
            depth -= 1
            if depth == 0:
                return match.start(), match.end(), pos
    raise ValueError('cannot instrument ' + label + ': unmatched function brace; input sources unchanged')


def trace_block(side, pc, q, p, vi, vf):
    return (
        'if (g_trace) {\n'
        f'  fprintf(stderr, "VPT {side} pc=%03x q=%08x p=%08x", (unsigned)({pc}), (unsigned)({q}), (unsigned)({p}));\n'
        '  for (int nimbus_k = 1; nimbus_k < 16; nimbus_k++)\n'
        f'    fprintf(stderr, " vi%d=%04x", nimbus_k, (unsigned)({vi}));\n'
        '  for (int nimbus_k = 1; nimbus_k < 32; nimbus_k++)\n'
        '    for (int nimbus_l = 0; nimbus_l < 4; nimbus_l++)\n'
        f'      fprintf(stderr, " vf%d.%c=%08x", nimbus_k, "xyzw"[nimbus_l], (unsigned)({vf}));\n'
        "  fputc('\\n', stderr);\n"
        '}\n')


def instrument_diff(source):
    """Patch an immutable snapshot, never a path; refuse changed/ambiguous shapes."""
    masked = mask_c(source)
    if re.search(r'\bg_trace(?:_run)?\b', masked):
        raise ValueError('cannot instrument vu1diff.c: trace symbols already present; input sources unchanged')
    interp = function_bounds(masked, r'\bstatic\s+void\s+run_interp\s*\([^;{}]*\)\s*\{', 'run_interp definition')
    main = function_bounds(masked, r'\bint\s+main\s*\([^;{}]*\)\s*\{', 'main definition')
    loop = unique(r'\bfor\s*\(\s*uint64_t\s+steps\s*=\s*0\s*;\s*steps\s*<\s*[0-9]+\s*;\s*steps\s*\+\+\s*\)\s*\{',
                  masked[interp[1]:interp[2]], 'run_interp pair loop')
    body = masked[main[1]:main[2]]
    increment = unique(r'\b(?:runs\s*\+\+|\+\+\s*runs)\s*;', body, 'main run increment')
    abort = unique(r'\bif\s*\(\s*bad\s*>\s*(?P<limit>[0-9]+)\s*&&\s*!g_jrt\s*\)\s*break\s*;',
                   body, 'native-trap early-break guard')
    init = r"""
  { const char* e = getenv("TR"); char* end = NULL;
    g_trace_run = e ? strtol(e, &end, 10) : 0;
    if (!e || !*e || !end || *end || g_trace_run < 1) {
      fprintf(stderr, "vu1pairtrace: TR must be a positive 1-based record run index\n"); return 2;
    }
  }
"""
    model = trace_block('I', 'pc', 'v->r.q', 'v->r.p', 'v->r.vi[nimbus_k]', 'v->r.vf[nimbus_k].u32[nimbus_l]')
    replacements = [
        (interp[0], interp[0], 'int g_trace = 0;\nstatic long g_trace_run = 0;\n'),
        (interp[1] + loop.end(), interp[1] + loop.end(), '\n' + model),
        (main[1], main[1], init),
        (main[1] + increment.end(), main[1] + increment.end(), '\n    g_trace = (runs == g_trace_run);'),
        (main[1] + abort.start(), main[1] + abort.end(),
         'if (bad > ' + abort['limit'] + ' && !g_jrt && runs >= g_trace_run) break;'),
    ]
    for start, end, replacement in sorted(replacements, reverse=True):
        source = source[:start] + replacement + source[end:]
    return '#include <stdio.h>\n#include <stdlib.h>\n' + source


def instrument_native(source):
    if re.search(r'\bg_trace\b', mask_c(source)):
        raise ValueError('cannot instrument native program: trace symbol already present')
    if re.search(r'#\s*pragma\s+push_macro\s*\(\s*"VN_ENTER"', source):
        raise ValueError('cannot trace selective fast locals: use a full-local reference program; input sources unchanged')
    unique(r'^\s*#\s*include\s+"vu1_native_common\.h"', source, 'native common include')
    if not re.search(r'\bVN_ENTER\s*\(\s*\)\s*;', mask_c(source)):
        raise ValueError('cannot instrument native program: VN_ENTER pattern not found')
    starts = list(re.finditer(r'^[ \t]*/\*\s+[0-9a-fA-F]{3}:', source, re.MULTILINE))
    pairs = list(re.finditer(r'^(?P<indent>[ \t]*)/\* (?P<pc>[0-9a-fA-F]{3}): [0-9a-fA-F]{16}[^\n]*\*/', source, re.MULTILINE))
    if not pairs or len(pairs) != len(starts):
        raise ValueError('cannot instrument native pair comments: expected /* XXX: 16-hex-word ... */ markers; input sources unchanged')
    for match in reversed(pairs):
        pc = int(match['pc'], 16)
        if pc >= 2048:
            raise ValueError('native pair comment PC is outside VU1 micro memory')
        block = trace_block('N', '0x' + match['pc'], 'vn_f2bits(q)', 'vn_f2bits(p)',
                            'vi[nimbus_k]', 'vn_f2bits(vf[nimbus_k][nimbus_l])')
        block = ''.join(match['indent'] + line + '\n' for line in block.splitlines())
        source = source[:match.start()] + block + source[match.start():]
    return '#include <stdio.h>\nextern int g_trace;\n' + source, len(pairs)


def parse_trace(text):
    streams = {'I': [], 'N': []}
    for line in clean_lines(text):
        if not line.startswith('VPT '):
            continue
        match = re.fullmatch(r'VPT ([IN]) pc=([0-9a-fA-F]{1,3}) (.+)', line)
        if not match or int(match[2], 16) >= 2048:
            raise ValueError('malformed VPT row or PC outside VU1 micro memory')
        registers = {}
        for token in match[3].split():
            key, sep, value = token.partition('=')
            if not sep or key not in REGISTERS or key in registers or not re.fullmatch(r'[0-9a-fA-F]{1,8}', value):
                raise ValueError('malformed, unknown or duplicate trace register')
            registers[key] = int(value, 16)
            if key.startswith('vi') and registers[key] > 65535:
                raise ValueError('trace integer register is outside 16 bits')
        if set(registers) != set(REGISTERS):
            raise ValueError('incomplete trace row: need q/p, vi1..15, vf1..31.xyzw')
        streams[match[1]].append({'pc': int(match[2], 16), 'registers': registers})
    if not streams['I'] or not streams['N']:
        raise ValueError('need both model and native trace rows; selected run/program may not have executed')
    return streams['I'], streams['N']


def first_difference(model, native, lookahead=64):
    """Earliest common prefix PC; then preserve visits and stop at first mismatch."""
    if not model or not native:
        raise ValueError('cannot align an empty trace')
    candidates = [(i + j, max(i, j), i, j)
                  for i in range(min(len(model), lookahead))
                  for j in range(min(len(native), lookahead)) if model[i]['pc'] == native[j]['pc']]
    if not candidates:
        raise ValueError('no common PC within alignment lookahead; check the selected program/run')
    _, _, mi, ni = min(candidates)
    result = {'model_offset': mi, 'native_offset': ni, 'pairs_compared': 0}
    i, j = mi, ni
    while i < len(model) and j < len(native):
        a, b = model[i], native[j]
        if a['pc'] != b['pc']:
            result.update(kind='control-flow', model_pc=a['pc'], native_pc=b['pc'])
            break
        differences = [(key, a['registers'][key], b['registers'][key]) for key in REGISTERS
                       if a['registers'][key] != b['registers'][key]]
        result['pairs_compared'] += 1
        if differences:
            result.update(kind='registers', pc=a['pc'], differences=differences)
            break
        i += 1
        j += 1
    else:
        result['kind'] = 'equal' if i == len(model) and j == len(native) else 'length'
    result.update(model_index=i, native_index=j,
                  previous_model=[row['pc'] for row in model[max(0, i - 6):i]],
                  previous_native=[row['pc'] for row in native[max(0, j - 6):j]])
    return result


def render_difference(result):
    kind = result['kind']
    output = [f'Alignment skipped prefixes: model {result["model_offset"]}, native {result["native_offset"]}.']
    if kind == 'registers':
        output.append(f'First differing aligned pair: pc={result["pc"]:03x}, model[{result["model_index"]}], native[{result["native_index"]}] (indices zero-based).')
        output += [f'  {name}: model={a:08x} native={b:08x}' for name, a, b in result['differences']]
    elif kind == 'control-flow':
        output.append(f'First control-flow divergence: model pc={result["model_pc"]:03x}, native pc={result["native_pc"]:03x}.')
    elif kind == 'length':
        output.append('Trace length differs after the common prefix; incomplete coverage, not an equal trace.')
    else:
        output.append(f'No register differences in {result["pairs_compared"]} aligned pair snapshots.')
    for side in ('model', 'native'):
        history = ' '.join(f'{pc:03x}' for pc in result['previous_' + side]) or '(none)'
        output.append('Previous 6 PCs (' + side + '): ' + history)
    if result['model_offset'] or result['native_offset']:
        output.append('Unaligned prefixes were skipped; this is a partial comparison.')
    output.append('NOT VERIFIED: diagnostic snapshots alone do not prove VU1 exactness, game pictures or launcher behavior.')
    return '\n'.join(output)


def analyze(text):
    model, native = parse_trace(text)
    result = first_difference(model, native)
    rc = 0 if result['kind'] == 'equal' and not (result['model_offset'] or result['native_offset']) else 1
    return render_difference(result), rc


def snapshot(path):
    before = path.stat()
    data = path.read_bytes()
    after = path.stat()
    if (before.st_ino, before.st_size, before.st_mtime_ns) != (after.st_ino, after.st_size, after.st_mtime_ns):
        raise ValueError('source changed while reading; retry with a stable snapshot: ' + str(path))
    return data


def prepare(args):
    tree, lift = Path(args.tree).expanduser().resolve(), Path(args.lift).expanduser().resolve()
    original = snapshot(tree / 'MASTER-TOOL-MIRROR/tools/ps2recomp/vu1diff.c')
    patched = instrument_diff(original.decode('utf-8'))
    flags = shlex.split(snapshot(tree / 'runtime/nimbus-cpu-ps2/determinism.flags').decode('utf-8'))
    if not flags:
        raise ValueError('empty determinism.flags; refusing a build without it')
    program = lift / args.program
    native_text, pair_count = None, None
    if lift.is_dir():
        programs = sorted(lift.glob('vu1n_*.c'))
        files = [lift / 'vu1_native.c'] + programs + sorted(lift.glob('*.h'))
        if program not in programs or not all(path.is_file() and not path.is_symlink() for path in files):
            raise ValueError('lift needs regular vu1_native.c, selected vu1n_*.c, program files and headers')
        native_text, pair_count = instrument_native(snapshot(program).decode('utf-8'))
    elif args.dry_run:
        programs = [program, lift / 'vu1n_<each-other>.c']
        files = []
    else:
        raise ValueError('lift folder not found')
    record = Path(args.record).expanduser().resolve()
    parent = Path(args.temp_parent).expanduser().resolve() if args.temp_parent else Path(tempfile.gettempdir()).resolve()
    if not args.dry_run:
        for name, path in (('lift', lift), ('record', record), ('temp parent', parent)):
            if path == tree or tree in path.parents:
                raise ValueError(name + ' must be outside the source tree for live use')
        if not record.is_file() or not parent.is_dir():
            raise ValueError('live use requires an existing record and temp parent')
    return dict(tree=tree, lift=lift, record=record, parent=parent, programs=programs, files=files,
                patched=patched, native_text=native_text, pair_count=pair_count, flags=flags,
                source_hash=hashlib.sha256(original).hexdigest())


def build_commands(plan, folder, cc):
    includes = [plan['tree'] / 'runtime/nimbus-cpu-ps2/include', plan['tree'] / 'runtime/nimbus-cpu-ps2/src',
                plan['tree'] / 'runtime/nimbus-ps2-hle/src', folder]
    flags = [cc, '-std=gnu11', '-O1', '-g', '-w'] + plan['flags']
    flags += [item for path in includes for item in ('-I', str(path))]
    flags += ['-DNIMBUS_PS2_VU1_MODEL_ID="diff"']
    sources = ['vu1_native.c', 'vu1diff.c'] + [path.name for path in plan['programs']]
    objects = [folder / (Path(name).stem + '.o') for name in sources]
    commands = [flags + ['-c', str(folder / name), '-o', str(obj)] for name, obj in zip(sources, objects)]
    commands.append([cc, '-o', str(folder / 'vu1diff')] + [str(obj) for obj in objects] + ['-lm'])
    return commands


def live(plan, args):
    # All source-pattern validation above happens before creating a temp folder.
    folder = Path(tempfile.mkdtemp(prefix='vu1pairtrace-', dir=plan['parent']))
    say('Private artifacts retained at: ' + str(folder))
    for source in plan['files']:
        shutil.copy2(source, folder / source.name)
    (folder / 'vu1diff.c').write_text(plan['patched'], encoding='utf-8')
    (folder / args.program).write_text(plan['native_text'], encoding='utf-8')
    for argv in build_commands(plan, folder, args.cc):
        say('$ ' + shlex.join(argv))
        result = subprocess.run(argv, cwd=folder, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, encoding='utf-8', errors='replace')
        say(result.stdout)
        if result.returncode:
            raise ValueError('compile/link failed; private artifacts retained')
    argv = [str(folder / 'vu1diff'), str(plan['record']), str(args.run_index), '0']
    say('$ ' + shlex.join(['env', 'TR=' + str(args.run_index), 'VU1DIFF_JR_TARGETS=0'] + argv))
    trace = folder / 'trace.log'
    with trace.open('x', encoding='utf-8') as output:
        with subprocess.Popen(argv, cwd=folder, env=dict(os.environ, TR=str(args.run_index), VU1DIFF_JR_TARGETS='0'),
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                              encoding='utf-8', errors='replace') as proc:
            for line in proc.stdout:
                if 'relay_key' not in line:
                    output.write(line)
            status = proc.wait()
    say('vu1diff exit: ' + str(status) + '; filtered trace: ' + str(trace))
    if status not in (0, 1):
        raise ValueError('vu1diff failed before comparison; inspect private trace')
    output, rc = analyze(trace.read_text(encoding='utf-8'))
    say(output)
    return rc


def positive_index(value):
    number = int(value)
    if not 1 <= number <= 2147483647:
        raise argparse.ArgumentTypeError('must be a 1-based run index in 1..2147483647')
    return number


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--tree')
    parser.add_argument('--lift')
    parser.add_argument('--record')
    parser.add_argument('--run-index', type=positive_index)
    parser.add_argument('--program', help='basename of the one vu1n_*.c program to instrument')
    parser.add_argument('--cc', default='clang-20', help='compiler executable (default clang-20)')
    parser.add_argument('--temp-parent', help='private artifacts parent (default system temp); outside tree for live use')
    parser.add_argument('--dry-run', action='store_true', help='validate available source patterns and preview; no writes/build/run')
    parser.add_argument('--analyze', metavar='TRACE', help='only compare existing trace text; - reads stdin, no build/run')
    args = parser.parse_args(argv)
    try:
        if args.analyze:
            if args.dry_run or any(value is not None for value in (args.tree, args.lift, args.record, args.run_index, args.program)):
                raise ValueError('--analyze is separate from build/dry-run arguments')
            text = sys.stdin.read() if args.analyze == '-' else Path(args.analyze).read_text(encoding='utf-8', errors='replace')
            output, rc = analyze(text)
            say(output)
            return rc
        for name in ('tree', 'lift', 'record', 'run_index', 'program'):
            if getattr(args, name) is None:
                raise ValueError('missing --' + name.replace('_', '-'))
        if not re.fullmatch(r'vu1n_[A-Za-z0-9_]+\.c', args.program):
            raise ValueError('--program must be a vu1n_*.c basename, without a directory')
        plan = prepare(args)
        say('vu1diff.c snapshot SHA256: ' + plan['source_hash'])
        say('Model patterns matched: run_interp / pair loop / main / run increment / early-break guard.')
        if args.dry_run:
            say('DRY RUN: no files created or changed; no compiler or record run executed.')
            say('Copy to private temp: vu1diff.c snapshot; lift vu1_native.c, vu1n_*.c, *.h.')
            say('Instrument only copied model loop and copied ' + args.program + '; trace TR=' + str(args.run_index) + ' (1-based).')
            if plan['native_text'] is None:
                say('Lift is absent: native-pattern validation and other-program enumeration deferred; placeholder below is not an executable command.')
            else:
                say('Native pair markers matched: ' + str(plan['pair_count']))
            folder = plan['parent'] / 'vu1pairtrace-DRY-RUN'
            for command in build_commands(plan, folder, args.cc):
                say('$ ' + shlex.join(command))
            say('$ ' + shlex.join(['env', 'TR=' + str(args.run_index), 'VU1DIFF_JR_TARGETS=0',
                                  str(folder / 'vu1diff'), str(plan['record']), str(args.run_index), '0']))
            say('Then align filtered model/native trace PCs, report the first difference and previous 6 PCs; retain only private artifacts.')
            return 0
        return live(plan, args)
    except (ValueError, OSError, UnicodeError) as exc:
        say('vu1pairtrace.py: stopped: ' + str(exc))
        return 2


if __name__ == '__main__':
    sys.exit(main())

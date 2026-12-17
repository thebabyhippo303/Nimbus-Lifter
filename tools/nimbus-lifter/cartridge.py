# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Cartridge frontend. Never execute a shell configuration supplied with a ROM."""
import json
import re
import sys
import subprocess

from profile_io import array, number, words


def records(paths, rom):
    result = set()
    for path in paths:
        with path.open(encoding='utf-8') as stream:
            for lineno, line in enumerate(stream, 1):
                parts = line.split()
                if not parts or parts[0].startswith('#'):
                    continue
                if len(parts) < 3:
                    raise ValueError(f"short instruction record at {path.name}:{lineno}")
                pc, thumb, op = int(parts[0], 16), int(parts[1]), int(parts[2], 16)
                if thumb not in (0, 1):
                    raise ValueError(f"bad instruction state at {path.name}:{lineno}")
                width = 2 if thumb else 4
                if not 0 <= pc < 2**32 or pc % width or not 0 <= op < 1 << (8 * width):
                    raise ValueError(f"invalid instruction at {path.name}:{lineno}")
                if pc < 0x4000:
                    # BIOS records never form part of a cartridge module.
                    continue
                if 0x08000000 <= pc < 0x0e000000:
                    off = pc & 0x1ffffff
                    if off + width > len(rom) or int.from_bytes(rom[off:off+width], 'little') != op:
                        raise ValueError(f"record disagrees with cartridge bytes at {pc:08x}")
                elif not (0x02000000 <= pc < 0x02040000 or 0x03000000 <= pc < 0x03008000):
                    raise ValueError(f"record outside ROM or work RAM at {pc:08x}")
                result.add((pc, thumb, op))
    return result


def write_records(path, rows):
    with path.open('w', encoding='ascii', newline='\n') as stream:
        for addr, state, op in sorted(rows):
            stream.write(f"{addr:08x} {state} {op:08x} 1 1\n")


def translate(p, tool, dst, python, interpreter):
    o = p.options
    rom = p.input.read_bytes()
    if not 0xc0 <= len(rom) <= 32 << 20:
        raise ValueError("expected a raw GBA cartridge of at most 32 MiB")
    block = number(o.pop('block_size', 64), 1, 65536)
    report = {"complete": False, "native_interpreter_fallback": False}
    if 'accepted' in o:
        accepted = p.pop_file('accepted')
        p.checked()
        rows = records([accepted], rom)
        report['record_source'] = 'explicit'
    else:
        trace = p.pop_files('trace')
        rows = records(trace, rom)
        if p.flag('infer_ram'):
            if 'ram_copies' in o or not any(pc < 0x08000000 for pc,_,_ in rows):
                raise ValueError('infer_ram requires a RAM trace and no explicit ram_copies')
            # Keep the existing discovery program in charge of matching and ties.
            infer = [sys.executable, '-IB', tool/'agb_ram_copies.py',p.input,*trace]
            for pair in array(o.get('lz77',[]),'lz77'):
                lo,hi = words(pair,2,'lz77')
                infer += ['--lz77',f'{lo:x}:{hi:x}']
            done = subprocess.run(infer,capture_output=True,text=True)
            (dst/'ram-copies.txt').write_text(done.stdout + done.stderr)
            match = re.fullmatch(r'RAM_COPIES="([0-9a-fA-F: ]*)"\s*',done.stdout)
            if done.returncode or not match:
                raise ValueError('RAM mapping unresolved. See source/ram-copies.txt')
            o['ram_copies'] = [[int(x,16) for x in row.split(':')] for row in match[1].split()]
            o.setdefault('ram_seed_check',True)
            report['inferred_copies'] = len(o['ram_copies'])
        candidate = dst/'discovery.cov'
        audit = dst/'discovery.json'
        cmd = [interpreter, '-I', '-B', tool/'agb_discover.py', p.input,
               candidate, '--audit', audit]
        if not p.flag('pointer_scan', False):
            cmd.append('--no-pointer-scan')
        for entry in array(o.pop('entries', []), 'entries'):
            cmd.extend(['--entry', f'{number(entry):x}'])
        if 'entries_file' in o:
            with p.pop_file("entries_file").open() as entries:
                for line in entries:
                    item = line.partition('#')[0].split()
                    if item:
                        cmd.extend(['--entry', f'{number(int(item[0],16)):x}'])
        for name, flag, length in [('code_ranges', '--code-range', 2),
                                    ('ram_copies', '--ram-copy', 4),
                                    ('lz77', '--lz77', 2)]:
            for row in array(o.pop(name, []), name):
                parts = words(row, length, name)
                if (name == 'code_ranges' and parts[1] <= parts[0]) or (
                    name == 'ram_copies' and (not parts[2] or parts[3] > 1)):
                    raise ValueError(f"invalid {name} record")
                cmd += [flag, ':'.join(f'{v:x}' for v in parts)]
        for key in ['ram_seed_check', 'literal_entries']:
            if p.flag(key):
                cmd.append('--'+key.replace('_','-'))
        rules = array(o.pop('rule_seeds', []), 'rule_seeds')
        if rules:
            if not all(isinstance(v, str) for v in rules):
                raise ValueError('rule names must be strings')
            cmd += ['--rule-seeds', ','.join(rules)]
        p.checked()
        if rows:
            write_records(dst/'trace.cov', rows)
            cmd += ['--trace', dst/'trace.cov']
        subprocess.run(cmd, check=True)
        discovery = json.loads(audit.read_text())
        report.update(record_source="discovery+trace" if trace else "discovery",
                      trace_variants=len(rows),
                      ram_unresolved_sites=sum(len(v.get('unresolved_indirect',[]))
                                               for v in discovery.get('ram_variants',[])),
                      unresolved_sites=len(discovery['unresolved_indirect']))
        rows.update(records([candidate], rom))
    if not rows:
        raise ValueError('no cartridge instructions available')
    report.update(instruction_variants=len(rows), ram_variants=sum(pc < 0x08000000 for pc, _, _ in rows))
    # This is an emission input, never a claim of complete execution coverage.
    write_records(dst/'records.txt', rows)
    del rows
    python(tool/'agb_native_recomp.py', dst/'records.txt', dst/'native.c',
           '--unsupported', dst/'unsupported.json', '--pipeline-development',
           '--game-id', p.id, '--rom', p.input, '--block-size', block)
    if json.loads((dst/'unsupported.json').read_text()):
        raise ValueError('unsupported ARM/Thumb records')
    python(tool/'agb_native_split_tu.py', dst/'native.c', dst/'split')
    return dst/'split', report

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Estimate VU1 recording settings from one host report (Nimbus 2.2).

Why: UN5 (Naruto Ultimate Ninja 5) taught that a small boot record does not
prove menu/fight programs; size SKIP / EVERY / MAX for the intended window.
Does: sum VIF1 MSCAL (0x14), MSCALF (0x15), MSCNT (0x17); assume those runs
are spread evenly over the supplied frame count; print a bounded record plan.
Usage: python3 -I vu1recplan.py REPORT --run-frames N --start-frame S
                             --frames W --max-records M
REPORT may be - for stdin. No capture, build, game, or file writes. See the doc.
"""
import argparse
from pathlib import Path
import re
import sys


OPS = ((0x14, 'MSCAL'), (0x15, 'MSCALF'), (0x17, 'MSCNT'))


def parse_report(text):
    """One command summary only; absent opcodes mean zero, never sum snapshots."""
    matches = []
    for line in text.splitlines():
        if 'relay_key' in line:
            continue
        match = re.search(r'\bvif1\s+cmds:\s*(.*)', line, re.IGNORECASE)
        if match:
            matches.append(match[1])
    if len(matches) != 1:
        raise ValueError('report must contain exactly one vif1 cmds: line; select one run summary')
    # The real report adds "vu1 runs ... xgkicks ..." after the opcode counts.
    section = re.split(r'\bvu1\s+runs\b', matches[0], maxsplit=1, flags=re.IGNORECASE)[0]
    counts = {}
    for token in section.split():
        match = re.fullmatch(r'([0-9a-fA-F]{2}):([0-9]+)', token)
        if not match:
            raise ValueError('malformed VIF1 count; expected a two-digit hex opcode and decimal count')
        opcode, count = int(match[1], 16), int(match[2], 10)
        if opcode in counts:
            raise ValueError('duplicate VIF1 opcode in command summary')
        counts[opcode] = count
    if not counts:
        raise ValueError('vif1 cmds: line has no command counts')
    return counts


def ceil_div(numerator, denominator):
    return (numerator + denominator - 1) // denominator


def decimal_ratio(numerator, denominator, places=3):
    """Fixed precision, rounded half up, without float overflow or precision loss."""
    scale = 10 ** places
    value, rem = divmod(numerator * scale, denominator)
    value += 2 * rem >= denominator
    return str(value // scale) + '.' + str(value % scale).zfill(places)


def make_plan(counts, run_frames, start_frame, frames, max_records):
    for name, value in (('run_frames', run_frames), ('frames', frames), ('max_records', max_records)):
        if type(value) is not int or value < 1:
            raise ValueError(name + ' must be a positive integer')
    if type(start_frame) is not int or start_frame < 0:
        raise ValueError('start_frame must be a nonnegative integer')
    if start_frame + frames > run_frames:
        raise ValueError('wanted window must fit within the supplied run frame count')
    if any(type(count) is not int or count < 0 for count in counts.values()):
        raise ValueError('VIF1 counts must be nonnegative integers')
    total = sum(counts.get(opcode, 0) for opcode, _ in OPS)
    if total == 0:
        raise ValueError('no MSCAL / MSCALF / MSCNT runs; cannot estimate a VU1 rate')
    window_runs = ceil_div(total * frames, run_frames)
    every = max(1, ceil_div(window_runs, max_records))
    maximum = ceil_div(window_runs, every)
    return {
        'total_runs': total, 'run_frames': run_frames, 'start_frame': start_frame,
        'frames': frames, 'budget': max_records, 'window_runs': window_runs,
        'skip': total * start_frame // run_frames, 'every': every, 'max': maximum,
    }


def render_plan(counts, plan):
    total, run_frames = plan['total_runs'], plan['run_frames']
    start, window = plan['start_frame'], plan['frames']
    span_runs = plan['every'] * plan['max']
    return '\n'.join([
        'ASSUMPTION: VU1 runs are spread evenly over the supplied run frames; estimates only.',
        'VIF1 runs: ' + ' + '.join(f'{opcode:02x}({name})={counts.get(opcode, 0)}' for opcode, name in OPS)
        + ' = ' + str(total),
        'Rate: ' + decimal_ratio(total, run_frames, 6) + f' VU1 runs/frame ({total} / {run_frames}).',
        f'Wanted frames: [{start}, {start + window}) ({window} frames, zero-based).',
        f'Estimated window runs: {plan["window_runs"]} (rounded up).',
        f'Record budget: {plan["budget"]}; planned records: {plan["max"]}.',
        f'NIMBUS_PS2_VU1_RECORD_SKIP={plan["skip"]}',
        f'NIMBUS_PS2_VU1_RECORD_EVERY={plan["every"]}',
        f'NIMBUS_PS2_VU1_RECORD_MAX={plan["max"]}',
        'Nominal span: ' + decimal_ratio(span_runs * run_frames, total) + ' frames; nominal end: '
        + decimal_ratio((plan['skip'] + span_runs) * run_frames, total) + '.',
        'NOT VERIFIED: these estimates do not prove that a record reaches the wanted scenes.',
    ])


def positive(value):
    number = int(value)
    if number < 1:
        raise argparse.ArgumentTypeError('must be a positive integer')
    return number


def nonnegative(value):
    number = int(value)
    if number < 0:
        raise argparse.ArgumentTypeError('must be a nonnegative integer')
    return number


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('report', metavar='REPORT', help='host text report with one vif1 cmds: line; - reads stdin')
    parser.add_argument('--run-frames', required=True, type=positive, help='frame count of the measured host run')
    parser.add_argument('--start-frame', required=True, type=nonnegative, help='first wanted frame (zero-based)')
    parser.add_argument('--frames', required=True, type=positive, help='number of wanted frames')
    parser.add_argument('--max-records', required=True, type=positive, help='record-count budget; selected MAX can be smaller')
    args = parser.parse_args(argv)
    try:
        text = sys.stdin.read() if args.report == '-' else Path(args.report).read_text(encoding='utf-8', errors='replace')
        counts = parse_report(text)
        plan = make_plan(counts, args.run_frames, args.start_frame, args.frames, args.max_records)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    print(render_plan(counts, plan))
    return 0


if __name__ == '__main__':
    sys.exit(main())

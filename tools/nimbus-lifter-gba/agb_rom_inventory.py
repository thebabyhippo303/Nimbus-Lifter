#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""GBA ROM inventory: every BIOS-compressed asset stream in the cartridge and an account of every ROM byte. Reads the ROM only.

  agb_rom_inventory.py ROM OUTDIR [--code ACCEPTED.txt] [--regions TSV ...] [--labels TSV] [--max-out N]

The texture standard extracts statically and accounts for every byte ('0 unexplained'); a count taken from play is a numerator
with no denominator (owner, radio gba #534). This tool gives the cartridge's side:
  streams   every BIOS-compressed stream (LZ77 0x10, Huffman 0x24/0x28, run-length 0x30, diff filters 0x81/0x82) that a 4-aligned
            ROM word points at and that decodes exactly (size in its header reached, no back-reference before the start). Each stream
            has its ROM range, decoded size and the ROM words that point at it (referenced). A sweep of every 4-aligned ROM offset
            also lists streams no ROM word points at (unreferenced: candidates only; a game may reach them by offset arithmetic).
  classes   by the decoded bytes only, never by a guess about the game: 'palette' (2..512 bytes, every halfword bit 15 clear),
            'tiles4' / 'tiles8' (a multiple of 32 / 64 bytes, kept as two counts of the same stream when both fit), 'map-or-other'.
            A class is a hint for the next step, not an asset name.
  accounting  every ROM byte goes to exactly one bin: code (--code: the lift's accepted records, ARM 4 / Thumb 2 bytes), streams,
            pointer words (4-aligned words that are ROM addresses), padding (runs of 0x00 or 0xFF of 16+ bytes at the ROM end or between),
            embedded cartridge headers' 192 bytes, and UNACCOUNTED: the rest, written as regions with their size, so a game decoder
            can be pointed at each one. An extraction is complete only when every unaccounted region is explained.
  --regions TSV  a game decoder's explained ROM ranges, one per line 'ROM_HEX<TAB>BYTES<TAB>CLASS' ('#' comments): each CLASS is its
            own bin. Files are taken in the order given, after code and before streams; a byte keeps the first bin that claims it.
  --no-stream-bin  streams are still found and listed, but their bytes get no bin of their own: only a decoder's --regions explain
            them. Use it once a game's decoders claim the real streams, so header coincidences (a word that happens to start 0x10/0x30)
            stay unaccounted instead of counting as explained.
  --labels TSV   'ROM_HEX<TAB>NAME' (e.g. a decomp's data labels): each unaccounted region is also counted under the label it lies in
            (unaccounted_by_label.tsv), so every leftover byte has a name to chase.
Outputs in OUTDIR: summary.json (all counts), streams.tsv, unreferenced.tsv, unaccounted.tsv (+ unaccounted_by_label.tsv). Nothing is extracted or written
as an image. Taught by KirBA B8KE01 (Marrow/OPUSB, GBA sweep 2026-12-01); --regions asked for by Quill (OPUSC, radio gba #641).
"""
import argparse, bisect, collections, json, os, struct, sys

BASE = 0x08000000


def lz77(rom, at, limit):
    if at + 4 > len(rom) or rom[at] != 0x10:
        return None
    n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16
    if not n or n > limit:
        return None
    out = 0; ip = at + 4
    try:
        while out < n:
            fl = rom[ip]; ip += 1
            for b in range(8):
                if out >= n:
                    break
                if fl & (0x80 >> b):
                    b0, b1 = rom[ip], rom[ip + 1]; ip += 2
                    ln = (b0 >> 4) + 3; d = (((b0 & 15) << 8) | b1) + 1
                    if d > out:
                        return None
                    out += ln
                else:
                    ip += 1; out += 1
    except IndexError:
        return None
    if out > n + 17:   # the last token may run up to 17 bytes past the size; more means it was not a stream
        return None
    return n, ip - at


def rl(rom, at, limit):
    if at + 4 > len(rom) or rom[at] != 0x30:
        return None
    n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16
    if not n or n > limit:
        return None
    out = 0; ip = at + 4
    try:
        while out < n:
            f = rom[ip]; ip += 1
            if f & 0x80:
                out += (f & 0x7f) + 3; ip += 1
            else:
                out += (f & 0x7f) + 1; ip += (f & 0x7f) + 1
    except IndexError:
        return None
    if ip > len(rom) or out > n + 130:
        return None
    return n, ip - at


def huffman(rom, at, limit):
    if at + 5 > len(rom) or rom[at] not in (0x24, 0x28):
        return None
    n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16
    if not n or n > limit:
        return None
    tree = (rom[at + 4] + 1) * 2
    bits = rom[at] & 0x0f
    stream = (n * 8 + bits - 1) // bits          # data units, each 'bits' wide, packed in 32-bit words
    words = (stream * bits + 31) // 32
    end = at + 4 + tree + words * 4
    if end > len(rom) or tree < 4:
        return None
    return n, end - at                            # size from the header only: the tree is not walked (a candidate, said so)


def diff(rom, at, limit):
    if at + 4 > len(rom) or rom[at] not in (0x81, 0x82):
        return None
    n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16
    if not n or n > limit or (rom[at] == 0x82 and n & 1):
        return None
    return n, 4 + n


DECODERS = (('lz77', lz77), ('rl', rl), ('huffman', huffman), ('diff', diff))


def classes(rom, at, kind, size):
    """Hints from the decoded size and, for LZ77, the decoded bytes (no game knowledge)."""
    out = []
    if size % 64 == 0:
        out.append('tiles8')
    if size % 32 == 0:
        out.append('tiles4')
    if kind == 'lz77' and size <= 512 and size % 2 == 0:
        data = lz77_bytes(rom, at, size)
        if data and all(not (struct.unpack_from('<H', data, i)[0] & 0x8000) for i in range(0, size, 2)):
            out.append('palette')
    return out or ['map-or-other']


def lz77_bytes(rom, at, n):
    out = bytearray(); ip = at + 4
    while len(out) < n:
        fl = rom[ip]; ip += 1
        for b in range(8):
            if len(out) >= n:
                break
            if fl & (0x80 >> b):
                b0, b1 = rom[ip], rom[ip + 1]; ip += 2
                ln = (b0 >> 4) + 3; d = (((b0 & 15) << 8) | b1) + 1
                for _ in range(ln):
                    out.append(out[-d])
            else:
                out.append(rom[ip]); ip += 1
    return bytes(out[:n])


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('rom'); ap.add_argument('outdir')
    ap.add_argument('--code', help="the lift's accepted records (ADDR T OPCODE ...), for the code bin")
    ap.add_argument('--regions', nargs='*', default=[], help="decoder ranges: ROM_HEX<TAB>BYTES<TAB>CLASS per line, in claim order")
    ap.add_argument('--no-stream-bin', action='store_true', help='list streams but bin their bytes only through --regions')
    ap.add_argument('--labels', help='ROM_HEX<TAB>NAME per line: name the unaccounted bytes by the label they lie in')
    ap.add_argument('--max-out', type=lambda v: int(v, 0), default=0x40000, help='largest decoded size taken as a stream (default 256 KiB: EWRAM)')
    a = ap.parse_args()
    rom = open(a.rom, 'rb').read(); n = len(rom)
    os.makedirs(a.outdir, exist_ok=True)
    # 1. ROM words that are ROM addresses
    pointers = collections.defaultdict(list)
    pointer_words = set()
    for off in range(0, n - 3, 4):
        v = struct.unpack_from('<I', rom, off)[0]
        if BASE <= v < BASE + n:
            pointers[v - BASE].append(off); pointer_words.add(off)
    # 2. referenced streams
    streams = {}
    for target, refs in pointers.items():
        for kind, dec in DECODERS:
            r = dec(rom, target, a.max_out)
            if r:
                streams[target] = (kind, r[0], r[1], refs); break
    # 3. unreferenced streams (sweep of 4-aligned offsets)
    unref = {}
    for off in range(0, n - 4, 4):
        if off in streams or rom[off] not in (0x10, 0x30):   # the sweep takes only LZ77 and RL: Huffman/diff headers are too loose
            continue
        dec = lz77 if rom[off] == 0x10 else rl
        r = dec(rom, off, a.max_out)
        if r and r[1] >= 16:
            unref[off] = (('lz77' if rom[off] == 0x10 else 'rl'), r[0], r[1])
    # 4. accounting
    bins = bytearray(n)   # 0 unaccounted, 1 code, 2 stream, 3 pointer word, 4 padding, 5 cartridge header, 6.. --regions classes
    names = ['unaccounted', 'code', 'stream', 'pointer-word', 'padding', 'cartridge-header']
    if a.code:
        for line in open(a.code):
            if line.startswith('#'):
                continue
            f = line.split()
            if len(f) < 2:
                continue
            at = int(f[0], 16)
            if BASE <= at < BASE + n:
                w = 2 if f[1] == '1' else 4
                for i in range(at - BASE, min(n, at - BASE + w)):
                    bins[i] = bins[i] or 1
    for path in a.regions:
        for line in open(path):
            f = line.split()
            if len(f) < 3 or line.startswith('#'):
                continue
            if f[2] not in names:
                if len(names) == 256:
                    sys.exit('agb_rom_inventory: more than 250 region classes')
                names.append(f[2])
            k = names.index(f[2]); lo = int(f[0], 16) - BASE
            for i in range(max(0, lo), min(n, lo + int(f[1]))):
                if not bins[i]:
                    bins[i] = k
    for at, (kind, size, length, _) in (() if a.no_stream_bin else streams.items()):
        for i in range(at, min(n, at + length)):
            if not bins[i]:
                bins[i] = 2
    for off in pointer_words:
        for i in range(off, off + 4):
            if not bins[i]:
                bins[i] = 3
    logo = rom[4:4 + 156]
    i = rom.find(logo, 1)
    while i >= 0:
        for j in range(max(0, i - 4), min(n, i - 4 + 192)):
            if not bins[j]:
                bins[j] = 5
        i = rom.find(logo, i + 1)
    for j in range(0, 192):
        if not bins[j]:
            bins[j] = 5
    j = 0
    while j < n:   # padding: a run of 16 or more equal 0x00 or 0xFF bytes in what is still unaccounted
        if not bins[j] and rom[j] in (0, 0xff):
            k = j
            while k < n and not bins[k] and rom[k] == rom[j]:
                k += 1
            if k - j >= 16:
                bins[j:k] = bytes([4]) * (k - j)
            j = k
        else:
            j += 1
    counts = collections.Counter(bins)
    # unaccounted regions
    regions = []; start = None
    for j in range(n + 1):
        un = j < n and bins[j] == 0
        if un and start is None:
            start = j
        if not un and start is not None:
            regions.append((start, j - start)); start = None
    by_kind = collections.Counter(k for k, *_ in streams.values())
    cls = collections.Counter()
    with open(os.path.join(a.outdir, 'streams.tsv'), 'w') as f:
        f.write('# rom_offset\tkind\tdecoded_size\tstream_bytes\tclasses\treferenced_by\n')
        for at in sorted(streams):
            kind, size, length, refs = streams[at]
            c = classes(rom, at, kind, size); cls.update(c)
            f.write('%08x\t%s\t%d\t%d\t%s\t%s\n' % (BASE + at, kind, size, length, ','.join(c), ','.join('%08x' % (BASE + r) for r in refs[:8]) + ('...' if len(refs) > 8 else '')))
    with open(os.path.join(a.outdir, 'unreferenced.tsv'), 'w') as f:
        f.write('# rom_offset\tkind\tdecoded_size\tstream_bytes (candidates: no ROM word points here)\n')
        for at in sorted(unref):
            f.write('%08x\t%s\t%d\t%d\n' % ((BASE + at,) + unref[at]))
    with open(os.path.join(a.outdir, 'unaccounted.tsv'), 'w') as f:
        f.write('# rom_offset\tbytes\n')
        for s, l in sorted(regions, key=lambda r: -r[1]):
            f.write('%08x\t%d\n' % (BASE + s, l))
    by_label = collections.Counter()
    if a.labels:
        labels = {}
        for line in open(a.labels):
            f = line.split()
            if len(f) >= 2 and not line.startswith('#'):
                labels[int(f[0], 16)] = f[1]
        la = sorted(labels)
        for s0, l in regions:
            p, e0 = BASE + s0, BASE + s0 + l
            while p < e0:
                li = bisect.bisect_right(la, p) - 1
                nxt = la[li + 1] if li + 1 < len(la) else BASE + n
                e = min(e0, nxt); by_label[labels[la[li]] if li >= 0 else '(before the first label)'] += e - p; p = e
        with open(os.path.join(a.outdir, 'unaccounted_by_label.tsv'), 'w') as f:
            f.write('# label\tunaccounted_bytes\n')
            for lab, c in by_label.most_common():
                f.write('%s\t%d\n' % (lab, c))
    summary = {'rom_bytes': n, 'streams_referenced': len(streams), 'streams_by_kind': dict(by_kind),
               'stream_decoded_bytes': sum(v[1] for v in streams.values()), 'stream_rom_bytes': sum(v[2] for v in streams.values()),
               'class_hints': dict(cls), 'streams_unreferenced_candidates': len(unref),
               'bytes_by_bin': {names[k]: v for k, v in sorted(counts.items())},
               'unaccounted_regions': len(regions), 'unaccounted_bytes': counts.get(0, 0),
               'largest_unaccounted': ['%08x+%d' % (BASE + s, l) for s, l in sorted(regions, key=lambda r: -r[1])[:10]],
               'unaccounted_pct': round(100.0 * counts.get(0, 0) / n, 3),
               'largest_unaccounted_labels': ['%s %d' % kv for kv in by_label.most_common(10)],
               'code_records_file': a.code, 'region_files': a.regions}
    json.dump(summary, open(os.path.join(a.outdir, 'summary.json'), 'w'), indent=1)
    print(json.dumps(summary, indent=1))


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""RAM_COPIES lines for build_native_core.sh, found from the oracle's own evidence.

  agb_ram_copies.py ROM TRACE [TRACE ...] [--gap N]

A GBA game copies some of its code from ROM into IWRAM or EWRAM and runs it there; build_native_core.sh needs each copy as
ROMADDR:RAMADDR:LEN:THUMB so agb_discover can decode the whole copied slice. The cov_trace records of RAM code carry the opcode the CPU
executed. This tool groups the RAM records (one instruction set each, records no more than --gap bytes apart, default 64) and finds, by
vote over consecutive record pairs searched in the ROM, the ROM-to-RAM offset that explains the most records; those records are one copy,
and the rest are searched again (an overlay, where the same RAM addresses ran several routines, gives one line per routine). A line's length
runs from its first to its last explained record; a real copy may be longer: widen it only on evidence (a relift stop "RAM code at ADDR").
A candidate slice must explain at least half of the records inside its own span (a real copy is dense; chance matches of short
sequences in code unpacked or built in RAM are sparse). Records no dense slice explains are reported (more than 16: as not a plain ROM
copy); a slice under 8 records counts only when it explains its whole RAM group, or within 4 KB of ROM of a copy of 8 or more found for the
same group (a library's helper);
the trace's own RAM records still reach the core, and no copy line is made up for them.
A tie between slices holding identical bytes over the copy's span goes to the lowest address; otherwise a tie goes to the image slice at the RAM address itself (code run where it was unpacked), else to the ROM over an --lz77 image; a tie between two ROM slices goes to the one nearest a copy already found for the same RAM group (the copying library's own code);
any other tie, and records no slice explains, are reported, never guessed (exit 1).

Taught by Sonic Advance (ASOE78, GBA sweep 2026-12-01, Tern/OPUSA); AZLE01's ten copies were found by hand (Jagan, radio #997/#1075/#1109).
"""
import argparse, collections, re, sys


def records(paths):
    out = collections.defaultdict(set)   # (addr, thumb) -> {opcode}
    for p in paths:
        for line in open(p):
            if line.startswith('#'):
                continue
            f = line.split()
            if len(f) < 3:
                continue
            a, t, op = int(f[0], 16), int(f[1]), int(f[2], 16)
            if (a >> 24) in (2, 3):
                out[(a, t)].add(op)
    return out


def lz77(rom, at):
    """The BIOS LZ77 stream (type 0x10) at ROM offset at, unpacked; None if it is not one (the decoder of agb_discover.lz77)."""
    if at + 4 > len(rom) or rom[at] != 0x10: return None
    n = rom[at + 1] | rom[at + 2] << 8 | rom[at + 3] << 16; out = bytearray(); ip = at + 4
    try:
        while len(out) < n:
            fl = rom[ip]; ip += 1
            for b in range(8):
                if len(out) >= n: break
                if fl & (0x80 >> b):
                    b0, b1 = rom[ip], rom[ip + 1]; ip += 2; ln = (b0 >> 4) + 3; d = (((b0 & 15) << 8) | b1) + 1
                    if d > len(out): return None
                    for _ in range(ln):
                        if len(out) < n: out.append(out[-d])
                else: out.append(rom[ip]); ip += 1
    except IndexError: return None
    return bytes(out)


def groups(recs, gap):
    gs, cur = [], []
    for (a, t) in sorted(recs, key=lambda k: (k[1], k[0])):
        if cur and (t != cur[-1][1] or a - cur[-1][0] > gap):
            gs.append(cur); cur = []
        cur.append((a, t))
    if cur:
        gs.append(cur)
    return gs


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('rom'); ap.add_argument('trace', nargs='+'); ap.add_argument('--gap', type=int, default=64)
    ap.add_argument('--lz77', action='append', default=[], help='hex ROM:RAM: a BIOS LZ77 program the game unpacks to RAM; its bytes are searched too')
    a = ap.parse_args()
    rom = open(a.rom, 'rb').read()
    # The search space: the ROM, then each unpacked --lz77 image (4-aligned); a source is printed at its own address (ROM or RAM).
    segs = [(0, len(rom), 0x08000000)]; space = bytearray(rom)
    for d in a.lz77:
        src, dst = (int(v, 16) for v in d.split(':'))
        img = lz77(rom, src & 0x1ffffff)
        if img is None: sys.exit(f'agb_ram_copies: no BIOS LZ77 stream at {src:08x}')
        space += bytes((-len(space)) % 4 + 16); segs.append((len(space), len(img), dst)); space += img
    rom = bytes(space)
    def source_addr(off):
        for start, n, base in segs:
            if start <= off < start + n: return base + off - start
        return None
    recs = records(a.trace)
    overlays = {k: v for k, v in recs.items() if len(v) > 1}
    lines, problems = [], []
    for g in groups(recs, a.gap):
        t = g[0][1]; size = 2 if t else 4
        pend = {(addr, op) for (addr, _) in g for op in recs[(addr, t)]}
        desc = f'{g[0][0]:08x}-{g[-1][0] + size:08x} {"thumb" if t else "arm"} ({len(g)} records)'
        # Vote: every pair of records one instruction apart is searched in the ROM; each hit proposes a delta ROM - RAM. The delta that
        # explains the most records is one copy (overlays: the same RAM addresses ran several routines, each found by its own delta).
        chosen = []   # ROM starts of the copies found for this group
        group_total = len(pend)
        chosen_big = []   # (ROM start, 8 records or more)
        while len(pend) >= 2:
            votes = collections.Counter()
            byaddr = collections.defaultdict(set)
            for addr, op in pend: byaddr[addr].add(op)
            for addr, op in pend:
                for op2 in byaddr.get(addr + size, ()):
                    pat = op.to_bytes(size, 'little') + op2.to_bytes(size, 'little')
                    n = 0
                    for m in re.finditer(re.escape(pat), rom):
                        if m.start() % size == 0:
                            votes[m.start() - addr] += 1; n += 1
                            if n > 64: break
            def explained(d):
                return {(addr, op) for addr, op in pend if 0 <= addr + d and source_addr(addr + d) is not None and rom[addr + d:addr + d + size] == op.to_bytes(size, 'little')}
            def dense(d):
                # A real copy explains most records inside its own span; chance matches of short sequences (code unpacked or built in RAM)
                # explain a few records scattered among many others. Under half explained in the span: not a copy.
                ex = explained(d)
                if not ex: return False
                lo_, hi_ = min(a for a, _ in ex), max(a for a, _ in ex)
                return 2 * len({a for a, _ in ex}) >= len({a for a, _ in pend if lo_ <= a <= hi_})   # distinct addresses: overlays run several opcodes at one address
            def anchored(d):
                # A short slice (under 8 records) is a copy only beside a big copy already found for this RAM group (the same library's
                # helper routines); elsewhere a 2-4 instruction match is chance.
                ex = explained(d)
                if len(ex) >= 8 or len(ex) == group_total: return True   # big, or the whole of a small group
                start = min(a for a, _ in ex) + d
                return any(abs(start - c) < 0x1000 for c, big in chosen_big if big)
            best = sorted(((len(explained(d)), d) for d, _ in votes.most_common(8) if dense(d) and anchored(d)), reverse=True)
            if not best or best[0][0] < 2:
                break
            n, d = best[0]
            tied = [x for c, x in best if c == n and {a for a, _ in explained(x)} == {a for a, _ in explained(d)}]   # rivals for the same records
            same = [x for x in tied if source_addr(min(a for a, _ in explained(x)) + x) == min(a for a, _ in explained(x))]
            if len(tied) > 1 and len(same) == 1:
                d = same[0]; tied = [d]   # the code runs where its image put it
            in_rom = [x for x in tied if source_addr(min(a for a, _ in explained(x)) + x) >> 24 == 8]
            if len(tied) > 1 and len(in_rom) == 1:
                d = in_rom[0]; tied = [d]   # the same bytes in the ROM and in an unpacked image: the ROM is the source
            if len(tied) > 1 and chosen:
                # A tie (a short routine whose bytes occur twice in the ROM): take the slice nearest to a copy already found for this RAM
                # group, the copying library's own code (ASOE78: the Flash library's ldrb/bx helper, at 08098ec8 beside its other routines).
                near = sorted((min(abs(lo_rom - (min(a for a, _ in explained(x)) + x)) for lo_rom in chosen), x) for x in tied)
                if near[0][0] != near[1][0]:
                    d = near[0][1]; tied = [d]
            if len(tied) > 1:
                # The same bytes at several places (a game carrying its IWRAM code twice, e.g. again inside a download image, B3SE78): when
                # every tied slice holds identical bytes over the copy's span, the lowest address is taken (the copy is the same either way).
                ex0 = explained(tied[0]); lo0 = min(a for a, _ in ex0); hi0 = max(a for a, _ in ex0) + size
                if len({rom[lo0 + x:hi0 + x] for x in tied}) == 1:
                    d = min(tied, key=lambda x: source_addr(lo0 + x)); tied = [d]
            if len(tied) > 1:
                problems.append(f'{desc}: {n} records fit {source_addr(min(x for x, _ in explained(tied[0])) + tied[0]):08x} and {source_addr(min(x for x, _ in explained(tied[1])) + tied[1]):08x} equally'); break
            ex = explained(d); lo = min(x for x, _ in ex); hi = max(x for x, _ in ex) + size
            lines.append(f'{source_addr(lo + d):x}:{lo:x}:{hi - lo:x}:{t}'); chosen.append(lo + d); chosen_big.append((lo + d, len(ex) >= 8))
            print(f'# {desc}: {lo:08x}-{hi:08x} = {source_addr(lo + d):08x} ({len(ex)} records)', file=sys.stderr)
            pend -= ex
        if len(pend) > 16:
            problems.append(f'{desc}: {len(pend)} records are not a plain ROM copy (unpacked or built in RAM?); left to the trace records')
        elif pend:
            problems.append(f'{desc}: {len(pend)} records match no ROM slice ({", ".join(f"{x:08x}" for x, _ in sorted(pend)[:6])}...)')
    for k, v in sorted(overlays.items()):
        print(f'# overlay (each variant is its own copy line above): {k[0]:08x} {"thumb" if k[1] else "arm"} ran {len(v)} opcodes '
              f'({", ".join(f"{o:x}" for o in sorted(v))})', file=sys.stderr)
    for p in problems:
        print(f'# NOT A COPY LINE: {p}', file=sys.stderr)
    print('RAM_COPIES="' + ' '.join(lines) + '"')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main())

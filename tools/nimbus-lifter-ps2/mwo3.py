#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""mwo3 (Nimbus 2.2, lane TOOLS; taught by Naruto Ultimate Ninja 5, SLES-55605): inspector for Metrowerks "MWo3" code overlays.

Why: UN5 keeps most of its game code in overlays (PRG/BTL.BIN, ADV.BIN, ETC.BIN, TEXT*.BIN), each a 0x40-byte MWo3 header followed by
code and data, loaded at one fixed address. The lifter (lift.py --overlay-set FILE:BASE:CODE_END[:LO-HI]) needs the REAL address the
code is linked at, the end of the code, the static-initialiser islands Metrowerks puts after the data, and the header-stripped raw
file. Getting the base wrong by 0x40 (the header) made every lift wrong until the prologue test below found it.

What it does, per file:
  1. Header: +0 "MWo3", +4 id, +8 load address, +0xC code size, +0x10 data size, +0x14 bss size, +0x18 ctor table, +0x1C dtor table,
     +0x20 name (zero padded, up to 0x20 bytes). Checks file size == 0x40 + code + data. A file whose magic is not MWo3 is reported
     as such (first bytes shown) and skipped: exit status 2, no guess.
  2. Code base: every `jal` inside the code that lands inside the file's address range is a call to an intra-overlay function; a
     function starts with `addiu sp,sp,-N` (0x27BDxxxx). Counted twice: code linked AT the load address (header not mapped), and code
     linked at load + 0x40 (the file mapped whole, header first, as the game's loader does). The one with more prologue hits is the
     real base. UN5: BTL 5457 of 8153 calls at load+0x40 against 548 at load (586 counting any addiu sp,sp,imm).
  3. Constructor / destructor tables (header +0x18 / +0x1C): entries, whether their targets fall in the island.
  4. Static-initialiser islands: code AFTER the data's code end (inside the data section): from the first function prologue there to
     the last `jr ra` plus its delay slot (exclusive end), every word checked with r5900.decode (zero unknown required), then the zero
     padding and the pointer table that follow. "none" when the data holds no prologue / jr ra pair.
  5. --raw DIR: writes <stem>.raw (the file without its 0x40 header) and prints the exact lift.py argument:
         --overlay-set DIR/<stem>.raw:BASE:CODE_END[:LO-HI]

Usage (plain Python 3, stdlib; run with -I):
  python3 -I mwo3.py FILE [FILE..] [--raw DIR]

Things to know: the island search is a scan, not a loader trace; it asks for a decode-clean run from a prologue to a `jr ra` and prints
the words around both bounds so the answer can be checked by eye (the lift's own --strict refuses an unreadable delay slot). The
ctor/dtor table entries come from the header, so a game whose header words differ will print nonsense: look at the header block first.
Status: written 2026-11-14 from ORCH's ovc2/3/4.py, jalchk2.py. See mwo3.md and TTT/UN5_2_2/TOOLS-LOG.md for the proof runs.
"""
import argparse
import os
import struct
import sys

here = os.path.dirname(os.path.abspath(__file__))
sys.path[0:0] = [here]
try:
    import r5900
except Exception:   # the decode check is optional; the rest needs nothing
    r5900 = None

HDR = 0x40


def is_prologue(x):
    return (x >> 16) == 0x27BD and bool(x & 0x8000)


def parse(d):
    if d[:4] != b'MWo3':
        return None
    mid, load, tsz, dsz, bsz, ctor, dtor = struct.unpack_from('<IIIIIII', d, 4)
    name = d[0x20:0x40].split(b'\0')[0].decode('latin-1')
    return dict(id=mid, load=load, tsz=tsz, dsz=dsz, bsz=bsz, ctor=ctor, dtor=dtor, name=name)


def base_test(d, h):
    """jal targets inside [load, load+len(d)): prologue hits if code is linked at load, and if linked at load + 0x40."""
    load = h['load']
    n = len(d)
    tot = a = b = a0 = 0
    for off in range(HDR, min(HDR + h['tsz'], n - 3), 4):
        x = struct.unpack_from('<I', d, off)[0]
        if x >> 26 != 3:
            continue
        t = (x & 0x3FFFFFF) << 2
        if load <= t < load + n:
            tot += 1
            o1 = t - load + HDR    # code linked at load (header not mapped)
            o2 = t - load          # code linked at load + 0x40 (file mapped whole)
            if o1 + 4 <= n:
                x1 = struct.unpack_from('<I', d, o1)[0]
                a0 += (x1 >> 16) == 0x27BD   # any addiu sp,sp,imm (the sign test is what separates a prologue from an epilogue)
                a += is_prologue(x1)
            if 0 <= o2 and o2 + 4 <= n and is_prologue(struct.unpack_from('<I', d, o2)[0]):
                b += 1
    return tot, a, b, a0


def decode_ok(w, pc):
    if r5900 is None:
        return True
    try:
        return r5900.decode(w, pc).kind != 'unknown'
    except Exception:
        return False


def main():
    ap = argparse.ArgumentParser(description='Metrowerks MWo3 overlay inspector')
    ap.add_argument('files', nargs='+')
    ap.add_argument('--raw', metavar='DIR', help='write the header-stripped raw file(s) here and print the lift.py argument')
    a = ap.parse_args()
    if a.raw:
        os.makedirs(a.raw, exist_ok=True)
    status = 0
    for path in a.files:
        d = open(path, 'rb').read()
        print('=' * 78)
        print('%s: %d bytes' % (path, len(d)))
        h = parse(d)
        if not h:
            print('  NOT a Metrowerks MWo3 overlay: bytes 0..3 are %s (%s), no header to inspect.' % (d[:4].hex(), repr(d[:4])))
            print('  first 16 bytes: %s' % d[:16].hex())
            status = 2
            continue
        print('  +0x00 magic MWo3 | +0x04 id %d | +0x08 load %08x | +0x0C code %08x | +0x10 data %08x | +0x14 bss %08x' % (h['id'], h['load'], h['tsz'], h['dsz'], h['bsz']))
        print('  +0x18 ctor table %08x | +0x1C dtor table %08x | +0x20 name %r' % (h['ctor'], h['dtor'], h['name']))
        exp = HDR + h['tsz'] + h['dsz']
        print('  file size %08x; header + code + data = %08x: %s' % (len(d), exp, 'equal' if exp == len(d) else 'NOT EQUAL (%+d)' % (len(d) - exp)))
        tot, ba, bb, ba0 = base_test(d, h)
        if tot < 20:
            real = h['load'] + HDR
            print('  base test: only %d intra-overlay jal (a data / text overlay): nothing to decide with. ASSUMING load + 0x40 like the code overlays (UNVERIFIED for this file).' % tot)
        else:
            real = h['load'] + HDR if bb >= ba else h['load']
            print('  base test: %d intra-overlay jal; function prologue (addiu sp,sp,-N) at the target: linked at %08x: %d (any addiu sp,sp,imm: %d) | linked at %08x: %d' % (tot, h['load'], ba, ba0, h['load'] + HDR, bb))
        print('  REAL CODE BASE %08x (%s)' % (real, 'load + 0x40: the file is mapped whole, header first' if real != h['load'] else 'load: header not mapped'))

        def off(addr): return HDR + addr - real
        def w(addr):
            o = off(addr)
            return struct.unpack_from('<I', d, o)[0] if 0 <= o <= len(d) - 4 else None
        code_end = real + h['tsz']
        data_end = code_end + h['dsz']
        print('  code %08x..%08x | data %08x..%08x | bss %08x..%08x' % (real, code_end, code_end, data_end, data_end, data_end + h['bsz']))
        # --- islands: prologue .. last jr ra (+ delay slot) in the data section
        pro = [x for x in range(code_end, data_end, 4) if w(x) is not None and is_prologue(w(x))]
        jrs = [x for x in range(code_end, data_end, 4) if w(x) == 0x03E00008]
        isl = None
        if pro and jrs and jrs[-1] > pro[0]:
            lo, hi = pro[0], jrs[-1] + 8
            if hi > data_end:
                print('  island candidate %08x..%08x leaves the data section: rejected' % (lo, hi))
            else:
                bad = [x for x in range(lo, hi, 4) if not decode_ok(w(x), x)]
                nj = sum(1 for x in jrs if lo <= x < hi)
                npro = sum(1 for x in pro if lo <= x < hi)
                print('  ISLAND %08x..%08x (%d bytes, %d words): %d prologues, %d jr ra, %d words r5900 cannot decode%s' % (lo, hi, hi - lo, (hi - lo) // 4, npro, nj, len(bad), '' if r5900 else ' (r5900 not importable: decode check skipped)'))
                if bad:
                    print('    undecodable: %s' % ', '.join('%08x:%08x' % (x, w(x)) for x in bad[:6]))
                else:
                    isl = (lo, hi)
                before = ' '.join('%08x' % w(x) for x in range(lo - 16, lo, 4))
                print('    words before the start: %s | first words: %s' % (before, ' '.join('%08x' % w(x) for x in range(lo, lo + 16, 4))))
                z = hi
                while z < data_end and w(z) == 0:
                    z += 4
                print('    last words: %s | then %d zero byte(s) to %08x' % (' '.join('%08x' % w(x) for x in range(hi - 16, hi, 4)), z - hi, z))
        else:
            print('  ISLAND none (data holds %d prologue(s), %d jr ra: no prologue .. jr ra pair)' % (len(pro), len(jrs)))
        # --- constructor / destructor tables
        for tab, nm, end in ((h['ctor'], 'ctor', h['dtor']), (h['dtor'], 'dtor', None)):
            if not (real <= tab < data_end + h['bsz']):
                print('  %s table %08x is outside the overlay image' % (nm, tab)); continue
            ents, x = [], tab
            lim = end if (end is not None and end > tab) else data_end
            while x < lim and w(x) is not None and w(x) not in (0, 0xFFFFFFFF) and len(ents) < 4096:
                ents.append(w(x)); x += 4
            msg = '  %s table %08x: %d entr%s' % (nm, tab, len(ents), 'y' if len(ents) == 1 else 'ies')
            if end is not None and end > tab:
                msg += ' (table runs to the dtor pointer %08x, %d bytes)' % (end, end - tab)
            if ents:
                msg += '; targets %08x..%08x' % (min(ents), max(ents))
                if isl:
                    msg += ', %d of %d inside the island' % (sum(1 for e in ents if isl[0] <= e < isl[1]), len(ents))
                msg += '; first: ' + ' '.join('%08x' % e for e in ents[:8])
            print(msg)
        # --- raw file and the lift argument
        stem = os.path.splitext(os.path.basename(path))[0]
        arg = '%s:%x:%x' % ('%s.raw' % stem if not a.raw else os.path.join(a.raw, stem + '.raw'), real, code_end)
        if isl:
            arg += ':%x-%x' % isl
        if a.raw:
            open(os.path.join(a.raw, stem + '.raw'), 'wb').write(d[HDR:])
            print('  wrote %s (%d bytes = file - 0x40)' % (os.path.join(a.raw, stem + '.raw'), len(d) - HDR))
        print('  lift.py argument: --overlay-set %s' % arg)
    return status


if __name__ == '__main__':
    sys.exit(main())

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""nps2ram (Nimbus 2.2, lane TOOLS; taught by Naruto Ultimate Ninja 5, SLES-55605): read EE RAM out of an NPS2 save state.

Why: a state saved by the native PS2 host (host-n6/nimbushost_ps2_state.c, `--save-state`) holds the whole machine at one frame. It is the
cheapest way to see what the GAME has put in memory: where an overlay really sits, what a structure looks like, which threads / tasks
exist, whether a code range in RAM equals a file. Every question during the UN5 bring-up ("is the overlay in RAM at 0x6C6D00 with its
header?", "is the task list built?") was answered this way with three scratch scripts. No emulator, no game run.

NPS2 file (see host-n6/nimbushost_ps2_state.h): 144-byte header = "NPS2" | u32 version | u32 flags (1 = body is zstd) | u32 pad |
u64 body_bytes | u64 body_fnv (FNV-1a 64 of the uncompressed body) | char game_id[16] | char elf_sha256[72] | u64 frame | u64 now |
u32 entry_count | u32 reserved; then the body: chunks "tag[4] | u32 version | u64 bytes | bytes padded to 16". Tags in order: MACH RAM_
SPR_ VUM_ IOP_ GS__ VU1_ IPU_ CARD [GSVM]. RAM_ is the 32 MB EE RAM, SPR_ the 16 KB scratchpad (0x70000000), VUM_ the 64 KB VU memory
(0x11000000).

Commands (python3 -I nps2ram.py STATE COMMAND ...; addresses are hex, 0x optional; inside a list expression plain numbers are DECIMAL; kseg0/kseg1 mirrors 0x8xxxxxxx / 0xAxxxxxxx are masked):
  info                         header, frame, chunk table (tag, version, bytes); --verify also checks the body FNV (slow in Python)
  dump LO:HI [-o FILE]         hexdump (16 bytes a row) or write the raw bytes
  words ADDR [N]               N 32-bit words (default 8) with the address, hex, signed value and a pointer hint
  find (--hex AABB.. | --ascii TEXT | --file PATH[:OFF:LEN]) [--limit N] [--align A]    search RAM, print hits
  cmp ADDR FILE [--offset O] [--length L]    compare RAM at ADDR with a file range word by word (first differences)
  list --gp GP --start EXPR [--skip-head] [--next OFF] [--fields OFF:TYPE:NAME,...] [--max N]   walk a linked list
         EXPR is a tiny expression: numbers, gp, +, -, and [EXPR] = the 32-bit word at that address, e.g. '[gp-748]'.
         --start gives the address of the head node; with --skip-head the walk begins at the head's next pointer. A node's next
         pointer is the word at +OFF (default 0); the list ends at 0. TYPE is u8 u16 s16 u32 s32 (a 4-byte field also prints as a pointer).
  --space ram|spr|vum          which chunk the addresses refer to (default ram)

Things to know: needs zstd to read compressed states: it uses Python 3.14's compression.zstd, else the `zstandard` module, else the
`zstd` command. Game addresses and gp are not stored in a form this tool decodes (the MACH chunk is a runtime struct): give gp yourself
(the value the game's crt0 loads into $gp, visible in the ELF's first instructions). The tool only reads; states stay where they are.
Status: written 2026-11-14 from ORCH's st.py / ovcmp.py / ovfind.py. See nps2ram.md and TTT/UN5_2_2/TOOLS-LOG.md for the proof runs.
"""
import argparse
import os
import struct
import subprocess
import sys

HDR = 144
SPACES = {'ram': ('RAM_', 0x2000000, 0x1FFFFFF, 0), 'spr': ('SPR_', 0x4000, 0x3FFF, 0x70000000), 'vum': ('VUM_', 0x10000, 0xFFFF, 0x11000000)}


def unzstd(b):
    try:
        from compression import zstd
        return zstd.decompress(b)
    except ImportError:
        pass
    try:
        import zstandard
        return zstandard.ZstdDecompressor().decompressobj().decompress(b)
    except ImportError:
        pass
    r = subprocess.run(['zstd', '-d', '-c'], input=b, capture_output=True)
    if r.returncode:
        raise SystemExit('nps2ram: cannot decompress the body (no compression.zstd, no zstandard, `zstd` failed: %s)' % r.stderr.decode()[:200])
    return r.stdout


class State:
    def __init__(self, path):
        f = open(path, 'rb').read()
        if f[:4] != b'NPS2':
            raise SystemExit('nps2ram: %s is not an NPS2 state' % path)
        self.path, self.size = path, len(f)
        self.version, self.flags = struct.unpack_from('<II', f, 4)
        self.body_bytes, self.body_fnv = struct.unpack_from('<QQ', f, 16)
        self.game_id = f[32:48].split(b'\0')[0].decode('latin-1')
        self.elf_sha = f[48:120].split(b'\0')[0].decode('latin-1')
        self.frame, self.now = struct.unpack_from('<QQ', f, 120)
        self.entry_count, = struct.unpack_from('<I', f, 136)
        self.body = unzstd(f[HDR:]) if self.flags & 1 else f[HDR:]
        if len(self.body) != self.body_bytes:
            raise SystemExit('nps2ram: body is %d bytes, the header says %d' % (len(self.body), self.body_bytes))
        self.chunks, o = {}, 0
        self.order = []
        while o + 16 <= len(self.body):
            tag = self.body[o:o + 4].decode('latin-1')
            ver, n = struct.unpack_from('<IQ', self.body, o + 4)
            self.chunks[tag] = (o + 16, n, ver)
            self.order.append(tag)
            o += 16 + ((n + 15) & ~15)

    def space(self, name):
        tag, size, mask, base = SPACES[name]
        if tag not in self.chunks:
            raise SystemExit('nps2ram: no %s chunk in this state' % tag)
        off, n, _ = self.chunks[tag]
        return self.body[off:off + n], mask, base

    def fnv(self):
        h = 1469598103934665603
        for b in self.body:
            h = ((h ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
        return h


class Mem:
    def __init__(self, st, space):
        self.m, self.mask, self.base = st.space(space)
        self.space = space

    def off(self, a):
        if self.space == 'ram':
            a &= 0x1FFFFFFF
        else:
            a -= self.base
        if not 0 <= a < len(self.m):
            raise SystemExit('nps2ram: address outside the %s chunk' % self.space)
        return a

    def r32(self, a):
        return struct.unpack_from('<I', self.m, self.off(a))[0]

    def bytes(self, a, n):
        o = self.off(a)
        return self.m[o:o + n]


def num(s, dec=False):
    """0x.. is hex; plain digits are hex for addresses, decimal inside an expression (dec=True)"""
    return int(s, 0) if s.lower().startswith(('0x', '-0x')) else int(s, 10 if dec else 16)


def evaluate(expr, mem, regs):
    toks, i = [], 0
    while i < len(expr):
        c = expr[i]
        if c.isspace():
            i += 1
        elif c in '[]+-':
            toks.append(c); i += 1
        else:
            j = i
            while j < len(expr) and expr[j] not in '[]+- ':
                j += 1
            toks.append(expr[i:j]); i = j
    pos = [0]

    def term():
        t = toks[pos[0]]
        pos[0] += 1
        if t == '[':
            v = add()
            if toks[pos[0]] != ']':
                raise SystemExit('nps2ram: missing ] in %r' % expr)
            pos[0] += 1
            return mem.r32(v)
        if t in regs:
            return regs[t]
        return num(t, True)

    def add():
        v = term()
        while pos[0] < len(toks) and toks[pos[0]] in '+-':
            op = toks[pos[0]]
            pos[0] += 1
            v = v + term() if op == '+' else v - term()
        return v & 0xFFFFFFFF
    v = add()
    if pos[0] != len(toks):
        raise SystemExit('nps2ram: cannot parse %r' % expr)
    return v


def hexdump(base, data):
    for k in range(0, len(data), 16):
        row = data[k:k + 16]
        print('%08x  %-47s  %s' % (base + k, ' '.join('%02x' % b for b in row), ''.join(chr(b) if 32 <= b < 127 else '.' for b in row)))


def main():
    ap = argparse.ArgumentParser(description='read EE RAM out of an NPS2 save state')
    ap.add_argument('state')
    ap.add_argument('command', choices=['info', 'dump', 'words', 'find', 'cmp', 'list'])
    ap.add_argument('args', nargs='*')
    ap.add_argument('--space', choices=list(SPACES), default='ram')
    ap.add_argument('-o', '--out')
    ap.add_argument('--verify', action='store_true')
    ap.add_argument('--hex'); ap.add_argument('--ascii'); ap.add_argument('--file')
    ap.add_argument('--limit', type=int, default=20); ap.add_argument('--align', type=int, default=1)
    ap.add_argument('--offset', type=lambda x: int(x, 0), default=0); ap.add_argument('--length', type=lambda x: int(x, 0))
    ap.add_argument('--gp'); ap.add_argument('--start'); ap.add_argument('--skip-head', action='store_true')
    ap.add_argument('--next', type=lambda x: int(x, 0), default=0)
    ap.add_argument('--fields', default=''); ap.add_argument('--max', type=int, default=64)
    ap.add_argument('--reg', action='append', default=[], help='NAME=VALUE for the list expression')
    a = ap.parse_args()
    st = State(a.state)
    if a.command == 'info':
        print('%s: %d bytes, NPS2 v%d, flags %d (%s)' % (a.state, st.size, st.version, st.flags, 'zstd body' if st.flags & 1 else 'raw body'))
        print('game_id %s | elf_sha256 %s | frame %d | now %d cycles | entry_count %d' % (st.game_id, st.elf_sha[:16], st.frame, st.now, st.entry_count))
        print('body %d bytes, FNV-1a 64 in header %016x%s' % (st.body_bytes, st.body_fnv, ''))
        for t in st.order:
            off, n, ver = st.chunks[t]
            print('  chunk %s v%-6d %10d bytes at body+0x%x' % (t, ver, n, off - 16))
        if a.verify:
            print('body FNV computed %016x: %s' % (st.fnv(), 'MATCH' if st.fnv() == st.body_fnv else 'DIFFERENT'))
        return 0
    mem = Mem(st, a.space)
    if a.command == 'dump':
        lo, hi = [num(x) for x in a.args[0].split(':')]
        data = mem.bytes(lo, hi - lo)
        if a.out:
            open(a.out, 'wb').write(data)
            print('wrote %d bytes (%08x..%08x) to %s' % (len(data), lo, hi, a.out))
        else:
            hexdump(lo, data)
    elif a.command == 'words':
        addr = num(a.args[0])
        n = int(a.args[1], 0) if len(a.args) > 1 else 8
        for k in range(n):
            v = mem.r32(addr + 4 * k)
            sv = v - (1 << 32) if v & 0x80000000 else v
            hint = ''
            try:
                if 0x100000 <= v < 0x2000000 and not v & 3:
                    hint = '-> ram word %08x' % mem.r32(v)
            except SystemExit:
                pass
            print('%08x  %08x  %11d  %s' % (addr + 4 * k, v, sv, hint))
    elif a.command == 'find':
        if a.hex:
            pat = bytes.fromhex(a.hex.replace(' ', ''))
        elif a.ascii is not None:
            pat = a.ascii.encode('latin-1')
        elif a.file:
            f, _, rest = a.file.partition(':')
            d = open(f, 'rb').read()
            if rest:
                o, _, n = rest.partition(':')
                o = int(o, 0)
                d = d[o:o + int(n, 0)] if n else d[o:]
            pat = d
        else:
            raise SystemExit('nps2ram find: give --hex, --ascii or --file')
        print('searching %d byte(s) in %s (%d bytes)' % (len(pat), a.space, len(mem.m)))
        hits, i = 0, mem.m.find(pat)
        while i >= 0 and hits < a.limit:
            if (i + mem.base) % a.align == 0:
                print('  hit at %08x' % (i + mem.base))
                hits += 1
            i = mem.m.find(pat, i + 1)
        print('%d hit(s)%s' % (hits, ' (limit reached)' if hits >= a.limit and i >= 0 else ''))
    elif a.command == 'cmp':
        addr = num(a.args[0])
        d = open(a.args[1], 'rb').read()
        d = d[a.offset:a.offset + a.length] if a.length else d[a.offset:]
        ram = mem.bytes(addr, len(d))
        diff = [k for k in range(0, len(d) - 3, 4) if ram[k:k + 4] != d[k:k + 4]]
        print('%08x..%08x vs %s[%#x:+%#x]: %d of %d words differ' % (addr, addr + len(d), a.args[1], a.offset, len(d), len(diff), len(d) // 4))
        for k in diff[:10]:
            print('   %08x ram %08x file %08x' % (addr + k, struct.unpack_from('<I', ram, k)[0], struct.unpack_from('<I', d, k)[0]))
        return 1 if diff else 0
    elif a.command == 'list':
        regs = {'gp': num(a.gp)} if a.gp else {}
        for r in a.reg:
            k, _, v = r.partition('=')
            regs[k] = num(v)
        if not a.start:
            raise SystemExit('nps2ram list: --start EXPR is required')
        node = evaluate(a.start, mem, regs)
        print('head node %08x' % node)
        if a.skip_head:
            node = mem.r32(node + a.next)
        flds = []
        for f in filter(None, a.fields.split(',')):
            off, typ, name = f.split(':')
            flds.append((int(off, 0), typ, name))
        seen = set()
        for k in range(a.max):
            if node == 0 or node in seen:
                print('end: %s' % ('next = 0' if node == 0 else 'LOOP back to %08x' % node))
                break
            seen.add(node)
            nxt = mem.r32(node + a.next)
            cols = []
            for off, typ, name in flds:
                raw = mem.bytes(node + off, 4)
                v = {'u8': raw[0], 'u16': struct.unpack_from('<H', raw)[0], 's16': struct.unpack_from('<h', raw)[0],
                     'u32': struct.unpack_from('<I', raw)[0], 's32': struct.unpack_from('<i', raw)[0]}[typ]
                cols.append('%s=%s' % (name, '%08x' % v if typ == 'u32' else ('%d' % v if typ in ('s16', 's32') else '%04x' % v)))
            print('node %08x next %08x %s' % (node, nxt, ' '.join(cols)))
            node = nxt
        else:
            print('stopped after %d nodes (--max)' % a.max)
    return 0


if __name__ == '__main__':
    sys.exit(main())

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""strref_name.py DOL SYMBOLS OUT.tsv: name functions from the diagnostic strings they reference (dev-only).

Middleware such as CRI ADX / Sofdec (and parts of the Dolphin SDK) prints its own function name in its error
strings: "E1122615: mwPlyRelCurFrm: handle is invalid.", "mwsffrm_DecideFrmType() : Invalid Pstruct",
"DEMOInit: invalid TV format". A function that loads the address of such a string (lis/addi, lis/ori, or an
r2/r13 small-data offset) is proposed under that name. A name is written only when exactly one function
references strings carrying it and every name-string that function references agrees.
SYMBOLS is a decomp-toolkit symbols.txt (boundaries). OUT: addr, size, name, nstrings, example string."""
import collections, re, struct, sys

SYM = re.compile(r'^(\S+) = (\.[\w.]+):0x([0-9A-Fa-f]+); // type:function size:0x([0-9A-Fa-f]+)')
IDENT = r'([A-Za-z_][A-Za-z0-9_]{3,})'
PATS = [re.compile(r'^E?\d{6,}\s*:?\s*' + IDENT + r'\s*(?:\(\s*\))?\s*:'),   # CRI error codes
        re.compile(r'^' + IDENT + r'\s*\(\s*\)\s*:'),                        # name() :
        re.compile(r'^' + IDENT + r'\s*:\s')]                                  # name: text (checked below)

def looks_like_function(n):
    # needs an inner lowercase->uppercase step or an underscore after a lowercase letter; skips module tags
    # like CDFS / MWSFD / ERROR
    return bool(re.search(r'[a-z][A-Z]|[a-z0-9]_[A-Za-z]|^[A-Z]{2,}[a-z]', n)) and not n.isupper()

def main():
    dol, symf, out = sys.argv[1:4]
    d = open(dol, 'rb').read()
    off = struct.unpack('>18I', d[0:72]); addr = struct.unpack('>18I', d[72:144]); size = struct.unpack('>18I', d[144:216])
    secs = [(addr[i], off[i], size[i]) for i in range(18) if size[i]]
    def rd(a, n):
        for b, o, s in secs:
            if b <= a and a + n <= b + s: return d[o + a - b:o + a - b + n]
        return None
    def cstr(a):
        for b, o, s in secs:
            if b <= a < b + s:
                e = d.find(b'\0', o + a - b, o + s)
                if e < 0 or e - (o + a - b) > 300: return None
                t = d[o + a - b:e]
                try: return t.decode('ascii')
                except UnicodeDecodeError: return None
        return None
    def strname(a):
        t = cstr(a)
        if not t or len(t) < 6: return None
        for i, p in enumerate(PATS):
            m = p.match(t)
            if m and (i < 2 or looks_like_function(m.group(1))): return m.group(1), t
        return None
    fns = []
    for l in open(symf):
        m = SYM.match(l)
        if m: fns.append((int(m.group(3), 16), int(m.group(4), 16)))
    # small-data bases from __init_registers (lis/ori r2 and r13 in the first code)
    r2 = r13 = None
    b0, o0, s0 = secs[0]
    regs = {}
    for a in range(b0, b0 + min(s0, 0x4000), 4):
        w = struct.unpack('>I', rd(a, 4))[0]; op = w >> 26; rD = (w >> 21) & 31; rA = (w >> 16) & 31; imm = w & 0xFFFF
        if op == 15 and rA == 0: regs[rD] = imm << 16
        elif op == 24 and rD in regs and rD == rA:
            regs[rA] = regs[rD] | imm
            if rA == 2 and r2 is None: r2 = regs[2]
            if rA == 13 and r13 is None: r13 = regs[13]
    refs = collections.defaultdict(list)   # function -> [(name, string)]
    for fa, fs in fns:
        hi = {}
        for a in range(fa, fa + fs, 4):
            b = rd(a, 4)
            if b is None: break
            w = struct.unpack('>I', b)[0]; op = w >> 26; rD = (w >> 21) & 31; rA = (w >> 16) & 31
            simm = struct.unpack('>h', b[2:4])[0]; uimm = w & 0xFFFF
            target = None
            if op == 15:                                   # lis / addis
                if rA == 0: hi[rD] = uimm << 16
                else: hi.pop(rD, None)
                continue
            if op == 14:                                   # addi / li
                if rA in hi: target = (hi[rA] + simm) & 0xFFFFFFFF
                elif rA == 2 and r2: target = (r2 + simm) & 0xFFFFFFFF
                elif rA == 13 and r13: target = (r13 + simm) & 0xFFFFFFFF
                hi.pop(rD, None)
            elif op == 24:                                 # ori
                if rD in hi: target = hi[rD] | uimm      # ori rA, rS(=rD field), imm
                hi.pop(rA, None)
            if target is not None:
                r = strname(target)
                if r: refs[(fa, fs)].append(r)
    users = collections.defaultdict(set)
    for f, l in refs.items():
        for n, t in l: users[n].add(f)
    n_ok = 0
    with open(out, 'w') as w:
        for (fa, fs), l in sorted(refs.items()):
            names = {n for n, _ in l}
            if len(names) != 1: continue
            n = names.pop()
            if len(users[n]) != 1: continue
            w.write('%08X\t%X\t%s\t%d\t%s\n' % (fa, fs, n, len(l), l[0][1].replace('\t', ' ').replace('\n', ' ').replace('\r', ' ')[:100]))
            n_ok += 1
    print('strref: %d functions named from their own diagnostic strings (%d referencing name-strings; r2=%s r13=%s)'
          % (n_ok, len(refs), hex(r2) if r2 else None, hex(r13) if r13 else None))

if __name__ == '__main__':
    main()

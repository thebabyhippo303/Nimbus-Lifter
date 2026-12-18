#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import re, sys, os, glob, collections
# katam src: every BIOS decompress call -> (symbols in its source arg, or in its function if the arg is a local), destination class, file:line
root = sys.argv[1]
CALL = re.compile(r'\b(LZ77UnComp(?:Vram|Wram)|RLUnComp(?:Vram|Wram)|HuffUnComp\w*|Diff\w*UnFilter\w*)\s*\(')
SYM = re.compile(r'\b([gs][A-Z][A-Za-z0-9_]*)\b')
def screen_dst(text, f, dst):
    """True when the destination is 'VRAM + n' (or (void*)VRAM + n) and the same function sets a BG's screen base to n
    (REG_BGxCNT / gBgCntRegs[x] = .. BGCNT_SCREENBASE(n / 0x800)): e.g. init.c:80-90, BG0 screen 4 = VRAM + 0x2000 is a tilemap"""
    m = re.fullmatch(r'\s*(?:\([^)]*\)\s*)*VRAM\s*\+\s*(0x[0-9A-Fa-f]+|\d+)\s*', dst)
    if not m or not f:
        return False
    off = int(m.group(1), 0)
    return off % 0x800 == 0 and any(int(b, 0) == off // 0x800 for b in re.findall(r'BGCNT_SCREENBASE\((0x[0-9A-Fa-f]+|\d+)\)', text[f[0]:f[1]]))


out = []
for path in sorted(glob.glob(os.path.join(root, 'src', '*.c'))):
    text = open(path, errors='replace').read()
    # function bodies: top-level '{' ... matching '}'
    funcs = []; depth = 0; start = None
    for i, ch in enumerate(text):
        if ch == '{':
            if depth == 0: start = i
            depth += 1
        elif ch == '}':
            depth -= 1
            if depth == 0 and start is not None: funcs.append((start, i)); start = None
    for m in CALL.finditer(text):
        # the argument list up to the matching ')'
        i = m.end(); d = 1
        while d and i < len(text):
            d += {'(': 1, ')': -1}.get(text[i], 0); i += 1
        args = text[m.end():i - 1]
        # split first arg at top-level comma
        d = 0; cut = len(args)
        for j, ch in enumerate(args):
            if ch in '([': d += 1
            elif ch in ')]': d -= 1
            elif ch == ',' and d == 0: cut = j; break
        src, dst = args[:cut], args[cut + 1:]
        line = text.count('\n', 0, m.start()) + 1
        syms = set(SYM.findall(src)); scope = 'arg'
        f = next(((a, b) for a, b in funcs if a <= m.start() <= b), None)
        fname = '-'
        if f:
            head = text[max(0, f[0] - 300):f[0]]
            fm = re.findall(r'\b([A-Za-z_][A-Za-z0-9_]*)\s*\([^;{}]*\)\s*$', head)
            fname = fm[-1] if fm else '-'
        if not syms and f:
            body = text[f[0]:f[1]]
            base = re.match(r'\s*(?:\([^)]*\)\s*)*([A-Za-z_][A-Za-z0-9_]*)', src)
            if base:
                var = base.group(1); seen = {var}; todo = [var]
                while todo:   # follow 'var = expr;' assignments, and the variables those use, inside the function
                    v = todo.pop()
                    for rhs in re.findall(r'\b' + re.escape(v) + r'\s*=\s*([^;]*);', body):
                        syms |= set(SYM.findall(rhs))
                        for w in re.findall(r'\b([a-z_][A-Za-z0-9_]*)\b', rhs):
                            if w not in seen and w not in ('const', 'struct', 'void', 'u8', 'u16', 'u32', 's16', 's32'):
                                seen.add(w); todo.append(w)
            scope = 'assigned' if syms else 'unresolved'
        fn = m.group(1)
        if 'Wram' in fn: cls = 'wram-data'
        elif re.search(r'0x0?601|0x0?6010000|OBJ_VRAM|0x6010000', dst): cls = 'obj-tiles'
        elif re.search(r'BG_SCREEN_ADDR|tilemapVram|0x0?600[EF]|0x600[EF]', dst) or 'Tilemap' in src or 'tilemap' in src: cls = 'bg-map'
        elif screen_dst(text, f, dst): cls = 'bg-map'
        else: cls = 'bg-tiles'
        out.append((os.path.basename(path), line, fn, cls, scope, ' '.join(sorted(syms)), src.strip()[:60], fname))
for o in out: print('%s:%d\t%s\t%s\t%s\t%s\t%s\t%s' % o)

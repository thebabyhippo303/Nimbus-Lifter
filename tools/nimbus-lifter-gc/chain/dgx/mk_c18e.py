#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import json, os, re, subprocess, sys
from pathlib import Path
# kit copy (2026-10-29): NIMBUS_DGX_CONFIG (a game's dgx.json, kit/chain/dgx/dgx_game.py) gives the game's addresses;
# without it every value is Sagas's and the output is the original tool's. A game without matched C has no sqrtf hy_.
_CFG = json.load(open(os.environ['NIMBUS_DGX_CONFIG'])) if os.environ.get('NIMBUS_DGX_CONFIG') else None
def _cfg(key, sagas):
    return _CFG[key] if _CFG is not None else sagas
SRC, DST = map(Path, sys.argv[1:3])
assert not DST.exists(), f'{DST} exists'

BLOCK = re.compile(r'(?P<ind>[ \t]*)if \(sagas_gp_direct && nimbus_gx_stream\) \{  /\* Direct GX: the same stores, then typed records \*/\n'
                   r'(?P=ind)    unsigned char cg_gpb\[(?P<n>\d+)\];\n'
                   r'(?P=ind)    unsigned char \*const cg_gp_dst = cg_gpb;\n'
                   r'(?P<body>.*?)'
                   r'(?P<call>(?P=ind)    ngx_gp_block\(cg_gpb, (?P=n)u\);\n)', re.S)
STORE = re.compile(r'const u(?P<bits>8|16|32) cg_gp_value = (?P<expr>[^;]*);\n[ \t]*memcpy\(cg_gp_dst \+ (?P<off>\d+)u, &cg_gp_value, (?P<sz>\d)u\);')
REG = re.compile(r'^(?:PPC_BE(?:16|32)\()?\(u(?:8|16|32)\)\(\(u(?:8|16|32)\)(r_G\d+)\)\)?$')
CONST = [re.compile(r'^\(u32\)\(s32\)\((-?\d+)\)$'), re.compile(r'^\(\(u32\)\(s32\)\((-?\d+)\) << 16\)$'), re.compile(r'^\(u32\)\((\d+)u?\)$')]
SIZES = {0x61: 5, 0x08: 6, 0x20: 5, 0x28: 5, 0x30: 5, 0x38: 5, 0x40: 9, 0x48: 1}


def reg_value(reg, text):
    """The constant a register holds at the end of text (its last assignment there), or None."""
    a = list(re.finditer(re.escape(reg) + r' = ([^;\n]*);', text))
    if not a:
        return None
    rhs = a[-1].group(1).strip()
    for i, c in enumerate(CONST):
        m = c.fullmatch(rhs)
        if m:
            v = int(m.group(1))
            return ((v << 16) if i == 1 else v) & 0xFFFFFFFF
    return None


def block_bytes(before, body, n):
    """Known byte values of the block (None: computed at run time)."""
    b = [None] * n
    for m in STORE.finditer(body):
        off, sz, bits = int(m['off']), int(m['sz']), int(m['bits'])
        r = REG.fullmatch(m['expr'].strip())
        if not r or sz * 8 != bits or off + sz > n:
            continue
        v = reg_value(r.group(1), before + body[:m.start()])
        if v is None:
            continue
        v &= (1 << bits) - 1
        for k in range(sz):
            b[off + k] = (v >> (8 * (sz - 1 - k))) & 0xFF
    return b


def plan(b, n):
    """The leading commands of known shape: [(kind, offset, size or count)], and where they end."""
    cmds, o = [], 0
    while o < n:
        op = b[o]
        if op is None:
            break
        if op == 0x00:
            r = 0
            while o + r < n and b[o + r] == 0x00:
                r += 1
            cmds.append(('nop', o, r)); o += r
            continue
        if op == 0x10:
            if o + 5 > n:
                break
            if b[o + 1] is not None and b[o + 2] is not None:
                k = ((b[o + 1] << 8) | b[o + 2]) + 1
                if k > 16 or o + 5 + 4 * k > n:
                    break
            else:
                rest = n - o - 5
                if rest <= 0 or rest % 4 or rest // 4 > 16:
                    break
                k = rest // 4
            cmds.append(('xf', o, k)); o += 5 + 4 * k
            continue
        size = SIZES.get(op)
        if size is None or o + size > n:
            break
        cmds.append((op, o, size)); o += size
    return cmds, o


def records(cmds, buf, ind):
    out = []
    for kind, o, x in cmds:
        if kind == 'nop':
            out.append(f'ngx_account(ngx_s, {x}u);')
        elif kind == 'xf':
            out.append(f'{{ uint32_t ngx_w[{x}]; for (unsigned ngx_j = 0; ngx_j < {x}u; ngx_j++) ngx_w[ngx_j] = ngx__be32({buf} + {o + 5}u + 4u * ngx_j); '
                       f'ngx_xf(ngx_s, ngx__be32({buf} + {o + 1}u) & 0xFFFFu, ngx_w, {x}u); }}')
        elif kind == 0x61:
            out.append(f'ngx_bp(ngx_s, {buf}[{o + 1}], ngx__be32({buf} + {o + 1}u) & 0xFFFFFFu);')
        elif kind == 0x08:
            out.append(f'ngx_cp(ngx_s, {buf}[{o + 1}], ngx__be32({buf} + {o + 2}u));')
        elif kind in (0x20, 0x28, 0x30, 0x38):
            out.append(f'ngx_xf_indexed(ngx_s, 0x{kind:02X}u, ngx__be32({buf} + {o + 1}u));')
        elif kind == 0x40:
            out.append(f'ngx_call_dl(ngx_s, ngx__be32({buf} + {o + 1}u), ngx__be32({buf} + {o + 5}u));')
        elif kind == 0x48:
            out.append('ngx_invalidate_vtx(ngx_s);')
    return ''.join(f'{ind}{r}\n' for r in out)


def guard(cmds, buf):
    g = []
    for kind, o, x in cmds:
        if kind == 'nop':
            g += [f'{buf}[{o + k}] == 0x00u' for k in range(x)]
        elif kind == 'xf':
            g += [f'{buf}[{o}] == 0x10u', f'(ngx__be32({buf} + {o + 1}u) >> 16) == {x - 1}u']
        else:
            g.append(f'{buf}[{o}] == 0x{kind:02X}u')
    return ' && '.join(g)


READY = 'sagas_gp_n == 0u && !nimbus_gx_draw_open && !nimbus_gx_draw_raw'
sites = []


def static_blocks(t, name):
    out, pos, n_done = [], 0, 0
    for m in BLOCK.finditer(t):
        n, ind, body = int(m['n']), m['ind'], m['body']
        b = block_bytes(t[:m.start()], body, n)
        cmds, end = plan(b, n)
        if not cmds:
            continue
        line = t.count('\n', 0, m.start('call')) + 1
        new_call = (f'{ind}    if (__builtin_expect({READY} && {guard(cmds, "cg_gpb")}, 1)) {{  /* C18B: records straight from the stores */\n'
                    f'{ind}        NimbusGxStream* const ngx_s = nimbus_gx_stream;\n'
                    f'{ind}        nimbus_gx_tail_n = 0;\n'
                    + records(cmds, 'cg_gpb', ind + '        ')
                    + (f'{ind}        ngx__decode(ngx_s, cg_gpb + {end}u, {n - end}u);\n' if end < n else '')
                    + f'{ind}    }} else ngx_gp_block(cg_gpb, {n}u);\n')
        out.append(t[pos:m.start('call')]); out.append(new_call); pos = m.end('call'); n_done += 1
        shape = ' '.join(('NOPx%d' % x) if k == 'nop' else ('XFx%d' % x) if k == 'xf' else '%02X' % k for k, o, x in cmds)
        sites.append((name, line, 'static-records', f'{n} bytes: {shape}' + (f' + {n - end} decoded' if end < n else '')))
    out.append(t[pos:])
    return ''.join(out), n_done


subprocess.run(['cp', '-al', str(SRC), str(DST)], check=True)
changed = {}
for f in sorted((SRC / 'funcs').glob('*.c')):
    t = f.read_text(errors='surrogateescape')
    u, n = static_blocks(t, f'funcs/{f.name}') if 'ngx_gp_block(cg_gpb' in t else (t, 0)
    if u != t:
        changed[f.relative_to(SRC)] = u
for b in sorted((DST / 'unity').glob('*.c')):
    t = b.read_text(errors='surrogateescape')
    t = t.replace(str(SRC), str(DST))
    os.unlink(b); b.write_text(t, errors='surrogateescape')
for rel, t in changed.items():
    p = DST / rel
    os.unlink(p); p.write_text(t, errors='surrogateescape')
man = json.loads((SRC / 'MANIFEST.json').read_text())
kinds = {}
for s in sites:
    kinds[s[2]] = kinds.get(s[2], 0) + 1
man.update(tree=str(DST), parent=str(SRC), c18b={'sites': len(sites), 'files': len(changed), 'kinds': kinds})
os.unlink(DST / 'MANIFEST.json'); (DST / 'MANIFEST.json').write_text(json.dumps(man, indent=1))
with open(DST / 'C18E_SITES.tsv', 'w') as w:
    w.write('file\tline\tkind\tshape\n')
    for s in sites:
        w.write('\t'.join(map(str, s)) + '\n')
print(f'{DST.name}: {len(sites)} C18B sites in {len(changed)} files: {kinds}')

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
import json, os, re, shutil, subprocess, sys
from pathlib import Path
_CFG = json.load(open(os.environ['NIMBUS_DGX_CONFIG'])) if os.environ.get('NIMBUS_DGX_CONFIG') else None
def _cfg(key, sagas):
    return _CFG[key] if _CFG is not None else sagas
def _ra(text, sagas_addr, game_addr):  # Sagas address -> game address in a code template (8 hex digits)
    return text.replace(sagas_addr, game_addr) if _CFG is not None else text
SRC, DST = map(Path, sys.argv[1:3])
assert not DST.exists(), f'{DST} exists'
subprocess.run(['cp', '-al', str(SRC), str(DST)], check=True)
INC = '#include "nimbus_hand_gx.h"  /* Direct GX */\n'

GPB = re.compile(r'(?P<ind>[ \t]*)/\* gpbatch: (?P<k>\d+) stores, (?P<n>\d+) bytes \*/\n'
                 r'(?P=ind)if \(sagas_gp_direct && sagas_gp_n <= SAGAS_GP_CAP - (?P<n2>\d+)u\) \{\n'
                 r'(?P=ind)    unsigned char \*const cg_gp_dst = sagas_gp_buf \+ sagas_gp_n;\n'
                 r'(?P<body>.*?)'
                 r'(?P=ind)    sagas_gp_n \+= (?P<n3>\d+)u;\n'
                 r'(?P=ind)\} else \{\n', re.S)

SETARRAY_OLD = '''                unsigned char *gx_d = sagas_gp_buf + sagas_gp_n;
                const u32 gx_be_base = PPC_BE32(gx_base), gx_be_stride = PPC_BE32(gx_stride);
                gx_d[0] = 8; gx_d[1] = (u8)(gx_r6 | 0xA0u);
                memcpy(gx_d + 2, &gx_be_base, 4); sagas_gp_n += 6u;
                if (gx_state) cg_inl_write32_gp(ctx, gx_a, gx_base);
                gx_d[6] = 8; gx_d[7] = (u8)(gx_r6 | 0xB0u);
                memcpy(gx_d + 8, &gx_be_stride, 4); sagas_gp_n += 6u;
                if (gx_state) cg_inl_write32_gp(ctx, gx_b, gx_stride);
'''
SETARRAY_NEW = '''                if (nimbus_gx_stream) {  /* Direct GX: GXSetArray = CP A0+n base, CP B0+n stride */
                    NimbusGxStream* const gx_s = ngx_ready();
                    ngx_cp(gx_s, gx_r6 | 0xA0u, gx_base);
                    if (gx_state) cg_inl_write32_gp(ctx, gx_a, gx_base);
                    ngx_cp(gx_s, gx_r6 | 0xB0u, gx_stride);
                    if (gx_state) cg_inl_write32_gp(ctx, gx_b, gx_stride);
                } else {
''' + ''.join('    ' + l + '\n' for l in SETARRAY_OLD.rstrip('\n').split('\n')) + '''                }
'''
MTX, NATIVES, SYM = {}, {}, {}
GX_LIB = tuple(int(x, 16) for x in _cfg('gx_lib', ['802DF000', '802E6200']))  # the GX SDK library's code (Sagas: GXInit 802DF5D8 ... GXSetGPMetric 802E60AC)
# GX library functions without a Direct GX scope: the profile's gx_scope_skip, for functions a
# game calls while a draw is open to write its vertices (GXDrawCubeFace). Sagas: none
# (per-thread scope counts make sleeping calls safe).
SCOPE_SKIP = set(_CFG.get('gx_scope_skip', [])) if _CFG is not None else set()
def scoped(name):
    m = re.match(r'func_([0-9A-F]{8})\.c$', name)
    if not m:
        return None
    a = m.group(1)
    if a in SCOPE_SKIP:
        return None
    kind = 1 if GX_LIB[0] <= int(a, 16) < GX_LIB[1] else 2
    return (a, SYM.get(a, '?') + (' (SDK)' if kind == 1 else ' (game)'), kind)
SCOPE_WRAP = '''
/* Direct GX scope (step 12, kind {k}): the gather-pipe commands of this call leave as typed records. */
void func_{a}(CPUState* ctx) {{
    uint32_t* const ngx_d = sagas_gp_direct && nimbus_gx_stream != 0 ? ngx_scope_enter({k}) : 0;
    func_{a}_ngxs(ctx);
    if (ngx_d) ngx_scope_exit(ngx_d);
}}
'''
# GXBegin (C6): the hooked header block's Direct GX branch opens the draw instead of passing its 3 bytes on
C6_FILE = 'func_%s.c' % _cfg('GXBegin', '802E2CA8')
C6_OLD = '''        // 802E2D54: sth     r30, -32768(r3)
        {
            u32 ea = r_G3 + (u32)(s32)(-32768);
            const u16 cg_gp_value = PPC_BE16((u16)((u16)r_G30));
            memcpy(cg_gp_dst + 1u, &cg_gp_value, 2u);
        }
        ngx_gp_block_cont(cg_gpb, 3u);
'''
C6_OLD = _ra(C6_OLD, '802E2D54', _cfg('GXBegin_sth', '802E2D54'))
C6_NEW = '''        // 802E2D54: sth     r30, -32768(r3)
        {
            u32 ea = r_G3 + (u32)(s32)(-32768);
            const u16 cg_gp_value = PPC_BE16((u16)((u16)r_G30));
            memcpy(cg_gp_dst + 1u, &cg_gp_value, 2u);
        }
        {   /* Direct GX C6: the draw opens here; it leaves as one record once its vertices are in. Vertex size for
               the format the GPU will use (the opcode's low 3 bits) from __GXData (r13 - 23240): VCD lo / hi at
               20 / 24, VAT A / B / C at 28 / 60 / 92 + 4 x format - flushed to the CP by this GXBegin's dirty-state
               pass above. Guest RAM reads only. */
            const u32 ngx_gd = mem_read32(ctx, ctx->gpr[13] + (u32)(s32)(-23240));
            const u32 ngx_fm = cg_gpb[0] & 7u;
            ngx_begin(cg_gpb[0], ((u32)cg_gpb[1] << 8) | cg_gpb[2],
                      ngx_vertex_size(mem_read32(ctx, ngx_gd + 20u), mem_read32(ctx, ngx_gd + 24u),
                                      mem_read32(ctx, ngx_gd + 28u + 4u * ngx_fm), mem_read32(ctx, ngx_gd + 60u + 4u * ngx_fm),
                                      mem_read32(ctx, ngx_gd + 92u + 4u * ngx_fm)));
        }
'''
C6_NEW = _ra(C6_NEW, '802E2D54', _cfg('GXBegin_sth', '802E2D54'))
if _CFG is not None:   # __GXData's small-data slot: (base register, offset) as the game's GXBegin loads it
    C6_NEW = C6_NEW.replace('ctx->gpr[13] + (u32)(s32)(-23240)', 'ctx->gpr[%d] + (u32)(s32)(%d)' % tuple(_CFG['gxdata']))
    C6_NEW = C6_NEW.replace('from __GXData (r13 - 23240)', 'from __GXData (r%d %+d)' % tuple(_CFG['gxdata']))
# The register GXBegin keeps the vertex count in when it stores the header (Sagas: r30).
_COUNT = (_CFG or {}).get('GXBegin_count_reg', 30)
if _COUNT != 30:
    C6_OLD = C6_OLD.replace('sth     r30', 'sth     r%d' % _COUNT).replace('r_G30', 'r_G%d' % _COUNT)
    C6_NEW = C6_NEW.replace('sth     r30', 'sth     r%d' % _COUNT).replace('r_G30', 'r_G%d' % _COUNT)
sites = []
skipped = []  # gpbatch blocks left on the byte path: (file, line, why)
# A block is hooked only when it starts a command: its first store writes a compile-time constant command opcode
# (the GX SDK writes a command's opcode byte as a constant; GX forbids state commands between GXBegin and GXEnd, so such
# a block is at a command boundary). A block whose first byte comes from memory or arithmetic continues a command an
# earlier store began (an opcode byte written out of the batch) or is vertex data, and decoding it as commands would be
# wrong: it keeps the byte path (C3 hooks those writers whole).
FIRST = re.compile(r'const u(8|16|32) cg_gp_value = (?:PPC_BE(?:16|32)\()?\(u(?:8|16|32)\)\(\(u(?:8|16|32)\)(r_G\d+)\)')
OPCODES = {0x61, 0x10, 0x08, 0x40, 0x20, 0x28, 0x30, 0x38, 0x48, 0x00}


def first_opcode(text_before, body):
    fm = FIRST.search(body)
    if not fm:
        return None
    size, reg = int(fm.group(1)), fm.group(2)
    a = list(re.finditer(re.escape(reg) + r' = ([^;]*);', text_before))
    if not a:
        return None
    k = re.fullmatch(r'\(u32\)\(s32\)\((-?\d+)\)', a[-1].group(1))
    if not k:
        return None
    v = int(k.group(1)) & 0xFFFFFFFF
    return (v >> (size - 8)) & 0xFF if size > 8 else v & 0xFF


def add_include(t, name):
    if INC in t:
        return t
    for anchor in ('#include "sagas_dc.h"\n',):
        if anchor in t:
            return t.replace(anchor, anchor + INC, 1)
    m = re.search(r'^#include [^\n]*\n', t, re.M)
    assert m, name
    return t[:m.end()] + INC + t[m.end():]


def hook_gpbatch(t, name):
    out, pos, n = [], 0, 0
    for m in GPB.finditer(t):
        ind, body, nb = m['ind'], m['body'], m['n']
        assert m['n2'] == nb == m['n3'], (name, m.start())
        for bad in ('goto ', 'return', 'sagas_gp_n', 'label_', 'cg_gp_dst ='):
            assert bad not in body, (name, bad, m.start())
        line = t.count('\n', 0, m.start()) + 1
        op = first_opcode(t[:m.start()], body)
        cont = op not in OPCODES  # may continue a command: decoded only behind the hook's own tail (ngx_gp_block_cont)
        if cont:
            skipped.append((name, line, 'continuation block, first byte ' + (f'0x{op:02X}' if op is not None else 'not a constant')))
        new = (f'{ind}/* gpbatch: {m["k"]} stores, {nb} bytes */\n'
               f'{ind}if (sagas_gp_direct && nimbus_gx_stream) {{  /* Direct GX: the same stores, then typed records */\n'
               f'{ind}    unsigned char cg_gpb[{nb}];\n'
               f'{ind}    unsigned char *const cg_gp_dst = cg_gpb;\n'
               f'{body}'
               f'{ind}    {"ngx_gp_block_cont" if cont else "ngx_gp_block"}(cg_gpb, {nb}u);\n'
               f'{ind}}} else if (sagas_gp_direct && sagas_gp_n <= SAGAS_GP_CAP - {nb}u) {{\n'
               f'{ind}    unsigned char *const cg_gp_dst = sagas_gp_buf + sagas_gp_n;\n'
               f'{body}'
               f'{ind}    sagas_gp_n += {nb}u;\n'
               f'{ind}}} else {{\n')
        out.append(t[pos:m.start()]); out.append(new); pos = m.end(); n += 1
        sites.append((name, line, 'gpbatch-cont' if cont else 'gpbatch', f'{m["k"]} stores, {nb} bytes'))
    out.append(t[pos:])
    return ''.join(out), n


# Single GX stores outside any gpbatch block (they go out through the host's MMIO hook): a store whose base register
# was last set to the 0xCC010000 lis (text order, fast body, not inside a gpbatch slow path). Each becomes a one-store
# continuation block behind a runtime check that its address is the gather pipe (NIMBUS_IS_GP: a wrong guess from the
# text takes the original store).
LIS = re.compile(r'(r_G\d+) = \(\(u32\)\(s32\)\(-13311\) << 16\);')
ASG = re.compile(r'(r_G\d+) = ')
ST = re.compile(r'(?P<ind>[ \t]*)u32 ea = (?P<reg>r_G\d+) \+ \(u32\)\(s32\)\(-32768\);\n(?P<ind2>[ \t]*)mem_write(?P<sz>8|16|32)_nogp\(ctx, ea, \((?P<ty>u8|u16|u32)\)(?P<val>[^;]*)\);\n')


def hook_single_stores(t, name):
    i = t.find('\nvoid func_')
    if i < 0:
        return t, 0
    head, body = t[:i], t[i:]
    masked = body
    for m in reversed(list(re.finditer(r'/\* gpbatch: [^*]*\*/\n', masked))):  # blank gpbatch slow paths
        j = masked.find('} else {', m.end())
        if j < 0:
            continue
        k, depth = j + len('} else {'), 1
        while depth and k < len(masked):
            depth += {'{': 1, '}': -1}.get(masked[k], 0); k += 1
        masked = masked[:m.start()] + ' ' * (k - m.start()) + masked[k:]
    events = sorted([(m.start(), 'lis', m.group(1)) for m in LIS.finditer(masked)] +
                    [(m.start(), 'asg', m.group(1)) for m in ASG.finditer(masked) if not LIS.match(masked, m.start())] +
                    [(m.start(), 'st', m) for m in ST.finditer(masked)])
    gp, hits = set(), []
    for e in events:
        if e[1] == 'lis': gp.add(e[2])
        elif e[1] == 'asg': gp.discard(e[2])
        elif e[2].group('reg') in gp: hits.append(e[2])
    out = body
    for m in reversed(hits):  # positions are the same in `masked` and `body`
        sz, ty, val, ind2 = m.group('sz'), m.group('ty'), m.group('val'), m.group('ind2')
        be = {'8': f'(u8)({val})', '16': f'PPC_BE16((u16)({val}))', '32': f'PPC_BE32((u32)({val}))'}[sz]
        new = (f'{m.group("ind")}u32 ea = {m.group("reg")} + (u32)(s32)(-32768);\n'
               f'{ind2}if (NIMBUS_IS_GP(ea) && sagas_gp_direct && nimbus_gx_stream) {{  /* Direct GX: one GX store */\n'
               f'{ind2}    const {ty} cg_gpv = {be};\n'
               f'{ind2}    ngx_gp_block_cont((const unsigned char*)&cg_gpv, {int(sz) // 8}u);\n'
               f'{ind2}}} else mem_write{sz}_nogp(ctx, ea, ({ty}){val});\n')
        out = out[:m.start()] + new + out[m.end():]
        sites.append((name, (head + out[:m.start()]).count('\n') + 1, 'single-store', f'{sz}-bit'))
    return head + out, len(hits)


changed = {}
for f in sorted((SRC / 'funcs').glob('*.c')) + sorted((SRC / 'unity').glob('*.c')):
    t = f.read_text(errors='surrogateescape')
    if 'gpbatch:' not in t and 'gx_attr_in = r_G3' not in t and f.name not in MTX and f.name not in NATIVES and '-13311' not in t:
        continue
    sc = scoped(f.name) if '-13311' in t and f.parent.name == 'funcs' else None
    rel = f.relative_to(SRC)
    u, n = hook_gpbatch(t, str(rel))
    u, ns = hook_single_stores(u, str(rel))
    if not n and not ns and 'gx_attr_in = r_G3' not in t and f.name not in MTX and f.name not in NATIVES and not sc:
        continue
    if 'gpbatch:' in t:
        assert n == t.count('/* gpbatch:'), (rel, n, t.count('/* gpbatch:'))
    k = u.count(SETARRAY_OLD)
    if 'gx_attr_in = r_G3' in t:
        assert k == t.count('gx_attr_in = r_G3'), (rel, k)
        for i in range(k):
            line = u.count('\n', 0, u.index(SETARRAY_OLD)) + 1
            u = u.replace(SETARRAY_OLD, SETARRAY_NEW, 1)
            sites.append((str(rel), line, 'gxsetarray-inline', 'CP A0+n / B0+n'))
    if f.name == C6_FILE and rel.parts[0] == 'funcs':
        assert u.count(C6_OLD) == 1, (rel, 'GXBegin header block')
        sites.append((str(rel), u.count('\n', 0, u.index(C6_OLD)) + 1, 'gxbegin-lift', 'header opens the draw'))
        u = u.replace(C6_OLD, C6_NEW)
    if sc:
        a, name, kind = sc
        head = f'\nvoid func_{a}(CPUState* ctx) {{\n'
        assert u.count(head) == 1, (rel, 'one definition')
        sites.append((str(rel), u.count('\n', 0, u.index(head)) + 2, 'scope', name))
        u = u.replace(head, f'\nstatic inline __attribute__((always_inline)) void func_{a}_ngxs(CPUState* ctx) {{\n')
        u = u.rstrip('\n') + '\n' + SCOPE_WRAP.format(a=a, k=kind)
    changed[rel] = add_include(u, str(rel))

# write: changed files unlinked first (DST is hard-linked to SRC); unity batches point at DST
for b in sorted((DST / 'unity').glob('*.c')):
    rel = b.relative_to(DST)
    t = changed.get(rel) or b.read_text(errors='surrogateescape')
    t = t.replace(str(SRC), str(DST))
    os.unlink(b); b.write_text(t, errors='surrogateescape')
for rel, t in changed.items():
    if rel.parts[0] == 'unity':
        continue
    p = DST / rel
    os.unlink(p); p.write_text(t, errors='surrogateescape')
man = json.loads((SRC / 'MANIFEST.json').read_text())
man.update(tree=str(DST), parent=str(SRC), direct_gx={'sites': len(sites), 'files': len(changed),
           'header': 'nimbus_hand_gx.h'})
os.unlink(DST / 'MANIFEST.json'); (DST / 'MANIFEST.json').write_text(json.dumps(man, indent=1))
with open(DST / 'DGX_SITES.tsv', 'w') as w:
    w.write('file\tline\tkind\tshape\n')
    for s in sites:
        w.write('\t'.join(map(str, s)) + '\n')
    for s in skipped:
        w.write('\t'.join(map(str, (s[0], s[1], 'note', s[2]))) + '\n')
kinds = {}
for s in sites:
    kinds[s[2]] = kinds.get(s[2], 0) + 1
print(f'{DST.name}: {len(sites)} Direct GX sites in {len(changed)} files: {kinds}; {len(skipped)} of them continuation blocks')

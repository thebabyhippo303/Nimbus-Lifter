#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""plan_dump_decode.py LOG DRAW: decode one draw's SAGAS_PLAN_LOG_DUMP block (the renderer's plan log, pipeline key,
vertex and pixel constants as hex) into the fields a "why is this draw invisible" check needs: the shader key's
format / TEV / channel flags, the fixed-function state, TEV stage inputs, materials, konst colours, texdims, viewport.
Layouts: renderer graphics/gxcore/include/nimbus/gxcore/shader.hpp (ShaderKey 852 B, PipelineKey 864 B)."""
import struct, sys
log, want = sys.argv[1], sys.argv[2]
blocks, cur, take = {}, None, False
for line in open(log):
    if line.startswith('D '):
        take = line.split()[1] == want
        if take: blocks['head'] = line.strip()
        continue
    if line.startswith('C '): take = False; continue
    if not take: continue
    s = line.strip()
    if s.endswith(':') or (':' in s and s.split(':')[0].split()[0] in ('pipeline', 'constants', 'pixel_constants', 'viewport', 'vertices')):
        cur = s.split()[0]; blocks[cur] = ''; continue
    if s.startswith('tex'):
        blocks.setdefault('tex', []).append(s); continue
    if cur and all(c in '0123456789abcdef' for c in s): blocks[cur] += s
b = {k: bytes.fromhex(v) for k, v in blocks.items() if k in ('pipeline', 'constants', 'pixel_constants', 'viewport', 'vertices')}
print(blocks['head'][:150])
p = b['pipeline']
names = 'num_tex_gens has_pos_mtx_idx has_tex_mtx_idx has_color0 has_color1 uv_mask textured tev_valid num_tev_stages alpha_comp0 alpha_comp1 alpha_logic lit_valid num_color_chans fog_fsel fog_proj fog_range tex_mtx_idx_mask chan_captured_mask has_n has_b has_t dualtex num_ind_stages ind_used zfreeze rgba6 dither per_pixel_depth ztest efb_pixel_format ztex_op flat_shading use_dst_alpha logic_op_shader logic_op_mode_s'.split()
print('key:', ' '.join(f'{n}={p[i]}' for i, n in enumerate(names)))
for c in range(4):
    o = 44 + 8 * c; print(f' litchan[{c}] light={p[o]} mat={p[o+1]} amb={p[o+2]} diff={p[o+3]} attn={p[o+4]} mask={p[o+5]:02x}')
for t in range(p[0]):
    o = 76 + 9 * t; print(f' texgen[{t}] en={p[o]} type={p[o+1]} row={p[o+2]} form={p[o+3]} proj={p[o+4]} post={p[o+7]} norm={p[o+8]}')
CC = 'cprev aprev c0 a0 c1 a1 c2 a2 texc texa rasc rasa one half konst zero'.split()
AC = 'aprev a0 a1 a2 texa rasa konst zero'.split()
for st in range(p[8]):
    o = 148 + 44 * st; s = p[o:o + 44]
    print(f' tev[{st}] C: a={CC[s[0]]} b={CC[s[1]]} c={CC[s[2]]} d={CC[s[3]]} bias={s[4]} op={s[5]} clamp={s[6]} scale={s[7]} dest={s[8]}'
          f' | A: a={AC[s[9]]} b={AC[s[10]]} c={AC[s[11]]} d={AC[s[12]]} bias={s[13]} op={s[14]} clamp={s[15]} scale={s[16]} dest={s[17]}'
          f' | ksel c={s[18]} a={s[19]} ras_swap={list(s[20:24])} tex_swap={list(s[24:28])} order tc={s[28]} map={s[29]} chan={s[30]} en={s[31]}')
f = p[852:864]
print(' fixed: cull=%d ztest=%d zfunc=%d zupd=%d blend=%d sub=%d src=%d dst=%d cupd=%d aupd=%d logic=%d mode=%d' % tuple(f))
k = b['constants']
mat = struct.unpack_from('<16i', k, 2208)
print(' materials amb0=%s amb1=%s mat0=%s mat1=%s' % (mat[0:4], mat[4:8], mat[8:12], mat[12:16]))
print(' posmtx', [tuple(round(x, 4) for x in struct.unpack_from('<4f', k, 16 * r)) for r in range(3)])
print(' proj  ', [tuple(round(x, 6) for x in struct.unpack_from('<4f', k, 96 + 16 * r)) for r in range(4)])
print(' pixelcenter', tuple(round(x, 7) for x in struct.unpack_from('<4f', k, 3344)), 'viewport_size', struct.unpack_from('<4f', k, 3360))
q = b['pixel_constants']
print(' tev colors', [struct.unpack_from('<4i', q, 16 * r) for r in range(4)])
print(' kcolors   ', [struct.unpack_from('<4i', q, 64 + 16 * r) for r in range(4)])
print(' alpha_ref ', struct.unpack_from('<4i', q, 128), 'texdims0', struct.unpack_from('<4f', q, 368))
print(' viewport', struct.unpack_from('<6f', b['viewport']))
v = b['vertices']; n = len(v) // 24
for i in range(min(n, 4)):
    print(' v%d' % i, tuple(round(x, 3) for x in struct.unpack_from('<6f', v, 24 * i)))
for t in blocks.get('tex', []): print(' ' + t)

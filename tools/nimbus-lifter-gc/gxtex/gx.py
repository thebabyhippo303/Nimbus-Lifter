"""GX texture format facts, buffer-size rules, and the tex1_ naming used by the GXRuntime renderer's texture dump
(aurora gxcore_draw.cpp sagas_texture_dump / texture_replacement.cpp compute_referenced_tlut_hash)."""
from .xxh64 import xxh64

I4, I8, IA4, IA8, RGB565, RGB5A3, RGBA8, C4, C8, C14X2, CMPR = 0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 14
TL_IA8, TL_RGB565, TL_RGB5A3 = 0, 1, 2

FORMAT_NAMES = {I4: 'I4', I8: 'I8', IA4: 'IA4', IA8: 'IA8', RGB565: 'RGB565', RGB5A3: 'RGB5A3', RGBA8: 'RGBA8',
                C4: 'C4', C8: 'C8', C14X2: 'C14X2', CMPR: 'CMPR'}
TLUT_NAMES = {TL_IA8: 'IA8', TL_RGB565: 'RGB565', TL_RGB5A3: 'RGB5A3'}

# (block width, block height) in texels; every block is 32 bytes except RGBA8 (64)
BLOCK = {I4: (8, 8), C4: (8, 8), CMPR: (8, 8),
         I8: (8, 4), IA4: (8, 4), C8: (8, 4),
         IA8: (4, 4), RGB565: (4, 4), RGB5A3: (4, 4), RGBA8: (4, 4), C14X2: (4, 4)}


def is_ci(fmt):
    return fmt in (C4, C8, C14X2)


def tex_buffer_size(w, h, fmt, mips=False, max_lod=0):
    """GXGetTexBufferSize (aurora dolphin/gx/GXTexture.cpp)."""
    bw, bh = BLOCK.get(fmt, (1, 1))
    bits = 64 if fmt == RGBA8 else 32
    if not mips:
        return bits * ((w + bw - 1) // bw) * ((h + bh - 1) // bh)
    total = 0
    while max_lod:
        total += bits * ((w + bw - 1) // bw) * ((h + bh - 1) // bh)
        if w == 1 and h == 1:
            return total
        w = 1 if w < 2 else w // 2
        h = 1 if h < 2 else h // 2
        max_lod -= 1
    return total


def referenced_range(fmt, base):
    """(lo, hi) palette indices referenced by the base-level bytes, or None (lo > hi)."""
    if fmt == C4:
        if not base:
            return None
        lo = min(min(b & 0xF, b >> 4) for b in set(base))
        hi = max(max(b & 0xF, b >> 4) for b in set(base))
    elif fmt == C8:
        if not base:
            return None
        lo, hi = min(base), max(base)
    else:
        vals = [((base[i] << 8) | base[i + 1]) & 0x3FFF for i in range(0, len(base) - 1, 2)]
        if not vals:
            return None
        lo, hi = min(vals), max(vals)
    return (lo, hi) if lo <= hi else None


def texture_name(w, h, fmt, data, tlut=None, ext='png'):
    """Renderer dump name for a texture, or None when the renderer would not dump it (CI without enough TLUT).
    data: texel bytes starting at the base level (may extend past it); tlut: palette bytes from the TLUT
    address on (as much as is available)."""
    base = bytes(data[:tex_buffer_size(w, h, fmt)])
    th = xxh64(base)
    if is_ci(fmt):
        if tlut is None:
            return None
        r = referenced_range(fmt, base)
        if r is None:
            return None
        lo, hi = r
        if 2 * (hi + 1) > len(tlut):
            return None
        lh = xxh64(bytes(tlut[2 * lo:2 * (hi + 1)]))
        return f'tex1_{w}x{h}_{th:016x}_{lh:016x}_{fmt}.{ext}'
    return f'tex1_{w}x{h}_{th:016x}_{fmt}.{ext}'


def parse_name(name):
    """tex1_ name -> dict(w, h, texhash, tluthash|None, fmt) or None."""
    stem = name.rsplit('/', 1)[-1].split('.', 1)[0]
    p = stem.split('_')
    if len(p) not in (4, 5) or p[0] != 'tex1':
        return None
    try:
        w, h = (int(v) for v in p[1].split('x'))
        return {'w': w, 'h': h, 'texhash': p[2], 'tluthash': p[3] if len(p) == 5 else None, 'fmt': int(p[-1])}
    except ValueError:
        return None

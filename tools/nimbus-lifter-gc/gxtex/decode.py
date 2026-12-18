"""GX texture -> tightly packed RGBA8, a pure-Python port of GXRuntime gxcore/src/texture_decode.cpp
(== Dolphin TextureDecoder_Generic). Same results bit for bit, including partial blocks, the GX CMPR
c1<=c2 transparent fourth color, IA8 byte order and out-of-range CI indices (transparent black).
Every function returns bytes of length w*h*4, or None where the C++ returns an empty vector."""
import struct
from functools import lru_cache

from . import gx


def _e5(n): return (n << 3) | (n >> 2)
def _e6(n): return (n << 2) | (n >> 4)
def _e4(n): return (n << 4) | n
def _e3(n): return (n << 5) | (n << 2) | (n >> 1)


def _rgb565(v):
    return bytes((_e5((v >> 11) & 0x1F), _e6((v >> 5) & 0x3F), _e5(v & 0x1F), 0xFF))


def _rgb5a3(v):
    if v & 0x8000:
        return bytes((_e5((v >> 10) & 0x1F), _e5((v >> 5) & 0x1F), _e5(v & 0x1F), 0xFF))
    return bytes((_e4((v >> 8) & 0xF), _e4((v >> 4) & 0xF), _e4(v & 0xF), _e3((v >> 12) & 0x7)))


def _ia8_be(v):  # v = (byte0 << 8) | byte1 ; byte0 = alpha, byte1 = intensity (rd_le16 then I=high)
    i = v & 0xFF
    return bytes((i, i, i, v >> 8))


@lru_cache(maxsize=None)
def _lut16(kind):
    f = {'rgb565': _rgb565, 'rgb5a3': _rgb5a3, 'ia8': _ia8_be}[kind]
    return tuple(f(v) for v in range(65536))


@lru_cache(maxsize=None)
def _lut8(kind):
    if kind == 'i8':
        return tuple(bytes((i, i, i, i)) for i in range(256))
    if kind == 'ia4':
        return tuple(bytes((_e4(b & 0xF),) * 3 + (_e4(b >> 4),)) for b in range(256))
    if kind == 'i4':
        return tuple(bytes((_e4(n),) * 4) for n in range(16))
    raise KeyError(kind)


@lru_cache(maxsize=64)
def _tile_perm(w, h, bw, bh):
    """perm[dst_texel] = source texel index in the tiled (full-block) layout."""
    bwidth = (w + bw - 1) // bw
    bsz = bw * bh
    perm = []
    for y in range(h):
        rowbase = (y // bh) * bwidth * bsz + (y % bh) * bw
        perm.extend(rowbase + (x // bw) * bsz + (x % bw) for x in range(w))
    return perm


def _need(w, h, fmt):
    return gx.tex_buffer_size(w, h, fmt)


def _walk_need(w, h, fmt):
    """Smallest size walk_tiles accepts: it bounds-checks only the rows it reads, so a partial last block row
    needs fewer bytes than the full tiled buffer."""
    bw, bh = gx.BLOCK[fmt]
    row = 32 // bh
    nblocks = ((w + bw - 1) // bw) * ((h + bh - 1) // bh)
    last_rows = h - ((h + bh - 1) // bh - 1) * bh
    return (nblocks - 1) * 32 + last_rows * row


def _values(fmt, w, h, data):
    """Per-destination-texel raw values (nibble/byte/u16) in raster order, or None if data is too short."""
    need = _need(w, h, fmt)
    if len(data) < _walk_need(w, h, fmt):
        return None
    if len(data) < need:
        data = data + bytes(need - len(data))  # padding is never read: it lies in the unread rows
    bw, bh = gx.BLOCK[fmt]
    perm = _tile_perm(w, h, bw, bh)
    if fmt in (gx.I4, gx.C4):
        d = data
        return [(d[s >> 1] & 0xF) if (s & 1) else (d[s >> 1] >> 4) for s in perm]
    if fmt in (gx.I8, gx.IA4, gx.C8):
        d = data
        return [d[s] for s in perm]
    n = (_need(w, h, fmt)) // 2
    u = struct.unpack_from('>%dH' % n, data, 0)
    if fmt == gx.C14X2:
        return [u[s] & 0x3FFF for s in perm]
    return [u[s] for s in perm]


def _rgba8(w, h, data):
    if len(data) < _need(w, h, gx.RGBA8):
        return None
    out = bytearray(w * h * 4)
    bwidth = (w + 3) // 4
    for y in range(h):
        by, ry = divmod(y, 4)
        for x in range(w):
            bx, rx = divmod(x, 4)
            b = (by * bwidth + bx) * 64
            k = (ry * 4 + rx) * 2
            o = (y * w + x) * 4
            out[o] = data[b + k + 1]
            out[o + 1] = data[b + 32 + k]
            out[o + 2] = data[b + 32 + k + 1]
            out[o + 3] = data[b + k]
    return bytes(out)


def _cmpr(w, h, data):
    out = bytearray(w * h * 4)
    off = 0
    n = len(data)
    for yy in range(0, h, 8):
        for xx in range(0, w, 8):
            for yb in (0, 4):
                for xb in (0, 4):
                    if off + 8 > n:
                        return None
                    c1, c2 = struct.unpack_from('>HH', data, off)
                    a = _rgb565(c1); b = _rgb565(c2)
                    if c1 > c2:
                        c = bytes(((b[i] * 3 + a[i] * 5) >> 3) for i in range(3)) + b'\xff'
                        d = bytes(((a[i] * 3 + b[i] * 5) >> 3) for i in range(3)) + b'\xff'
                    else:
                        c = bytes(((a[i] + b[i]) >> 1) for i in range(3)) + b'\xff'
                        d = c[:3] + b'\x00'
                    ct = (a, b, c, d)
                    for y in range(4):
                        py = yy + yb + y
                        bits = data[off + 4 + y]
                        for x in range(4):
                            px = xx + xb + x
                            if px < w and py < h:
                                o = (py * w + px) * 4
                                out[o:o + 4] = ct[(bits >> 6) & 3]
                            bits = (bits << 2) & 0xFF
                    off += 8
    return bytes(out)


def decode_texture(fmt, w, h, data):
    """Non-CI formats."""
    if w == 0 or h == 0 or data is None:
        return None
    data = bytes(data)
    if fmt == gx.RGBA8:
        return _rgba8(w, h, data)
    if fmt == gx.CMPR:
        return _cmpr(w, h, data)
    kind = {gx.I4: ('8', 'i4'), gx.I8: ('8', 'i8'), gx.IA4: ('8', 'ia4'), gx.IA8: ('16', 'ia8'),
            gx.RGB565: ('16', 'rgb565'), gx.RGB5A3: ('16', 'rgb5a3')}.get(fmt)
    if kind is None:
        return None
    vals = _values(fmt, w, h, data)
    if vals is None:
        return None
    lut = _lut8(kind[1]) if kind[0] == '8' else _lut16(kind[1])
    return b''.join([lut[v] for v in vals])


def decode_tlut(tlut_fmt, entries, data):
    """Palette -> list of 4-byte RGBA entries, or None."""
    if entries == 0 or data is None or entries * 2 > len(data):
        return None
    kind = {gx.TL_IA8: 'ia8', gx.TL_RGB565: 'rgb565', gx.TL_RGB5A3: 'rgb5a3'}.get(tlut_fmt)
    if kind is None:
        return None
    lut = _lut16(kind)
    return [lut[v] for v in struct.unpack_from('>%dH' % entries, bytes(data), 0)]


def decode_ci(fmt, w, h, data, tlut_fmt, tlut_entries, tlut):
    if w == 0 or h == 0 or data is None:
        return None
    vals = _values(fmt, w, h, bytes(data))
    if vals is None:
        return None
    pal = decode_tlut(tlut_fmt, tlut_entries, tlut)
    if pal is None:
        return None
    pal = pal + [b'\x00\x00\x00\x00'] * (max(vals, default=0) + 1 - len(pal))
    return b''.join([pal[v] for v in vals])


def decode(fmt, w, h, data, tlut_fmt=None, tlut_entries=0, tlut=None):
    if gx.is_ci(fmt):
        return decode_ci(fmt, w, h, data, tlut_fmt, tlut_entries, tlut)
    return decode_texture(fmt, w, h, data)

"""XXH64 (seed 0 by default). Uses the system libxxhash through ctypes when present, else a pure-Python
implementation (identical output, slower)."""
import ctypes
import ctypes.util
import struct

_lib = None
for _cand in (ctypes.util.find_library('xxhash'), 'libxxhash.so.0', 'libxxhash.so', 'libxxhash.dylib'):
    if not _cand:
        continue
    try:
        _lib = ctypes.CDLL(_cand)
        _lib.XXH64.restype = ctypes.c_uint64
        _lib.XXH64.argtypes = (ctypes.c_char_p, ctypes.c_size_t, ctypes.c_uint64)
        break
    except (OSError, AttributeError):
        _lib = None

_M = 0xFFFFFFFFFFFFFFFF
P1, P2, P3, P4, P5 = (0x9E3779B185EBCA87, 0xC2B2AE3D27D4EB4F, 0x165667B19E3779F9,
                      0x85EBCA77C2B2AE63, 0x27D4EB2F165667C5)


def _rotl(x, r):
    return ((x << r) | (x >> (64 - r))) & _M


def _round(acc, lane):
    acc = (acc + lane * P2) & _M
    return (_rotl(acc, 31) * P1) & _M


def _merge(acc, val):
    acc ^= _round(0, val)
    return (acc * P1 + P4) & _M


def xxh64_py(data, seed=0):
    data = bytes(data)
    n = len(data)
    i = 0
    if n >= 32:
        v1 = (seed + P1 + P2) & _M
        v2 = (seed + P2) & _M
        v3 = seed & _M
        v4 = (seed - P1) & _M
        lim = n - 32
        while i <= lim:
            a, b, c, d = struct.unpack_from('<4Q', data, i)
            v1 = _round(v1, a); v2 = _round(v2, b); v3 = _round(v3, c); v4 = _round(v4, d)
            i += 32
        h = (_rotl(v1, 1) + _rotl(v2, 7) + _rotl(v3, 12) + _rotl(v4, 18)) & _M
        for v in (v1, v2, v3, v4):
            h = _merge(h, v)
    else:
        h = (seed + P5) & _M
    h = (h + n) & _M
    while i + 8 <= n:
        k = _round(0, struct.unpack_from('<Q', data, i)[0])
        h ^= k
        h = (_rotl(h, 27) * P1 + P4) & _M
        i += 8
    if i + 4 <= n:
        h ^= (struct.unpack_from('<I', data, i)[0] * P1) & _M
        h = (_rotl(h, 23) * P2 + P3) & _M
        i += 4
    while i < n:
        h ^= (data[i] * P5) & _M
        h = (_rotl(h, 11) * P1) & _M
        i += 1
    h ^= h >> 33
    h = (h * P2) & _M
    h ^= h >> 29
    h = (h * P3) & _M
    h ^= h >> 32
    return h


def xxh64(data, seed=0):
    if _lib is not None:
        b = bytes(data)
        return _lib.XXH64(b, len(b), seed)
    return xxh64_py(data, seed)


BACKEND = 'libxxhash' if _lib is not None else 'python'

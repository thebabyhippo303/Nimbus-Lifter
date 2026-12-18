#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Read-only NIMHDP2 pack keys + GBA tile hashes for the Zelda static inventories (ZINV).

Key rule, from the shipped renderer (TriBA tree, read before writing this, owner #575):
- nimbus_agb_tile_hash: renderer/base/native/sagas/agb_graphics.h:35-50 - FNV-1a over the
  8x8 RGBA cell in row order; BGR555 expanded (v<<3)|(v>>2), colour index 0 is RGBA(0,0,0,0),
  other indices alpha 255; hash 0 is stored as 1.
- The runtime query for a plain lookup hashes the tile as stored in VRAM (flips=0):
  agb_compositor.cpp:186 (tile_hash=hash(...,0)); agb_assets.cpp:154-156 tries the context
  key first and falls back to the plain key, so a plain hit always replaces the tile.
- The pack builder (agb_assets_build.py:149-158) keys only non-uniform source cells and adds
  all four flip variants of each captured cell to the plain index; context keys
  (agb_assets_build.py:159-167) are FNV-1a over the five u64 hashes [self, up, down, left,
  right], matching agb_compositor.cpp:223 (BG, neighbours hashed with their own flips) and
  agb_compositor.cpp:271 (OBJ, neighbours unflipped, empty hash outside the object).
- NIMHDP2 pack.bin layout as read by agb_assets.cpp:84: header <8s4I> (magic NIMHDP2\\0,
  scale, plain_count, context_count, reserved), then plain_count entries, then
  context_count entries; each entry is 16 bytes (key u64, image u32, flips u8, pad 3).

Nothing here writes to a pack or a ROM. Self-test: FNV-1a of 256 zero bytes is
0xd80ac658736bb725 (the builder's own native-hash check, agb_assets_build.py:25).
"""
import struct

import numpy as np

FNV_OFFSET = np.uint64(0xCBF29CE484222325)
FNV_PRIME = np.uint64(0x100000001B3)


def fnv1a_batch(rows: np.ndarray) -> np.ndarray:
    """rows: uint8 (N, K). Returns uint64 (N,) FNV-1a hashes, 0 mapped to 1."""
    if len(rows) == 0:
        return np.empty(0, dtype=np.uint64)
    cols = np.ascontiguousarray(rows.T, dtype=np.uint64)
    h = np.full(rows.shape[0], FNV_OFFSET, dtype=np.uint64)
    with np.errstate(over="ignore"):
        for col in cols:
            np.bitwise_xor(h, col, out=h)
            np.multiply(h, FNV_PRIME, out=h)
    h[h == 0] = np.uint64(1)
    return h


def bgr555_to_rgba(pal_bytes: bytes) -> np.ndarray:
    """Raw little-endian BGR555 bytes -> (M, 4) uint8 RGBA, alpha 255 (agb_graphics.h:43)."""
    u16 = np.frombuffer(pal_bytes, dtype="<u2")
    out = np.empty((len(u16), 4), dtype=np.uint8)
    for k in range(3):
        v = (u16 >> (k * 5)) & 31
        out[:, k] = ((v << 3) | (v >> 2)).astype(np.uint8)
    out[:, 3] = 255
    return out


def _hash_tiles(ci: np.ndarray, pal: np.ndarray):
    rgba = pal[ci]  # (K, 64, 4)
    rgba_u32 = rgba.view(np.uint32).reshape(len(ci), 64)
    non_uniform = np.any(rgba_u32 != rgba_u32[:, :1], axis=1)
    return fnv1a_batch(rgba.reshape(len(ci), 256)), non_uniform


def hash_4bpp_tiles(tiles: list, bank32: bytes, flips: int = 0):
    """K 32-byte 4bpp tiles + one 16-colour bank -> (hashes, non-uniform RGBA mask)."""
    if not tiles:
        return np.empty(0, dtype=np.uint64), np.empty(0, dtype=bool)
    raw = np.frombuffer(b"".join(tiles), dtype=np.uint8).reshape(len(tiles), 32)
    ci = np.empty((len(tiles), 64), dtype=np.uint8)
    ci[:, 0::2] = raw & 0x0F
    ci[:, 1::2] = raw >> 4
    if flips:
        ci = _apply_flips(ci, flips)
    pal = bgr555_to_rgba(bank32[:32]).copy()
    pal[0] = 0
    return _hash_tiles(ci, pal)


def hash_8bpp_tiles(tiles: list, pal512: bytes, flips: int = 0):
    """K 64-byte 8bpp tiles + one 256-colour palette -> (hashes, non-uniform mask)."""
    if not tiles:
        return np.empty(0, dtype=np.uint64), np.empty(0, dtype=bool)
    ci = np.frombuffer(b"".join(tiles), dtype=np.uint8).reshape(len(tiles), 64).copy()
    if flips:
        ci = _apply_flips(ci, flips)
    pal = np.zeros((256, 4), dtype=np.uint8)
    loaded = bgr555_to_rgba(pal512[:512])
    pal[: len(loaded)] = loaded
    pal[0] = 0
    return _hash_tiles(ci, pal)


def _apply_flips(ci: np.ndarray, flips: int) -> np.ndarray:
    grid = ci.reshape(len(ci), 8, 8)
    if flips & 1:
        grid = grid[:, :, ::-1]
    if flips & 2:
        grid = grid[:, ::-1, :]
    return grid.reshape(len(ci), 64)


def context_hash(keys5) -> int:
    """FNV-1a over five little-endian u64 tile hashes (agb_graphics.h:49-51)."""
    return int(fnv1a_batch(np.frombuffer(struct.pack("<5Q", *keys5), dtype=np.uint8).reshape(1, 40))[0])


EMPTY_HASH = int(fnv1a_batch(np.zeros((1, 256), dtype=np.uint8))[0])


def index_uniform_4bpp(t32: bytes) -> bool:
    lo = t32[0] & 15
    return all((b & 15) == lo and (b >> 4) == lo for b in t32)


def lz77_decompress(rom: bytes, off: int, max_out: int = 0x40000):
    """BIOS LZ77 at file offset off -> (decoded bytes, compressed span) or (None, 0)."""
    if off < 0 or off + 4 > len(rom) or rom[off] != 0x10:
        return None, 0
    dec_len = rom[off + 1] | (rom[off + 2] << 8) | (rom[off + 3] << 16)
    if dec_len == 0 or dec_len > max_out:
        return None, 0
    out = bytearray()
    ip = off + 4
    n = len(rom)
    while len(out) < dec_len:
        if ip >= n:
            return None, 0
        flags = rom[ip]
        ip += 1
        for bit in range(8):
            if len(out) >= dec_len:
                break
            if flags & (0x80 >> bit):
                if ip + 1 >= n:
                    return None, 0
                b0, b1 = rom[ip], rom[ip + 1]
                ip += 2
                disp = (((b0 & 0x0F) << 8) | b1) + 1
                length = (b0 >> 4) + 3
                if disp > len(out):
                    return None, 0
                for _ in range(length):
                    out.append(out[-disp])
                    if len(out) >= dec_len:
                        break
            else:
                if ip >= n:
                    return None, 0
                out.append(rom[ip])
                ip += 1
    return bytes(out[:dec_len]), ip - off


def load_pack_keys(path: str) -> dict:
    """NIMHDP2 header + sorted distinct plain/context key arrays. Reads the file only.
    Also reads a NAGBMAP1 source map (agb_assets_build.py), the key index a rule-3.8 tile pack is split from:
    entries <QQIHHBB6x>, plain key = first u64, context key = second u64; alias (lut_id) keys are kept, as the
    resolver serves them. A map holds no pixels, so pack_tiles is its image count."""
    with open(path, "rb") as f:
        magic, scale, np_cnt, nc_cnt, n4 = struct.unpack("<8s4I", f.read(24))
        if magic == b"NAGBMAP1":
            raw = f.read((np_cnt + nc_cnt) * 32)
            f.seek(0, 2)
            total = f.tell()
            ent = np.frombuffer(raw, dtype=np.dtype([("tile", "<u8"), ("ctx", "<u8"), ("rest", "V16")]))
            plain = np.sort(ent["tile"][:np_cnt].copy())
            ctx = np.sort(ent["ctx"][np_cnt:].copy())
            return {
                "path": path, "size": total, "scale": int(scale), "format": "NAGBMAP1",
                "plain_count": int(np_cnt), "distinct_plain_keys": int(len(np.unique(plain))),
                "context_count": int(nc_cnt), "distinct_context_keys": int(len(np.unique(ctx))),
                "pack_tiles": int(n4),
                "plain_sorted": plain, "context_sorted": ctx,
            }
        assert magic == b"NIMHDP2\x00", f"unexpected magic {magic!r}"
        plain_raw = f.read(np_cnt * 16)
        ctx_raw = f.read(nc_cnt * 16)
        pixel_off = f.tell()
        f.seek(0, 2)
        total = f.tell()
    dt = np.dtype([("key", "<u8"), ("image", "<u4"), ("flips", "u1"), ("pad", "3u1")])
    plain = np.sort(np.frombuffer(plain_raw, dtype=dt)["key"].copy())
    ctx = np.sort(np.frombuffer(ctx_raw, dtype=dt)["key"].copy())
    tile_bytes = 8 * scale * 8 * scale * 4
    return {
        "path": path, "size": total, "scale": int(scale),
        "plain_count": int(np_cnt), "distinct_plain_keys": int(len(np.unique(plain))),
        "context_count": int(nc_cnt), "distinct_context_keys": int(len(np.unique(ctx))),
        "pack_tiles": int((total - pixel_off) // tile_bytes),
        "plain_sorted": plain, "context_sorted": ctx,
    }


def keys_in_sorted(queries: np.ndarray, sorted_keys: np.ndarray) -> np.ndarray:
    if len(queries) == 0 or len(sorted_keys) == 0:
        return np.zeros(len(queries), dtype=bool)
    idx = np.searchsorted(sorted_keys, queries)
    clipped = np.minimum(idx, len(sorted_keys) - 1)
    return (idx < len(sorted_keys)) & (sorted_keys[clipped] == queries)


if __name__ == "__main__":
    assert EMPTY_HASH == 0xD80AC658736BB725, hex(EMPTY_HASH)
    assert context_hash([1, 2, 3, 4, 5]) != context_hash([5, 4, 3, 2, 1])
    t = bytes(range(32))
    h1, _ = hash_4bpp_tiles([t], bytes(32))
    h2, _ = hash_4bpp_tiles([t], bytes(32), flips=1)
    assert h1[0] != h2[0]
    print("zelda_pack self-test OK (empty hash 0xd80ac658736bb725)")

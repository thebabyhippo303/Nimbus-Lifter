"""RGBA8 image writers/readers (PNG via PIL; DDS uncompressed A8R8G8B8 written directly)."""
import struct

from PIL import Image


def write_png(path, w, h, rgba):
    Image.frombytes('RGBA', (w, h), rgba).save(path, compress_level=6)


def write_dds(path, w, h, rgba):
    """Uncompressed 32-bit DDS (B8G8R8A8 in memory, the D3DFMT_A8R8G8B8 layout PIL and most tools read)."""
    hdr = struct.pack('<4s7I44x', b'DDS ', 124, 0x1 | 0x2 | 0x4 | 0x1000 | 0x8, h, w, w * 4, 0, 1)
    pf = struct.pack('<2I4s5I', 32, 0x41, b'\0\0\0\0', 32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
    caps = struct.pack('<5I', 0x1000, 0, 0, 0, 0)
    px = bytearray(rgba)
    px[0::4], px[2::4] = rgba[2::4], rgba[0::4]
    with open(path, 'wb') as f:
        f.write(hdr + pf + caps + bytes(px))


def write_image(path, w, h, rgba):
    (write_dds if str(path).lower().endswith('.dds') else write_png)(path, w, h, rgba)


def read_rgba(path):
    """-> (w, h, rgba bytes)"""
    im = Image.open(path)
    im.load()
    im = im.convert('RGBA')
    return im.width, im.height, im.tobytes()

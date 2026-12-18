"""Dragon Ball Z: Sagas (GZEE70) -- the Pipeworks/Avalanche "database" archives (.dbl .dbp .dbu .dba).

File layout (Database__LoadFromBuffer / ParseFileHeader / ReadObjectHeader):
  [optional ASCII preamble: the file starts with its decimal length, e.g. "192 \\nC:\\...ExportTemp.dbl..."]
  0x20-byte header: +0 "0", +8 magic "GCN"/"DB", +0x10 version 0x100 (byte-swapped -> header is little-endian;
                    .dbu/.dba are), +0x18 object count, +0x1C payload size
  objects: u16 type, u16 flags, u32 size, u16 ?, [32-byte name if flags&2]; header is 0x20/0x40 bytes when
           flags&8 (else 0xA/0x2A); then `size` payload bytes. Payloads are always big-endian.
  .dbu ("UBERDBL", DBLMerge) = many .dbl/.dbp files concatenated as objects; a type-2456 object (payload = the
  source path) precedes each merged file's objects.

Texture chunks:
  130, 134 -> TextureMgr__LoadTextureSet : set header 0x38 (+0 entry count, +0xC frame count, +0x18 name),
              entries of 0x48 bytes from +0x38; each entry is uploaded with gfxTexCache__LoadTexture ->
              TexBind__CreateFromDesc.
  135      -> TextureMgr__RegisterTextureSet : +0xC entry count, entries of 0x48 bytes from +0x18 (image/palette
              swaps that TexBind__SetImageData points an existing bind at).
  Texture descriptor (0x48): +0 flags, +4 next mip level (descriptor offset), +0xC texel offset, +0x10 u16 width,
  +0x12 u16 height, +0x18 frame, +0x1C palette offset, +0x28 32-byte name (tail of the source .tga path).
  Offsets are relative to the start of the set (TextureSet__RelocatePointers). Format (CreateFromDesc):
  flags&0x38 = class, flags&7 = kind:
     class 0x00: 2 RGB565, 5 CMPR          class 0x10: 1 IA4, 2 IA8
     class 0x18: 2 RGB5A3, 4 RGBA8 (CMPR when flags&0x8000; then an I8 alpha texture of the same size
                 follows the CMPR texels and is drawn too)
     class 0x08 / 0x28 (paletted): 0 C4, 1 C8, 2 C14X2; TLUT 16 entries for C4 else 256;
        TLUT format IA8 for class 0x28, else RGB565 when flags&0x8000, else RGB5A3.
        flags&0x8000 on a paletted texture: a second, IA8 TLUT follows the RGB565 one (alpha), and the game
        draws the texture with both, so both variants are yielded.
  A descriptor with texel offset 0 is a placeholder bind whose image is supplied by a type-135 set.
"""
import struct
from collections import Counter

from .. import gx
from ..banner import iter_banner
from ..record import TextureRecord

GAME_IDS = ('GZEE70',)
TITLE = 'Dragon Ball Z: Sagas'
ARCHIVE_EXTS = ('.dbl', '.dbp', '.dbu', '.dba')
TEXSET_TYPES = {130: 0x38, 134: 0x38, 135: 0x18}   # chunk type -> offset of the first descriptor
TEXSET_COUNT = {130: 0x0, 134: 0x0, 135: 0xC}       # chunk type -> offset of the descriptor count
SUBFILE_TYPE = 2456

_stats = Counter()
_problems = []


def summary():
    return {'stats': dict(_stats), 'problems': list(_problems)}


def parse_objects(d):
    """-> (magic, endian, [(type, flags, name, payload_off, size)]); raises ValueError on a malformed file."""
    t = d[:8].split(b'\0')[0].split(b' ')[0].split(b'\n')[0]
    base = int(t) if t.isdigit() else 0
    hdr = d[base:base + 0x20]
    if len(hdr) < 0x20:
        raise ValueError('short header')
    magic = hdr[8:12].split(b'\0')[0]
    if magic not in (b'GCN', b'DB'):
        raise ValueError(f'bad magic {magic!r}')
    if struct.unpack_from('>I', hdr, 16)[0] == 0x100:
        e = '>'
    elif struct.unpack_from('<I', hdr, 16)[0] == 0x100:
        e = '<'
    else:
        raise ValueError('bad version')
    count = struct.unpack_from(e + 'I', hdr, 0x18)[0]
    off = base + 0x20
    objs = []
    for _ in range(count):
        if off + 10 > len(d):
            raise ValueError(f'object header past end at 0x{off:x}')
        typ, fl, size, _x = struct.unpack_from(e + 'HHIH', d, off)
        n = (0x40 if fl & 2 else 0x20) if fl & 8 else (0x2A if fl & 2 else 0xA)
        name = d[off + 10:off + 0x2A].split(b'\0')[0].decode('latin1') if fl & 2 else ''
        if off + n + size > len(d):
            raise ValueError(f'object type {typ} at 0x{off:x} runs past end')
        objs.append((typ, fl, name, off + n, size))
        off += n + size
    return magic.decode(), e, objs


def gx_format(flags):
    cls, kind = flags & 0x38, flags & 7
    if cls == 0x00:
        return {2: gx.RGB565, 5: gx.CMPR}.get(kind)
    if cls == 0x10:
        return {1: gx.IA4, 2: gx.IA8}.get(kind)
    if cls == 0x18:
        if kind == 2:
            return gx.RGB5A3
        if kind == 4:
            return gx.CMPR if flags & 0x8000 else gx.RGBA8
        return None
    if cls in (0x08, 0x28):
        return {0: gx.C4, 1: gx.C8, 2: gx.C14X2}.get(kind)
    return None


def tlut_format(flags):
    if flags & 0x38 == 0x28:
        return gx.TL_IA8
    return gx.TL_RGB565 if flags & 0x8000 else gx.TL_RGB5A3


def _tlut_reach(fmt):
    # bytes of palette an index of this format can reach (C14X2: 14-bit indices)
    return {gx.C4: 32, gx.C8: 512}.get(fmt, 0x8000)


def _cstr(b):
    return b.split(b'\0')[0].decode('latin1')


def iter_set(d, base, end, typ, source, set_index):
    u32 = lambda o: struct.unpack_from('>I', d, o)[0]
    first = TEXSET_TYPES[typ]
    count = u32(base + TEXSET_COUNT[typ])
    frames = u32(base + 0xC) if typ != 135 else None
    set_name = _cstr(d[base + 0x18:base + 0x38]) if typ != 135 else ''
    if base + first + count * 0x48 > end:
        _problems.append(f'{source}: set {set_index} (type {typ}) claims {count} descriptors past its end')
        return
    for i in range(count):
        e = base + first + i * 0x48
        flags, child, _r8, texoff = struct.unpack_from('>IIII', d, e)
        w, h = struct.unpack_from('>HH', d, e + 0x10)
        frame, paloff = struct.unpack_from('>II', d, e + 0x18)
        name = _cstr(d[e + 0x28:e + 0x48])
        fmt = gx_format(flags)
        where = f'{source}: set {set_index} (type {typ}) desc {i} {name!r} flags 0x{flags:x}'
        _stats['descriptors'] += 1
        if fmt is None:
            _problems.append(f'{where}: no GX format for these flags (CreateFromDesc leaves it unset)')
            continue
        if texoff == 0:
            # placeholder: the bind is created but its texels come later from a type-135 swap set
            # (TexBind__SetImageData), which is extracted on its own
            _stats['placeholders_no_texels'] += 1
            continue
        if base + texoff >= end:
            _problems.append(f'{where}: texel offset 0x{texoff:x} outside the set')
            continue
        mips, c, seen = 1, child, set()
        while c and c not in seen and base + c + 0x48 <= end:
            seen.add(c); mips += 1
            c = u32(base + c + 4)
        need = gx.tex_buffer_size(w, h, fmt)
        rec = TextureRecord(source=source, width=w, height=h, fmt=fmt,
                            data=d[base + texoff:min(end, base + texoff + need)], name=name,
                            mips=mips, extra={'chunk': str(typ), 'set': set_name, 'flags': f'0x{flags:x}'})
        if frames is not None and frame >= frames:
            rec.extra['note'] = 'frame index >= set frame count (not loaded by LoadTextureSet)'
        if fmt == gx.CMPR and flags & 0x38 == 0x18:
            # class 0x18 kind 4 + flags&0x8000: CMPR colour, and CreateFromDesc records a second format, I8
            # (bind +0x14 = 1): an I8 alpha texture of the same size follows the CMPR texels
            aoff = texoff + need
            aneed = gx.tex_buffer_size(w, h, gx.I8)
            if base + aoff + aneed <= end:
                _stats['textures'] += 1
                _stats['alpha_i8_variants'] += 1
                yield TextureRecord(source=source, width=w, height=h, fmt=gx.I8,
                                    data=d[base + aoff:base + aoff + aneed], name=name, mips=1,
                                    extra=dict(rec.extra, texture='alpha (I8 after CMPR)'))
                rec.extra['texture'] = 'colour (CMPR)'
            else:
                _problems.append(f'{where}: CMPR+I8 alpha flags but the I8 texels run past the set')
        if gx.is_ci(fmt):
            if paloff == 0 or base + paloff >= end:
                _problems.append(f'{where}: palette offset 0x{paloff:x} outside the set')
                continue
            rec.tlut_fmt = tlut_format(flags)
            rec.tlut_entries = 16 if fmt == gx.C4 else 256
            rec.tlut = d[base + paloff:min(end, base + paloff + _tlut_reach(fmt))]
            rec.extra['tlut_fmt'] = gx.TLUT_NAMES[rec.tlut_fmt]
            if flags & 0x8000:
                # RGB565 colour TLUT + a second IA8 TLUT right after it carrying the alpha (bind flag 4 in
                # CreateFromDesc); the game draws with both, so the renderer sees the texture under each
                apal = paloff + 2 * rec.tlut_entries
                if base + apal < end:
                    alpha = TextureRecord(source=source, width=w, height=h, fmt=fmt, data=rec.data, name=name,
                                          mips=mips, tlut_fmt=gx.TL_IA8, tlut_entries=rec.tlut_entries,
                                          tlut=d[base + apal:min(end, base + apal + _tlut_reach(fmt))],
                                          extra=dict(rec.extra, tlut_fmt='IA8', palette='alpha'))
                    rec.extra['palette'] = 'colour'
                    _stats['textures'] += 1
                    _stats['alpha_palette_variants'] += 1
                    yield alpha
                else:
                    _problems.append(f'{where}: flags say colour+alpha TLUTs but the alpha TLUT is past the set')
        _stats['textures'] += 1
        yield rec


def iter_archive(d, path, log):
    magic, endian, objs = parse_objects(d)
    sub = None
    nsets = 0
    for typ, fl, oname, off, size in objs:
        if typ == SUBFILE_TYPE:
            sub = _cstr(d[off:off + size])
            continue
        if typ in TEXSET_TYPES:
            nsets += 1
            _stats[f'chunk{typ}'] += 1
            source = f'{path}:{sub}' if sub else path
            yield from iter_set(d, off, off + size, typ, source, nsets - 1)


def iter_textures(disc, log=print):
    for e in disc.files:
        if not e.path.lower().endswith(ARCHIVE_EXTS):
            continue
        d = disc.read(e)
        try:
            n0 = _stats['textures']
            yield from iter_archive(d, e.path, log)
            _stats['archives_parsed'] += 1
            _stats['archives_with_textures'] += _stats['textures'] > n0
        except (ValueError, struct.error) as ex:
            _problems.append(f'{e.path}: could not parse: {ex}')
    yield from iter_banner(disc)

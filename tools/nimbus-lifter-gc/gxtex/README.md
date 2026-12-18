# gxtex: static GameCube texture extraction

gxtex pulls every texture out of a GameCube disc image without running the game. It names each one the way the
GXRuntime renderer names its runtime dump (`SAGAS_TEX_DUMP`) and its replacement lookup:

    tex1_{w}x{h}_{texhash:016x}_{fmt}.png                    non-paletted
    tex1_{w}x{h}_{texhash:016x}_{tluthash:016x}_{fmt}.png    C4 (8) / C8 (9) / C14X2 (10)

- `texhash` is the XXH64 (seed 0) of the base level's raw GX bytes, `GXGetTexBufferSize(w, h, fmt, no mips)` long.
- `tluthash` is the XXH64 of the palette bytes for the indices the base level actually uses: bytes
  `[2*min, 2*(max+1))`.

An upscaled PNG saved under the same name replaces the texture in the port. The rules come from
`aurora/lib/gfx/gxcore_draw.cpp` (`sagas_texture_dump`) and `texture_replacement.cpp`. Decoding is a pure-Python
port of `gxcore/src/texture_decode.cpp`, checked bit for bit against the C++ on random data for every format,
including odd sizes and truncated buffers.

## Use

    cd ~/sagas-textures
    python3 -m gxtex extract --iso GAME.iso --out static [--game GZEE70] [--validate dump] [--ext png|dds]
    python3 -m gxtex validate --out static --dump dump     # compare names and pixels against a runtime dump
    python3 -m gxtex games                                 # list the registered plugins
    python3 -m gxtex ls --iso GAME.iso                     # list the disc's files

`--game` defaults to the disc's own ID. Output is one image per unique name plus `INDEX.csv`, which has one row
per occurrence: name, source archive, the record or file name inside it, w, h, fmt, mips, TLUT format and
plugin extras. Files that already exist are skipped unless you pass `--overwrite`.

## Package layout

| module | role |
|---|---|
| `disc.py` | raw .iso/.gcm reader: header, FST, `read(entry or path)` |
| `gx.py` | format constants, block sizes, `tex_buffer_size`, `referenced_range`, `texture_name`, `parse_name` |
| `decode.py` | `decode(fmt, w, h, data, tlut_fmt, tlut_entries, tlut)`, which returns RGBA8 bytes or None |
| `xxh64.py` | XXH64 through libxxhash (ctypes), with a pure-Python fallback |
| `imageio.py` | PNG/DDS writers and an RGBA reader |
| `banner.py` | the `opening.bnr` banner, common to all discs |
| `record.py` | `TextureRecord`, the only thing a plugin hands back |
| `extract.py` / `validate.py` / `__main__.py` | driver, dedup, INDEX.csv, validator, CLI |
| `games/` | one plugin per game, registered by disc ID |

## Writing a plugin for another game

Create `gxtex/games/<anything>.py`. It is found automatically and needs only:

```python
from ..record import TextureRecord
from .. import gx
from ..banner import iter_banner      # optional

GAME_IDS = ('GXXE01',)                # 6-char disc IDs (a 4-char prefix also matches other regions)
TITLE = 'Some Game'

def iter_textures(disc, log):
    for e in disc.files:                       # disc.files: DiscEntry(path, offset, size)
        if not e.path.endswith('.arc'):
            continue
        data = disc.read(e)
        ...                                    # parse the game's archive; decompress if needed
        yield TextureRecord(source=e.path, name='tex name if the format has one',
                            width=w, height=h, fmt=gx.C8, mips=n,
                            data=texel_bytes_from_base_level,
                            tlut_fmt=gx.TL_RGB5A3, tlut_entries=256,
                            tlut=palette_bytes_from_tlut_address_on)
    yield from iter_banner(disc)

def summary():                                 # optional: counts and problems shown after extraction
    return {'stats': {...}, 'problems': [...]}
```

What to get right, because each one changes the name:

- **The w/h/fmt the game passes to `GXInitTexObj`.** Find the game's texture-descriptor loader (the function that
  calls `GXInitTexObj`/`GXInitTlutObj`) and map its descriptor fields to GX formats exactly as it does. Don't
  guess from file extensions.
- **Every way the game draws a texture.** If it draws one texel block with two palettes, or with a companion
  alpha texture, yield one record per variant. The renderer sees and names each variant separately. The GZEE70
  plugin is a worked example: RGB565 and IA8-alpha TLUT pairs, and CMPR with an I8 alpha texture.
- **TLUT bytes.** Hand over the palette from its start, plus whatever follows it, the way it sits in RAM. The
  renderer hashes the referenced range even when that runs past the declared entry count.
- **Textures the game changes at runtime** (palette animation, generated or composited textures, render
  targets, movies) can't be matched statically. The validator lists them as misses.

Validate against a runtime dump (`--validate`). Each missing name is reported with whether its texel hash was
found under a different TLUT hash, which almost always points to a palette variant you haven't modelled.

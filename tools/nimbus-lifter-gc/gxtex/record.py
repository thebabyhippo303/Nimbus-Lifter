"""What a game plugin yields to the library."""
from dataclasses import dataclass, field
from typing import Optional


@dataclass
class TextureRecord:
    source: str            # where it came from, e.g. 'Data/foo.arc' or 'Data/foo.arc:inner/file'
    width: int
    height: int
    fmt: int               # GX texture format number (gx.I4 ... gx.CMPR)
    data: bytes            # texel bytes from the base level on (at least the base level; may run past it)
    name: str = ''         # name the asset format carries (file name, record name...), if any
    mips: int = 1          # level count including the base level (informational)
    tlut_fmt: Optional[int] = None     # CI only: GX TLUT format (gx.TL_IA8 / TL_RGB565 / TL_RGB5A3)
    tlut_entries: int = 0              # CI only: palette entries the game loads (GXInitTlutObj n_entries)
    tlut: Optional[bytes] = None       # CI only: palette bytes from the TLUT address on, as much as is
                                       # available (the renderer reads past the loaded entries if the
                                       # texture references them, so hand over the trailing bytes too)
    extra: dict = field(default_factory=dict)   # anything else worth putting in INDEX.csv (str values)

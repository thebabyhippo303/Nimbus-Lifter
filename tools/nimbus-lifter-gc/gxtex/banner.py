"""opening.bnr (BNR1/BNR2): the 96x32 RGB5A3 disc banner at offset 0x20. Common to every GameCube disc, so any
plugin can yield it with `yield from banner.iter_banner(disc)`."""
from . import gx
from .record import TextureRecord


def iter_banner(disc):
    for e in disc.files:
        if e.path.lower().endswith('.bnr'):
            d = disc.read(e)
            if d[:3] == b'BNR' and len(d) >= 0x1820:
                yield TextureRecord(source=e.path, width=96, height=32, fmt=gx.RGB5A3,
                                    data=d[0x20:0x1820], name='banner', extra={'kind': 'banner'})

"""gxtex: game-agnostic static GameCube texture extraction, named like the GXRuntime renderer's texture dump
(tex1_{w}x{h}_{xxh64}[_{tlut xxh64}]_{fmt}) so extracted textures key the same replacements. Game-specific archive
formats live in gxtex/games/<gameid>.py plugins; see README.md."""
from . import gx, decode, disc, imageio, record, xxh64  # noqa: F401

__all__ = ['gx', 'decode', 'disc', 'imageio', 'record', 'xxh64']

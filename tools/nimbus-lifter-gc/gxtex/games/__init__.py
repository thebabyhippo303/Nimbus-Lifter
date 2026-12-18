"""Game plugin registry. A plugin is a module in this package that defines

    GAME_IDS = ('GZEE70', ...)          # 6-character disc IDs it handles
    TITLE = 'Human readable title'
    def iter_textures(disc, log):       # disc: gxtex.disc.Disc; log: callable(str)
        yield gxtex.record.TextureRecord(...)

and optionally  `def summary() -> dict`  (counts it wants reported). Modules are discovered automatically."""
import importlib
import pkgutil

_registry = None


def registry():
    global _registry
    if _registry is None:
        _registry = {}
        for m in pkgutil.iter_modules(__path__):
            if m.name.startswith('_'):
                continue
            mod = importlib.import_module(f'{__name__}.{m.name}')
            for gid in getattr(mod, 'GAME_IDS', ()):
                _registry[gid.upper()] = mod
    return _registry


def get(game_id):
    r = registry()
    gid = game_id.upper()
    if gid in r:
        return r[gid]
    for k, mod in r.items():  # allow region-agnostic 4-char prefix match (GZEE -> GZEE70)
        if k[:4] == gid[:4]:
            return mod
    raise KeyError(f'no plugin for game {game_id}; known: {", ".join(sorted(r)) or "none"}')

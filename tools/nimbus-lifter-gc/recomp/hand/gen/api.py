# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Regenerate declared hand families before emission; reject stale pinned units."""
import hashlib
import json
from pathlib import Path


def verify_generated(entry, raw_function, effects):
    if entry.provenance.get('section_g_kind') != 'generated':
        return
    name = entry.provenance.get('generator')
    if name == 'gen_br':
        from .gen_br import SUPPORTED_VERSIONS, generate
    elif name == 'gen_inv2':
        from .gen_inv2 import VERSION, generate
        SUPPORTED_VERSIONS = (VERSION,)
    elif name == 'psmtx':
        from .psmtx import VERSION, generate
        SUPPORTED_VERSIONS = (VERSION,)
    elif name == 'octree':
        from .octree import VERSION, generate
        SUPPORTED_VERSIONS = (VERSION,)
    elif name == 'tex_filter':
        from .tex_filter import VERSION, generate
        SUPPORTED_VERSIONS = (VERSION,)
    elif name == 'geometry':
        from .geometry import VERSION, generate
        SUPPORTED_VERSIONS = (VERSION,)
    elif name == 'fp_unavailable':
        from .fp_unavailable import VERSION, generate
        SUPPORTED_VERSIONS = (VERSION,)
    else:
        raise ValueError('unsupported hand generator: ' + str(name))
    version = entry.provenance.get('version')
    if version not in SUPPORTED_VERSIONS:
        raise ValueError('hand generator version changed; regenerate and revalidate')
    if len(entry.sources) != 1:
        raise ValueError('generated hand unit requires one self-contained source')
    identity = hashlib.sha256(json.dumps({
        'generator': name, 'version': version,
        'guest': hashlib.sha256(entry.guest_bytes).hexdigest(),
        'budget': raw_function.budget, 'effects': effects.sha256,
    }, sort_keys=True).encode()).hexdigest()
    regenerated, _ = generate(raw_function, identity, effects, version=version)
    if regenerated.encode() != Path(entry.sources[0]).read_bytes():
        raise ValueError('generated hand body changed; regenerate and revalidate: ' + entry.symbol)

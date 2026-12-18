"""Compare a static extraction dir against a runtime dump dir (same tex1_ names, any image extension)."""
import os

from . import gx, imageio

IMG_EXTS = ('.png', '.dds', '.tga', '.bmp')


def _names(d):
    out = {}
    for f in os.listdir(d):
        stem, ext = os.path.splitext(f)
        if ext.lower() in IMG_EXTS and f.startswith('tex1_'):
            out[stem] = os.path.join(d, f)
    return out


def validate(out_dir, dump_dir, log=print):
    ours, theirs = _names(out_dir), _names(dump_dir)
    common = sorted(set(ours) & set(theirs))
    missing = sorted(set(theirs) - set(ours))
    equal, differ = 0, []
    for stem in common:
        w1, h1, a = imageio.read_rgba(ours[stem])
        w2, h2, b = imageio.read_rgba(theirs[stem])
        if (w1, h1) == (w2, h2) and a == b:
            equal += 1
        else:
            ndiff = sum(1 for i in range(0, min(len(a), len(b)), 4) if a[i:i + 4] != b[i:i + 4])
            differ.append((stem, (w1, h1), (w2, h2), ndiff))
    # near-misses: a dump name whose texel hash we have under a different TLUT hash, or same size/format
    by_tex = {}
    for stem in ours:
        p = gx.parse_name(stem)
        if p:
            by_tex.setdefault((p['w'], p['h'], p['texhash'], p['fmt']), []).append(stem)
    near = []
    for stem in missing:
        p = gx.parse_name(stem)
        hit = by_tex.get((p['w'], p['h'], p['texhash'], p['fmt'])) if p else None
        near.append((stem, 'texhash found, TLUT hash differs: ' + ','.join(hit) if hit else 'texhash not found'))
    res = {'dump': len(theirs), 'static': len(ours), 'overlap': len(common), 'pixels_equal': equal,
           'pixels_differ': differ, 'missing': near}
    log(f'runtime dump {len(theirs)} | static {len(ours)} | overlap {len(common)} '
        f'({100.0 * len(common) / max(1, len(theirs)):.1f}% of dump) | pixel-identical {equal}/{len(common)}')
    for s, a, b, n in differ:
        log(f'  PIXELS DIFFER {s}: static {a} dump {b}, {n} texels differ')
    for s, why in near:
        log(f'  missing {s}: {why}')
    return res

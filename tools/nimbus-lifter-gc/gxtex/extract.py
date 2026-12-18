"""Driver: plugin records -> renderer-named, deduplicated RGBA images + INDEX.csv."""
import csv
import hashlib
import os
from concurrent.futures import ProcessPoolExecutor

from . import decode, gx, imageio
from .disc import Disc
from .games import get as get_plugin

INDEX_FIELDS = ['name', 'source', 'record', 'w', 'h', 'fmt', 'fmt_name', 'mips', 'tlut_fmt', 'extra']


def _render(job):
    """worker: decode + write one texture -> (out_name, sha1 of RGBA or None, bytes written)"""
    out_dir, name, fmt, w, h, data, tf, te, tlut = job
    rgba = decode.decode(fmt, w, h, data, tf, te, tlut)
    if rgba is None:
        return name, None, 0
    path = os.path.join(out_dir, name)
    imageio.write_image(path, w, h, rgba)
    return name, hashlib.sha1(rgba).hexdigest(), os.path.getsize(path)


def extract(iso, out_dir, game=None, ext='png', workers=None, log=print, overwrite=False):
    os.makedirs(out_dir, exist_ok=True)
    disc = Disc(iso)
    plugin = get_plugin(game or disc.game_id)
    log(f'{disc.game_id} "{disc.title}" -> plugin {plugin.__name__} ({len(disc.files)} files on disc)')

    rows, jobs, seen = [], [], {}
    unnamed = []
    for rec in plugin.iter_textures(disc, log):
        name = gx.texture_name(rec.width, rec.height, rec.fmt, rec.data, rec.tlut, ext)
        extra = ';'.join(f'{k}={v}' for k, v in rec.extra.items() if k != 'tlut_fmt')
        row = {'name': name or '', 'source': rec.source, 'record': rec.name, 'w': rec.width, 'h': rec.height,
               'fmt': rec.fmt, 'fmt_name': gx.FORMAT_NAMES.get(rec.fmt, '?'), 'mips': rec.mips,
               'tlut_fmt': gx.TLUT_NAMES.get(rec.tlut_fmt, '') if rec.tlut_fmt is not None else '',
               'extra': extra}
        rows.append(row)
        if name is None:
            unnamed.append(rec)
            continue
        if name in seen:
            seen[name].append(rec)
            continue
        seen[name] = [rec]
        if overwrite or not os.path.exists(os.path.join(out_dir, name)):
            jobs.append((out_dir, name, rec.fmt, rec.width, rec.height, rec.data, rec.tlut_fmt,
                         rec.tlut_entries, rec.tlut))
    log(f'{len(rows)} texture records, {len(seen)} unique names, {len(unnamed)} not nameable; '
        f'decoding {len(jobs)}')

    failed, total_bytes = [], 0
    with ProcessPoolExecutor(max_workers=workers, initializer=os.nice, initargs=(10,)) as ex:
        for i, (name, digest, nbytes) in enumerate(ex.map(_render, jobs, chunksize=8)):
            if digest is None:
                failed.append(name)
            total_bytes += nbytes
            if (i + 1) % 500 == 0:
                log(f'  {i + 1}/{len(jobs)}')

    # same name, different decoded pixels (e.g. one texel block under two TLUT formats): report, keep first
    collisions = []
    for name, recs in seen.items():
        if len(recs) > 1 and len({(r.tlut_fmt, r.tlut_entries) for r in recs}) > 1:
            pix = {decode.decode(r.fmt, r.width, r.height, r.data, r.tlut_fmt, r.tlut_entries, r.tlut)
                   for r in recs}
            if len(pix) > 1:
                collisions.append(name)

    rows.sort(key=lambda r: (r['name'], r['source']))
    with open(os.path.join(out_dir, 'INDEX.csv'), 'w', newline='') as f:
        wr = csv.DictWriter(f, INDEX_FIELDS)
        wr.writeheader()
        wr.writerows(rows)
    disc.close()
    stats = {'records': len(rows), 'unique': len(seen), 'unnamed': len(unnamed), 'decoded_now': len(jobs),
             'decode_failed': failed, 'collisions': collisions, 'bytes_written_now': total_bytes}
    if hasattr(plugin, 'summary'):
        stats['plugin'] = plugin.summary()
    return stats

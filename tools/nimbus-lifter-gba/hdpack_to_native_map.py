#!/usr/bin/env python3
"""Convert an interpreter-era HD tile pack (rt/agb_hdpack.h: NIMHDP1/NIMHDP2 pack.bin) into the native renderer's
immutable asset map (renderer/base/native/sagas/agb_assets.h: NAGBMAP1 + image files on disk).

The pack keys tiles the way the native compositor does (FNV-1a 64 over the 8x8 RGBA in the tile's own orientation, bit-replicated
colours, transparent pixels zero), and stores per key which flips turn the tile into the stored HD image; the native map stores the
same flips and the resolver applies them when cropping. Plain entries only come from a version-1 pack; a version-2 pack's context
entries are written as context entries (context key as stored).

Tiles are packed into RGBA PNG atlases of ATLAS x ATLAS tiles (image index, x, y in 8-pixel units as the map wants). Nothing in the
source pack is modified. Personal HD material: never shipped.

usage: hdpack_to_native_map.py PACK.bin OUTDIR [--atlas 64] [--tier N]
writes OUTDIR/map.nagbmap and OUTDIR/atlas/NNNN.png; --tier N area-downsamples every tile to N x (8 px) so a pack folder can
hold the GameCube-style tier folders 1x/2x/3x/4x (run once per tier with OUTDIR = PACK_FOLDER/Nx)
"""
import argparse, os, struct, sys
from pathlib import Path
from PIL import Image

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('pack', type=Path); ap.add_argument('out', type=Path); ap.add_argument('--atlas', type=int, default=64); ap.add_argument('--skip-atlases', action='store_true', help='the atlas PNGs already exist: rewrite the map only'); ap.add_argument('--tier', type=int, default=0, help='output scale (1-8): tiles are box-downsampled from the pack scale')
    a = ap.parse_args()
    f = open(a.pack, 'rb'); magic = f.read(8)
    if magic == b'NIMHDP1\0': scale, count = struct.unpack('<II', f.read(8)); nctx = 0
    elif magic == b'NIMHDP2\0': scale, count, nctx, _ = struct.unpack('<IIII', f.read(16))
    else: sys.exit('not an HD pack')
    side = 8 * scale; tile_bytes = side * side * 4
    out_scale = a.tier if a.tier else scale; out_side = 8 * out_scale
    if out_scale > scale: sys.exit('--tier above the pack scale')
    ent = [struct.unpack('<QIB3x', f.read(16)) for _ in range(count)]
    ctx = [struct.unpack('<QIB3x', f.read(16)) for _ in range(nctx)]
    px_offset = f.tell(); size = os.path.getsize(a.pack); ntiles = (size - px_offset) // tile_bytes
    print(f'pack: scale {scale}, {count} plain keys, {nctx} context keys, {ntiles} tiles', flush=True)
    out = a.out; (out / 'atlas').mkdir(parents=True, exist_ok=True)
    per = a.atlas * a.atlas; nimg = (ntiles + per - 1) // per
    # tile t -> image t // per, column (t % per) % atlas, row (t % per) // atlas; the map stores original pixels (column*8, row*8)
    for img in range(0 if a.skip_atlases else nimg):
        first = img * per; n = min(per, ntiles - first)
        rows = (n + a.atlas - 1) // a.atlas
        im = Image.new('RGBA', (a.atlas * out_side, rows * out_side))
        f.seek(px_offset + first * tile_bytes)
        for i in range(n):
            tile = Image.frombytes('RGBA', (side, side), f.read(tile_bytes))
            if out_side != side: tile = tile.resize((out_side, out_side), Image.BOX)
            im.paste(tile, ((i % a.atlas) * out_side, (i // a.atlas) * out_side))
        im.save(out / 'atlas' / f'{img:04d}.png', optimize=False, compress_level=1)
        if img % 10 == 0: print(f'  atlas {img + 1}/{nimg}', flush=True)
    def entry(key, ctxkey, tile, flips):
        # x/y are original-image pixel coordinates (multiples of 8), as agb_assets_build.py writes them; the resolver scales them
        return struct.pack('<QQIHHB7x', key, ctxkey, tile // per, ((tile % per) % a.atlas) * 8, ((tile % per) // a.atlas) * 8, flips)
    plain = sorted(ent, key=lambda e: e[0]); context = sorted(ctx, key=lambda e: e[0])
    with open(out / 'map.nagbmap.tmp', 'wb') as m:
        m.write(b'NAGBMAP1' + struct.pack('<IIII', out_scale, len(plain), len(context), nimg))
        for key, tile, flips in plain: m.write(entry(key, 0, tile, flips & 3))
        for key, tile, flips in context: m.write(entry(0, key, tile, flips & 3))
        for img in range(nimg):
            p = f'atlas/{img:04d}.png'.encode(); m.write(struct.pack('<I', len(p)) + p)
    os.replace(out / 'map.nagbmap.tmp', out / 'map.nagbmap')
    print(f'wrote {out / "map.nagbmap"}: {len(plain)} plain, {len(context)} context entries, {nimg} atlases of {a.atlas}x{a.atlas} tiles at {out_side}px (scale {out_scale})')

if __name__ == '__main__': main()

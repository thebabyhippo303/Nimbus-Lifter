# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""LAYOUT cells of a composed OAM frame (Marrow/OPUSB; Vellum gba #980).

The live capture resolves each hardware OAM entry's own 8x8 tiles (renderer/base/native/sagas/agb_compositor.cpp), so a pack key must
be the RGBA of one piece's tile as that piece draws it (flips and bank applied), at that cell's true position. A composed frame image
holds those blocks at each piece cell (X0 + 8i, Y0 + 8j), not on a grid from the image corner (pieces need not be 8-aligned), and a
cell another piece draws over holds neither piece's tile. And a mapped block must lie inside its image (agb_assets.cpp:171).

  cells, occluded, laid = piece_cells(img, parts, rgba)
    img      HxWx4 uint8, the composed frame as saved
    parts    [(X0, Y0, blk, raws)]: each piece's index block (8h x 8w, flips and bank applied, <= 0 or index % 16 == 0 transparent) at
             its offset in img, and raws {(i, j): source tile bytes} for the 8x8 cell at (i, j) of blk (flips applied)
    rgba     blk -> (8h x 8w x 4 uint8) RGBA with transparent pixels zeroed, the image's own palette lookup
  cells    [(X, Y)]: piece cells whose block in img equals that piece's own tile (and holds >= 2 colours, as every LAYOUT row does)
  occluded [part number]: pieces with a non-uniform cell that img does not show as-is; draw those pieces alone (piece_image) so
           their tiles get keys of their own
  laid     source tiles shown by the cells (written to laid_tiles.txt: the tiles a LAYOUT row keys)
"""
import numpy as np


def zeroed(blk):
    b = blk.copy(); b[b[..., 3] == 0] = 0
    return b


def keyable(b):
    return len({tuple(q) for q in b.reshape(-1, 4)}) >= 2


def piece_cells(img, parts, rgba):
    H, W = img.shape[:2]; cells = []; occluded = []; seen = set(); laid = set()
    for n, (X0, Y0, blk, raws) in enumerate(parts):
        own = zeroed(rgba(blk)); h, w = blk.shape
        hidden = False
        for j in range(0, h, 8):
            for i in range(0, w, 8):
                X, Y = X0 + i, Y0 + j
                mine = own[j:j + 8, i:i + 8]
                if not keyable(mine):
                    continue                                 # a uniform tile is never keyed
                if X < 0 or Y < 0 or X + 8 > W or Y + 8 > H or not np.array_equal(zeroed(img[Y:Y + 8, X:X + 8]), mine):
                    hidden = True; continue
                if (X, Y) not in seen:
                    seen.add((X, Y)); cells.append((X, Y))
                laid.add(raws[(i, j)])
        if hidden:
            occluded.append(n)
    return cells, occluded, laid


def piece_image(blk, raws, rgba):
    """a piece drawn alone (8h x 8w RGBA), its keyable cells and the source tiles they show"""
    img = rgba(blk); img[img[..., 3] == 0] = 0
    cells = [(i, j) for j in range(0, blk.shape[0], 8) for i in range(0, blk.shape[1], 8) if keyable(img[j:j + 8, i:i + 8])]
    return img, cells, {raws[c] for c in cells}


def raws_of(tiles, w, h, hf, vf):
    """{(i, j): bytes} for a w x h piece whose tile at (cx, cy) (unflipped) is tiles[cy][cx]: its cell after the flips"""
    out = {}
    for cy in range(h):
        for cx in range(w):
            out[(8 * (w - 1 - cx if hf else cx), 8 * (h - 1 - cy if vf else cy))] = tiles[cy][cx]
    return out

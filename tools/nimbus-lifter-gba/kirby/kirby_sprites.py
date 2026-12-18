#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""B8KE01 sprite bank, static decode from the ROM only (Marrow/OPUSB, count audit Vellum #556; method of Taiketsu static-decode/FORMAT.md).

  kirby_sprites.py ROM OUTDIR [--check BRKLOG ...]

The game's sprite graphics header (RAM pointer 0x03003674 -> ROM 0x083b909c, also the ROM word at 0x080002c4):
  +0x00 A  anim table: u32[N] -> variant pointer array -> u32 script
  +0x04 B  frame table: u32[N] -> 12-byte frame records {u16 first_piece & MASK (literal 0x081563c0), u16 npieces, u16 w, u16 h, u16, u16}
  +0x08 C  piece table: u32[N] -> 6-byte OAM attribute records
  +0x0c P  palettes, 32 bytes each (cmd -2: P + 32*idx)
  +0x10 T  4bpp tile pool start (cmd -1 idx >= 0: T + 32*idx, n tiles)
  +0x14 S  tile pool end; 8bpp tiles count back from it (idx < 0: S + 64*idx)
Script words (interpreter 0x08155128, handler table 0x08d6081c): a word >= 0 is a frame entry (duration, frame id: 2 words); a negative
word w runs handler ~w: -1 tiles(3) -2 palette(3) -3 loop back(end) -4 end -5 (2) -6 (3) -7 move(2) -8 (3) -9 switch anim(end)
-10 (4) -11 (2) -12 (2).
"""
import argparse, collections, json, os, struct, sys

BASE = 0x08000000
HDR = 0x083b909c
LEN = {-1: 3, -2: 3, -5: 2, -6: 3, -7: 2, -8: 3, -10: 4, -11: 2, -12: 2}
END = {-3, -4, -9}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('rom'); ap.add_argument('outdir'); ap.add_argument('--check', nargs='*', default=[])
    a = ap.parse_args()
    rom = open(a.rom, 'rb').read()
    w = lambda x: struct.unpack_from('<I', rom, x - BASE)[0]
    s32 = lambda x: struct.unpack_from('<i', rom, x - BASE)[0]
    h = lambda x: struct.unpack_from('<H', rom, x - BASE)[0]
    A, B, C, P, T, S = (w(HDR + 4 * i) for i in range(6))
    # the three tables are each 4*N bytes and each one ends where the next region starts: A -> frames, B -> pieces, C -> palettes
    N = (w(B) - A) // 4
    assert A + 4 * N == w(B) and B + 4 * N == w(C) and C + 4 * N == P, 'layout'
    anims = [w(A + 4 * i) for i in range(N)]
    fptr = [w(B + 4 * i) for i in range(N)]
    pptr = [w(C + 4 * i) for i in range(N)]
    script_lo, script_hi = HDR + 24, A
    # variant arrays: words from A[i] that point into the script region, up to the next variant array start or a non-pointer word
    vstarts = sorted(set(anims))
    variants = {}
    for i, va in enumerate(anims):
        nxt = next((x for x in vstarts if x > va), A)
        out = []; x = va
        while x < nxt:
            v = w(x)
            if not (script_lo <= v < script_hi and v % 4 == 0):
                break
            out.append(v); x += 4
        variants[i] = out
    # scripts
    EXT = 0x10000                          # three loads use idx 0x8000xxxx: (idx << 6) wraps to S + 64*(idx & 0xffffff), past S
    tiles4 = bytearray((S + EXT - T) // 32)     # per 32-byte unit of the pool (and the area past S those loads reach)
    pal_used = set(); tile_loads = set(); t8_units = set(); frames_used = collections.defaultdict(set); script_words = bytearray(script_hi - script_lo)
    probs = []
    bad = collections.Counter(); cmds = collections.Counter()
    for i in range(N):
        for v in variants[i]:
            x = v; steps = 0
            while script_lo <= x < script_hi and steps < 4096:
                steps += 1
                c = s32(x)
                if c >= 0:
                    fid = w(x + 4); frames_used[i].add(fid); n = 2
                elif c in END:
                    n = 2 if c in (-3, -9) else 1
                    for k in range(x, x + 4 * n):
                        script_words[k - script_lo] = 1
                    cmds[c] += 1
                    break
                elif c in LEN:
                    n = LEN[c]; cmds[c] += 1
                    if c == -1:
                        idx = s32(x + 4); cnt = w(x + 8) & (0x7ff if idx >= 0 else 0x3ff)   # handler 0x08155370: (desc[8] << 21) >> 16 (4bpp), << 22 (8bpp)
                        tile_loads.add((idx, cnt))
                        if idx >= 0:
                            lo, units = T + 32 * idx, cnt
                        else:
                            lo, units = (S + ((idx << 6) & 0xffffffff)) & 0xffffffff, 2 * cnt
                            t8_units.update(range((lo - T) // 32, (lo - T) // 32 + units, 2))   # each 8bpp tile = two 32-byte units from its first
                        for u in range((lo - T) // 32, (lo - T) // 32 + units):
                            if 0 <= u < len(tiles4):
                                tiles4[u] = 1
                            else:
                                bad['tile-outside-pool'] += 1; probs.append(('tile', i, v, x, idx, cnt))
                    elif c == -2:
                        idx = w(x + 4); pal_used.add(idx)
                else:
                    bad['unknown-cmd %d' % c] += 1; break
                for k in range(x, x + 4 * n):
                    if script_lo <= k < script_hi:
                        script_words[k - script_lo] = 1
                x += 4 * n
    # frames and pieces: each anim's frame array runs to the next distinct frame pointer, its pieces to the next distinct piece pointer
    def spans(ptrs, end):
        st = sorted(set(ptrs)); return {p: (st[j + 1] if j + 1 < len(st) else end) - p for j, p in enumerate(st)}
    fspan = spans(fptr, B); pspan = spans(pptr, C)
    MASK = w(0x081563c0)
    nframes = sum(fspan[p] // 12 for p in fspan)
    frem = sum(fspan[p] % 12 for p in fspan); npieces = sum(pspan[p] // 6 for p in pspan)
    fbad = 0; fref = 0
    for i in range(N):
        nf = fspan[fptr[i]] // 12; npc = pspan[pptr[i]] // 6
        for f in range(nf):
            first, cnt = h(fptr[i] + 12 * f) & MASK, h(fptr[i] + 12 * f + 2)
            if first + cnt > npc:
                fbad += 1
        for fid in frames_used[i]:
            fref += 1
            if fid == 0xffffffff:
                bad['frame-id-none (sentinel -1: nothing drawn)'] += 1
            elif fid >= nf:
                bad['frame-id-out-of-range'] += 1; probs.append(('frame', i, fid, nf))
    npal = (T - P) // 32
    # distinct tile content: 4bpp units referenced by 4bpp loads vs 8bpp loads (64-byte tiles)
    t4set = set(); t8set = set()
    for u in range(len(tiles4)):
        if tiles4[u] and u not in t8_units and (u - 1) not in t8_units:
            t4set.add(rom[T - BASE + 32 * u:T - BASE + 32 * u + 32])
    for u in t8_units:
        t8set.add(rom[T - BASE + 32 * u:T - BASE + 32 * u + 64])
    unused = sum(1 for i in range(N) if not variants[i])
    var_ptr_bytes = sum(4 * len(v) for v in variants.values())
    out = {
        'header': '%08x' % HDR, 'tables': {'A': '%08x' % A, 'B': '%08x' % B, 'C': '%08x' % C, 'P': '%08x' % P, 'T': '%08x' % T, 'S': '%08x' % S},
        'animations': N, 'animation_ids_without_scripts': unused, 'tiles8_referenced': len(t8_units), 'tiles8_distinct': len(t8set), 'tiles4_referenced': sum(tiles4) - 2 * len(t8_units), 'tiles4_distinct': len(t4set), 'distinct_variant_arrays': len(vstarts), 'scripts': sum(len(v) for v in variants.values()),
        'distinct_scripts': len({s for v in variants.values() for s in v}),
        'script_region_bytes': script_hi - script_lo, 'script_bytes_walked': sum(script_words) + 0, 'variant_pointer_bytes': var_ptr_bytes,
        'commands': {str(k): v for k, v in sorted(cmds.items())},
        'frame_records': nframes, 'frame_span_remainder_bytes': frem, 'frame_mask': '%x' % MASK, 'frame_ids_referenced_by_scripts': fref, 'frame_records_bad_piece_range': fbad,
        'oam_pieces': npieces, 'oam_piece_bytes': C - pptr[0] if pptr else 0,
        'palettes': npal, 'palettes_referenced': len(pal_used), 'palette_max_index': max(pal_used) if pal_used else None,
        'tile_pool_bytes': S - T, 'tile_pool_4bpp_tiles': (S - T) // 32, 'tile_loads_distinct': len(tile_loads),
        'tile_pool_units_referenced': sum(tiles4[:(S - T) // 32]), 'tile_pool_bytes_referenced': 32 * sum(tiles4[:(S - T) // 32]),
        'tile_pool_bytes_unreferenced': S - T - 32 * sum(tiles4[:(S - T) // 32]), 'past_S_8bpp_bytes_referenced': 32 * sum(tiles4[(S - T) // 32:]),
        'past_S_8bpp_end': '%08x' % (T + 32 * max((j for j in range(len(tiles4)) if tiles4[j]), default=0) + 32),
        'problems': dict(bad),
    }
    os.makedirs(a.outdir, exist_ok=True)
    # unreferenced pool runs, for the ledger
    runs = []; j = 0
    while j < (S - T) // 32:
        if not tiles4[j]:
            k = j
            while k < (S - T) // 32 and not tiles4[k]:
                k += 1
            runs.append((T + 32 * j, 32 * (k - j))); j = k
        else:
            j += 1
    with open(os.path.join(a.outdir, 'pool_unreferenced.tsv'), 'w') as f:
        f.write('# rom\tbytes (tile pool bytes no animation script loads)\n')
        for s, l in runs:
            f.write('%08x\t%d\n' % (s, l))
    out['tile_pool_unreferenced_runs'] = len(runs)
    out['tile_pool_unreferenced_largest'] = ['%08x+%d' % r for r in sorted(runs, key=lambda r: -r[1])[:8]]
    # cross-checks against oracle break logs (diagnostic only, never a source): every DMA'd tile source must be a referenced pool unit
    for path in a.check:
        seen = collections.Counter()
        for line in open(path):
            t = line.split()
            if len(t) < 6 or t[0] != '[break]':
                continue
            regs = dict(zip(t[4::2], t[5::2]))
            if t[1] in ('08152644', '08152610'):
                v = int(regs['r0'], 16)
                if T <= v < S:
                    seen['pool-src'] += 1
                    if not tiles4[(v - T) // 32]:
                        seen['pool-src-NOT-referenced'] += 1
            if t[1] == '081553ac':
                v = int(regs['r2'], 16); seen['script-cmd'] += 1
                if not (script_lo <= v < script_hi and script_words[v - script_lo]):
                    seen['script-cmd-NOT-walked'] += 1
        out['check ' + os.path.basename(os.path.dirname(path))] = dict(seen)
    with open(os.path.join(a.outdir, 'problems.tsv'), 'w') as f:
        for p in probs:
            f.write('\t'.join(('%x' % v if isinstance(v, int) else v) for v in p) + '\n')
    rg = [(0x083b9090, HDR + 24 - 0x083b9090, 'sprite-header'), (A, 4 * N, 'sprite-anim-table'), (B, 4 * N, 'sprite-frame-table'),
          (C, 4 * N, 'sprite-piece-table'), (w(B), B - w(B), 'sprite-frame-records'), (pptr[0], C - pptr[0], 'sprite-oam-pieces'),
          (P, T - P, 'sprite-palettes')]
    for va, arr in variants.items():
        if arr:
            rg.append((anims[va], 4 * len(arr), 'sprite-variant-pointers'))
    j = 0
    while j < len(script_words):
        if script_words[j]:
            k = j
            while k < len(script_words) and script_words[k]:
                k += 1
            rg.append((script_lo + j, k - j, 'sprite-scripts')); j = k
        else:
            j += 1
    j = 0
    while j < len(tiles4):
        if tiles4[j]:
            k = j
            while k < len(tiles4) and tiles4[k]:
                k += 1
            rg.append((T + 32 * j, 32 * (k - j), 'sprite-tiles')); j = k
        else:
            j += 1
    for s0, l in runs:
        rg.append((s0, l, 'sprite-pool-unreferenced'))
    with open(os.path.join(a.outdir, 'ranges.tsv'), 'w') as f:
        for r in rg:
            f.write('%08x\t%d\t%s\n' % r)
    json.dump(out, open(os.path.join(a.outdir, 'summary.json'), 'w'), indent=1)
    print(json.dumps(out, indent=1))


if __name__ == '__main__':
    main()

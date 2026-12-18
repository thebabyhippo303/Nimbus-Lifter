#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""A Link to the Past (AZLE01 USA) static graphics inventory + pack coverage, Marrow's way.

  azle_inventory.py ROM DECOMP_DATA_DIR OUTDIR [PACK_BIN]

The cart is one 8 MiB ROM but two games; Four Swords is counted by fs_inventory.py.
This tool counts ALttP only, using the monotonic split Vellum established (radio gba
#908, checked against our cart): ALttP code 080682EC..08134940 and ALttP rodata
0814C428..083C3BBC; Four Swords and shared regions are out of scope except that every
data object is ranged for the whole-cart byte map.

Graphics come from the decomp's own enumeration: the zeldaalttp decomp (mini, d3802f5)
builds a ROM with sha1 a272055a... equal to our cart's, and its data/data.s lists every
data object in ROM order as INCBINs — baserom incbins carry their own offset+length, and
the 247 graphics/alttp sheets sit between them in the same order as alttp_gfxdep.mk.
The parse here is sequential: a baserom incbin must land exactly on the cursor, a
graphics incbin takes the cursor as its address, and its size is the span to the next
anchored object (for .lz sheets, cross-checked against the BIOS stream span). Any
disagreement is a check, not a silent count. Sheet offsets embedded in rom_00XXXXXX
filenames must match the cursor too.

Beyond the 247 declared sheets, the contiguous sheet region is walked stream by stream
so unnamed auxiliary sheets are counted with the same whole-tile byte check, and the
raw 8bpp Mode 7 world-map tileset at 0828A7E0 is counted as its own class. Six
GBA-added tile streams sit outside the declared sheets as plain baserom incbins; they
are found by their LZ77UnCompVram loader sites in the decomp asm and counted as
gba-lz-tiles (Vellum's audit, radio gba #1020, re-verified against the cart).

Palettes are the trap (Vellum #908): the game assembles 16-colour CGRAM banks in RAM
(02000C00) from SNES sub-palette rows (rom3a.s palette builders; sub-palette data in
083BD758..083BFB58 and sprite rows elsewhere). Candidate banks for coverage are built
by --palette-rows: every 15-colour row in the given ROM span(s), expanded to a
16-colour bank with colour 0 from each candidate backdrop. The layout was learned from
the runtime keylogs (see NOTES.md): drawn tiles' colours occur verbatim as consecutive
15-colour rows at 30-byte stride in the sub-palette span. This is an upper-bound
candidate set, stated as such; the silent alternative (raw 32-byte banks) is reported
alongside under --palette-raw32 for comparison.

Coverage and pack keys as in tmc_inventory.py / zelda_pack.py.
"""
import collections
import hashlib
import json
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from zelda_pack import hash_4bpp_tiles, hash_8bpp_tiles, keys_in_sorted, load_pack_keys, lz77_decompress

B = 0x08000000
EXPECT_SHA256 = "f328f8f07d736288a00c80d31cc1630f3aa02aaf20efdcba73d31dae832b5d76"
SHEET_REGION = (0x23482C, 0x28A7E0)     # contiguous LZ 4bpp sheets (file offsets)
MODE7 = (0x28A7E0, 0x28E7E0)            # raw 8bpp world-map tileset
ALTTP_SPANS = ((0x0682EC, 0x134940), (0x14C428, 0x3C3BBC))  # code + rodata (file offsets)
# GBA-added 4bpp tile streams loaded by name in the decomp asm, never declared as
# graphics incbins (Vellum #1020): (file offset, VRAM dest, asm evidence).
GBA_LZ_TILES = (
    (0x3B0F1C, "06000000", "rom3.s:22790-22792 LZ77UnCompVram (pal 083B1998, map 083B1A38)"),
    (0x3B2064, "06000000", "rom3.s:22812-22814 LZ77UnCompVram (pal 083B1998, map 083B3154)"),
    (0x3B37B4, "06000000", "rom5.s:153-156 LZ77UnCompVram"),
    (0x3B47FC, "06003400", "rom5.s:157-159, 412-414 LZ77UnCompVram"),
    (0x3B4920, "06011000", "rom5.s:270-272 LZ77UnCompVram to OBJ VRAM"),
    (0x3C23D4, "06002000", "rom5.s:168-170 LZ77UnCompVram"),
)

checks = []


def check(kind, where, detail):
    checks.append((kind, where, detail))


def parse_data_asm(path):
    """Sequential INCBIN parse. Returns [(addr_file_off, size_or_None, label, incbin_arg)]."""
    out = []
    cursor = None
    label = None
    for line in open(path, errors="replace"):
        m = re.match(r"^(\w+):", line)
        if m:
            label = m.group(1)
            continue
        m = re.search(r'\.INCBIN\s+"baserom\.gba",\s*0x([0-9A-Fa-f]+),\s*0x([0-9A-Fa-f]+)(?:\s*-\s*0x([0-9A-Fa-f]+))?', line)
        if m:
            addr = int(m.group(1), 16)
            # spelling is 0xSTART, 0xEND-0xSTART (length written as a difference)
            size = int(m.group(2), 16) - int(m.group(3), 16) if m.group(3) else int(m.group(2), 16)
            if cursor is not None and addr != cursor and out and out[-1][3] == "baserom":
                check("INCBIN-GAP", path, f"baserom incbin at {addr:#x} but cursor is {cursor:#x}")
            out.append([addr, size, label, "baserom"])
            cursor = addr + size
            label = None
            continue
        m = re.search(r'\.INCBIN\s+"([^"]+)"', line)
        if m:
            out.append([cursor, None, label, m.group(1)])
            label = None
    # Resolve addresses in file order: baserom incbins anchor the cursor, a
    # gUnknown_08XXXXXX label names its own address, anything else takes the cursor.
    # Sizes of unanchored incbins = span to the next resolved start.
    cursor = None
    for row in out:
        m = re.search(r"08[0-9A-Fa-f]{6}$", row[2] or "")
        label_addr = (int(m.group(0), 16) - B) if m else None
        if row[3] == "baserom":
            cursor = row[0] + row[1]
        else:
            if label_addr is not None:
                if cursor is not None and label_addr != cursor:
                    check("INCBIN-LABEL-ADDR", path, f"{row[2]} label addr {label_addr:#x} != cursor {cursor:#x}")
                row[0] = label_addr
            else:
                row[0] = cursor
            cursor = None  # unknown until the next anchor
        if cursor is None and label_addr is not None and row[3] != "baserom":
            cursor = None
    for i, row in enumerate(out):
        if row[1] is None and row[0] is not None:
            nxt = next((r[0] for r in out[i + 1:] if r[0] is not None), None)
            row[1] = (nxt - row[0]) if nxt is not None else None
    return out


def main():
    rom_p, data_d, out_d = sys.argv[1:4]
    pack_p = sys.argv[4] if len(sys.argv) > 4 else None
    os.makedirs(out_d, exist_ok=True)
    rom = open(rom_p, "rb").read()
    assert len(rom) == 8388608
    sha = hashlib.sha256(rom).hexdigest()
    if sha != EXPECT_SHA256:
        check("CART-HASH-MISMATCH", rom_p, f"sha256 {sha} != expected AZLE01 USA {EXPECT_SHA256}")

    # integrity of the sequential parse: baserom incbin layout must be sorted & non-overlapping,
    # and data.s is one contiguous run from its first object.
    data_rows = []
    for fn in ("data.s", "data_842735C.s", "data_84274AC.s", "4swords_text.s"):
        p = os.path.join(data_d, fn)
        if os.path.exists(p):
            data_rows += parse_data_asm(p)
    anchored = [r for r in data_rows if r[0] is not None and r[3] == "baserom"]
    for a, b in zip(anchored, anchored[1:]):
        if b[0] < a[0] + a[1]:
            check("INCBIN-OVERLAP", "data asm", f"{a[2]} @{B + a[0]:08x}+{a[1]} overlaps {b[2]} @{B + b[0]:08x}")

    # Decode the six GBA-added streams up front: their bytes are ranged as tiles
    # below, so they must be cut out of the baserom incbins that contain them.
    gba_dec = {}
    for off, _dest, _ev in GBA_LZ_TILES:
        dec, span = lz77_decompress(rom, off)
        if dec is None:
            check("GBA-LZ", "gba-lz-tiles", f"no LZ77 stream at {B + off:08x}")
        else:
            gba_dec[off] = (dec, (span + 3) & ~3)

    objects = []
    ranges = []
    labels = {}
    gfx_rows = []
    for addr, size, label, inc in data_rows:
        if addr is None:
            check("INCBIN-NOADDR", str(label), f"{inc}: no anchored address (parse before first baserom incbin)")
            continue
        if label:
            labels[addr] = label
        if inc.startswith("graphics/"):
            gfx_rows.append((addr, size, label, inc))
        else:
            # range the incbin minus any GBA-added tile stream inside it
            segs = [(addr, addr + (size or 0))]
            for off, (_dec, csz) in sorted(gba_dec.items()):
                cut = (off, off + csz)
                nxt = []
                for s, e in segs:
                    if e <= cut[0] or s >= cut[1]:
                        nxt.append((s, e))
                    else:
                        if s < cut[0]:
                            nxt.append((s, cut[0]))
                        if cut[1] < e:
                            nxt.append((cut[1], e))
                segs = nxt
            for s, e in segs:
                if e > s:
                    ranges.append((s, e - s, "azle-data-incbin"))
    if len(gfx_rows) != 247:
        check("GFXDEP-COUNT", "data.s", f"{len(gfx_rows)} graphics incbins, expected 247 (gfxdep.mk)")

    tile_items = []   # (cls, decoded, bpp, rom file offset)

    def add_tiles(cls, dec, bpp, addr):
        unit = 32 if bpp == 4 else 64
        n = len(dec) // unit
        if n and len(dec) % unit:
            check("TILE-TRUNC", cls, f"{B + addr:08x} {len(dec)} bytes not whole {bpp}bpp tiles")
        tile_items.append((cls, dec[: n * unit], bpp, addr))
        return n

    def in_alttp(addr):
        return any(lo <= addr < hi for lo, hi in ALTTP_SPANS)

    for addr, size, label, inc in gfx_rows:
        name = os.path.basename(inc)
        m = re.match(r"rom_00([0-9A-Fa-f]+)\.", name)
        if m and int(m.group(1), 16) != addr:
            check("SHEET-OFFSET", name, f"filename offset {int(m.group(1), 16):#x} != sequential address {addr:#x}")
        if not in_alttp(addr):
            check("SHEET-REGION", name, f"sheet at {B + addr:08x} outside the ALttP spans")
        if name.endswith(".lz"):
            dec, span = lz77_decompress(rom, addr)
            if dec is None:
                check("SHEET-LZ", name, f"no LZ77 stream at {B + addr:08x}")
                continue
            if size is not None and not (span <= size < span + 4):
                check("SHEET-SPAN", name, f"incbin span {size} vs LZ span {span}")
            tiles = add_tiles("sheet-tiles", dec, 4, addr)
            objects.append(("sheet-tiles", addr, (span + 3) & ~3, "LZ77 4bpp", len(dec), tiles,
                            "assembled CGRAM banks (see NOTES)", f"data.s {inc} label {label}"))
            ranges.append((addr, (span + 3) & ~3, "alttp-sheet-tiles"))
        else:
            if size is None:
                check("SHEET-SIZE", name, "raw sheet with no following anchor for its size")
                continue
            dec = rom[addr:addr + size]
            tiles = add_tiles("sheet-raw-tiles", dec, 4, addr)
            objects.append(("sheet-raw-tiles", addr, size, "raw 4bpp", size, tiles,
                            "assembled CGRAM banks (see NOTES)", f"data.s {inc} label {label}"))
            ranges.append((addr, size, "alttp-sheet-tiles"))

    # unnamed auxiliary LZ sheets inside the contiguous region (walked stream by stream;
    # each offsets against the declared sheets above, gaps must parse as LZ tile sheets).
    # An aux stream counts as tiles only if some loader can name it: every ALttP sheet
    # table and direct load goes through an aligned u32 pointer somewhere in the cart,
    # so a stream with no aligned u32 pointer anywhere is unreferenced (Marrow gba
    # #1142, Vellum ruling #1147, the FS #1120(i) rule) - listed, 0 tile slots.
    rom_ptrs = {struct.unpack_from("<I", rom, i)[0] for i in range(0, len(rom) - 3, 4)}
    declared = sorted((a, a + (s or 0)) for a, s, _, _ in gfx_rows if SHEET_REGION[0] <= a < SHEET_REGION[1])
    cur = SHEET_REGION[0]
    di = 0
    while cur < SHEET_REGION[1]:
        while di < len(declared) and declared[di][1] <= cur:
            di += 1
        if di < len(declared) and declared[di][0] <= cur:
            cur = declared[di][1]
            continue
        dec, span = lz77_decompress(rom, cur)
        if dec and len(dec) % 32 == 0 and 32 <= len(dec) <= 0x10000:
            csz = (span + 3) & ~3
            if B + cur in rom_ptrs:
                tiles = add_tiles("aux-sheet-tiles", dec, 4, cur)
                objects.append(("aux-sheet-tiles", cur, csz, "LZ77 4bpp", len(dec), tiles,
                                "assembled CGRAM banks (see NOTES)",
                                "unnamed sheet in the contiguous region; byte check: LZ77 to whole tiles; aligned u32 pointer names it"))
                ranges.append((cur, csz, "alttp-sheet-tiles"))
            else:
                objects.append(("aux-sheet-unreferenced", cur, csz, "LZ77 4bpp", len(dec), 0,
                                "-",
                                "unnamed sheet in the contiguous region; byte check: LZ77 to whole tiles; no aligned u32 pointer anywhere names it"))
                ranges.append((cur, csz, "alttp-aux-sheet-unreferenced"))
            cur += csz
        else:
            nxt = declared[di][0] if di < len(declared) else SHEET_REGION[1]
            raw = rom[cur:nxt]
            if raw and not (set(raw) <= {0} or set(raw) <= {0xFF}):
                objects.append(("sheet-region-unclassified", cur, len(raw), "unclassified", len(raw), 0, "-",
                                "bytes between declared sheets that are not an LZ tile sheet"))
                ranges.append((cur, len(raw), "alttp-sheet-unclassified"))
                check("SHEET-REGION-GAP", "sheet region", f"{B + cur:08x} +{len(raw)} bytes")
            cur = nxt

    # Mode 7 world-map tileset (raw 8bpp)
    dec7 = rom[MODE7[0]:MODE7[1]]
    tiles7 = add_tiles("mode7-tiles", dec7, 8, MODE7[0])
    objects.append(("mode7-tiles", MODE7[0], len(dec7), "raw 8bpp", len(dec7), tiles7,
                    "256-colour world-map palette", "raw 8bpp Mode 7 world-map tileset (Vellum #908)"))
    ranges.append((MODE7[0], len(dec7), "alttp-mode7-tiles"))

    # GBA-added LZ tile streams (title/file-select/UI sheets), decoded above
    for off, dest, ev in GBA_LZ_TILES:
        if off not in gba_dec:
            continue
        if not in_alttp(off):
            check("GBA-LZ-REGION", "gba-lz-tiles", f"stream at {B + off:08x} outside the ALttP spans")
        dec, csz = gba_dec[off]
        tiles = add_tiles("gba-lz-tiles", dec, 4, off)
        objects.append(("gba-lz-tiles", off, csz, "LZ77 4bpp", len(dec), tiles,
                        "assembled CGRAM banks (see NOTES)",
                        f"GBA-added tile stream -> VRAM {dest}: asm {ev} (Vellum #1020)"))
        ranges.append((off, csz, "alttp-gba-lz-tiles"))

    # ---------- tally ----------
    def uniform(t, bpp):
        if bpp == 8:
            return len(set(t)) == 1
        lo = t[0] & 15
        return all((b & 15) == lo and (b >> 4) == lo for b in t)

    per_cls = collections.defaultdict(lambda: {"slots": 0, "distinct": set(), "nonuniform": set()})
    total_slots = 0
    for cls, dec, bpp, addr in tile_items:
        unit = 32 if bpp == 4 else 64
        for i in range(0, len(dec), unit):
            t = dec[i:i + unit]
            total_slots += 1
            per_cls[cls]["slots"] += 1
            per_cls[cls]["distinct"].add(t)
            if not uniform(t, bpp):
                per_cls[cls]["nonuniform"].add(t)
    with open(os.path.join(out_d, "tiles.tsv"), "w") as f:
        f.write("# class\ttile (hex)\n")
        for cls in sorted(per_cls):
            for t in sorted(per_cls[cls]["distinct"]):
                f.write(f"{cls}\t{t.hex()}\n")
    obj_count = collections.Counter(o[0] for o in objects)
    tally = {}
    for cls in sorted(set(list(per_cls) + [o[0] for o in objects])):
        c = per_cls.get(cls, {"slots": 0, "distinct": set(), "nonuniform": set()})
        tally[cls] = {"objects": int(obj_count.get(cls, 0)), "tiles": c["slots"],
                      "distinct_tiles": len(c["distinct"]), "distinct_nonuniform_tiles": len(c["nonuniform"]),
                      "palettes": 0, "tilemaps": 0}
    all_distinct = set().union(*[c["distinct"] for c in per_cls.values()]) if per_cls else set()
    all_nonuniform = set().union(*[c["nonuniform"] for c in per_cls.values()]) if per_cls else set()
    tally["TOTAL"] = {"objects": len(objects), "tiles": total_slots,
                      "distinct_tiles_all_classes": len(all_distinct),
                      "distinct_nonuniform_tiles": len(all_nonuniform),
                      "distinct_uniform_tiles": len(all_distinct) - len(all_nonuniform),
                      "data_incbin_objects": len(data_rows)}

    # ---------- coverage ----------
    cov_res = None
    if pack_p:
        pack = load_pack_keys(pack_p)
        plain = pack["plain_sorted"]
        # Candidate banks are built by build_candidate_banks() (learned palette layout).
        cand_banks, cand_pal256, bank_note = build_candidate_banks(rom)
        tiles4 = sorted({t for c in per_cls.values() for t in c["nonuniform"] if len(t) == 32})
        tiles8 = sorted({t for c in per_cls.values() for t in c["nonuniform"] if len(t) == 64})

        def measure(tiles, banks, hashfn):
            hit = np.zeros(len(tiles), dtype=bool)
            kc, hc = [], []
            for bk in banks:
                h, nu = hashfn(tiles, bk)
                inpack = keys_in_sorted(h, plain) & nu
                kc.append(h[nu])
                hc.append(h[inpack])
                hit |= inpack
            return ({t for t, m in zip(tiles, hit) if m},
                    int(len(np.unique(np.concatenate(kc)))) if kc else 0,
                    int(len(np.unique(np.concatenate(hc)))) if hc else 0)

        hit4, k4, kh4 = measure(tiles4, cand_banks, hash_4bpp_tiles)
        hit8, k8, kh8 = measure(tiles8, cand_pal256, hash_8bpp_tiles)
        hit_set = hit4 | hit8
        denom = len(all_nonuniform)
        cov_res = {"pack": {k: v for k, v in pack.items() if k not in ("plain_sorted", "context_sorted")},
                   "denominator_distinct_nonuniform_tiles": denom,
                   "replaced_tiles": len(hit_set),
                   "coverage_pct_tiles": 100.0 * len(hit_set) / denom if denom else 0.0,
                   "distinct_candidate_rgba_keys": k4 + k8, "candidate_keys_in_pack": kh4 + kh8,
                   "candidate_banks": len(cand_banks), "candidate_pal256": len(cand_pal256),
                   "by_class": {cls: {"distinct_nonuniform_tiles": len(per_cls[cls]["nonuniform"]),
                                      "replaced_tiles": sum(1 for t in per_cls[cls]["nonuniform"] if t in hit_set)}
                                for cls in sorted(per_cls)},
                   "note": bank_note + " Plain keys only; context/layout hits not included."}

    with open(os.path.join(out_d, "objects.tsv"), "w") as f:
        f.write("# ALttP graphics objects (ROM offsets only; rows can overlap). class\trom\trom_bytes\tformat\tdecoded_bytes\ttiles\tpalette\towner_evidence\n")
        for o in sorted(objects, key=lambda o: (o[1], o[0])):
            f.write(f"{o[0]}\t{B + o[1]:08x}\t{o[2]}\t{o[3]}\t{o[4]}\t{o[5]}\t{o[6]}\t{o[7]}\n")
    with open(os.path.join(out_d, "ranges.tsv"), "w") as f:
        for a, n, c in ranges:
            f.write(f"{B + a:08x}\t{n}\t{c}\n")
    with open(os.path.join(out_d, "labels.tsv"), "w") as f:
        for a in sorted(labels):
            f.write(f"{B + a:08x}\t{labels[a]}\n")
    with open(os.path.join(out_d, "checks.tsv"), "w") as f:
        for k, w, d in checks:
            f.write(f"{k}\t{w}\t{d}\n")
    json.dump(tally, open(os.path.join(out_d, "tally.json"), "w"), indent=2)
    if cov_res:
        json.dump(cov_res, open(os.path.join(out_d, "coverage.json"), "w"), indent=2)
    result = {"game": "The Legend of Zelda: A Link to the Past (AZLE01 USA)", "rom_sha256": sha,
              "tally_total": tally["TOTAL"], "checks": len(checks),
              "check_kinds": dict(collections.Counter(k for k, _, _ in checks)), "coverage": cov_res}
    json.dump(result, open(os.path.join(out_d, "inventory.json"), "w"), indent=2)
    print(json.dumps(result, indent=2)[:4000])


def build_candidate_banks(rom):
    """Candidate CGRAM banks, layout learned from the runtime keylogs (see NOTES.md):
    drawn colours are 15-colour ROM rows passed per-channel through the brightness LUT
    at 0822BE66 (sub_08133468, rom5.s:13082; state 1 = default brightness, state 0 =
    identity). Of the 161 distinct runtime hit hashes (alttp-301/302), all 142
    non-text rows locate as 15-colour windows under LUT1 (receipts-src/
    diag_alttp_pal6.py): 122 in the sub-palette span 083BD758..083BFB58 and 20 in
    seven dungeon/text-bank data.s objects (the extra SPANS below, file offsets).
    Rows for content the two captures never reached may still be missed. Of the
    other 19 hits, 18 are code-set text-colour pairs (white 0x7FFF / blue
    0x4C00), synthesized below; 1 row (colours 0, 0x7E6D, 0x035F) locates
    nowhere and is not generatable here.
    Colour 0 of each bank is 0: the pack hash zeroes index-0 pixels regardless."""
    def lut_at(s):
        return [struct.unpack_from("<H", rom, 0x22BE66 + s * 64 + i * 2)[0] for i in range(32)]

    def xform(c, lut):
        return lut[c & 31] | lut[(c >> 5) & 31] << 5 | lut[(c >> 10) & 31] << 10

    # File offsets. First span: the sub-palette span. Extra spans: the data.s
    # objects holding the 20 located rows outside it (gUnknown_0814C630/_0814C654
    # merged, _0814FF40, _08168144, _0816FF2E, _0817D690, _083B566C).
    SPANS = [(0x3BD758, 0x3BFB58), (0x14C630, 0x14C6B4), (0x14FF40, 0x150978),
             (0x168144, 0x168154), (0x16FF2E, 0x16FF90), (0x17D690, 0x17D6A0),
             (0x3B566C, 0x3B574C)]
    banks = set()
    for s0, s1 in SPANS:
        span = np.frombuffer(rom[s0:s1], dtype="<u2")
        for lut in (lut_at(1), lut_at(0), lut_at(2)):
            xf = [xform(int(c), lut) for c in span]
            for w in range(len(xf) - 15):
                bank = b"\x00\x00" + struct.pack("<15H", *xf[w:w + 15])
                banks.add(bank)
    for a in range(1, 16):
        for b in range(1, 16):
            if a == b:
                continue
            for ca, cb in ((0x4C00, 0x7FFF), (0x7FFF, 0x4C00)):
                bank = bytearray(32)
                struct.pack_into("<H", bank, a * 2, ca)
                struct.pack_into("<H", bank, b * 2, cb)
                banks.add(bytes(bank))
    pal256 = set()
    lut1 = lut_at(1)
    span32 = np.frombuffer(rom[0x3BD758:0x3BFB58], dtype="<u2")
    xf_all = [xform(int(c), lut1) for c in span32]
    for w in range(0, len(xf_all) - 256, 16):
        pal256.add(struct.pack("<256H", *xf_all[w:w + 256]))
    note = ("Candidate banks: every 15-colour window (stride 1 colour) of the sub-palette "
            "span 083BD758..083BFB58 and of the six extra spans holding the seven "
            "dungeon/text-bank objects with the remaining located rows (0814C630/0814C654 "
            "merged, 0814FF40, 08168144, 0816FF2E, 0817D690, "
            "083B566C), under brightness LUTs 1, 0 and 2 (sub_08133468), plus synthesized "
            "text-window banks; layout learned from runtime keylogs (142/161 sampled hit "
            "rows locate as ROM windows, 18 white/blue text rows synthesized, 1 sampled "
            "row not generatable; rows for content the captures never reached may still "
            "be missed). Upper bound per tile (any candidate bank).")
    return sorted(banks), sorted(pal256), note


if __name__ == "__main__":
    main()


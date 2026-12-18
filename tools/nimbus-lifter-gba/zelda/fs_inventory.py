#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Four Swords (AZLE01 USA) static graphics inventory + shipped-pack coverage, Marrow's way.

  fs_inventory.py ROM OUTDIR [PACK_BIN]

Independent count for the Four Swords half of the AZLE01 cart. The engine is Capcom
Flagship's, the same archive architecture as The Minish Cap: two archives
(gGlobalGfxAndPalettes 0844DD74..0854F7E8, gMapData 0854F7E8..08641608) reached through
12-byte records <u32 ctrl|offset, u32 dest, i32 size> (size<0 = BIOS LZ77, decoded length
in the low bits; top-byte low nibble = language gate, 0xD = end; 0x80 = continue) and
4-byte palette records. Table addresses are Vellum's structural pointers (radio gba #908,
~/vellum-wf/notes/zelda-inv/audit_four_swords.py) treated as hints: every one is
re-validated against our cart in this run (chain parses, LZ headers, dest ranges), and
every disagreement lands in checks.tsv. The zeldaalttp decomp (mini, d3802f5) builds a
ROM whose sha1 a272055a... equals our cart's, so its labels are address-true.

Differences from Vellum's audit script, on purpose:
- Archive bytes no record claims are NOT counted as tiles. They are classified by
  byte checks only (BIOS LZ77 decoding to whole tiles -> archive-lz-unreferenced,
  listed with 0 tile slots since no decompress call reaches them, Vellum #1120;
  zero runs -> padding) and anything else stays archive-unclassified, listed per region.
- Area tiles bind to their chain's palette set plus the FS room-common banks are NOT
  assumed: chains here carry their palette-set records the BZME way and the audit's
  whole-side unions are kept only where no finer binding exists, stated per class.
- Brightness: default brightness 1 is direct BGR555 (src/main.c:62, rom2.c:41-49 via
  Vellum #908); banks remapped through the brightness 0/2 LUTs at 08137B98/08137C58 are
  tested as extra candidates and reported separately, never merged into the headline.

Coverage and pack keys as in tmc_inventory.py / zelda_pack.py. The whole-cart byte map
and the ALttP/FS split live in azle_inventory.py; this tool emits the FS ranges for it.
"""
import collections
import hashlib
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from zelda_pack import hash_4bpp_tiles, keys_in_sorted, load_pack_keys, lz77_decompress

B = 0x08000000
GFX = 0x44DD74
GFX_END = 0x54F7E8
MAP = 0x54F7E8
MAP_END = 0x641608
PAL_TBL, PAL_COUNT = 0x429750, 42        # file offsets; pointers to 4-byte palette chains
OBJPAL_TBL, OBJPAL_COUNT = 0x146DBC, 36  # word = banks<<24 | byte offset into GFX archive
GFXCHAINS = (0x143794, 0x143DB8)         # flat 12-byte GfxGroup chains over GFX archive
MAPCHAINS = ((0x143DF8, 0x146060),)      # chain region over gMapData
MAP_PTR_TBL, MAP_PTR_COUNT = 0x146060, 352  # loader's pointer table into that region
FIXED = (0x146994, 0x146DBC)             # 8-byte FixedTypeGfx records <offset-word, size>
EXPECT_SHA256 = "f328f8f07d736288a00c80d31cc1630f3aa02aaf20efdcba73d31dae832b5d76"

checks = []


def check(kind, where, detail):
    checks.append((kind, where, detail))


def main():
    rom_p, out_d = sys.argv[1:3]
    pack_p = sys.argv[3] if len(sys.argv) > 3 else None
    os.makedirs(out_d, exist_ok=True)
    rom = open(rom_p, "rb").read()
    assert len(rom) == 8388608
    sha = hashlib.sha256(rom).hexdigest()
    if sha != EXPECT_SHA256:
        check("CART-HASH-MISMATCH", rom_p, f"sha256 {sha} != expected AZLE01 USA {EXPECT_SHA256}")

    def u32o(o):
        return struct.unpack_from("<I", rom, o)[0]

    def dec_lz(off, want_compressed=None, where=""):
        # FS record size for an LZ load is 0x80000000 | compressed size (unlike BZME's
        # decoded size): verified on chain @08143794 (magnitude 6216 = span 6214 rounded to 4).
        dec, span = lz77_decompress(rom, off)
        if dec is None:
            check("LZ-FAIL", where, f"no BIOS LZ77 stream at {B + off:08x}")
            return None, 0
        if want_compressed is not None and (span + 3) & ~3 != want_compressed:
            check("LZ-SIZE", where, f"compressed span {span} (rounded {(span + 3) & ~3}) != record size {want_compressed} at {B + off:08x}")
        return dec, span

    gfx_cov = bytearray(GFX_END - GFX)
    map_cov = bytearray(MAP_END - MAP)

    def mark(buf, off, sz):
        a, b = max(0, off), min(len(buf), off + sz)
        if a < b:
            buf[a:b] = b"\x01" * (b - a)

    objects = []
    tile_items = []   # (cls, decoded, candidate banks set, rom file offset)
    ranges = []

    def add_tiles(cls, dec, banks, addr):
        n = len(dec) // 32
        if n and len(dec) % 32:
            check("TILE-TRUNC", cls, f"{B + addr:08x} decoded {len(dec)} not whole 4bpp tiles")
        tile_items.append((cls, dec[: n * 32], banks, addr))
        return n

    # ---------- palette groups (pointer table; byte offsets into the GFX archive) ----------
    if u32o(PAL_TBL - 4) > 0x08800000 or B <= u32o(PAL_TBL - 4) < B + len(rom):
        pass  # bounds are asserted by chain parsing below, group by group
    pal_groups = {}   # gi -> (pram1024, touched banks)
    bg_banks_all, obj_banks_all = set(), set()
    for gi in range(PAL_COUNT):
        ptr = u32o(PAL_TBL + gi * 4)
        if not ptr:
            continue
        cur = ptr - B
        pram = bytearray(1024)
        touched = []
        for _ in range(16):
            boff, dst, cf = struct.unpack_from("<HBB", rom, cur)
            npal = 16 if (cf & 0xF) == 0 else (cf & 0xF)
            if GFX + boff + npal * 32 > GFX_END or dst + npal > 32:
                check("PALGROUP-RANGE", f"group {gi}", f"offset {boff:#x} +{npal} banks to dest {dst} out of range")
                break
            mark(gfx_cov, boff, npal * 32)
            pram[dst * 32:(dst + npal) * 32] = rom[GFX + boff:GFX + boff + npal * 32]
            touched.extend(range(dst, dst + npal))
            objects.append(("palette-group-load", GFX + boff, npal * 32, "BGR555", npal * 32, 0,
                            f"banks {dst}..{dst + npal - 1}", f"PaletteGroup[{gi}] table @{B + PAL_TBL:08x}"))
            ranges.append((GFX + boff, npal * 32, "fs-palette"))
            cur += 4
            if not (cf & 0x80):
                break
        else:
            check("PALGROUP-LONG", f"group {gi}", "chain over 16 records")
        pal_groups[gi] = (bytes(pram), sorted(set(touched)))
        for k in set(touched):
            (bg_banks_all if k < 16 else obj_banks_all).add(bytes(pram[k * 32:(k + 1) * 32]))

    objpal_banks = set()
    for oi in range(OBJPAL_COUNT):
        w = u32o(OBJPAL_TBL + oi * 4)
        npal = (w >> 24) & 0xF or 16
        boff = w & 0xFFFFFF
        if GFX + boff + npal * 32 > GFX_END:
            check("OBJPAL-RANGE", f"ObjPalette[{oi}]", f"offset {boff:#x} +{npal} banks past archive")
            continue
        mark(gfx_cov, boff, npal * 32)
        for k in range(npal):
            objpal_banks.add(rom[GFX + boff + k * 32: GFX + boff + (k + 1) * 32])
        objects.append(("obj-palette", GFX + boff, npal * 32, "BGR555", npal * 32, 0,
                        f"{npal} banks", f"ObjPalettes[{oi}] table @{B + OBJPAL_TBL:08x}"))
        ranges.append((GFX + boff, npal * 32, "fs-palette"))
    obj_banks_all |= objpal_banks

    # palette archive head: every 32-byte bank in 0..0x4960 is a bank object (ids sequential here)
    pal_bank_total = 0
    pal_banks_distinct = set()
    for poff in range(0, 0x4900, 32):
        b32 = rom[GFX + poff:GFX + poff + 32]
        pal_bank_total += 1
        pal_banks_distinct.add(b32)
        if not all(gfx_cov[poff:poff + 32]):
            mark(gfx_cov, poff, 32)
            objects.append(("palette-bank", GFX + poff, 32, "BGR555", 32, 0, "16 colours",
                            f"archive palette bank +0x{poff:04x} (no group loads it)"))
            ranges.append((GFX + poff, 32, "fs-palette"))
    mark(gfx_cov, 0x2820, 512)  # direct literal palette (fs_loader_sites / Vellum #908)
    for k in range(16):
        bg_banks_all.add(rom[GFX + 0x2820 + k * 32: GFX + 0x2820 + (k + 1) * 32])
    # inline text-colour glyph remap LUTs 08137D9C..08137E5C (6 x 32B nibble-remap
    # tables for the font blitter sub_0800F0A0, indexed by the 08427474 pointer table;
    # not Link tunic palettes as first labelled - Marrow/Vellum gba #1112/#1114)
    for addr in range(0x137D9C, 0x137E5C, 32):
        b32 = rom[addr:addr + 32]
        pal_bank_total += 1
        pal_banks_distinct.add(b32)
        obj_banks_all.add(b32)
        objects.append(("obj-palette-inline", addr, 32, "BGR555", 32, 0, "1 bank",
                        "text-colour glyph remap LUT (08427474 table -> sub_0800F0A0)"))
        ranges.append((addr, 32, "fs-palette-inline"))

    # ---------- 12-byte record chains (shared walker for both archives) ----------
    def dest_class(dest):
        # Charblocks run to 0x0600D000 (charbase 3 = 0600C000, e.g. BG0 HUD
        # bgcnt 0x1F0C); every real screenblock load is >= 0x0600D000 (Vellum #1122).
        if 0x06000000 <= dest < 0x0600D000:
            return "bg-tiles"
        if 0x0600D000 <= dest < 0x06010000:
            return "bg-tilemap"
        if 0x06010000 <= dest < 0x06018000:
            return "obj-tiles"
        if 0x02000000 <= dest < 0x02040000 or 0x03000000 <= dest < 0x03008000:
            return "ewram-data"
        return "other-dest"

    seen_items = set()
    tilemap_count = 0

    def walk_records(lo, hi, base, cov, archive, pal_bind):
        """Flat chain range: records tile [lo,hi) back to back; a dest==size==0 record is a
        palette-set for the chain it ends (BZME LoadMapData semantics). pal_bind='gfx' binds
        tile records to whole-side unions; 'map' binds to the chain palette set (+union when
        the chain carries none). Returns the end offset reached."""
        nonlocal tilemap_count
        starts = lo if isinstance(lo, (list, tuple)) else None
        cur = starts[0] if starts else lo
        start_iter = iter(starts[1:]) if starts else None
        while cur + 12 <= hi:
            chain = []
            pal_grp = None
            start = cur
            if starts:  # a pointed-to start must look like a record, else it is another struct
                u0, dest, sz = struct.unpack_from("<IIi", rom, cur)
                sane = (u0 & 0xFFFFFF) < len(cov) and (dest == 0 or dest_class(dest) != "other-dest")
                if not sane:
                    check("CHAIN-START", archive, f"@{B + start:08x} first word {u0:08x} dest {dest:08x} is not a record; skipped")
                    nxt = next(start_iter, None)
                    if nxt is None:
                        break
                    cur = nxt
                    continue
            while cur + 12 <= hi:
                u0, dest, sz = struct.unpack_from("<IIi", rom, cur)
                cur += 12
                if dest == 0 and sz == 0 and ((u0 >> 24) & 0xF) != 0xD:
                    pal_grp = u0 & 0x7FFFFFFF
                    if not (u0 & 0x80000000):
                        break
                    continue
                if ((u0 >> 24) & 0xF) == 0xD:
                    chain = None if not chain else chain
                    break
                chain.append((u0, dest, sz))
                if not (u0 & 0x80000000):
                    break
            if chain is None:
                if starts:
                    nxt = next(start_iter, None)
                    if nxt is None:
                        break
                    cur = nxt
                continue
            for u0, dest, sz in chain:
                off = u0 & 0xFFFFFF
                src = base + off
                if src >= base + len(cov):
                    check("RECORD-RANGE", archive, f"offset {off:#x} past archive (chain @{B + start:08x})")
                    continue
                cls = dest_class(dest)
                # Two EWRAM records are BG0 screen maps (dest 0202D910 = gBG0Buffer),
                # not the OBJ tiles other gfx EWRAM LZ loads DMA on to OBJ VRAM
                # (Vellum gba #1120: 084ECC98 GfxGroup 5 file_select.s sub_0800FD28,
                # 08541F68 GfxGroup 9 game_select.s - same stream as its ->0600E000 copy).
                ewram_map = src in (0x4ECC98, 0x541F68) and cls == "ewram-data"
                if sz < 0:
                    dec, span = dec_lz(src, (sz & 0x7FFFFFFF) or None, f"{archive} chain @{B + start:08x}")
                    if dec is None:
                        continue
                    csz, fmt = (span + 3) & ~3, "LZ77"
                elif sz == 0:
                    continue
                else:
                    dec, csz, fmt = rom[src:src + sz], sz, "raw"
                mark(cov, off, csz)
                ranges.append((src, csz, f"fs-{archive}-{cls}"))
                if (src, len(dec), cls) in seen_items:
                    continue
                seen_items.add((src, len(dec), cls))
                tiles = 0
                is_tiles = (cls in ("bg-tiles", "obj-tiles") or (cls == "ewram-data" and archive == "gfx" and fmt == "LZ77")) and not ewram_map
                if is_tiles and len(dec) % 32 == 0:
                    if pal_bind == "map" and pal_grp in pal_groups:
                        pram, touched = pal_groups[pal_grp]
                        banks = {pram[k * 32:(k + 1) * 32] for k in touched if k < 16} or bg_banks_all
                        note = f"palette set {pal_grp} of chain @{B + start:08x}"
                    else:
                        banks = bg_banks_all if cls == "bg-tiles" else obj_banks_all if cls == "obj-tiles" else (bg_banks_all | obj_banks_all)
                        note = "all BG banks (upper bound)" if cls == "bg-tiles" else "all OBJ banks (upper bound)" if cls == "obj-tiles" else "all BG+OBJ banks (upper bound)"
                    tiles = add_tiles(f"{archive}-{cls}", dec, banks, src)
                elif cls == "ewram-data" and dest < 0x06000000:
                    note = "-"
                else:
                    note = "-"
                if cls in ("bg-tilemap", "other-dest") or (cls == "ewram-data" and dest < 0x06000000):
                    tilemap_count += 1 if cls == "bg-tilemap" else 0
                objects.append((f"{archive}-ewram-tilemap" if ewram_map else f"{archive}-{cls}", src, csz, fmt, len(dec), tiles,
                                note if tiles else "-",
                                f"chain @{B + start:08x} +0x{off:06x} ->{dest:08x} ctrl {(u0 >> 24) & 0xF:#x}"
                                + ("; BG0 screen map to gBG0Buffer, not tiles" if ewram_map else "")))
            if starts:
                nxt = next(start_iter, None)
                if nxt is None:
                    break
                cur = nxt
        return cur

    end_gfx_chains = walk_records(GFXCHAINS[0], GFXCHAINS[1], GFX, gfx_cov, "gfx", "gfx")
    ranges.append((GFXCHAINS[0], GFXCHAINS[1] - GFXCHAINS[0], "fs-gfxgroup-chains"))
    ranges.append((PAL_TBL, PAL_COUNT * 4, "fs-palette-group-table"))

    # FixedTypeGfx OBJ sheets (8-byte records; size>0 raw)
    seen_ft = set()
    for cur in range(FIXED[0], FIXED[1], 8):
        w0, w1 = struct.unpack_from("<Ii", rom, cur)
        off = w0 & 0xFFFFFF
        if w1 > 0 and (off, w1) not in seen_ft:
            seen_ft.add((off, w1))
            mark(gfx_cov, off, w1)
            raw = rom[GFX + off:GFX + off + w1]
            tiles = add_tiles("fixed-obj-tiles", raw, obj_banks_all, GFX + off)
            objects.append(("fixed-obj-tiles", GFX + off, w1, "raw 4bpp", w1, tiles,
                            "all OBJ banks (upper bound)", f"FixedTypeGfx record @{B + cur:08x}"))
            ranges.append((GFX + off, w1, "fs-fixed-obj-tiles"))
    ranges.append((FIXED[0], FIXED[1] - FIXED[0], "fs-fixedtype-table"))
    ranges.append((OBJPAL_TBL, OBJPAL_COUNT * 4, "fs-objpalette-table"))

    # Dynamic sprite sheets + direct sheets (loader refs in Vellum #908; extents re-checked:
    # each is a raw 4bpp run bounded by the next loader-named offset or archive structure)
    for off_, end_, note in ((0x004960, 0x01D780, "DynamicSpriteSheet[0] (loader 080034E8)"),
                             (0x01D780, 0x0306E0, "DynamicSpriteSheet[1] (loader 080034E8)"),
                             (0x0306E0, 0x041B20, "DynamicSpriteSheet[2] (loader 080034E8)"),
                             (0x044B20, 0x046B20, "DynamicSpriteSheet[3] (loader 080034E8)")):
        sz = end_ - off_
        mark(gfx_cov, off_, sz)
        tiles = add_tiles("dyn-obj-tiles", rom[GFX + off_:GFX + end_], obj_banks_all, GFX + off_)
        objects.append(("dyn-obj-tiles", GFX + off_, sz, "raw 4bpp", sz, tiles,
                        "all OBJ banks (upper bound)", note))
        ranges.append((GFX + off_, sz, "fs-dyn-obj-tiles"))
    for off_, sz, cls, banks, note in (
            (0x041B20, 512, "obj-tiles", obj_banks_all, "Direct OBJ tiles ->06010200"),
            (0x042120, 1024, "obj-tiles", obj_banks_all, "Object 4 pad OBJ tiles ->06010000+slot (game_select.s sub_0804E198; Marrow #1119)"),
            (0x043320, 2048, "bg-tiles", bg_banks_all, "HUD number digits ->0600CB00 (file_select.s sub_0802C9B8; Marrow #1119)"),
            (0x044520, 1536, "bg-anim-tiles", bg_banks_all, "Animated BG tiles ->06004240"),
            (0x08C114, 15360, "obj-tiles", obj_banks_all, "Contiguous OBJ sheet block +0x8C114..+0x8FD14"),
            (0x0AE6FC, 1024, "bg-tiles", bg_banks_all, "Message-window frame BG ->0600D200 (rom_0800D4F0.s; Marrow #1119)"),
            (0x0AEAFC, 96, "bg-tiles", bg_banks_all, "Message-window frame BG ->0600CCE0 (rom_0800D4F0.s; Marrow #1119)"),
            (0x0AEB5C, 512, "bg-tiles", bg_banks_all, "Message-window frame BG ->0600CC60 (rom_0800D4F0.s; Marrow #1119)")):
        mark(gfx_cov, off_, sz)
        tiles = add_tiles(cls, rom[GFX + off_:GFX + off_ + sz], banks, GFX + off_)
        objects.append((cls, GFX + off_, sz, "raw 4bpp", sz, tiles,
                        "all OBJ banks (upper bound)" if "obj" in cls else "all BG banks (upper bound)", note))
        ranges.append((GFX + off_, sz, f"fs-{cls}"))
    # Font glyph sheets (08427460 struct offsets): proportional glyphs whose nibbles
    # are remapped (0xF markers stripped) and bit-shifted into VRAM by the blitter
    # sub_0800EE50/sub_0800F0A0 (rom_0800D4F0.s:2447,2787) - raw 32-byte slices never
    # enter VRAM, so 0 ROM tile slots, font-data like BZME01 (Vellum gba #1114).
    for off_, sz in ((0x0AED5C, 0x4000), (0x0B2D5C, 0x4000), (0x0B6D5C, 0x8000), (0x0BED5C, 0x4000)):
        mark(gfx_cov, off_, sz)
        objects.append(("font-data", GFX + off_, sz, "packed glyphs", sz, 0, "-",
                        "font glyph sheet (08427460 struct; blitter sub_0800EE50/sub_0800F0A0, LUTs at 08137D9C)"))
        ranges.append((GFX + off_, sz, "fs-font-data"))
    for off_, cls, banks, note in (
            (0x0A4890, "bg-tiles", bg_banks_all, "Direct LZ77 BG"),
            (0x0EB8CC, "obj-tiles", obj_banks_all, "Object 98 state 9 OBJ LZ77 ->06012C00 (game_select.s; Marrow #1119)")):
        dec, span = dec_lz(GFX + off_, None, note)
        if dec:
            csz = (span + 3) & ~3
            mark(gfx_cov, off_, csz)
            tiles = add_tiles(cls, dec, banks, GFX + off_)
            objects.append((cls, GFX + off_, csz, "LZ77", len(dec), tiles,
                            "all OBJ banks (upper bound)" if "obj" in cls else "all BG banks (upper bound)", note))
            ranges.append((GFX + off_, csz, f"fs-{cls}"))
    # language tilemaps (dest screenblocks; loader sites 084275FC / 08137F64)
    for off_ in sorted({0x0A479C, 0x0A4980, 0x0A4A1C, 0x0A4AB8, 0x0A4BFC, 0x0A4C98, 0x0ADD34, 0x0AE2FC, 0x0AE4FC}):
        dec, span = dec_lz(GFX + off_, None, "language tilemap")
        if dec:
            csz = (span + 3) & ~3
            mark(gfx_cov, off_, csz)
            tilemap_count += 1
            objects.append(("lz-tilemap", GFX + off_, csz, "LZ77 tilemap", len(dec), 0, "-",
                            f"language screen tilemap +0x{off_:06x}"))
            ranges.append((GFX + off_, csz, "fs-lz-tilemap"))

    # ---------- gMapData chains + frame object lists ----------
    # The chains live at 08143DF8..08146060; the loader indexes them through the
    # 352-entry pointer table at 08146060 (08146090+ in Vellum's list is inside it).
    map_starts = sorted({u32o(MAP_PTR_TBL + i * 4) - B for i in range(MAP_PTR_COUNT)})
    outside = [s for s in map_starts if not (MAPCHAINS[0][0] <= s < MAPCHAINS[0][1])]
    if outside:
        check("MAP-PTR-RANGE", "gMapData chains",
              f"{len(outside)} pointer-table entries land at {B + outside[0]:08x}.. in the u16 array before the chain region (metatile data, not records)")
    # Chains tile the region back to back (verified: a flat walk ends exactly at the
    # region end with no desync); the pointer table above is the loader's index into it.
    end_map = walk_records(MAPCHAINS[0][0], MAPCHAINS[0][1], MAP, map_cov, "map", "map")
    if end_map != MAPCHAINS[0][1]:
        check("MAP-CHAIN-TILING", "gMapData chains", f"flat walk ended at {B + end_map:08x}, region ends {B + MAPCHAINS[0][1]:08x}")
    ranges.append((MAPCHAINS[0][0], MAPCHAINS[0][1] - MAPCHAINS[0][0], "fs-map-chains"))
    ranges.append((MAP_PTR_TBL, MAP_PTR_COUNT * 4, "fs-map-chain-table"))
    # GfxGroup pointer table exists too (084297F8, 25 groups into the flat range): evidence
    gfx_ptrs = [u32o(0x4297F8 + i * 4) for i in range(25)]
    if not all(B + GFXCHAINS[0] <= p < B + GFXCHAINS[1] for p in gfx_ptrs):
        check("GFX-PTR-RANGE", "GfxGroups", "a pointer-table entry lands outside the flat chain range")
    ranges.append((0x4297F8, 25 * 4, "fs-gfxgroup-table"))
    for off_ in (0x000670, 0x000790):  # two BG3 tilemaps no chain names (Vellum #908)
        dec, span = dec_lz(MAP + off_, None, "BG3 tilemap")  # decoded 2048 checked below
        if dec and len(dec) != 2048:
            check("BG3-SIZE", "gMapData", f"+0x{off_:06x} decoded {len(dec)} != 2048")
        if dec:
            csz = (span + 3) & ~3
            mark(map_cov, off_, csz)
            tilemap_count += 1
            objects.append(("map-bg-tilemap", MAP + off_, csz, "LZ77 tilemap", len(dec), 0, "-",
                            f"BG3 tilemap +0x{off_:06x} in gMapData"))
            ranges.append((MAP + off_, csz, "fs-map-bg-tilemap"))
    fobj = MAP_END - MAP - 0x0DFD44
    mark(map_cov, 0x0DFD44, fobj)
    objects.append(("frame-obj-lists", MAP + 0x0DFD44, fobj, "OAM piece lists", fobj, 0, "-",
                    "gFrameObjLists tail of gMapData (ref 08000F98)"))
    ranges.append((MAP + 0x0DFD44, fobj, "fs-frame-obj-lists"))

    # Archive-end sheet: the last 32 KiB of the GFX archive is one raw 4bpp sheet
    # (1024 tiles); a 4-entry loader struct at 081382AC names its first 384-byte parts
    # (+0xF9A74, +0x180 stride). Counted as tiles on that evidence + whole-tile size.
    sheet_off, sheet_sz = 0x0F9A74, GFX_END - GFX - 0x0F9A74
    mark(gfx_cov, sheet_off, sheet_sz)
    tiles = add_tiles("archive-end-sheet-tiles", rom[GFX + sheet_off:GFX_END], bg_banks_all | obj_banks_all, GFX + sheet_off)
    objects.append(("archive-end-sheet-tiles", GFX + sheet_off, sheet_sz, "raw 4bpp", sheet_sz, tiles,
                    "all BG+OBJ banks (upper bound)", "BG animation graphics sheet (table 08138BB4; loader struct @081382AC names +0xF9A74 in 384-byte parts; sheet runs to archive end)"))
    ranges.append((GFX + sheet_off, sheet_sz, "fs-archive-end-sheet"))
    ranges.append((0x1382AC, 32, "fs-sheet-loader-struct"))

    # ---------- archive leftovers: byte checks only, never auto-classed as tiles ----------
    for base, cov, archive, banks in ((GFX, gfx_cov, "gfx", bg_banks_all | obj_banks_all),
                                      (MAP, map_cov, "map", bg_banks_all)):
        i = 0
        while i < len(cov):
            if cov[i]:
                i += 1
                continue
            if rom[base + i] == 0x10:
                dec, span = lz77_decompress(rom, base + i)
                if dec and 32 <= len(dec) <= 0x10000 and len(dec) % 32 == 0:
                    csz = (span + 3) & ~3
                    mark(cov, i, csz)
                    # No decompress call reaches these blobs (checked: no chain record,
                    # pointer or archive offset names them) - listed, not counted as
                    # graphics (Marrow's method, Vellum gba #1120 ruling (b)).
                    objects.append((f"{archive}-lz-unreferenced", base + i, csz, "LZ77", len(dec), 0,
                                    "-",
                                    "byte check: BIOS LZ77 to whole 4bpp tiles; no loader record or decompress call reaches it"))
                    ranges.append((base + i, csz, f"fs-{archive}-lz-unreferenced"))
                    i += csz
                    continue
            j = i
            while j < len(cov) and not cov[j]:
                j += 1
            raw = rom[base + i:base + j]
            mark(cov, i, j - i)
            if set(raw) <= {0} or set(raw) <= {0xFF}:
                objects.append(("padding", base + i, j - i, "pad", j - i, 0, "-", f"uniform run in {archive} archive"))
                ranges.append((base + i, j - i, "padding"))
            else:
                objects.append((f"{archive}-unclassified", base + i, j - i, "unclassified", j - i, 0, "-",
                                f"archive bytes no loader record claims and byte checks do not prove tiles ({archive} +0x{i:06x})"))
                ranges.append((base + i, j - i, f"fs-{archive}-unclassified"))
                check("ARCHIVE-UNCLASSIFIED", archive, f"+0x{i:06x} {j - i} bytes")
            i = j

    # ---------- tally + coverage (same measures as tmc_inventory) ----------
    def uniform(t):
        lo = t[0] & 15
        return all((b & 15) == lo and (b >> 4) == lo for b in t)

    per_cls = collections.defaultdict(lambda: {"slots": 0, "distinct": set(), "nonuniform": set()})
    cand = collections.defaultdict(set)
    total_slots = 0
    for cls, dec, banks, addr in tile_items:
        for i in range(0, len(dec), 32):
            t = dec[i:i + 32]
            total_slots += 1
            per_cls[cls]["slots"] += 1
            per_cls[cls]["distinct"].add(t)
            if not uniform(t):
                per_cls[cls]["nonuniform"].add(t)
                cand[t].update(banks)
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
                      "palettes": 0, "tilemaps": int(obj_count.get(cls, 0)) if "tilemap" in cls else 0}
    all_distinct = set().union(*[c["distinct"] for c in per_cls.values()]) if per_cls else set()
    tally["TOTAL"] = {"objects": len(objects), "tiles": total_slots,
                      "distinct_tiles_all_classes": len(all_distinct),
                      "distinct_nonuniform_tiles": len(cand),
                      "distinct_uniform_tiles": len(all_distinct) - len(cand),
                      "palettes": pal_bank_total, "distinct_palette_banks": len(pal_banks_distinct),
                      "tilemaps": tilemap_count,
                      "gfx_archive_bytes": GFX_END - GFX, "map_archive_bytes": MAP_END - MAP}

    cov_res = None
    if pack_p:
        pack = load_pack_keys(pack_p)
        plain = pack["plain_sorted"]
        tiles = sorted(cand)
        idx = {t: i for i, t in enumerate(tiles)}

        def measure(bank_map):
            hit = np.zeros(len(tiles), dtype=bool)
            by_bank = collections.defaultdict(list)
            for t in tiles:
                for bk in bank_map(t):
                    by_bank[bk].append(t)
            kc, hc = [], []
            for bk, ts in by_bank.items():
                h, nu = hash_4bpp_tiles(ts, bk)
                inpack = keys_in_sorted(h, plain) & nu
                kc.append(h[nu])
                hc.append(h[inpack])
                for t, m in zip(ts, inpack):
                    if m:
                        hit[idx[t]] = True
            return hit, (int(len(np.unique(np.concatenate(kc)))) if kc else 0,
                         int(len(np.unique(np.concatenate(hc)))) if hc else 0)

        hit, (nkeys, nkhits) = measure(lambda t: cand[t])
        # brightness 0/2 LUT variants of every candidate bank, separately (Vellum #908)
        lut_lo = [struct.unpack_from("<H", rom, 0x137B98 + i * 2)[0] for i in range(96)]
        lut_hi = [struct.unpack_from("<H", rom, 0x137C58 + i * 2)[0] for i in range(96)]

        def remap(bank, lut):
            # LUT entries are pre-shifted per channel (checked: entries 32.. are <<5, 64.. <<10)
            out = bytearray(32)
            for i in range(16):
                c = struct.unpack_from("<H", bank, i * 2)[0]
                v = lut[c & 31] | lut[32 + ((c >> 5) & 31)] | lut[64 + ((c >> 10) & 31)]
                struct.pack_into("<H", out, i * 2, v & 0x7FFF)
            return bytes(out)

        hit_lut, _ = measure(lambda t: {remap(b, lut_lo) for b in cand[t]} | {remap(b, lut_hi) for b in cand[t]})
        hit_set = {t for t, m in zip(tiles, hit) if m}
        lut_extra = {t for t, m in zip(tiles, hit_lut) if m} - hit_set
        denom = len(cand)
        per_cls_cov = {cls: {"distinct_nonuniform_tiles": len(per_cls[cls]["nonuniform"]),
                             "replaced_tiles": sum(1 for t in per_cls[cls]["nonuniform"] if t in hit_set)}
                       for cls in sorted(per_cls)}
        cov_res = {"pack": {k: v for k, v in pack.items() if k not in ("plain_sorted", "context_sorted")},
                   "denominator_distinct_nonuniform_tiles": denom,
                   "replaced_tiles": len(hit_set),
                   "coverage_pct_tiles": 100.0 * len(hit_set) / denom if denom else 0.0,
                   "distinct_bound_rgba_keys": nkeys, "bound_rgba_keys_in_pack": nkhits,
                   "coverage_pct_bound_keys": 100.0 * nkhits / nkeys if nkeys else 0.0,
                   "brightness_lut_extra_tiles": len(lut_extra),
                   "by_class": per_cls_cov,
                   "note": "plain keys only; whole-side bank unions where no chain binding (upper bound); brightness-LUT hits counted separately; context/layout hits not included"}

    with open(os.path.join(out_d, "objects.tsv"), "w") as f:
        f.write("# Four Swords graphics objects (ROM offsets only; rows can overlap). class\trom\trom_bytes\tformat\tdecoded_bytes\ttiles\tpalette\towner_evidence\n")
        for o in sorted(objects, key=lambda o: (o[1], o[0])):
            f.write(f"{o[0]}\t{B + o[1]:08x}\t{o[2]}\t{o[3]}\t{o[4]}\t{o[5]}\t{o[6]}\t{o[7]}\n")
    with open(os.path.join(out_d, "ranges.tsv"), "w") as f:
        for a, n, c in ranges:
            f.write(f"{B + a:08x}\t{n}\t{c}\n")
    with open(os.path.join(out_d, "checks.tsv"), "w") as f:
        for k, w, d in checks:
            f.write(f"{k}\t{w}\t{d}\n")
    json.dump(tally, open(os.path.join(out_d, "tally.json"), "w"), indent=2)
    if cov_res:
        json.dump(cov_res, open(os.path.join(out_d, "coverage.json"), "w"), indent=2)
    result = {"game": "The Legend of Zelda: Four Swords (AZLE01 USA)", "rom_sha256": sha,
              "tally_total": tally["TOTAL"], "checks": len(checks),
              "check_kinds": dict(collections.Counter(k for k, _, _ in checks)), "coverage": cov_res}
    json.dump(result, open(os.path.join(out_d, "inventory.json"), "w"), indent=2)
    print(json.dumps(result, indent=2)[:4000])


if __name__ == "__main__":
    main()


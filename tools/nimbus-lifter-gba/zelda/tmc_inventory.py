#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""BZME01 (The Minish Cap, USA) static graphics inventory + shipped-pack coverage, Marrow's way.

  tmc_inventory.py ROM MANIFEST_DIR DECOMP_S_DIR OUTDIR [PACK_BIN]

Method (Taiketsu standard, owner #663; Marrow form #685/#716): follow the game's own loaders
to its tables, decode every entry from the cartridge, give every graphic one objects.tsv row,
tally distinct tiles per class, and emit ranges.tsv so agb_rom_inventory.py can give every
ROM byte a disposition with the leftovers listed.

Loaders and tables (each checked against our cart's bytes in this run; hints are the tmc
decomp at beaf1ade, whose tmc.sha1 b4bd50e4... equals our cart's sha1):
- LoadPaletteGroup / LoadGfxGroup: tmc src/common.c:226-323. PaletteGroup records are
  <u16 paletteId, u8 destBank, u8 count|0x80-continue>, palettes are 32-byte banks at
  gGlobalGfxAndPalettes + paletteId*32. GfxItem records are <u32 ctrl|offset, u32 dest,
  i32 size>; size<0 is BIOS LZ77 (decoded length in the low bits), size>=0 is a raw DMA;
  ctrl low nibble 0x7 = always, 0xD = end record, 0xE/0xF/other = language gates; the
  0x80 bit of the top byte is the continue bit. Sources are gGlobalGfxAndPalettes + offset.
- Pointer tables in our ROM (found by scanning for runs of pointers whose chains parse by
  the loader rules above, then asserted here): gPaletteGroups 208 entries at 0x080FF850
  ([0] is a NULL word, groups 1..207; the table ends exactly where the first GfxGroup
  chain begins, 0x080FFB90; decomp data/gfx/palette_groups.s gPaletteGroups:: has 208
  .4byte rows, Marrow gba #1001); gGfxGroups 133 entries at 0x08100AA8 ([0] NULL, groups
  1..132, followed by Thumb function pointers; data/gfx/gfx_groups.s likewise).
- Area tilesets: data/map/tileset_headers.s and tile_headers.s hold chains of the same
  12-byte records over gMapData (0x08324AE4, map_data.s:8), ending in a palette-set record
  (dest=0, size=0, u0 = palette group id). Chain starts are the labels' @ addresses in the
  .s files; every record is re-validated against the ROM (LZ77 decodes to the stated size).
- The two archives' contents are enumerated by the decomp asset manifests (gfx/map/assets
  jsons, the USA start/size/type list). Every entry is verified: sorting, overlap, contiguity
  inside its archive, and for .lz entries the BIOS stream span. A hint that disagrees with
  the cart is recorded in checks.tsv, never silently counted.
- LoadPalettes (common.c:244-256) DMA-copies BGR555 banks unchanged into the palette buffer,
  so pack keys use the raw ROM banks (no brightness LUT in this game).

Coverage (owner #599/#603, Vellum #832): denominator = distinct non-uniform tiles of the
whole static inventory (blank/uniform listed apart); a tile counts as HD-replaced only when
its hash under a palette bank its own loader binds is in the shipped pack's plain index
(zelda_pack.py). Area tiles bind to their chain's palette group; global BG/OBJ tiles bind to
every bank any palette group loads to that side (an upper bound, stated as such). The
stricter distinct (tile, bound-bank) RGBA-key count and its hit rate are reported alongside.
Context-key (layout-resolved) hits are a separate render pass and are NOT in these numbers.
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
GMAPDATA = 0x324AE4          # 0x08324AE4
GGLOBAL = 0x5A2E80           # 0x085A2E80, first gfx.json palette entry
PAL_TBL, PAL_COUNT = 0x080FF850, 208   # [0]=NULL dummy, groups 1..207 (Marrow #1001)
GFX_TBL, GFX_COUNT = 0x08100AA8, 133   # [0]=NULL dummy, groups 1..132
FIXED_TBL, FIXED_COUNT = 0x08132B30, 525  # gFixedTypeGfxData (vram.c:156-210): [0]=0 dummy,
                             # then fixedTypeGfx_1..525: low 24 bits archive offset with bit 0
                             # as the LZ77 flag (entry 214), bits 24-30 = 512-byte slot count.
                             # The table ends where gUnk_08133368 (objPalettes.c) begins.
OBJPAL_TBL = 0x08133368      # gUnk_08133368: u32 per OBJ palette id >= 0x16 (color.c:250):
                             # low 24 bits archive offset, bits 24-27 palette-bank count
ROOM_PAL_GROUPS = (11, 12)   # LoadGfxGroups, gameUtils.c:800-812: loaded for every room
# GfxGroups whose only loaders show their char-0 tiles on a 256-colour (8bpp) BG, so
# their tiles key as 64-byte tiles despite the gfx.json ".4bpp" asset names (Marrow
# gba #1042, extended to the staff roll on the same evidence; Tally re-verified):
# 39-42 portal cutscene (enterPortalSubtask.c:178 bg1 0x9e83, table :107),
# 58-63 intro story panels (cutscene.c:243 bg2 0x1dc1, load index+0x3a :261),
# 64-72 staff-roll pictures (staffroll.c:113 bg2 0x1dc3, table gUnk_08127CEC).
# Every other LoadGfxGroup site and table was checked: none loads these groups.
GFX8_GROUPS = frozenset(range(39, 43)) | frozenset(range(58, 73))
# Single 8bpp streams inside otherwise-4bpp groups (Vellum's exhaustive BGCNT scan,
# gba #1045, re-verified): group 22's two rolling-barrel streams (manager loads it
# alone, rollingBarrelManager.c:266, bg2 0xBC82 affine + bg1 0x5E86 text, both
# 256-colour :270-271) and group 2's title sword stream (ctrl 0xF loads only for
# language != 0, common.c case 0xF, where title.c:245 sets bg2 CHARBASE(2) |
# BGCNT_256COLOR affine; the group-2 stream to 06000000 stays 4bpp). Keyed by
# (group, ROM file offset of the stream).
GFX8_STREAMS = frozenset({(22, 0x5D1180), (22, 0x5D6400), (2, 0x8D2360)})
EXPECT_SHA256 = "bedc74df62755f705398273de8ed3bc59be610cf55760d0b9aa277f1f5035e73"

checks = []


def check(kind, where, detail):
    checks.append((kind, where, detail))


def main():
    rom_p, man_d, s_d, out_d = sys.argv[1:5]
    pack_p = sys.argv[5] if len(sys.argv) > 5 else None
    os.makedirs(out_d, exist_ok=True)
    rom = open(rom_p, "rb").read()
    assert len(rom) == 16777216
    sha = hashlib.sha256(rom).hexdigest()
    if sha != EXPECT_SHA256:
        check("CART-HASH-MISMATCH", rom_p, f"sha256 {sha} != expected BZME01 USA {EXPECT_SHA256}")

    def u32(a):
        return struct.unpack_from("<I", rom, a - B)[0]

    def dec_lz(off, want=None, where=""):
        dec, span = lz77_decompress(rom, off)
        if dec is None:
            check("LZ-FAIL", where, f"no BIOS LZ77 stream at {B + off:08x}")
            return None, 0
        if want is not None and len(dec) != want:
            check("LZ-SIZE", where, f"decoded {len(dec)} != record size {want} at {B + off:08x}")
        return dec, span

    # ---------- manifests (hints; verified entry by entry) ----------
    mans = {}
    for name in ("tmc_gfx", "tmc_map", "tmc_assets"):
        raw = [e for e in json.load(open(os.path.join(man_d, name + ".json"))) if "path" in e]
        # USA list: an entry applies when it has a plain 'start' and either no 'variants'
        # list or 'USA' in it (per-region-starts entries are other regions outright).
        mans[name] = [e for e in raw if "start" in e and ("variants" not in e or "USA" in e["variants"])]
        if len(raw) != len(mans[name]):
            check("MANIFEST-NONUSA", name, f"{len(raw) - len(mans[name])} entries are other-region variants; excluded")
    for name, base in (("tmc_gfx", GGLOBAL), ("tmc_map", GMAPDATA)):
        es = sorted(mans[name], key=lambda e: e["start"])
        cur = base
        for e in es:
            if e["start"] != cur:
                check("MANIFEST-GAP", name, f"{e['path']} starts {e['start']} expected {cur} (gap/overlap {e['start'] - cur})")
                cur = e["start"]
            cur += e["size"]
            if e["path"].endswith(".lz"):
                dec, span = lz77_decompress(rom, e["start"])
                if dec is None:
                    check("MANIFEST-LZ", name, f"{e['path']} not an LZ77 stream at {B + e['start']:08x}")
                elif not (span <= e["size"] < span + 4):
                    check("MANIFEST-LZSPAN", name, f"{e['path']} size {e['size']} vs stream span {span}")
        mans[name + "_end"] = cur
    by_start = {}
    for name in ("tmc_gfx", "tmc_map", "tmc_assets"):
        for e in mans[name]:
            by_start[e["start"]] = (name, e)

    # ---------- palette groups (ROM table; loader semantics src/common.c:226) ----------
    pal_group_banks = []   # per group: (bg bank byte tuple list in dest order, obj list)
    bg_banks_all, obj_banks_all = set(), set()
    pal_spans = []
    assert u32(PAL_TBL) == 0 and u32(GFX_TBL) == 0, "group tables start with a NULL dummy"
    first_gfx_chain = u32(GFX_TBL + 4)
    assert PAL_TBL + PAL_COUNT * 4 == first_gfx_chain, "palette-group table end check"
    for gi in range(PAL_COUNT):
        if u32(PAL_TBL + gi * 4) == 0:
            pal_group_banks.append(([], [], bytes(1024), []))  # group 0 dummy; never loaded
            continue
        cur = u32(PAL_TBL + gi * 4) - B
        pram = bytearray(1024)
        touched = []
        for _ in range(16):
            pid, dst, cf = struct.unpack_from("<HBB", rom, cur)
            n = 16 if (cf & 0xF) == 0 else (cf & 0xF)
            src = GGLOBAL + pid * 32
            if src + n * 32 > mans["tmc_gfx_end"] or dst + n > 32:
                check("PALGROUP-RANGE", f"group {gi}", f"paletteId {pid} +{n} banks to dest {dst} out of range")
                break
            pram[dst * 32:(dst + n) * 32] = rom[src:src + n * 32]
            touched.extend(range(dst, dst + n))
            pal_spans.append((src, n * 32))
            cur += 4
            if not (cf & 0x80):
                break
        else:
            check("PALGROUP-LONG", f"group {gi}", "chain over 16 records")
        bg = [bytes(pram[k * 32:(k + 1) * 32]) for k in sorted(set(touched)) if k < 16]
        ob = [bytes(pram[k * 32:(k + 1) * 32]) for k in sorted(set(touched)) if k >= 16]
        pal_group_banks.append((bg, ob, bytes(pram), sorted(set(touched))))
        bg_banks_all.update(bg)
        obj_banks_all.update(ob)

    def room_bg_banks(pal_grp):
        """BG banks in a room: LoadGfxGroups' groups 11+12 (gameUtils.c:800-812) plus the
        tileset chain's palette set (LoadMapData dest==NULL record, beanstalkSubtask.c:140)."""
        out = set()
        for g in ROOM_PAL_GROUPS + ((pal_grp,) if pal_grp is not None and pal_grp < PAL_COUNT else ()):
            out.update(pal_group_banks[g][0])
        return out

    def room_pal256(pal_grp):
        pram = bytearray(1024)
        for g in ROOM_PAL_GROUPS + ((pal_grp,) if pal_grp is not None and pal_grp < PAL_COUNT else ()):
            _, _, gp, touched = pal_group_banks[g]
            for k in touched:
                pram[k * 32:(k + 1) * 32] = gp[k * 32:(k + 1) * 32]
        return bytes(pram[:512])

    pal_entries = sorted((e for e in mans["tmc_gfx"] if e.get("type") == "palette"), key=lambda e: e["start"])
    pal_entry_banks = [rom[e["start"]:e["start"] + 32] for e in pal_entries]
    # Palette ids are sparse: banks sit at GGLOBAL + id*32 (ids to 3774) with other gfx
    # interleaved, so check alignment and, where the path names the id, the id itself.
    for e in pal_entries:
        if (e["start"] - GGLOBAL) % 32:
            check("PALETTE-ALIGN", e["path"], f"start {e['start']} is not GGLOBAL + id*32")
        m = re.search(r"gPalette_(\d+)\.", e["path"])
        if m and int(m.group(1)) * 32 != e["start"] - GGLOBAL:
            check("PALETTE-ID", e["path"], f"id {m.group(1)} does not match offset {e['start'] - GGLOBAL:#x}")
    # OBJ palettes loaded through gUnk_08133368 are candidates for every OBJ tile too
    objpal_n = 0
    while True:
        w = u32(OBJPAL_TBL + objpal_n * 4)
        npal, off = (w >> 24) & 0xF, w & 0xFFFFFF
        if not (1 <= npal <= 15 and off % 32 == 0 and off + npal * 32 <= 3775 * 32):
            break
        for k in range(npal):
            obj_banks_all.add(rom[GGLOBAL + off + k * 32: GGLOBAL + off + (k + 1) * 32])
        objpal_n += 1

    # ---------- objects ----------
    objects = []    # (cls, rom_addr, rom_bytes, fmt, decoded_bytes, tiles, palette note, evidence)
    tile_items = [] # (cls, decoded bytes, bpp, candidate bank bytes set, pal256 candidate list, rom_addr)
    ranges = []     # (rom_addr, bytes, class) for agb_rom_inventory --regions

    def dest_class(dest):
        # Charblocks run to 0x0600D000 (charbase 3 = 0600C000); every real
        # screenblock load is >= 0x0600D000 (Vellum gba #1122, FS catch - same
        # cutoff here; BZME01's only C000 record is dual-loaded as bg-tiles).
        if 0x06000000 <= dest < 0x0600D000:
            return "bg-tiles"
        if 0x0600D000 <= dest < 0x06010000:
            return "bg-tilemap"
        if 0x06010000 <= dest < 0x06018000:
            return "obj-tiles"
        if 0x05000000 <= dest < 0x05000400:
            return "palette-data"
        if 0x02000000 <= dest < 0x02040000 or 0x03000000 <= dest < 0x03008000:
            return "ewram-data"
        return "other-dest"

    def bpp_of(entry, dec_len):
        if entry and ".8bpp" in entry["path"]:
            return 8
        if entry and ".4bpp" in entry["path"]:
            return 4
        return 4 if dec_len % 32 == 0 else 0

    def add_tiles(cls, dec, bpp, banks, addr):
        unit = 32 if bpp == 4 else 64
        n = len(dec) // unit
        if n and len(dec) % unit:
            check("TILE-TRUNC", cls, f"{B + addr:08x} decoded {len(dec)} not a whole number of {bpp}bpp tiles")
        tile_items.append((cls, dec[: n * unit], bpp, banks, addr))
        return n

    # palette banks as objects
    for i, e in enumerate(sorted(pal_entries, key=lambda e: e["start"])):
        objects.append(("palette-bank", e["start"], 32, "BGR555", 32, 0, "16 colours", f"gfx.json {e['path']} (paletteId {i})"))
        ranges.append((e["start"], 32, "gfx-palette-bank"))

    # ---------- GfxGroups over gGlobalGfxAndPalettes ----------
    gfx_blob_len = mans["tmc_gfx_end"] - GGLOBAL
    gfx_covered = bytearray(gfx_blob_len)
    for s, n in pal_spans:
        gfx_covered[s - GGLOBAL: s - GGLOBAL + n] = b"\x01" * n
    for e in pal_entries:  # every palette bank is an inventoried object whether a group loads it or not
        gfx_covered[e["start"] - GGLOBAL: e["start"] - GGLOBAL + e["size"]] = b"\x01" * e["size"]
    seen_gfx = set()
    lang_tiles = 0
    for gi in range(GFX_COUNT):
        if u32(GFX_TBL + gi * 4) == 0:
            continue  # group 0 dummy
        cur = u32(GFX_TBL + gi * 4) - B
        for _ in range(128):
            u0, dest, sz = struct.unpack_from("<IIi", rom, cur)
            ctrl = (u0 >> 24) & 0xF
            off = u0 & 0xFFFFFF
            cont = bool(u0 & 0x80000000)
            cur += 12
            if ctrl == 0xD:
                break
            if off >= gfx_blob_len:
                check("GFXITEM-RANGE", f"GfxGroup[{gi}]", f"offset {off:#x} past archive {gfx_blob_len:#x}")
                break
            src = GGLOBAL + off
            ent = by_start.get(src, (None, None))[1]
            cls = dest_class(dest)
            if sz < 0:
                want = (sz & 0x7FFFFFFF) if (sz & 0x7FFFFFFF) else None
                dec, span = dec_lz(src, want if want and want <= 0x40000 else None, f"GfxGroup[{gi}]")
                if dec is None:
                    break
                csz = (span + 3) & ~3
                fmt = "LZ77"
            else:
                dec, csz, fmt = rom[src:src + sz], sz, "raw"
            gfx_covered[off:off + csz] = b"\x01" * csz
            ranges.append((src, csz, "gfx-" + cls))
            if (src, len(dec), cls) not in seen_gfx:
                seen_gfx.add((src, len(dec), cls))
                tiles = 0
                is8 = cls == "bg-tiles" and (gi in GFX8_GROUPS or (gi, src) in GFX8_STREAMS)
                if cls in ("bg-tiles", "obj-tiles"):
                    bpp = 8 if is8 else bpp_of(ent, len(dec))
                    # banks: set of 32-byte banks (4bpp) or list of 512-byte palettes (8bpp)
                    if bpp == 4:
                        banks = bg_banks_all if cls == "bg-tiles" else obj_banks_all
                    else:
                        half = slice(0, 512) if cls == "bg-tiles" else slice(512, 1024)
                        banks = {pram[half] for (_, _, pram, _t) in pal_group_banks}
                    tiles = add_tiles("gfx-" + cls, dec, bpp, banks, src)
                    if ctrl != 0x7:
                        lang_tiles += tiles
                objects.append(("gfx-" + cls, src, csz, fmt, len(dec), tiles,
                                "BG banks (all groups)" if cls == "bg-tiles" else "OBJ banks (all groups)" if cls == "obj-tiles" else "-",
                                f"GfxGroup[{gi}] ->{dest:08x} ctrl {ctrl:#x}" + (f" = {ent['path']}" if ent else " (no gfx.json entry at start)")
                                + ("; 8bpp: only loader shows it on a 256-colour BG (GFX8_GROUPS/GFX8_STREAMS)" if is8 else "")))
            if not cont:
                break
        else:
            check("GFXGROUP-LONG", f"GfxGroup[{gi}]", "chain over 128 records")

    # ---------- FixedType gfx table (gFixedTypeGfxData, vram.c:156) ----------
    assert u32(FIXED_TBL) == 0, "FixedType table index 0 must be the dummy word"
    assert FIXED_TBL + (FIXED_COUNT + 1) * 4 == OBJPAL_TBL, "FixedType table must end at gUnk_08133368"
    for idx in range(1, FIXED_COUNT + 1):
        data = u32(FIXED_TBL + idx * 4)
        lz = data & 1
        off, slots = data & 0xFFFFFE, (data >> 24) & 0x7F
        src = GGLOBAL + off
        ent = by_start.get(src, (None, None))[1]
        if ent is None or "fixedTypeGfx" not in ent["path"]:
            check("FIXEDTYPE-ENTRY", f"index {idx}", f"offset {off:#x} is not a gfx.json fixedTypeGfx entry start")
            continue
        if lz:
            dec, span = dec_lz(src, slots * 512, f"gFixedTypeGfxData[{idx}]")
            csz = ent["size"]
            fmt = "LZ77 4bpp"
        else:
            dec, csz, fmt = rom[src:src + ent["size"]], ent["size"], "raw 4bpp"
            if (ent["size"] + 511) // 512 != slots:
                check("FIXEDTYPE-SLOTS", ent["path"], f"table slots {slots} != ceil(size {ent['size']}/512)")
        gfx_covered[off:off + ent["size"]] = b"\x01" * ent["size"]
        tiles = add_tiles("fixed-obj-tiles", dec, 4, obj_banks_all, src)
        objects.append(("fixed-obj-tiles", src, csz, fmt, len(dec), tiles,
                        "OBJ banks (all groups + gUnk_08133368)", f"gFixedTypeGfxData[{idx}] = {ent['path']}"))
        ranges.append((src, ent["size"], "fixed-obj-tiles"))
    ranges.append((FIXED_TBL - B, (FIXED_COUNT + 1) * 4, "fixedtype-gfx-table"))
    ranges.append((OBJPAL_TBL - B, objpal_n * 4, "obj-palette-table"))

    # gfx.json spans no GfxGroup/FixedType/palette record claimed: classified by family
    # and, for the 46 'unknown' entries, by their ROM referrers (checked one by one):
    # - font glyph blobs are packed nibbles unpacked at run time (text.c:302-326 glyph
    #   tables gUnk_08109248[9], text.c:718-748 gUnk_081092AC[10] UnpackTextNibbles), so
    #   they are font data, not ROM tiles. Only the first 0x1580 bytes of the 086AAEE0
    #   blob are glyphs; the rest is Minish Village tileset chunks (TOWN_SPANS below).
    # - The town/village tileset managers LoadResourceAsync raw 4bpp tile chunks to
    #   BG_SCREEN_ADDR(0..6 / 16..22) = charblocks 0 and 2 (BG_SCREEN_SIZE 0x800,
    #   defines.h:52-54): those bytes are BG tiles, not screen maps (Vellum gba #1058,
    #   correcting this tool's earlier bg-tilemap-data / font-data classes).
    # - the small all-u16<0x8000 unknowns are BGR555 colour data (085A97A0 is loaded by
    #   LoadPalettes, templeOfDropletsManager.c:503; 085B4180 read as u16 colours,
    #   lightRayManager.c:233).
    # - 085C4620 / RupeeKeyDigits are DMA'd 32-byte digit tiles (pauseMenu.c:1280, ui.c).
    font_blobs = set()
    for tbl, cnt in ((0x08109248, 9), (0x081092AC, 10)):
        for i in range(cnt):
            font_blobs.add(u32(tbl + i * 4) - B)
    # Manifest blobs that split into segments with different dispositions:
    # entry start -> [(offset in entry, size, class, bpp, evidence)] (Vellum #1058).
    TOWN_SPANS = {
        0x086AAEE0 - B: [
            (0, 0x1580, "font-data", 0, "packed glyphs (text.c UnpackTextNibbles); not ROM tiles"),
            (0x1580, 0x28000, "town-bg-tiles", 4, "Minish Village tileset chunks 5x8 (minishVillageTileSetManager.c:44-95 tables, :144 LoadResourceAsync to BG_SCREEN_ADDR(0..6/16..22))"),
        ],
        0x086D4460 - B: [
            (0, 0x8000, "town-bg-tiles", 4, "Minish Village side-house tiles LO+HI (roomInit.c:1831-1834 LoadResourceAsync to BG_SCREEN_ADDR(0)/(16))"),
            (0x8000, 0xC000, "town-bg-tiles", 4, "Hyrule Town tileset chunks (hyruleTownTileSetManager.c:66 table, :191-192 LoadResourceAsync to BG_SCREEN_ADDR(0..4/16..20))"),
        ],
        0x086E8460 - B: [
            (0, 0xC800, "town-bg-tiles", 4, "Hyrule Town festival tileset chunks + second-oracle-house head (hyruleTownTileSetManager.c:74-80 table, :155 LoadResourceAsync to BG_SCREEN_ADDR(3))"),
        ],
    }
    EXplicit = {
        0x085A97A0 - B: ("palette-data", 0, "LoadPalettes bank 5 (templeOfDropletsManager.c:503)"),
        0x085B4180 - B: ("palette-data", 0, "u16 colour table (lightRayManager.c:233)"),
        0x085C4620 - B: ("digit-tiles", 4, "DmaCopy32 32-byte digit tiles (pauseMenu.c:1280)"),
        0x085C4B20 - B: ("digit-tiles", 4, "Rupee/key digit tiles (ui.c)"),
    }
    ranges.append((0x08109248 - B, 9 * 4, "font-glyph-table"))
    ranges.append((0x081092AC - B, 10 * 4, "font-glyph-table"))
    for e in sorted((x for x in mans["tmc_gfx"] if x.get("type") != "palette"), key=lambda x: x["start"]):
        s = e["start"] - GGLOBAL
        if all(gfx_covered[s:s + e["size"]]):
            continue
        dec, fmt = None, "raw"
        if e["path"].endswith(".lz"):
            dec, _ = dec_lz(e["start"], None, "gfx.json " + e["path"])
            fmt = "LZ77"
        if dec is None:
            dec = rom[e["start"]:e["start"] + e["size"]]
        path = e["path"]
        segs = TOWN_SPANS.get(e["start"])
        if segs:
            assert sum(n for _, n, _, _, _ in segs) == e["size"], f"TOWN_SPANS must tile {path}"
            for off, n, cls, bpp, note in segs:
                seg = dec[off:off + n]
                tiles = add_tiles(cls, seg, 4, bg_banks_all, e["start"] + off) if bpp == 4 else 0
                objects.append((cls, e["start"] + off, n, fmt if bpp else "data", len(seg), tiles,
                                "BG banks (all groups)" if tiles else "-",
                                f"gfx.json type={e.get('type')} {path} +{off:#x}; {note}"))
                ranges.append((e["start"] + off, n, cls))
            gfx_covered[s:s + e["size"]] = b"\x01" * e["size"]
            continue
        expl = EXplicit.get(e["start"])
        if e["start"] in font_blobs or (0x08692F60 - B <= e["start"] < 0x086AAEE0 - B and e.get("type") == "unknown"):
            cls, bpp, note = "font-data", 0, "packed glyphs (text.c UnpackTextNibbles); not ROM tiles"
        elif expl:
            cls, bpp, note = expl
        elif e.get("type") == "unknown" and len(dec) >= 2 and all(
                (dec[i] | dec[i + 1] << 8) < 0x8000 for i in range(0, len(dec) - 1, 2)):
            cls, bpp, note = "palette-data", 0, "every u16 < 0x8000: BGR555 colour data"
        elif "bgAnim" in path:
            cls, bpp, note = "bg-anim-tiles", 4, "BG animation frames (backgroundAnimations.c gfxOffset tables)"
        elif "gFigurineGfx" in path:
            cls, bpp, note = "figurine-tiles", 4, "figurine menu sprites (figurineMenu.c gFigurines)"
        elif "_JP" in path:
            cls, bpp, note = "alt-lang-tiles", bpp_of(e, len(dec)) or 4, "Japanese-build variant in the shared archive; no USA loader record"
        else:
            cls, bpp, note = "gfx-unreferenced-tiles", bpp_of(e, len(dec)), "no GfxGroup/FixedType/palette record covers its bytes"
            if e.get("type") == "unknown":
                if dec[:1] == b"\x10":
                    d2, _ = dec_lz(e["start"], None, path)
                    if d2 and len(d2) % 32 == 0:
                        dec, fmt, bpp = d2, "LZ77", 4
                        note += "; byte check: BIOS LZ77 stream decoding to whole 4bpp tiles"
                else:
                    note += "; byte check: size is a whole number of 4bpp tiles"
        tiles = 0
        if bpp == 4:
            banks = bg_banks_all if cls == "bg-anim-tiles" else obj_banks_all if cls == "figurine-tiles" else (bg_banks_all | obj_banks_all)
            tiles = add_tiles(cls, dec, 4, banks, e["start"])
        elif bpp == 8:
            tiles = add_tiles(cls, dec, 8, {p for (_, _, pr, _t) in pal_group_banks for p in (pr[:512], pr[512:])}, e["start"])
        objects.append((cls, e["start"], e["size"], fmt if bpp else "data", len(dec), tiles,
                        "BG banks (all groups)" if cls == "bg-anim-tiles" else "OBJ banks (all groups)" if cls == "figurine-tiles" else "BG+OBJ banks (all groups)" if tiles else "-",
                        f"gfx.json type={e.get('type')} {path}; {note}"))
        ranges.append((e["start"], e["size"], cls))
        gfx_covered[s:s + e["size"]] = b"\x01" * e["size"]
    if not all(gfx_covered):
        gaps = []
        i = 0
        while i < gfx_blob_len:
            if not gfx_covered[i]:
                j = i
                while j < gfx_blob_len and not gfx_covered[j]:
                    j += 1
                gaps.append((GGLOBAL + i, j - i))
                i = j
            else:
                i += 1
        for a, n in gaps:
            objects.append(("gfx-archive-gap", a, n, "unclassified", n, 0, "-", "archive bytes in no record and no gfx.json entry"))
            ranges.append((a, n, "gfx-archive-gap"))
        check("GFX-GAPS", "gGlobalGfxAndPalettes", f"{len(gaps)} uncovered runs, {sum(n for _, n in gaps)} bytes")

    # ---------- area/room header chains over gMapData ----------
    label_addrs = {}
    for fn in ("tileset_headers.s", "tile_headers.s"):
        for m in re.finditer(r"^(\w+)::\s*@\s*0?([0-9A-Fa-f]{8})", open(os.path.join(s_d, fn)).read(), re.M):
            label_addrs[int(m.group(2), 16)] = f"{fn}:{m.group(1)}"
    chain_refs = {}   # gMapData file offset -> (cls by dest, decoded len, palette banks set)
    hdr_ranges = []
    for addr, who in sorted(label_addrs.items()):
        cur = addr - B
        recs = []
        ok = True
        pal_grp = None
        for _ in range(64):
            if cur + 12 > len(rom):
                ok = False
                break
            u0, dest, sz = struct.unpack_from("<IIi", rom, cur)
            cur += 12
            if dest == 0 and sz == 0:
                pal_grp = u0 & 0x7FFFFFFF
                if not (u0 & 0x80000000):
                    break
                continue
            off = u0 & 0xFFFFFF
            if GMAPDATA + off >= mans["tmc_map_end"] or not (0x02000000 <= dest < 0x02040000 or 0x06000000 <= dest < 0x06018000 or dest == 0):
                ok = False
                break
            recs.append((off, dest, sz))
            if not (u0 & 0x80000000):
                break
        else:
            ok = False
        if not ok or not recs:
            continue  # pointer lists and other tables sit between chains; bytes claimed below
        hdr_ranges.append((addr - B, cur - (addr - B), "map-header-chain"))
        banks = room_bg_banks(pal_grp)
        for off, dest, sz in recs:
            src = GMAPDATA + off
            if sz < 0:
                dec, _ = dec_lz(src, (sz & 0x7FFFFFFF) or None, who)
                dlen = len(dec) if dec else 0
            else:
                dlen = sz
            prev = chain_refs.get(src)
            cls = dest_class(dest) if dest >= 0x06000000 else "ewram-data"
            if prev is None:
                chain_refs[src] = [cls, dlen, set(banks), who, dest, pal_grp]
            else:
                if prev[0] != cls:
                    check("AREA-DESTCLASS", who, f"{B + src:08x} loaded as {prev[0]} by {prev[3]} and as {cls} here")
                prev[2].update(banks)
    ranges.extend(hdr_ranges)
    if hdr_ranges:
        lo = min(a for a, _, _ in hdr_ranges)
        hi = max(a + n for a, n, _ in hdr_ranges)
        ranges.append((lo, hi - lo, "map-headers"))  # pointer lists between chains; claimed last

    # map archive objects from the verified manifest; chain refs bind palettes
    map_type_cls = {"subTileSet": None, "tileSet": "map-metatile-defs", "tileSet_types": "map-tile-types",
                    "tileMap": "map-tilemap", "dungeon_map": "map-dungeon-map", "map_collision": "map-collision",
                    "map_mapping1": "map-data", "map_mapping2": "map-data", "unknown": "map-unknown"}
    for e in sorted(mans["tmc_map"], key=lambda x: x["start"]):
        src = e["start"]
        dec = None
        if e["path"].endswith(".lz"):
            dec, _ = dec_lz(src, None, "map.json " + e["path"])
        if dec is None:
            dec = rom[src:src + e["size"]]
        ref = chain_refs.get(src)
        tiles = 0
        if e.get("type") == "subTileSet" and ref is not None and ref[0] != "bg-tiles":
            # Chain dest is a screenblock (e.g. 0600f000 = BG3 screen 30): a BG
            # screen map carried in a tileset chain, not tiles (Marrow gba #1096).
            cls = "area-" + ref[0]
            objects.append((cls, src, e["size"], "LZ77", len(dec), 0, "-",
                            f"map.json {e['path']}; chain {ref[3]} ->{ref[4]:08x} (screenblock dest: BG screen map, not tiles)"))
        elif e.get("type") == "subTileSet":
            bpp = 8 if ".8bpp" in e["path"] else 4
            cls = "area-bg-tiles"
            if ref:
                banks = ref[2]
                note = (f"room groups 11+12 + palette set {ref[5]} of {ref[3]}" if ref[5] is not None
                        else f"room groups 11+12 (chain {ref[3]} has no palette-set record)")
            else:
                banks, note = bg_banks_all, "no header chain; all BG banks (upper bound)"
                check("AREA-NOCHAIN", e["path"], f"subTileSet at {B + src:08x} in no tileset/tile header chain")
            if bpp == 8:
                banks256 = {room_pal256(ref[5] if ref else None)}
                tiles = add_tiles(cls, dec, 8, banks256, src)
            else:
                tiles = add_tiles(cls, dec, 4, banks, src)
            objects.append((cls, src, e["size"], "LZ77", len(dec), tiles, note,
                            f"map.json {e['path']}" + (f"; chain {ref[3]} ->{ref[4]:08x}" if ref else "")))
        else:
            cls = map_type_cls.get(e.get("type"), "map-data")
            objects.append((cls, src, e["size"], "LZ77" if e["path"].endswith(".lz") else "raw", len(dec), 0, "-",
                            f"map.json type={e.get('type')} {e['path']}" + (f"; chain dest {ref[4]:08x}" if ref else "")))
        ranges.append((src, e["size"], cls))

    # ---------- assets.json: ROM-resident sprite sheets + game data ----------
    for e in sorted(mans["tmc_assets"], key=lambda x: x["start"]):
        src, ty = e["start"], e.get("type", "-")
        if ty == "gfx":
            dec = rom[src:src + e["size"]]
            fmt = "raw"
            if e["path"].endswith(".lz"):
                d2, _ = dec_lz(src, None, "assets.json " + e["path"])
                if d2:
                    dec, fmt = d2, "LZ77"
            bpp = bpp_of(e, len(dec))
            tiles = add_tiles("assets-obj-tiles", dec, bpp or 4, obj_banks_all if bpp != 8 else {pr[512:] for (_, _, pr, _t) in pal_group_banks}, src) if bpp else 0
            objects.append(("assets-obj-tiles" if tiles else "assets-gfx-data", src, e["size"], fmt, len(dec), tiles,
                            "OBJ banks (all groups)" if tiles else "-", f"assets.json {e['path']}"))
            ranges.append((src, e["size"], "assets-obj-tiles" if tiles else "assets-gfx-data"))
        else:
            cls = "assets-" + (ty if ty != "-" else "data")
            objects.append((cls, src, e["size"], "raw", e["size"], 0, "-", f"assets.json type={ty} {e['path']}"))
            ranges.append((src, e["size"], cls))

    # ---------- strings + attract-demo data after the gfx archive ----------
    # translation:: @089B1D90 (data/strings.s:9, USA incbin) runs to the demo palettes;
    # demo.c:62-67 copies 089FD1B4 palettes (0x100) into the palette buffer, 089FD2F4
    # tiles (0x8000) to both VRAM tile bases, 08A05751 maps (2x0x800) to the BG buffers;
    # demo.c:168-182 reads sprite/OAM data around 08A068BF up to the sound voicegroups.
    STR0, DPAL, DTIL, DMAP, DEND = 0x089B1D90 - B, 0x089FD1B4 - B, 0x089FD2F4 - B, 0x08A05751 - B, 0x08A0F890 - B
    # The demo blob is shown 8bpp on both copies: BG (demo.c:69-70 bg1 0x1c81 /
    # bg2 0x1d82, both 256-colour char 0) and OBJ (demo.c:162 gOamCmd._4 = 0x2000
    # sets the OBJ 256-colour bit in the intr.s sub_080B2874 walker). Vellum #1045.
    demo_pal8 = {pram[:512] for (_, _, pram, _t) in pal_group_banks} | {pram[512:] for (_, _, pram, _t) in pal_group_banks}
    demo_tiles = add_tiles("demo-tiles", rom[DTIL:DTIL + 0x8000], 8, demo_pal8, DTIL)
    for cls, a, nbytes, fmt, decn, tiles, pal, ev in (
            ("text-strings", STR0, DPAL - STR0, "packed strings", DPAL - STR0, 0, "-", "data/strings.s:9 translation USA incbin"),
            ("demo-palette-data", DPAL, DTIL - DPAL, "BGR555", DTIL - DPAL, 0, "8 banks copied", "demo.c:62-63 MemCopy to palette buffer"),
            ("demo-tiles", DTIL, 0x8000, "raw 8bpp", 0x8000, demo_tiles, "BG+OBJ 256-colour prams (all palette groups); demo banks at 089FD1B4 copied over", "demo.c:64-65 MemCopy to 06000000 and 06010000; 8bpp both copies (demo.c:69-70, :162)"),
            ("demo-data", DTIL + 0x8000, DMAP - (DTIL + 0x8000), "data", DMAP - (DTIL + 0x8000), 0, "-", "between demo tiles and demo BG maps; no loader names it"),
            ("demo-bg-maps", DMAP, 0x1000, "BG maps", 0x1000, 0, "-", "demo.c:66-67 MemCopy to BG1/BG2 buffers"),
            ("demo-data", DMAP + 0x1000, DEND - (DMAP + 0x1000), "data", DEND - (DMAP + 0x1000), 0, "-", "demo sprite/OAM data (demo.c:168-182) up to the m4a voicegroups")):
        objects.append((cls, a, nbytes, fmt, decn, tiles, pal, ev))
        ranges.append((a, nbytes, cls))

    # table bytes themselves
    ranges.append((PAL_TBL - B, PAL_COUNT * 4, "palette-group-table"))
    ranges.append((GFX_TBL - B, GFX_COUNT * 4, "gfx-group-table"))
    chain_bytes = set()
    for tbl, cnt in ((PAL_TBL, PAL_COUNT), (GFX_TBL, GFX_COUNT)):
        for i in range(cnt):
            chain_bytes.add(u32(tbl + i * 4) - B)
    # (chain record bytes are inside the map-headers / the two table-adjacent regions;
    #  the palette chains and gfx chains regions are claimed coarsely here)
    pal_chain_lo = min(p for i in range(PAL_COUNT) if (p := u32(PAL_TBL + i * 4))) - B
    ranges.append((pal_chain_lo, PAL_TBL - B - pal_chain_lo, "palette-group-chains"))
    gfx_chain_lo = PAL_TBL + PAL_COUNT * 4 - B
    ranges.append((gfx_chain_lo, GFX_TBL - B - gfx_chain_lo, "gfx-group-chains"))

    # ---------- tally ----------
    def uniform(t, bpp):
        if bpp == 8:
            return len(set(t)) == 1
        lo = t[0] & 15
        return all((b & 15) == lo and (b >> 4) == lo for b in t)

    per_cls = collections.defaultdict(lambda: {"slots": 0, "distinct": set(), "nonuniform": set()})
    cand4 = collections.defaultdict(set)    # tile bytes -> candidate 32B banks
    cand8 = collections.defaultdict(set)    # tile bytes -> candidate 512B palettes
    cls_of_tile4 = collections.defaultdict(set)
    cls_of_tile8 = collections.defaultdict(set)
    total_slots = 0
    for cls, dec, bpp, banks, addr in tile_items:
        unit = 32 if bpp == 4 else 64
        for i in range(0, len(dec), unit):
            t = dec[i:i + unit]
            total_slots += 1
            c = per_cls[cls]
            c["slots"] += 1
            c["distinct"].add(t)
            if not uniform(t, bpp):
                c["nonuniform"].add(t)
                if bpp == 4:
                    cand4[t].update(banks)
                    cls_of_tile4[t].add(cls)
                else:
                    cand8[t].update(banks)
                    cls_of_tile8[t].add(cls)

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
                      "palettes": int(obj_count.get(cls, 0)) if cls == "palette-bank" else 0,
                      "tilemaps": int(obj_count.get(cls, 0)) if "tilemap" in cls or "metatile" in cls else 0}
    all_distinct = set().union(*[c["distinct"] for c in per_cls.values()]) if per_cls else set()
    all_nonuniform = set(cand4) | set(cand8)
    tally["TOTAL"] = {"objects": len(objects), "tiles": total_slots,
                      "distinct_tiles_all_classes": len(all_distinct),
                      "distinct_nonuniform_tiles": len(all_nonuniform),
                      "distinct_uniform_tiles": len(all_distinct) - len(all_nonuniform),
                      "palettes": len(pal_entry_banks),
                      "distinct_palette_banks": len(set(pal_entry_banks)),
                      "language_gated_tile_slots": lang_tiles}

    # ---------- coverage vs the shipped pack (plain keys, palette-bound) ----------
    cov = None
    if pack_p:
        pack = load_pack_keys(pack_p)
        plain = pack["plain_sorted"]

        def measure(cand, hashfn):
            tiles = sorted(cand)
            idx = {t: i for i, t in enumerate(tiles)}
            hit = np.zeros(len(tiles), dtype=bool)
            by_bank = collections.defaultdict(list)
            for t in tiles:
                for bk in cand[t]:
                    by_bank[bk].append(t)
            key_chunks, hit_chunks = [], []
            for bk, ts in by_bank.items():
                h, nu = hashfn(ts, bk)
                inpack = keys_in_sorted(h, plain) & nu
                key_chunks.append(h[nu])
                hit_chunks.append(h[inpack])
                for t, m in zip(ts, inpack):
                    if m:
                        hit[idx[t]] = True
            keys = int(len(np.unique(np.concatenate(key_chunks)))) if key_chunks else 0
            khit = int(len(np.unique(np.concatenate(hit_chunks)))) if hit_chunks else 0
            return tiles, hit, keys, khit

        t4, hit4, keys4, khit4 = measure(cand4, hash_4bpp_tiles)
        t8, hit8, keys8, khit8 = measure(cand8, hash_8bpp_tiles)
        hit_set = {t for t, m in zip(t4, hit4) if m} | {t for t, m in zip(t8, hit8) if m}
        per_cls_cov = {}
        for cls in sorted(per_cls):
            nu = per_cls[cls]["nonuniform"]
            per_cls_cov[cls] = {"distinct_nonuniform_tiles": len(nu),
                                "replaced_tiles": sum(1 for t in nu if t in hit_set)}
        denom = len(all_nonuniform)
        cov = {"pack": {k: v for k, v in pack.items() if k not in ("plain_sorted", "context_sorted")},
               "denominator_distinct_nonuniform_tiles": denom,
               "replaced_tiles": len(hit_set),
               "coverage_pct_tiles": 100.0 * len(hit_set) / denom if denom else 0.0,
               "distinct_bound_rgba_keys": keys4 + keys8,
               "bound_rgba_keys_in_pack": khit4 + khit8,
               "coverage_pct_bound_keys": 100.0 * (khit4 + khit8) / (keys4 + keys8) if (keys4 + keys8) else 0.0,
               "by_class": per_cls_cov,
               "note": "plain keys only; global BG/OBJ tiles bound to every bank loaded to that side (upper bound); context/layout hits not included"}

    # ---------- outputs ----------
    with open(os.path.join(out_d, "objects.tsv"), "w") as f:
        f.write("# BZME01 graphics objects (ROM offsets only; rows can overlap). class\trom\trom_bytes\tformat\tdecoded_bytes\ttiles\tpalette\towner_evidence\n")
        for o in sorted(objects, key=lambda o: (o[1], o[0])):
            f.write(f"{o[0]}\t{B + o[1]:08x}\t{o[2]}\t{o[3]}\t{o[4]}\t{o[5]}\t{o[6]}\t{o[7]}\n")
    with open(os.path.join(out_d, "ranges.tsv"), "w") as f:
        for a, n, c in ranges:
            f.write(f"{B + a:08x}\t{n}\t{c}\n")
    with open(os.path.join(out_d, "labels.tsv"), "w") as f:
        labs = {}
        for name in mans:
            if isinstance(mans[name], list):
                for e in mans[name]:
                    labs[e["start"]] = e["path"]
        for a, w in label_addrs.items():
            labs[a - B] = w
        for a, lbl in ((PAL_TBL - B, "gPaletteGroups"), (GFX_TBL - B, "gGfxGroups"),
                       (GMAPDATA, "gMapData"), (GGLOBAL, "gGlobalGfxAndPalettes")):
            labs[a] = lbl
        for a in sorted(labs):
            f.write(f"{B + a:08x}\t{labs[a]}\n")
    with open(os.path.join(out_d, "checks.tsv"), "w") as f:
        for k, w, d in checks:
            f.write(f"{k}\t{w}\t{d}\n")
    json.dump(tally, open(os.path.join(out_d, "tally.json"), "w"), indent=2)
    if cov:
        json.dump(cov, open(os.path.join(out_d, "coverage.json"), "w"), indent=2)
    result = {"game": "The Legend of Zelda: The Minish Cap (BZME01 USA)", "rom_sha256": sha,
              "tally_total": tally["TOTAL"], "checks": len(checks),
              "check_kinds": dict(collections.Counter(k for k, _, _ in checks)),
              "coverage": cov}
    json.dump(result, open(os.path.join(out_d, "inventory.json"), "w"), indent=2)
    print(json.dumps(result, indent=2)[:4000])


if __name__ == "__main__":
    main()


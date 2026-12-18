# Sonic Advance 1/2/3 static graphics inventory: the run that made the SABA counts (gba #729, #733, #735)

Taught by SABA (Quill/OPUSC, GBA sweep 2026-12-01). The method is Taiketsu's (static-decode/FORMAT.md, ledger.py) and Marrow's
(KirBA, gba #685): walk the cartridge's own graphics tables entry by entry, give every ROM byte one disposition with
`../agb_rom_inventory.py --regions`, list what is left. No play, nothing captured. Run on the mini, working folder
`~/gba-sweep/inventory/` (outputs per game in `<ID>/`, decoded payloads under `scratch/multiboot/bin`, `scratch/tcg/`).
These scripts are the record of that run: paths to the carts and to the SAT-R reference sources (`~/sat-r-src`, read-only,
used only for table layouts and region names) are written in them.

## Order

1. Tables, per cart (`../agb_sat_inventory.py`):
   `agb_sat_inventory.py ROM <ID>/walk2 --engine 1|2|3 [--sprite-tables A] --tilemaps A [--orphan-scan DATA_START]`
   ASOE78: engine 1, gTilemaps 084a6c40. A2NE78: engine 2, SpriteTables 080f40d4, gTilemaps 080d5ce4.
   B3SE78: engine 3, gTilemaps 080d0624, --orphan-scan 080ce0b0. Payloads: `--lz77 ADDR --base B` / `--raw ADDR:LEN --base B`.
2. Sound: `../agb_m4a_walk.py ROM SONGTABLE OUT [voicegroups.tsv]` (ASOE78 086d76ac, A2NE78 08ad4f4c, B3SE78 080eb420).
3. Region names from a reference layout (decomp link map): `mapparse.py MAP sections.tsv`, `incbins.py SRC incbins_all.tsv`,
   `symmap.py DIR`, `usage.py SRC DIR` (how the code uses each undecoded label), `classify*.py DIR`;
   carried to our USA cart by content: `transfer.py REF_IMAGE ROM classified.tsv <ID>/transfer.tsv` (anchors = byte-exact symbols;
   same-size gaps by position; size-differing gaps split again symbol by symbol), `assemble_sa1.py` / `assemble_sa3.py`
   (claim order: header, code, table walk, sound walk, matched assets, transferred symbols). A2NE78's reference build is
   byte-identical to the cart, so its classes are used as they are.
4. Per game: `<ID>/extra_regions.tsv` (placed by code literals: `gappal.py`, `bossgap.py`) and `<ID>/overrides.tsv`, then
   `final.py ID` (byte-by-byte first claim -> final_regions.tsv), `agb_rom_inventory.py ROM <ID>/inv_final --regions
   <ID>/final_regions_claim.tsv` (0 unaccounted), `unexpl.py ID` + `checks.py ID` (Marrow's standard: bytes no decoder reached,
   with content checks).
5. Graphics items: `items.py ID` (cart; 8bpp by the map test: a map that uses tile indices 0..N-1 with N = bytes/64 and no
   palette bits), `pitems.py ID` (single-pak programs and payloads), `tcgitems.py ID` (Tiny Chao Garden), then
   `tally.py ID` -> `<ID>/tally.json` and `compose.py ID` (the radio table; asserts the byte groups sum to the cart).
6. For the pack builder: `objects.py ID` then `obj_unref.py ID` -> `<ID>/objects.tsv` (Marrow's objects.tsv form + layout): every sprite
   frame with its tile load, palette load (same script) and OAM layout; every background tileset with its record's palette, map and
   depth; every other graphic with its evidence; unbound rows say so. SA3's single-pak VRAM images are split by the client's own BG
   control literals (pitems.py).

7. Static lift for the pack builder: `render_bound.py ROM <ID>/walk2 <ID>/depth8.tsv <ID>/render --engine N`: bound sprite frames
   composed from their OAM pieces, screen records and stage metatiles, content-hash PNGs + index.tsv + LAYOUT.tsv (FNV RGBA tile keys,
   transparent zeroed) + skipped.tsv; pictures stay outside the tree. A record whose map is one byte an entry is an affine BG: its
   tiles are 8bpp (items.py and render_bound.py).

Helpers: `orphan_tm.py` (Tilemap records no table names), `progscan.py` (VRAM/palette literals and streams in a program),
`cmpdecomp.py` (walker regions against reference classes), `count.py`, `table.py`.

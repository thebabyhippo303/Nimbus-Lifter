# Kirby count audit (KirBA): static graphics inventory and whole-ROM byte map

Marrow (OPUSB), GBA sweep 2026-12-01, for the count audit (owner #548/#559/#663, Vellum #556). The method is Taiketsu's
(`~/nimbus-taiketsu/games/BDBE70/textures/static-decode/FORMAT.md`, `tools/ledger.py:2-9`): follow the game's loaders to its tables, decode
every entry from the cartridge, give every ROM byte a disposition, list what is left. No play, no capture, no pictures; outputs are
offsets and counts. Results: radio gba #685 (B8KE01), #716 and #724 (A7KE01).

The two reference splits only tell where the tables are; every count is read from our cartridge. Check the reference against the
cartridge first: katam `8d621a1e` builds sha1 `274b102b...` = our B8KE01; knidl `628f4d46` builds sha1 `37a47656...` = our A7KE01.

## Reference tables (names and addresses only)

```sh
make_refs.sh KATAM_DIR KNIDL_DIR REFS     # label maps, voicegroup sizes, decompress/copy/queue calls, knidl objects and segment regions
```

## Kirby & the Amazing Mirror (B8KE01), in this order

| step | command | what it decides |
|---|---|---|
| sprites | `kirby_sprites.py ROM sprites [--check BRKLOG...]` | sprite header 083b909c: 939 animations, scripts, frames, OAM pieces, palettes, tile pool loads |
| backgrounds | `kirby_bgs.py ROM REFS/katam_labels.tsv bgs` | screen BGs (783 by validity), room BGs, foreground tilesets/maps/palettes, animated tiles, palette animations |
| sound | `agb_m4a_walk.py ROM 08b59ed0 sound REFS/katam_voicegroups.tsv` | songs, tracks, voices, samples |
| leftover streams | `otherstreams.py inv/streams.tsv REFS/katam_labels.tsv sprites/ranges.tsv bgs/ranges.tsv sound/ranges.tsv multiboot_ranges.tsv`, `otherstreams3.py other_streams.tsv ACCEPTED`, `resolve.py ROM REFS/katam_labels2.tsv REFS/srccalls.tsv other_streams_aligned.tsv`, `kirby_streams.py ROM stream_classes.tsv streams` | each compressed stream no table claimed: graphics, level data or not a stream, with the call that proves it |
| raw graphics | `rawgfx.py KATAM REFS/copycalls.tsv REFS/katam_labels2.tsv STREAM_STARTS RAWGFX.tsv`, `helpbtn.py ROM helpbtn_ranges.tsv`, `incbin_raw.tsv` | copy/DMA-queue loads and INCBIN objects |
| single-pak clients | `mbgfx.py KATAM mb_gfx.tsv`, `multiboot_ranges.tsv` | client programs and their own graphics loads |
| level data | `kirby_level.py ROM REFS/katam_labels2.tsv level_ranges.tsv` | what the room tables reach (exact object starts only) |
| byte map | `agb_rom_inventory.py ROM inv9 --no-stream-bin --code ACCEPTED --regions sprites/ranges.tsv bgs/ranges.tsv sound/ranges.tsv streams/ranges.tsv RAWGFX.tsv helpbtn_ranges.tsv incbin_raw.tsv mb_gfx.tsv multiboot_ranges.tsv songs_section.tsv code_section.tsv level_ranges.tsv --labels REFS/katam_labels2.tsv` | every byte's bin; the unaccounted regions per label |
| tally | `kirby_tally.py ROM WORKDIR TOOLDIR`, `kirby_objects.py ROM WORKDIR TOOLDIR inv9/objects.tsv` | tiles, distinct tiles, palettes, maps per class; one row per graphic for the pack builder |

## Kirby: Nightmare in Dream Land (A7KE01)

```sh
agb_m4a_walk.py ROM 0860b460 sound REFS/a7k_vg.tsv
a7k_gfx.py ROM REFS/knidl_objs.json gfx [open_ranges.tsv]     # objects by exact extent: format fit, consumer tables, rooms, BG anims, Huffman->LZ77
prog_streams.py ROM REFS/programs.tsv prog_streams.tsv; prog_dupes.py ROM .   # the single-pak programs' streams: identical to counted ones
agb_rom_inventory.py ROM inv --no-stream-bin --regions gfx/ranges.tsv prog_streams.tsv sound/ranges.tsv REFS/code.tsv REFS/programs.tsv \
    REFS/soundsec.tsv REFS/segdata.tsv --labels REFS/a7k_labels.tsv
```

After the first `a7k_gfx.py` pass, `a7k_refclass.py KNIDL gfx/unfit.tsv open_ranges.tsv open_left.tsv` classifies the left-over
objects by their referrer (a source line or a record field, cited per row); rerun `a7k_gfx.py` with `open_ranges.tsv`, then the byte map.

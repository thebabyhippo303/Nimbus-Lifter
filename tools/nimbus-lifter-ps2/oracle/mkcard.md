# mkcard.py: a formatted PS2 memory card file with saves in it

## Why it exists
PCSX2 oracle runs sometimes need a save on the card. The card file PCSX2 makes by itself is erased flash (all 0xFF, unformatted), and
Naruto Ultimate Ninja 5 reads that as "No ... data found" even when New Game is chosen (measured on the mini PC, run `un5-route4`). A
pre-made empty folder card was not mounted either. Our own host keeps memory cards as folders (`mc/port0/<save folder>`), and the
owners' saves are folders too, so this tool puts save folders onto a raw card image PCSX2 can use as `Mcd001.ps2`.

## What it does
Writes an 8 MB PS2 memory card image in the standard layout (superblock "Sony PS2 Memory Card Format 1.2.0.0", 512-byte pages with
16 spare bytes, 2 pages per cluster, 8192 clusters, indirect FAT list at cluster 8, FAT clusters 9..40, allocatable area from cluster
41 to 8135, Hamming ECC per 128-byte chunk in the spare area, unused pages erased). Each save folder goes into the card root under its
own name with all its files. The image is then read back with its own parser and every file is compared; any difference or any page
whose ECC does not match is an error (exit 1).

## How to use it
```
python3 -I mkcard.py OUT.ps2 SAVE_DIR [SAVE_DIR ...]     # e.g. ~/Games/PS2/SLES55605/save/BESLES-55605NARUTO5
python3 -I mkcard.py --list CARD.ps2                    # the card's folders and files, plus the ECC check
oracle.sh NAME ISO ... -c OUT.ps2                       # the run gets a copy as slot 1
```

## Things to know
- Plain Python 3, standard library only. Written from the format, no third-party code.
- The read-back check uses the same ECC function as the writer, so it proves the image is self-consistent, not that a console accepts
  it. The proof that it is right is a game reading its save from it in PCSX2 (status below).
- Only the 8 MB card size, root-level save folders and regular files. Timestamps are the build time (UTC).
- Game saves are game data: build cards outside `~/nimbus` (desktop `~/un5-port`, mini PC `~/pcsx2-oracle`).

## Status
Written 2026-11-14 by ORCH for Nimbus 2.2 (taught by Naruto Ultimate Ninja 5, SLES-55605). Checked: a synthetic save (4 files incl. an
empty one) and the owner's EU save (7 files) read back equal with 0 ECC errors. PCSX2 run `un5-route5` with the owner's save: see PLAN-2.2.md.

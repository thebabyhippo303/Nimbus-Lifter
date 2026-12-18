# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Per-game lifter configuration (Nimbus 1.7: the Nimbus Lifter PSP front end serves more than one PSP game).

overlay_region: (lo, hi) guest range whose static jal/j targets are dynamic overlay calls, or None (no code overlays).
pack_extent:    start sector of the overlay container file in the ISO (None: no overlay container).
prx_base:       load base of a relocatable main module (ELF 0xFFA0); the lifter and the host get the image relocated
                to it by prx_reloc.py (None: fixed-address ET_EXEC).
seeds / soname: default seeds file (relative to this directory) and core file name.
"""
GAMES = {
    "NPJH50107": {"title": "Gundam vs. Gundam NEXT PLUS", "overlay_region": (0x09BCF800, 0x09C46C00),
                  "pack_extent": 361568, "prx_base": None, "seeds": "seeds/NPJH50107.tsv", "soname": "libpsp_npjh50107.so",
                  "overlay_format": "mwo3", "overlay_bank_bytes": 0x13e00, "overlay_members": 480},
    "ULUS10537": {"title": "Dragon Ball Z: Tenkaichi Tag Team", "overlay_region": (0x08A814A0, 0x08AEFB70),
                  "pack_extent": 57104, "prx_base": None, "seeds": "seeds/ULUS10537.tsv", "soname": "libpsp_ulus10537.so"},
    "ULUS10234": {"title": "Dragon Ball Z: Shin Budokai - Another Road", "overlay_region": None,
                  "pack_extent": None, "prx_base": 0x08804000, "seeds": "seeds/ULUS10234.tsv", "soname": "libpsp_ulus10234.so"},
    "ULUS10081": {"title": "Dragon Ball Z: Shin Budokai", "overlay_region": None,
                  "pack_extent": None, "prx_base": 0x08804000, "seeds": "seeds/ULUS10081.tsv", "soname": "libpsp_ulus10081.so"},
    "UCES00422": {"title": "Ridge Racer 2", "overlay_region": None,
                  "pack_extent": None, "prx_base": 0x08804000, "seeds": "seeds/UCES00422.tsv", "soname": "libpsp_uces00422.so"},
    # 2.3: fixed-address ET_EXEC at 0x08804000 (one segment, file 0x234980, memory 0x447000), no code overlays (games/NPHG00087/INTAKE.md)
    "NPHG00087": {"title": "Bleach: Heat the Soul 7", "overlay_region": None,
                  "pack_extent": None, "prx_base": None, "seeds": "seeds/NPHG00087.tsv", "soname": "libpsp_nphg00087.so"},
}


def get(game_id):
    if game_id not in GAMES:
        raise SystemExit("unknown game id %r (tools/nimbus-lifter-psp/games.py knows %s)" % (game_id, ", ".join(sorted(GAMES))))
    return GAMES[game_id]

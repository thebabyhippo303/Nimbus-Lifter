#!/usr/bin/env python3
"""GBA cartridge intake: the INTAKE.txt facts of a new game, from the ROM itself.

  agb_intake.py ARCHIVE ROOT [--by NAME] [--note TEXT]   write ROOT/<ID>/intake/{ARCHIVE copy, x/rom.gba, INTAKE.txt}
  agb_intake.py ARCHIVE --print                           the same facts on stdout, nothing written

ARCHIVE is a .zip holding exactly one .gba, or a bare .gba. The archive is untrusted: member names are checked (no folders, no
'..', one .gba only, at most 32 MiB), the ROM is read into memory and written by this tool into a fresh x/ folder; nothing is
extracted by the zip library. 7z and rar are refused (unpack them by hand into an empty folder and pass the .gba).

Facts, and only facts: size, sha256, sha1, crc32; the header (title, game code, maker, version, the fixed 0x96 byte, the header
checksum against the computed one); the destination letter of the game code (4th character) as printed, with the usual letter table;
every save-library string (EEPROM_V, SRAM_V, SRAM_F_V, FLASH_V, FLASH512_V, FLASH1M_V) and link-library string (MultiSio*,
MultiBoot*, RFU*; an RFU match without 'RFU_' is printed as possibly data) with its offset; every embedded cartridge header (a copy of the ROM's own
logo bytes at +4 of a 4-aligned offset other than 0: its game code, maker and the word at +0xC0, which is the multiboot entry of a
single-pak download image; Marrow/OPUSB's review on B8KE01). No save size, link mode or region decision is made here: the chip size is measured on the oracle
(consoles/gba.md 13.2) and the game decides its link modes. Nimbus id = game code + maker (AZLE + 01 -> AZLE01).

Taught by AZLE01 and BZME01 (REIGAN's hand intakes, 2026-11-28); written for the GBA sweep (SABA, KirBA), 2026-12-01 (Tern, OPUSA).
"""
import argparse, datetime, hashlib, pathlib, re, shutil, sys, zipfile, zlib

MAX_ROM = 32 * 1024 * 1024
SAVE_LIBS = (rb'EEPROM_V\d{3}', rb'SRAM_F_V\d{3}', rb'SRAM_V\d{3}', rb'FLASH1M_V\d{3}', rb'FLASH512_V\d{3}', rb'FLASH_V\d{3}')
LINK_LIBS = (rb'MultiSio[0-9A-Za-z_]*', rb'Multi[Bb]oot[0-9A-Za-z_]*', rb'RFU[0-9A-Za-z_]*')
# The destination letter of a GBA game code, as it is printed in the Nintendo code convention. Printed beside the letter, never used to decide.
DEST = {'E': 'USA', 'P': 'Europe', 'J': 'Japan', 'D': 'Germany', 'F': 'France', 'I': 'Italy', 'S': 'Spain', 'X': 'Europe (other)',
        'Y': 'Europe (other)', 'K': 'Korea', 'C': 'China', 'U': 'Australia'}


def fail(msg):
    sys.exit(f'agb_intake: {msg}')


def read_rom(archive):
    """(member name or None, rom bytes); refuses anything but one plain .gba."""
    suffix = archive.suffix.lower()
    if suffix == '.gba':
        if archive.stat().st_size > MAX_ROM:
            fail(f'{archive}: larger than 32 MiB')
        return None, archive.read_bytes()
    if suffix in ('.7z', '.rar'):
        fail(f'{archive}: {suffix} is not read here; unpack it by hand into an empty folder and pass the .gba')
    if suffix != '.zip':
        fail(f'{archive}: not a .zip or .gba')
    with zipfile.ZipFile(archive) as z:
        infos = z.infolist()
        for i in infos:
            n = i.filename
            if n.startswith('/') or '\\' in n or '..' in n.split('/'):
                fail(f'{archive}: unsafe member name {n!r}')
        gba = [i for i in infos if not i.is_dir() and i.filename.lower().endswith('.gba')]
        if len(gba) != 1:
            fail(f'{archive}: {len(gba)} .gba members ({[i.filename for i in gba]}); exactly one is taken')
        g = gba[0]
        if '/' in g.filename:
            fail(f'{archive}: the .gba sits in a folder inside the zip ({g.filename!r}); unpack by hand')
        if g.file_size > MAX_ROM:
            fail(f'{archive}: {g.filename} declares {g.file_size} bytes, over 32 MiB')
        with z.open(g) as f:
            data = f.read(MAX_ROM + 1)
        if len(data) > MAX_ROM or len(data) != g.file_size:
            fail(f'{archive}: {g.filename} read {len(data)} bytes, declared {g.file_size}')
        return g.filename, data


def strings(data, patterns):
    out = []
    for pat in patterns:
        for m in re.finditer(pat, data):
            out.append((m.start(), m.group(0).decode('ascii')))
    return sorted(set(out))


def embedded_headers(d):
    """(offset, code, maker, word at +0xC0) for every 4-aligned copy of this ROM's own logo block (0x04-0x9F) past offset 0."""
    logo, out, at = d[0x04:0xA0], [], 1
    if len(set(logo)) < 16:
        return None   # a blank or filler logo block would match every run of filler: not scanned
    while True:
        at = d.find(logo, at)
        if at < 0:
            return out
        h = at - 4
        if h > 0 and h % 4 == 0 and h + 0xC4 <= len(d):
            out.append((h, d[h + 0xAC:h + 0xB0].decode('ascii', 'replace'), d[h + 0xB0:h + 0xB2].decode('ascii', 'replace'),
                        int.from_bytes(d[h + 0xC0:h + 0xC4], 'little')))
        at += 1


def facts(archive):
    member, d = read_rom(archive)
    if len(d) < 0xC0:
        fail(f'{archive}: {len(d)} bytes is too short for a GBA header')
    title = d[0xA0:0xAC].rstrip(b'\0').decode('ascii', 'replace')
    code = d[0xAC:0xB0].decode('ascii', 'replace')
    maker = d[0xB0:0xB2].decode('ascii', 'replace')
    if not re.fullmatch(r'[0-9A-Z]{4}', code) or not re.fullmatch(r'[0-9A-Z]{2}', maker):
        fail(f'{archive}: header code {code!r} maker {maker!r} are not a game code; no id is made up')
    computed = (-(sum(d[0xA0:0xBD]) + 0x19)) & 0xFF
    return {
        'archive': archive, 'member': member, 'rom': d,
        'archive_sha256': hashlib.sha256(archive.read_bytes()).hexdigest(),
        'size': len(d), 'sha256': hashlib.sha256(d).hexdigest(), 'sha1': hashlib.sha1(d).hexdigest(),
        'crc32': '%08x' % zlib.crc32(d),
        'title': title, 'code': code, 'maker': maker, 'version': d[0xBC],
        'fixed96': d[0xB2], 'hdr_chk': d[0xBD], 'hdr_computed': computed,
        'save': strings(d, SAVE_LIBS), 'link': strings(d, LINK_LIBS),
        'embedded': embedded_headers(d), 'id': code + maker,
    }


def lines(f, by, note, stored_archive=None):
    dest = f['code'][3]
    hdr_ok = 'ok' if f['hdr_chk'] == f['hdr_computed'] else 'MISMATCH'
    fixed_ok = 'ok' if f['fixed96'] == 0x96 else f'MISMATCH (0x{f["fixed96"]:02x})'
    src = f'source: {f["archive"]}' + (f' (copied to {stored_archive})' if stored_archive else '')
    out = [f'{f["id"]} - GBA cartridge intake by {by}, {datetime.date.today().isoformat()}, tools/nimbus-lifter-gba/agb_intake.py.',
           f'{src}; archive sha256 {f["archive_sha256"]}',
           f'member: {f["member"]!r}, one .gba, read in memory and written to x/rom.gba' if f['member'] else 'member: a bare .gba, copied to x/rom.gba',
           f'rom: {f["size"]:,} B  sha256 {f["sha256"]}  sha1 {f["sha1"]}  crc32 {f["crc32"]}',
           f'header: title {f["title"]!r}, game code {f["code"]}, maker {f["maker"]}, version {f["version"]}, fixed 0x96 {fixed_ok}, '
           f'header checksum 0x{f["hdr_chk"]:02x} computed 0x{f["hdr_computed"]:02x} {hdr_ok} -> Nimbus id {f["id"]}',
           f'destination letter: {dest!r} ({DEST.get(dest, "not in the letter table")}, by the code convention only)']
    out.append('save library: ' + (', '.join(f'{s} at 0x{o:x}' for o, s in f['save']) if f['save'] else 'NONE FOUND (no save, or a library this tool does not know: look)'))
    out.append('  (the chip size is measured on the oracle, never taken from the string: consoles/gba.md 13.2)')
    link = [f'{s} at 0x{o:x}' + ('' if s.startswith('RFU_') else ' (possibly data)' if s.startswith('RFU') else '') for o, s in f['link']]
    out.append('link library: ' + (', '.join(link) if link else 'none found'))
    emb = f['embedded']
    if emb is None:
        out.append('embedded cartridge headers: not scanned (the logo block at 0x04 is blank or filler)')
    else:
        out.append(f'embedded cartridge headers: {len(emb)}' + (': ' + ', '.join(f'0x{o:x} {c}{m} +0xC0={w:08x}' for o, c, m, w in emb) if emb else ''))
    if note:
        out.append(f'note: {note}')
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('archive', type=pathlib.Path)
    ap.add_argument('root', type=pathlib.Path, nargs='?', help='games root, e.g. ~/Games/GBA; the tool makes ROOT/<ID>/intake')
    ap.add_argument('--print', action='store_true', help='print the facts, write nothing')
    ap.add_argument('--by', default='agb_intake.py')
    ap.add_argument('--note', default='')
    a = ap.parse_args()
    f = facts(a.archive)
    if a.print or a.root is None:
        print('\n'.join(lines(f, a.by, a.note)))
        return
    intake = a.root.expanduser() / f['id'] / 'intake'
    if intake.exists() and any(intake.iterdir()):
        fail(f'{intake} exists and is not empty; an intake is written once (move it aside to redo)')
    (intake / 'x').mkdir(parents=True, exist_ok=True)
    stored = intake / a.archive.name
    shutil.copyfile(a.archive, stored)
    (intake / 'x' / 'rom.gba').write_bytes(f['rom'])
    (intake / 'x' / 'rom.gba').chmod(0o444)
    text = '\n'.join(lines(f, a.by, a.note, stored)) + '\n'
    (intake / 'INTAKE.txt').write_text(text)
    sys.stdout.write(text)
    print(f'written: {intake}/INTAKE.txt, {intake}/x/rom.gba (read only)')


if __name__ == '__main__':
    main()

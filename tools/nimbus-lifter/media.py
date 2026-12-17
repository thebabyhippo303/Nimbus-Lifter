# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Read a local disc without writing user-controlled member names to the filesystem."""
import hashlib
import re
import sys
import zipfile
from pathlib import Path

from profile_io import array, number

ROOT = Path(__file__).resolve().parents[1]


def _member_key(name):
    if not isinstance(name, str):
        raise ValueError("expected an ISO member name")
    parts = name.replace('\\', '/').strip('/').split('/')
    if any(s in ('', '.', '..') for s in parts):
        raise ValueError("invalid ISO member path")
    return '/'.join(parts).upper()


class Disc:
    def __init__(self, path):
        sys.path.insert(0, str(ROOT / 'rr2'))
        import isolist
        f, entries, _ = isolist.walk(path)
        self.file = f
        self.entries = {}
        for name, lba, length, flags in entries:
            if flags & 2:
                continue
            key = _member_key(name)
            if key in self.entries:
                # Multi-extent content may occur in a data container. Never
                # guess an extent when that specific member is requested.
                self.entries[key] = None
            else:
                self.entries[key] = (lba * isolist.SEC, length)

    def read(self, name, limit=128 << 20):
        location = self.entries.get(_member_key(name))
        if not location:
            raise ValueError(f"absent or ambiguous ISO member {name}")
        offset, size = location
        if not 0 < size <= limit:
            raise ValueError(f"invalid ISO member size for {name}")
        self.file.seek(offset)
        buf = self.file.read(size)
        if len(buf) != size:
            raise ValueError("short read in ISO member")
        return buf

    def ps2(self):
        text = self.read('SYSTEM.CNF', 1 << 20).decode('latin1')
        boot = re.findall(r'(?im)^\s*BOOT2\s*=\s*cdrom\d*:\s*([^;\r\n\x00]+)', text)
        if len(boot)!=1:
            raise ValueError("expected one BOOT2 record in SYSTEM.CNF")
        return self.read(boot[0].strip())

    def overlays(self, profile, dst):
        for index, overlay in enumerate(array(profile.options.get('overlays', []), 'overlays')
                                       if 'overlays' in profile.options else
                                       ([profile.options['overlay']] if 'overlay' in profile.options else [])):
            if not isinstance(overlay, dict) or 'member' not in overlay:
                continue
            if 'file' in overlay:
                raise ValueError('choose a file or an ISO member for each overlay')
            raw = self.read(overlay.pop('member'))
            start = number(overlay.pop('skip',0),0,len(raw)-1)
            literal = raw[start:]
            if 'sha256' in overlay and hashlib.sha256(literal).hexdigest()!=overlay.pop('sha256'):
                raise ValueError(f'wrong overlay bytes at index {index}')
            name=dst/f'overlay-{index:03d}.bin'
            name.write_bytes(literal)
            overlay['file']=str(name)


def unpack(profile, dst):
    """Return the actual executable. Profiles may pin both media and image hashes."""
    src = profile.input
    target = profile.target
    with src.open('rb') as f:
        first = f.read(0x440)
        f.seek(16 * 2048)
        iso = f.read(6) == b'\x01CD001'
    if target == 'gc' and first[0x1c:0x20] == b'\xc2\x33\x9f\x3d':
        sys.path.insert(0, str(ROOT/'nimbus-lifter-gc'))
        from gxtex.disc import Disc as Cube
        with Cube(src, load_fst=False) as disc:
            data = disc.main_dol()
        name = 'main.dol'
    elif target == 'gba' and first[:4] == b'PK\x03\x04':
        sys.path.insert(0, str(ROOT/'nimbus-lifter-gba'))
        import agb_intake
        try:
            _, data = agb_intake.read_rom(src)
        except (SystemExit, zipfile.BadZipFile, RuntimeError) as exc:
            raise ValueError(f"invalid cartridge archive: {exc}") from exc
        name = 'cartridge.gba'
    elif target in ('ps2', 'psp') and iso:
        disc=Disc(src)
        try:
            if target=='ps2':
                data=disc.ps2()
                disc.overlays(profile,dst)
                irx = profile.options.get('irx')
                if isinstance(irx,dict):
                    for i,mod in enumerate(array(irx.get('modules'),'modules')):
                        if not isinstance(mod,dict) or 'member' not in mod:
                            continue
                        if 'file' in mod:
                            raise ValueError('choose one IRX input per entry')
                        name = _member_key(mod.pop('member'))
                        member = dst/f'module-{i:03d}.bin'
                        member.write_bytes(disc.read(name))
                        mod['file'] = str(member)
                        mod.setdefault('name',Path(name).stem)
            else:
                if 'pack_member' in profile.options:
                    key = _member_key(profile.options.pop('pack_member'))
                    location = disc.entries.get(key)
                    if not location or location[0] % 2048:
                        raise ValueError('invalid PSP pack member')
                    if set(profile.options) & {'overlays','pack_extent','iso','archive','archive_member'}:
                        raise ValueError('pack_member conflicts with an explicit archive or overlay table')
                    profile.packed_region = location
                elif profile.options.get('overlay_format')=='mwo3':
                    if 'archive_member' in profile.options:
                        if 'archive' in profile.options:
                            raise ValueError("provide a single overlay archive")
                        archive=dst/'overlay-archive.bin'
                        archive.write_bytes(disc.read(profile.options.pop('archive_member')))
                        profile.options['archive']=str(archive)
                elif 'overlays' in profile.options:
                    if 'iso' in profile.options:
                        raise ValueError("packed overlays already use the input ISO")
                    profile.options['iso']=str(src)
                if 'executable' in profile.options:
                    if 'image_sha256' not in profile.options:
                        raise ValueError("a separate PSP executable requires image_sha256")
                    supplied=profile.pop_file('executable')
                    if supplied.stat().st_size > 128 << 20:
                        raise ValueError("oversize PSP executable")
                    data=supplied.read_bytes()
                else:
                    data=disc.read('PSP_GAME/SYSDIR/BOOT.BIN')
                    if not data.startswith(b'\x7fELF'):
                        raise ValueError("no plain BOOT.BIN; supply an extracted executable and image_sha256")
            name='main.elf'
        finally:
            disc.file.close()
    else:
        return src
    image=dst/name
    image.write_bytes(data)
    return image

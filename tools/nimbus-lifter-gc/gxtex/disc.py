"""GameCube disc image (raw .iso/.gcm) reader: boot header, FST listing, file reads. Opened read-only."""
import struct


class DiscEntry:
    __slots__ = ('path', 'offset', 'size')

    def __init__(self, path, offset, size):
        self.path, self.offset, self.size = path, offset, size

    def __repr__(self):
        return f'DiscEntry({self.path!r}, 0x{self.offset:x}, {self.size})'


class Disc:
    def __init__(self, path, *, load_fst=True):
        self.path = path
        self.f = open(path, 'rb')
        hdr = self._read(0, 0x440)
        self.game_id = hdr[0:6].decode('ascii', 'replace')
        if struct.unpack_from('>I', hdr, 0x1C)[0] != 0xC2339F3D:
            raise ValueError(f'{path}: not a GameCube disc image (missing magic 0xC2339F3D)')
        self.title = hdr[0x20:0x400].split(b'\0')[0].decode('latin1')
        self.dol_offset, self.fst_offset, self.fst_size = struct.unpack_from('>III', hdr, 0x420)
        self.files = self._parse_fst() if load_fst else []
        self.by_path = {e.path.lower(): e for e in self.files}

    def _read(self, off, n):
        self.f.seek(off)
        return self.f.read(n)

    def main_dol(self):
        """Read executable sections only, after checking the header and extent."""
        hdr = self._read(self.dol_offset, 0x100)
        if self.dol_offset < 0x440 or len(hdr) != 0x100:
            raise ValueError("invalid DOL header location")
        offsets = struct.unpack_from(">18I", hdr)
        sizes = struct.unpack_from(">18I", hdr, 0x90)
        size = max((offset+n for offset,n in zip(offsets,sizes) if n), default=0)
        if not 0x100 < size <= 64*1024*1024:
            raise ValueError("invalid DOL extent")
        data = self._read(self.dol_offset, size)
        if len(data) != size:
            raise ValueError("truncated DOL in disc")
        return data

    def _parse_fst(self):
        fst = self._read(self.fst_offset, self.fst_size)
        n = struct.unpack_from('>I', fst, 8)[0]
        strtab = fst[n * 12:]

        def name(o):
            return strtab[o:strtab.index(b'\0', o)].decode('latin1')

        out = []
        prefix, ends = [''], [n]
        for i in range(1, n):
            while i >= ends[-1]:
                ends.pop(); prefix.pop()
            w0, a, b = struct.unpack_from('>III', fst, i * 12)
            nm = name(w0 & 0xFFFFFF)
            if w0 >> 24:
                prefix.append(prefix[-1] + nm + '/'); ends.append(b)
            else:
                out.append(DiscEntry(prefix[-1] + nm, a, b))
        return out

    def read(self, entry):
        if isinstance(entry, str):
            entry = self.by_path[entry.lower()]
        return self._read(entry.offset, entry.size)

    def close(self):
        self.f.close()

    def __enter__(self):
        return self

    def __exit__(self, *a):
        self.close()

#!/usr/bin/env python3
"""afsnames.py: GvsG AFS reader WITH the name table (AFS\\0, n, n*(off,size), then (nt_off,nt_size) pointer, name table = n x 48 B: 32 B name + 16 B date/size).
usage: afsnames.py ARCHIVE -> prints idx off size name. Library: toc(path) -> [(name, off, size)]. Parent idea: tools/sbar/afs.py (which also reads the name table)."""
import sys, struct
def toc(path):
    with open(path, 'rb') as f:
        d = f.read(8); assert d[:4] == b'AFS\0', d
        n = struct.unpack('<I', d[4:])[0]; t = struct.unpack('<%dI' % (2 * n), f.read(8 * n))
        nt = struct.unpack('<II', f.read(8)); names = [''] * n
        if nt[0]:
            f.seek(nt[0]); b = f.read(nt[1])
            for i in range(n): names[i] = b[i * 48:i * 48 + 32].split(b'\0')[0].decode('latin1')
    return [(names[i], t[2 * i], t[2 * i + 1]) for i in range(n)]
if __name__ == '__main__':
    for i, (nm, o, s) in enumerate(toc(sys.argv[1])): print(i, o, s, nm, sep='\t')

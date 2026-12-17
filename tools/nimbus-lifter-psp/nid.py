# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""PSP NID helpers.

NID = first 4 bytes of SHA-1(function name), read little-endian.
Name tables are built ONLY from allowed sources:
  * BSD-3 pspsdk headers (*.h under src/, never tools/)
  * MIT uOFW (include/ and src/ identifiers)
  * names read from the executable itself
No GPL NID/name tables are used.
"""
import hashlib
import os
import re
import struct

_IDENT = re.compile(r'\b([A-Za-z_][A-Za-z0-9_]{2,})\s*\(')
_IDENT_ANY = re.compile(rb'(?:sce|Sce)[A-Za-z0-9_]{3,}')
# names with fixed NIDs of the module entry points
EXTRA_NAMES = ["module_start_thread_parameter", "module_stop_thread_parameter", "module_sdk_version", "module_start", "module_stop", "module_reboot_before",
               "module_reboot_phase", "module_bootstart",
               "module_info", "syslib_exports"]


def nid_of(name):
    if isinstance(name, str):
        name = name.encode()
    return struct.unpack('<I', hashlib.sha1(name).digest()[:4])[0]


def _scan_text(text, out):
    for m in _IDENT.finditer(text):
        out.add(m.group(1))


def collect_names_from_tree(root, exts, skip_dirs=("tools", ".git")):
    """Collect candidate identifiers (anything followed by '(') from files."""
    names = set()
    for dp, dn, fn in os.walk(root):
        dn[:] = [d for d in dn if d not in skip_dirs]
        for f in fn:
            if f.endswith(exts):
                try:
                    with open(os.path.join(dp, f), 'r', errors='replace') as fh:
                        _scan_text(fh.read(), names)
                except OSError:
                    pass
    return names


def collect_names_from_binary(data):
    """sce*/Sce* identifiers present as strings in a binary."""
    return {m.group(0).decode('ascii', 'replace') for m in _IDENT_ANY.finditer(data)}


def build_table(pspsdk_root=None, uofw_root=None, binary=None):
    """Return {nid: name}. First name wins on (unlikely) collisions."""
    cands = set(EXTRA_NAMES)
    if pspsdk_root:
        cands |= collect_names_from_tree(pspsdk_root, ('.h',))
    if uofw_root:
        for sub in ('include', 'src'):
            p = os.path.join(uofw_root, sub)
            if os.path.isdir(p):
                cands |= collect_names_from_tree(p, ('.h', '.c'))
    if binary is not None:
        cands |= collect_names_from_binary(binary)
    table = {}
    for n in sorted(cands):
        table.setdefault(nid_of(n), n)
    return table

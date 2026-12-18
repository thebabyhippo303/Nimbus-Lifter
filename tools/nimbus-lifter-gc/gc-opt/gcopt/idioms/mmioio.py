# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""mmio-io: profile-guided runtime MMIO check for the fast (fastmem) core architecture.

Signature: a function the fastmem diagnostic run (host `GC_FM_DIAG=1`, lines `[fastmem] site func_XXXXXXXX+0x..: N`)
reports as faulting: it reaches hardware registers (0xCC000000) through computed addresses, which the fast CPU
header's compile-time check (SAGAS_MMIO_CONST) cannot see, so every such access takes a SIGSEGV round trip.
Typical on SDK code that keeps register bases in pointer globals (Budokai 2: 291k faults in 30 s, 0 in Sagas).

Transform: in those functions only, mem_read{8,16,32,64}( / mem_write{8,16,32,64}( become the header's _io
variants, which test `SAGAS_IS_IO(addr)` at run time and call the slow accessor directly. All other functions
keep the zero-cost fastmem path.

Exactness: the _io variant calls the same ppc_mem_*_slow accessor (and SAGAS_GP_TRY for gather-pipe stores) that
the host's fault handler emulates after the fault, so the guest-visible effect is identical by construction; only
the trap disappears. Needs the fast header (runtime/nimbus-cpu/fast/cpu.h, Sagas inc-opt9); a plain-header build
has no _io accessors.
"""
import re

NAME = 'mmio-io'
ACCESS = re.compile(r'\bmem_(read|write)(8|16|32|64)\(')
SITE = re.compile(r'\[fastmem\] site (func_[0-9A-Fa-f]{8})\+0x[0-9a-f]+ .*: (\d+)')


def load_sites(path, min_faults=1):
    """function -> faults from one or more diagnostic logs (comma separated paths)"""
    out = {}
    for p in path.split(','):
        for line in open(p, errors='replace'):
            m = SITE.search(line)
            if m and int(m.group(2)) >= min_faults:
                out[m.group(1)] = out.get(m.group(1), 0) + int(m.group(2))
    return out


def transform_text(text, fname, io_funcs):
    fn = fname[:-2] if fname.endswith('.c') else fname
    if fn not in io_funcs:
        return text, []
    new, n = ACCESS.subn(lambda m: 'mem_%s%s_io(' % (m.group(1), m.group(2)), text)
    if not n:
        return text, []
    return new, [{'status': 'applied', 'accessors': n, 'faults': io_funcs[fn]}]

#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""core_gate.py pre LIFTDIR HLE_SRC DETFLAGS | core_gate.py post COMPILED_CORE
Owner 2026-11-08: a PS2 core cannot be compiled unless it follows Infinite World. Run by build_lifted.sh: `pre` before anything compiles, `post` on the linked core (which is deleted on failure)."""
import re, shutil, struct, subprocess, sys
from pathlib import Path

def die(msg): sys.exit('CORE GATE FAILED, core not built: ' + msg)
def tool(name):
    for t in (name + '-20', name):
        if shutil.which(t): return t
    die(name + ' not found')

def elf_blocks(path):
    b = open(path, 'rb').read(); n = len(b) // 4; a = struct.unpack('<%dI' % n, b[:n * 4]); blks = []
    for i, w in enumerate(a):
        if ((w >> 24) & 0x7F) != 0x4A: continue
        ad = w & 0xFFFF; c = (w >> 16) & 0xFF or 256
        if ad >= 0x800 or ad + c > 0x800: continue
        s = i + 1 + ((i + 1) % 2)
        if s + 2 * c > n: continue
        blks.append((i * 4, ad, c, s * 4, b[s * 4:s * 4 + 8 * c]))
    blks.sort(); chains = []; cur = []
    for x in blks:
        if cur and x[0] - (cur[-1][3] + 8 * cur[-1][2]) <= 48: cur.append(x)
        else:
            if cur: chains.append(cur)
            cur = [x]
    if cur: chains.append(cur)
    def end(x): return any(struct.unpack_from('<I', x[4], 8 * q + 4)[0] & 0x40000000 for q in range(x[2]))
    return [x for c in chains if any(end(y) for y in c) for x in c]

def pre(lift, hle, det):
    lift, hle = Path(lift), Path(hle); nat = lift / 'vu1_native.c'
    if not nat.is_file(): die('no generated native VU1 code (vu1_native.c)')
    man = (lift / 'MANIFEST.txt').read_text().split(); files = sorted(f.name for f in lift.glob('vu1n_*.c'))
    if not files or any(f not in man for f in files) or 'vu1_native.c' not in man: die('native VU1 files are not all in the build list')
    if 'vu1_aot.c' in man: die('an interpreter-backed VU1 table is in the build list')
    src = nat.read_text(errors='replace')
    if not re.search(r'k_table = \{ 2,', src): die('VU1 table is not the native type')
    be = lift / 'boot.elf'
    if not be.is_file(): die('lift folder has no boot.elf to check VU1 coverage against')
    def arr(n): return {int(a): [int(x.strip().rstrip('ull'), 16) for x in b.split(',')] for a, b in re.findall(n + r'_(\d+)\[\] = \{ ([^}]*) \}', src)}
    pcs, raw = arr('vnd_pcs'), arr('vnd_raw'); exact = {}; masked = {}
    for k in pcs:
        for pc, w in zip(pcs[k], raw[k]): exact.setdefault(pc, set()).add(w); masked.setdefault(pc, set()).add(w & ~0x7FF)
    blks = elf_blocks(be); miss = 0
    if '"SLES55605"' in (lift / 'dispatch.c').read_text(errors='replace'):
        # 2.2 (owner 2026-11-14, "Skip lifted CPU code", scoped to SLES55605 only): a block whose header address the lifter emitted as a VU0
        # instruction (VU0I(c, word, addr) in the lifted C) is the game's own CPU code that only looks like a VIF1 MPG header, not microcode.
        # The other PS2 games are counted exactly as before (they hold such look-alikes too: IW 64, SDBZ 181, BT3 61 - a later decision).
        vu0 = set()
        for f in lift.glob('tu_*.c'):
            vu0 |= {int(x, 16) for x in re.findall(r'VU0I\(c, 0x[0-9a-f]{8}u, 0x([0-9a-f]{8})u\)', f.read_text(errors='replace'))}
        d = be.read_bytes(); phoff = struct.unpack_from('<I', d, 0x1C)[0]; segs = []
        for i in range(struct.unpack_from('<H', d, 0x2C)[0]):
            t, off, va, pa, fs = struct.unpack_from('<5I', d, phoff + 32 * i)
            if t == 1 and fs: segs.append((off, va, fs))
        def va_of(off): return next((v + off - o for o, v, fs in segs if o <= off < o + fs), None)
        cpu = [x for x in blks if va_of(x[0]) in vu0]
        blks = [x for x in blks if va_of(x[0]) not in vu0]
        print(f'core gate (pre): SLES55605: {len(cpu)} look-alike blocks in lifted CPU code not counted (owner 2026-11-14)')
    for off, ad, n, s, code in blks:
        for q in range(n):
            w = int.from_bytes(code[8 * q:8 * q + 8], 'little')
            if w not in exact.get(ad + q, ()) and (w & ~0x7FF) not in masked.get(ad + q, ()): miss += 1
    if not blks or miss: die(f'VU1 coverage of the ELF is not 100% ({miss} pairs missing in {len(blks)} blocks)')
    flags = open(det).read().split()
    for f in ('-ffp-contract=off',):
        if f not in flags: die('determinism flags lack ' + f)
    t = '\n'.join((hle / f).read_text(errors='replace') for f in ('ps2_gs.c', 'ps2_gsq.c', 'ps2_vu1.c'))
    for n in ('gif_feed', 'ps2_gs_gif_run', 'ps2_gs_path3', 'ps2_gif_path1', 'ps2_gsq_gif'):
        if not re.search(r'\b' + n + r'\s*\(', t): die('raw GIF path is missing ' + n)
    if 'ps2_gif_path1(m, qaddr)' not in (hle / 'ps2_vu1.c').read_text(errors='replace'): die('VU1 XGKICK does not go down the raw GIF path')
    gen = (Path(__file__).parent / 'vu1native.py').read_text(errors='replace')
    if 'set(A) != set(B)' not in gen: die('vu1native.py merge_variants can fold programs with different reaches')
    if 'def full_reach' not in gen or 'extra_starts' not in gen[gen.index('def full_reach'):gen.index('def full_reach') + 400]: die('vu1native.py does not key on dynamic jump starts')
    v = (hle / 'ps2_vu1.c').read_text(errors='replace')
    if not re.search(r'for \(uint32_t k = 0; k < 2048; k\+\+\) \{ uint64_t w; memcpy\(&w, imem\(m\) \+ 8 \* k, 8\); h = ', v): die('VU1 capture does not key on the full VU1 memory image')
    print(f'core gate (pre): pass, {len(files)} native VU1 programs, {len(blks)} ELF blocks 100% covered, raw GIF path present, generator rules hold')

def post(core):
    data = open(core, 'rb').read(); KICK = 'ps2_vu1_kick'
    for s in (b'vu1_run_interp', b'vu1_run_fast', b'vu1_verify_run', b'pre-decoded fast path', b'nimbus_ps2_vu1_interp'):
        if s in data: die('interpreter fallback found in the compiled core: ' + s.decode())
    if data[:2] == b'MZ':
        p = subprocess.run([tool('llvm-objdump'), '-p', core], capture_output=True, text=True).stdout
        if KICK not in p: die('core does not import ' + KICK)
        print('core gate (post): pass, imports', KICK, '(Windows import table)'); return
    und = subprocess.run([tool('llvm-nm'), '-D', '--undefined-only', core], capture_output=True, text=True).stdout
    if not re.search(r'\b' + KICK + r'\b', und): die('core does not import ' + KICK)
    dis = subprocess.run([tool('llvm-objdump'), '-d', '--no-show-raw-insn', core], capture_output=True, text=True).stdout
    calls = len(re.findall(r'\b(?:call[a-z]*|bl?|jmp[a-z]*)\s+[0-9a-fx]+\s+<' + KICK + r'(?:@plt)?[+>]', dis))
    if not calls: die('core imports ' + KICK + ' but never calls it')
    print('core gate (post): pass,', calls, 'call sites to', KICK, ', no interpreter symbols')

if __name__ == '__main__':
    if sys.argv[1] == 'pre': pre(*sys.argv[2:5])
    elif sys.argv[1] == 'post': post(sys.argv[2])
    else: sys.exit('usage: core_gate.py pre LIFTDIR HLE DETFLAGS | post CORE')

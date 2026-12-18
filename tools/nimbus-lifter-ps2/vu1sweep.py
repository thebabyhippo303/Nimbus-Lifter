#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""vu1sweep.py (Nimbus 2.0, lane VU1): the VU1 sweep record the source gate (tools/releases/2.0/gate20.py, vu1_addresses) needs for the two PS2 games.

Owner order 2026-11-08: "assign a gate to fail any build with a missing VU1 address". A sweep record is a statement produced by a run:
every VU1 microprogram address the game's native VU1 code is entered at while the real host plays real fights is compiled natively, made on the exact
native VU1 source the build ships. This tool makes the record. It never writes a number it did not measure, and it never edits the gate or the native code.

  vu1sweep.py games                                  the table (per game: native file, boot ELF, disc, save, scenarios)
  vu1sweep.py devhost  --tree TREE --out DIR         build the dev host (PS2 sources of TREE, RELEASE off, so NIMBUS_PS2_VU1_AOT_DUMP works) into DIR
  vu1sweep.py run      --game G --host H --core C --iso ISO --tree TREE --work W [--jobs N] [--only a,b] [--list]
                                                     play every scenario headless on the real host and core, with the VU1 image dump on
  vu1sweep.py record   --game G --core C --work W [--out FILE] [--cand CAND]
                                                     static ELF coverage + core binding + every dumped image checked against the native dispatcher
                                                     + the runs' own counters; writes the record the gate reads (FAIL loudly, exit 1, on any miss)
  vu1sweep.py all      (run, then record)
  vu1sweep.py selftest                               the checker catches a missing program / a changed word / a short core (needs --game G --work W)

What the record means (see the lines it writes):
  blocks / fully_covered   the VIF1 MPG microprogram upload blocks in the boot ELF (elfmpg.py's scan) whose every pair is in the native tables (static)
  misses                   static word misses + dumped run-time images (micro memory + entry) no compiled program matches + the host's own native 'miss' counter
  traps / runs             total traps of the headless runs and the number of runs that reached their last frame with a clean end line
  vu1_native_sha256        sha256 of the native VU1 C file the sweep was made on (gate20 compares it with the file it finds)
  core_binds_native        the core under test holds every program array of that file byte for byte (so the runs ran this code)
Every run is HEADLESS (a dev check, not a proof of picture): fights are confirmed from draw counts and screenshot sheets, see the record's run lines.
"""
import argparse, array, hashlib, json, mmap, os, re, shutil, struct, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
DATA = HERE / 'vu1sweep'
HOME = Path.home()

# ---------------------------------------------------------------------------------------------------- the game table
# native / elf / iso paths are the desktop WSL ones the gate (gate20.VU1) and the 1.9 lift work folders use. Game data stays outside ~/nimbus.
GAMES = {
    'SLUS21842': dict(title='Dragon Ball Z: Infinite World', native=HOME / 'Games/PS2/lift/g/vu1_native.c', elf=HOME / 'Games/PS2/SLUS21842/extracted/SLUS_218.42',
                      iso=HOME / 'Games/PS2/iso/IW.iso', save='BASLUS-21842DBZIW', record='vu1-sweep.txt', blocks=271, tag='IW'),
    'SLUS21442': dict(title='Super Dragon Ball Z', native=HOME / 'Games/PS2/SLUS21442/lift/a/vu1_native.c', elf=HOME / 'Games/PS2/SLUS21442/x/SLUS_214.42',
                      iso=HOME / 'Games/PS2/SLUS21442/in-disc/sd.iso', save='BASLUS-21442SDBZ', record='vu1-sweep-SLUS21442.txt', blocks=None, tag='SDBZ'),
    'SLES55605': dict(title='Naruto Shippuden: Ultimate Ninja 5', native=HOME / 'Games/PS2/SLES55605/lift-a13/vu1_native.c', elf=HOME / 'Games/PS2/SLES55605/extracted/SLES_556.05',
                      iso=HOME / 'Games/PS2/SLES55605/intake/Naruto Shippuden - Ultimate Ninja 5.iso', save='BESLES-55605NARUTO5', record='vu1-sweep-SLES55605.txt', blocks=None, tag='UN5'),
    # 2.2 (CORE-OUGI, gate group D): Budokai Tenkaichi 3. Native = the lift of the shipped final core 0ab7f016 (2.1 FINAL f1, MASTER-TOOL-MIRROR/tools/releases/2.2/ps2_games.json:101):
    # lift v2 (= c1 + three view hooks), its vu1_native.c is the --fast form 5431a66c ('vu1native.py 1f c3ece85fdfe0ed68', the id the core carries).
    # ~/bt3-port/lift/a (565cd047, INTAKE.md:127) is the reference form of the same programs and is NOT what the core holds.
    # UN5 above: lift-a13 = the lift of the shipped dev / release core a29 (build-a29 CORE-PROVENANCE + the core's 'vu1native.py 1f 8d369b041426b22b').
    'SLUS21678': dict(title='Dragon Ball Z: Budokai Tenkaichi 3', native=HOME / 'bt3-native/view/lift-v2/vu1_native.c', elf=HOME / 'Games/PS2/SLUS21678/extracted/SLUS_216.78',
                      iso=HOME / 'Games/PS2/SLUS21678/intake/Dragon Ball Z - Budokai Tenkaichi 3 (USA) (En,Ja).iso', save='BASLUS-21678DBZT3', record='vu1-sweep-SLUS21678.txt', blocks=None, tag='BT3'),
    # 2.4 (OPUS, CARBON radio #305): Yu Yu Hakusho Forever (Japan). Native = lift y9 (the first core with every fight-path program; 42 JR targets).
    'SLPS25499': dict(title='Yu Yu Hakusho Forever', native=HOME / 'Games/PS2/SLPS25499/lift-y14/vu1_native.c', vu0_native=HOME / 'Games/PS2/SLPS25499/lift-y14/vu0_native.c',   # 2.4: the y14 core's lift (--fast); the VU0 row (owner 2026-11-25)
                      elf=HOME / 'Games/PS2/SLPS25499/extracted/SLPS_254.99',
                      iso=HOME / 'Games/PS2/SLPS25499/intake/Yuu Yuu Hakusho Forever (Japan).iso', save='BISLPS-25499-sys', record='vu1-sweep-SLPS25499.txt', blocks=None, tag='YYH'),
}

def sha256_file(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''): h.update(b)
    return h.hexdigest()

def die(msg, code=1):
    print('VU1 SWEEP FAILED: ' + msg, file=sys.stderr); sys.exit(code)

# ---------------------------------------------------------------------------------------------------- the native VU1 file: tables and dispatcher
class Native:
    """The generated vu1_native.c: program tables (pcs/raw/msk per program), the entry lists (vne_XXX) and the native_run switch. Parsed, never edited."""
    def __init__(self, path):
        self.path = Path(path); data = self.path.read_bytes(); self.sha = hashlib.sha256(data).hexdigest(); src = data.decode(errors='replace')
        def arr(name, hexw):
            return {int(n): [int(x.strip().rstrip('ul'), 16) for x in b.split(',') if x.strip()] for n, b in re.findall(name + r'_(\d+)\[\] = \{ ([^}]*) \}', src)}
        self.pcs = arr('vnd_pcs', 3); self.raw = arr('vnd_raw', 16); self.msk = arr('vnd_msk', 16)
        if not self.pcs or sorted(self.pcs) != sorted(self.raw) or sorted(self.pcs) != sorted(self.msk): die(f'{path}: program tables missing or unequal (pcs/raw/msk)')
        for k in self.pcs:
            if not (len(self.pcs[k]) == len(self.raw[k]) == len(self.msk[k])): die(f'{path}: program {k} has unequal pcs/raw/msk lengths')
        self.nprog = len(self.pcs); self.npairs = sum(len(v) for v in self.pcs.values())
        self.fn = []   # program function names in vnp[] order
        # the picker's own program order: vnp[] = { fn, pcs, raws, msks, n } by index
        m = re.search(r'static const VnProg vnp\[\] = \{(.*?)\};', src, re.S)
        order = re.findall(r'\{ \w+, vnd_pcs_(\d+), vnd_raw_(\d+), vnd_msk_(\d+), (\d+) \}', m.group(1)) if m else []
        self.fn = re.findall(r'\{ (vu1n_\w+), vnd_pcs_', m.group(1)) if m else []
        self.fast = False
        if m and not order:   # 2.2: the --fast form (vu1native.py --fast): vnp[] = { fn, vnrg_i, runs, vnmk_i | 0, masked }; the debug arrays vnd_* hold the same pairs in the same order
            fo = re.findall(r'\{ (vu1n_\w+), vnrg_(\d+), (\d+), (?:vnmk_(\d+)|0), (\d+) \}', m.group(1))
            rg = {int(n): re.findall(r'\{ 0x([0-9a-f]{3}), (\d+), vnd_raw_\d+ \+ \d+ \}', b) for n, b in re.findall(r'vnrg_(\d+)\[\] = \{ ([^}]*\}(?:, \{[^}]*\})*) \}', src)}
            ok = len(fo) == self.nprog
            for i, (fn, ri, nr, mi, nm) in enumerate(fo):
                if not ok: break
                ok = int(ri) == i and (not mi or int(mi) == i) and len(rg.get(i, [])) == int(nr) and sum(int(c) for _, c in rg.get(i, [])) + int(nm) == len(self.pcs[i])
            if not ok: die(f'{path}: the --fast vnp[] table does not match the program arrays')
            self.fn = [x[0] for x in fo]; self.fast = True
        elif len(order) != self.nprog or any(not (a == b == c) or int(a) != i or int(n) != len(self.pcs[int(a)]) for i, (a, b, c, n) in enumerate(order)):
            die(f'{path}: the vnp[] table does not match the program arrays')
        self.ent = {int(e, 16): [int(x) for x in b.split(',') if x.strip()] for e, b in re.findall(r'vne_([0-9a-f]{3})\[\] = \{ ([^}]*) \}', src)}
        # native_run: case 0xEEE: return vn_pick(m, v, I, 0xEEE, vne_EEE, N);  everything else returns 3 (a miss)
        body = src[src.find('static int native_run('):]
        self.cases = {}
        for e, tgt, n in re.findall(r'^    case 0x([0-9a-f]{3}): return vn_pick\(m, v, I, 0x[0-9a-f]{3}, vne_([0-9a-f]{3}), (\d+)\);', body, re.M):
            lst = self.ent.get(int(tgt, 16))
            if lst is None or len(lst) != int(n): die(f'{path}: case {e} names entry list {tgt} of the wrong size')
            self.cases[int(e, 16)] = lst
        ncase = len(re.findall(r'^    case 0x[0-9a-f]{3}:', body, re.M))
        if ncase != len(self.cases) or not self.cases: die(f'{path}: {ncase - len(self.cases)} native_run cases are not plain vn_pick dispatches')
        mt = re.search(r'k_table = \{ 2, (\d+), (\d+), 0,', src)
        self.table = (int(mt.group(1)), int(mt.group(2))) if mt else None
        if self.table != (self.nprog, self.npairs): die(f'{path}: k_table says {self.table}, the arrays hold {(self.nprog, self.npairs)}')
        self.any = {}   # pc -> set of (raw, msk): the static question "is this word compiled at this address"
        for k in self.pcs:
            for pc, w, m_ in zip(self.pcs[k], self.raw[k], self.msk[k]): self.any.setdefault(pc, set()).add((w, m_))

    def word_ok(self, pc, w):
        return any(((w ^ r) & m) == 0 for r, m in self.any.get(pc, ()))

    def pick(self, imem, entry):
        """what native_run + vn_pick do: the first program of the entry's list whose every pair matches micro memory (under its masks); None = return 3 (a miss)"""
        lst = self.cases.get(entry & 0x7FF)
        if lst is None: return None, 'no native_run case for this entry'
        best = (-1, None)
        for c in lst:
            ok = 0; pcs = self.pcs[c]; raw = self.raw[c]; msk = self.msk[c]
            for p, r, m in zip(pcs, raw, msk):
                if ((int.from_bytes(imem[8 * p:8 * p + 8], 'little') ^ r) & m) == 0: ok += 1
            if ok == len(pcs): return c, None
            if ok > best[0]: best = (ok, c)
        return None, f'no compiled program matches micro memory (best {best[0]}/{len(self.pcs[best[1]]) if best[1] is not None else 0} pairs of program {best[1]}, {len(lst)} candidates)'

# ---------------------------------------------------------------------------------------------------- static: the MPG blocks of the boot ELF
def elf_blocks(path):
    """elfmpg.py's scan, without numpy: every VIF1 MPG upload in the file, grouped into the chains the game sends together; only chains holding an end marker."""
    b = Path(path).read_bytes(); a = array.array('I'); a.frombytes(b[:len(b) & ~3])
    if sys.byteorder != 'little': a.byteswap()
    blks = []
    for i, w in enumerate(a):
        if ((w >> 24) & 0x7F) != 0x4A: continue
        ad = w & 0xFFFF; n = (w >> 16) & 0xFF or 256
        if ad >= 0x800 or ad + n > 0x800: continue
        s = i + 1 + ((i + 1) % 2)
        if s + 2 * n > len(a): continue
        blks.append((i * 4, ad, n, s * 4, b[s * 4:s * 4 + 8 * n]))
    blks.sort(); chains = []; cur = []
    for x in blks:
        if cur and x[0] - (cur[-1][3] + 8 * cur[-1][2]) <= 48: cur.append(x)
        else:
            if cur: chains.append(cur)
            cur = [x]
    if cur: chains.append(cur)
    has_end = lambda x: any(struct.unpack_from('<I', x[4], 8 * q + 4)[0] & 0x40000000 for q in range(x[2]))
    return [c for c in chains if any(has_end(x) for x in c)]

# lower-word fields the game's EE code may patch into micro memory after an upload (an immediate for that opcode): branch targets and load/store offsets (imm11, bits 0-10),
# IADDIU / ISUBIU (imm15 = bits 0-10 and 21-24). Everything else, every upper word, the special group (lower op 0x40) and a word whose I bit makes the lower half a literal,
# must match exactly. (Orchestrator ruling 2026-11-09 night: strict rule; the 1.8 rule was w & ~0x7FF on the whole pair.)
IMM_FIELD = {0x00: 0x7FF, 0x01: 0x7FF, 0x04: 0x7FF, 0x05: 0x7FF, 0x08: 0x1E007FF, 0x09: 0x1E007FF,
             0x20: 0x7FF, 0x21: 0x7FF, 0x28: 0x7FF, 0x29: 0x7FF, 0x2C: 0x7FF, 0x2D: 0x7FF, 0x2E: 0x7FF, 0x2F: 0x7FF}
def imm_mask(w):
    hi = w >> 32; lo = w & 0xFFFFFFFF
    if hi & 0x80000000: return 0   # I bit: the lower half is a float literal, not an instruction
    return IMM_FIELD.get(lo >> 25, 0)

def lookalike_offsets(nat, elf):
    """2.2 (owner 2026-11-14 "Skip lifted CPU code", SLES55605 only; the same test as MASTER-TOOL-MIRROR/tools/ps2recomp/core_gate.py:46-62): the ELF offsets of MPG-looking
    blocks whose header address the lifter emitted as a VU0 instruction (VU0I(c, word, addr) in the lift's tu_*.c) = the game's own CPU code that only
    looks like a VIF1 MPG header. Empty for every other game (their lifts' dispatch.c does not name SLES55605)."""
    lift = Path(nat.path).parent; disp = lift / 'dispatch.c'
    if not disp.is_file() or '"SLES55605"' not in disp.read_text(errors='replace'): return set()
    vu0 = set()
    for f in lift.glob('tu_*.c'): vu0 |= {int(x, 16) for x in re.findall(r'VU0I\(c, 0x[0-9a-f]{8}u, 0x([0-9a-f]{8})u\)', f.read_text(errors='replace'))}
    d = Path(elf).read_bytes(); phoff = struct.unpack_from('<I', d, 0x1C)[0]; segs = []
    for i in range(struct.unpack_from('<H', d, 0x2C)[0]):
        t, off, va, pa, fs = struct.unpack_from('<5I', d, phoff + 32 * i)
        if t == 1 and fs: segs.append((off, va, fs))
    def va_of(off): return next((v + off - o for o, v, fs in segs if o <= off < o + fs), None)
    return {x[0] for c in elf_blocks(elf) for x in c if va_of(x[0]) in vu0}

def static_cover(nat, elf):
    """per ELF block word: 'exact' = a compiled pair at that address equals it under the compiled masks; 'imm' = it differs from a compiled pair there only in an immediate field of its
    lower opcode (imm_mask); 'lenient' = it differs only in the low 11 bits of the pair (the 1.8 sweep's rule) but not in an immediate field; anything else is a gap.
    fully_covered (strict) = blocks with only exact/imm words; fully_covered_lenient = the old 1.8 number, printed beside it for one release."""
    chains = elf_blocks(elf); blocks = [x for c in chains for x in c]
    skip = lookalike_offsets(nat, elf); blocks = [x for x in blocks if x[0] not in skip]   # 2.2: core_gate.py's SLES55605 rule (look-alike blocks in lifted CPU code)
    full = full_len = exact_full = 0; exact_words = imm_words = len_words = gap_words = 0; missing = []; lenient_only = []; lenient_list = []; block_bad = []
    for off, ad, n, s, code in blocks:
        gaps = []; len_ = []; pat = 0
        for q in range(n):
            w = int.from_bytes(code[8 * q:8 * q + 8], 'little'); pc = ad + q
            if nat.word_ok(pc, w): exact_words += 1; continue
            cands = nat.any.get(pc, ())
            im = imm_mask(w)
            if any(((w ^ r) & m & ~im) == 0 for r, m in cands): imm_words += 1; pat += 1; continue
            if any(((w ^ r) & ~0x7FF) == 0 for r, m in cands): len_words += 1; len_.append(pc); lenient_list.append((off, ad, n, pc, w)); continue
            gap_words += 1; gaps.append(pc)
        block_bad.append((off, [('len', pc_, ) for pc_ in len_], len(gaps)))
        full += not gaps and not len_; full_len += not gaps; exact_full += (not gaps and not len_ and not pat)
        if gaps or len_: missing.append((off, ad, n, len(gaps) + len(len_), (gaps + len_)[0]))
        if len_ and not gaps: lenient_only.append((off, ad, n, len(len_), len_[0]))
    return dict(chains=len(chains), blocks=len(blocks), lookalike_skipped=len(skip), full=full, full_lenient=full_len, exact_full=exact_full, exact_words=exact_words, imm_words=imm_words, lenient_words=len_words,
                miss_words=gap_words, missing=missing, lenient_only=lenient_only, lenient_list=lenient_list, strict_full=full, block_bad=block_bad, uniq=len({(x[1], x[4]) for x in blocks}))

# ---------------------------------------------------------------------------------------------------- the core runs this native code
def core_binds(nat, core, fold_ones=False):
    """every program array of the native file (pcs, raw, msk) is in the core, byte for byte: the runs below ran this code, not another build's.
    fold_ones (2.4, the VU0 row only): a msk array that is all ones carries nothing and the compiler folds it out of the compare (YYH's VU0 program), so it is not looked for"""
    with open(core, 'rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as mm:
        lost = []
        for k in range(nat.nprog):
            arrs = (('raw', nat.raw[k], '<Q'),) if getattr(nat, 'fast', False) else (('pcs', nat.pcs[k], '<I'), ('raw', nat.raw[k], '<Q'), ('msk', nat.msk[k], '<Q'))   # 2.2: the --fast dispatcher reads only the raw words (ranges into vnd_raw); pcs / msk are debug arrays the linker drops
            for nm, vals, fmt in arrs:
                if fold_ones and nm == 'msk' and all(v == 0xFFFFFFFFFFFFFFFF for v in vals): continue
                blob = b''.join(struct.pack(fmt, v) for v in vals)
                if mm.find(blob) < 0: lost.append(f'{nm}_{k}')
    return lost

# ---------------------------------------------------------------------------------------------------- run-time: dumped micro-memory images against the dispatcher
def read_dump(d):
    """NIMBUS_PS2_VU1_AOT_DUMP directory: programs.txt 'key entry' lines and <key>.imem (the whole 16 KB micro memory when the program was entered)"""
    out = []; p = Path(d) / 'programs.txt'
    if not p.is_file(): return out
    for ln in p.read_text().splitlines():
        t = ln.split()
        if len(t) == 2: out.append((t[0], int(t[1], 16)))
    return out

def check_dumps(nat, dirs):
    """every distinct (micro-memory image, entry) of every dump directory is run through the dispatcher once; a miss is listed for EVERY directory (scenario) that met it"""
    seen = {}; misses = []; entries = set(); picked = set()
    for d in dirs:
        for key, ent in read_dump(d):
            if (key, ent) not in seen:
                f = Path(d) / (key + '.imem'); im = f.read_bytes() if f.is_file() else b''
                if len(im) != 16384: seen[(key, ent)] = (None, 'imem file missing or short')
                else:
                    c, why = nat.pick(im, ent); seen[(key, ent)] = (c, why)
                    if c is not None: entries.add(ent); picked.add(c)
                    else: entries.add(ent)
            c, why = seen[(key, ent)]
            if c is None and not any(m[0] == d and m[1] == key and m[2] == ent for m in misses): misses.append((d, key, ent, why))
    return dict(images=len(seen), entries=sorted(entries), picked=len(picked), misses=misses, distinct_misses=len({(k, e) for _, k, e, _ in misses}))

def unexecuted_words(nat, st, dirs):
    """Orchestrator ruling (option B): an ELF word that is not exact/immediate-covered counts as 'present in run-time images, on no executed path' only when (1) at least one dumped run-time micro-memory
    image holds exactly that word at that address, and (2) every such image was matched by a compiled program that does not contain that address (so the run never needed the word).
    Anything else stays an uncovered gap. Returns (listed words, still-uncovered words)."""
    want = {(pc, w) for _o, _a, _n, pc, w in st['lenient_list']}; ev = {k: [0, True] for k in want}   # (pc,w) -> [images holding it, all of them matched by a program without pc]
    seen = set()
    for d in dirs:
        for key, ent in read_dump(d):
            if (key, ent) in seen: continue
            seen.add((key, ent)); f = Path(d) / (key + '.imem')
            if not f.is_file(): continue
            im = f.read_bytes()
            if len(im) != 16384: continue
            hits = [k for k in want if int.from_bytes(im[8 * k[0]:8 * k[0] + 8], 'little') == k[1]]
            if not hits: continue
            c, _why = nat.pick(im, ent)
            for k in hits:
                ev[k][0] += 1
                if c is None or k[0] in set(nat.pcs[c]): ev[k][1] = False
    listed = []; open_ = []
    for o, a, n, pc, w in st['lenient_list']:
        cnt, ok = ev[(pc, w)]
        (listed if cnt > 0 and ok else open_).append((o, a, n, pc, w, cnt))
    return listed, open_

# ---------------------------------------------------------------------------------------------------- scenarios: the play that reaches fights
B = dict(SELECT=0x0100, L3=0x0200, R3=0x0400, START=0x0800, UP=0x1000, RIGHT=0x2000, DOWN=0x4000, LEFT=0x8000,
         L2=0x0001, R2=0x0002, L1=0x0004, R1=0x0008, TRI=0x0010, O=0x0020, X=0x0040, SQ=0x0080)
def mask(s):
    m = 0
    for t in s.split('+'): m |= B[t]
    return m

def compile_events(text, loader):
    """the 1.8 plan format (CORE run 4 sweep driver sw.py): boot | start N | w N | p BTN[+BTN] [H] | p2 | hold | rel | a LX LY RX RY N | shot NAME | end N.
    Added here: 'include NAME [until N]' = the events of plan NAME (frames below N) first, then this plan continues at frame N. That stands in for the NPS2
    states the 1.8 sweeps started from (the host refuses a state made by another build): the same pad timeline, replayed from the disc boot.
    'boot' = disc boot, title, Load Game with the bundled card, main menu at frame 9800. Returns (events per port, last frame)."""
    f = 0; ev = {0: [], 1: []}; held = {0: 0, 1: 0}
    for ln in text.splitlines():
        t = ln.split('#')[0].split()
        if not t: continue
        c = t[0]
        if c == 'include':
            sub, sf = compile_events(loader(t[1]), loader)
            until = int(t[3]) if len(t) > 3 and t[2] == 'until' else sf
            for po in (0, 1): ev[po] += [e for e in sub[po] if e[0] < until]
            f = until
        elif c == 'boot':
            ev[0] += [(0, 0), (8900, B['X']), (8906, 0), (9200, B['DOWN']), (9206, 0), (9300, B['X']), (9306, 0)]; ev[1].append((0, 0)); f = 9800
        elif c == 'start':
            if ev[0] and int(t[1]) != f: raise ValueError(f'plan says start {t[1]} but the included part ends at frame {f}')
            f = int(t[1]); ev[0].append((f, 0)); ev[1].append((f, 0))
        elif c == 'w': f += int(t[1])
        elif c in ('p', 'p2'):
            po = 1 if c == 'p2' else 0; h = int(t[2]) if len(t) > 2 else 6
            ev[po].append((f, held[po] | mask(t[1]))); f += h; ev[po].append((f, held[po])); f += 6
        elif c in ('hold', 'hold2'):
            po = 1 if c == 'hold2' else 0; held[po] |= mask(t[1]); ev[po].append((f, held[po]))
        elif c in ('rel', 'rel2'):
            po = 1 if c == 'rel2' else 0; held[po] = 0; ev[po].append((f, 0))
        elif c in ('a', 'a2'):
            po = 1 if c == 'a2' else 0; an = ' '.join(t[1:5]); n = int(t[5])
            ev[po].append((f, held[po], an)); f += n; ev[po].append((f, held[po], '80 80 80 80')); f += 6
        elif c == 'end': f += int(t[1])
    return ev, f

def compile_plan(text, loader=None):
    ev, f = compile_events(text, loader or (lambda n: (DATA / 'iw' / 'plans' / (n + '.plan')).read_text()))
    pads = []
    for po in (0, 1):
        pads.append(''.join(f'{e[0]} {0xffff ^ e[1]:04x}' + (' ' + e[2] if len(e) > 2 else '') + '\n' for e in ev[po]))
    return pads[0], pads[1], f

# Super DBZ Training roster and Versus stage pads (the 1.9 SDBZ lab's mkrp.py / mkvs.py, generators unchanged in substance): headless pad scripts, active-low masks
U, R_, D_, L_, TRI, CIR, X_, SQ, L1, R1, ST = 0x1000, 0x2000, 0x4000, 0x8000, 0x0010, 0x0020, 0x0040, 0x0080, 0x0004, 0x0008, 0x0800
def _mash(out, f, i, tap):
    seq = [SQ, X_, TRI, CIR, L1, SQ | X_]; k = i % 10
    if k < 6: tap(f, seq[k])
    elif k == 6:
        for m in (D_, D_ | R_, R_): tap(f, m, 4); f += 6
        tap(f, SQ)
    elif k == 7:
        for m in (D_, D_ | R_, R_): tap(f, m, 4); f += 6
        tap(f, TRI)
    elif k == 8:
        for m in (L_, D_ | L_, D_, D_ | R_, R_): tap(f, m, 4); f += 6
        tap(f, CIR)
    else:
        for m in (D_, D_ | L_, L_): tap(f, m, 4); f += 6
        tap(f, X_)
    return f + 40
def pad_text(out):
    return '0 ffff\n' + ''.join(f'{f} {0xffff ^ m:04x}\n' for f, m in sorted(out))
def sdbz_roster_pad(r, c):
    """Training mode, P1 cursor moved from Goku (row 2, col 0) to (r, c), COM stays, mashing attacks and motions until frame 12800"""
    out = []
    def tap(f, m, hold=8): out.append((f, m)); out.append((f + hold, 0))
    for f in range(400, 1000, 150): tap(f, X_)
    tap(7700, ST); tap(7900, D_); tap(8020, D_); tap(8200, X_)
    f = 8500; dy = r - 2
    for _ in range(abs(dy)): tap(f, D_ if dy > 0 else U); f += 24
    for _ in range(c): tap(f, R_); f += 24
    tap(8700, X_); tap(8900, X_)
    f = 9700; i = 0
    while f < 12800: f = _mash(out, f, i, tap); i += 1
    return pad_text(out), None, 12900
def sdbz_stage_pads(n):
    """Versus, stage cursor moved n steps right from Random, both players mash until frame 14000"""
    res = []
    for who in ('P1', 'P2'):
        out = []
        def tap(f, m, hold=8): out.append((f, m)); out.append((f + hold, 0))
        if who == 'P1':
            for f in (400, 460, 520, 580, 640, 700, 760, 820): tap(f, X_)
            tap(7700, ST); tap(8000, D_); tap(8100, R_); tap(8200, X_); tap(8700, X_); tap(9000, X_)
        else:
            tap(8850, X_); tap(9150, X_); f = 9330
            for _ in range(n): tap(f, R_); f += 24
            tap(9600, X_)
        f = 10600 if who == 'P1' else 10625; i = 3 if who == 'P2' else 0
        while f < 14000: f = _mash(out, f, i, tap); i += 1
        res.append(pad_text(out))
    return res[0], res[1], 14200

def sdbz_menu_pad(r, c):
    """Super DBZ main menu, cell (row r, column c) of the title menu (Training is row 2 col 0, Versus is row 1 col 1 in the known pads), CROSS to enter it, then a fixed, deterministic
    walk through whatever opens: CROSS presses with D-pad moves between them (never TRIANGLE/CIRCLE, so it does not back out), START now and then. Not guided by a picture: the record
    reports what ran (images, entries, draws), not which mode this was."""
    out = []
    def tap(f, m, hold=8): out.append((f, m)); out.append((f + hold, 0))
    for f in range(400, 1000, 150): tap(f, X_)
    tap(7700, ST)
    f = 7900
    for _ in range(r): tap(f, D_); f += 120
    for _ in range(c): tap(f, R_); f += 120
    tap(8200 + 60 * r + 60 * c, X_)
    f = 8700; i = 0; moves = [D_, R_, D_, L_, U, R_, D_, D_ | R_]
    while f < 16000:
        tap(f, X_); f += 90
        if i % 3 == 2: tap(f, moves[(i // 3 + r * 2 + c) % len(moves)]); f += 60
        if i % 11 == 10: tap(f, ST); f += 60
        i += 1
    return pad_text(out), None, 16100

def un5_roster_pad(r, c, linked=False):
    """2.2 (UN5): boot to Free Battle as vu1sweep/un5/fb2.pad does (CROSS / START through the intro, DOWN at Mode Select), then at the
    "Select Character" screen (field 4450) the 1P cursor (or, linked=True, the Linked Character cursor after the 1P pick) moves down r and right c
    from Naruto (row 0 col 3), CROSS through 2P and "Battle!", then attacks and motions mashed until field 12800 (the COM fights back)."""
    out = []
    def tap(f, m, hold=8): out.append((f, m)); out.append((f + hold, 0))
    for line in (DATA / 'un5' / 'fb2.pad').read_text().splitlines():
        p = line.split()
        if len(p) == 2 and 0 < int(p[0]) < 4450: out.append((int(p[0]), 0xffff ^ int(p[1], 16)))
    f = 4470
    if linked: tap(f, X_); f += 160
    for _ in range(r): tap(f, D_); f += 24
    for _ in range(c): tap(f, R_); f += 24
    f += 40
    while f < 5700: tap(f, X_); f += 150
    i = 0
    while f < 12800: f = _mash(out, f, i, tap); i += 1
    return pad_text(out), None, 12900

def yyh_roster_pad(r1, c1, r2, c2, st):
    """2.4 (YYH, OPUS): boot with the provided save (all 20 fighters, 8 stages) as vu1sweep/yyh/fight1.pad does (CIRCLE / START through the load
    notices and the title, Continue, Mode Select DOWN to Gachinko Fight, Taiman, 1P), then on the 2x10 Character Select (1P cursor on Yusuke, row 0
    col 4; the screen takes input from field ~6600: earlier presses are lost, seen live 2026-11-28) the 1P cursor moves to (r1, c1) and picks
    (CIRCLE, CIRCLE for the "initial state" choice), the COM cursor (it starts on 1P's cell) moves to (r2, c2) and picks the same way (the game
    refuses a same-costume mirror pick, so (r2, c2) != (r1, c1)), the Map Select cursor (up from ~550 fields after the COM pick) moves st right
    and confirms, CIRCLE through the intros, then attacks and motions mashed (the COM fights back) until field 14000."""
    assert (r1, c1) != (r2, c2)
    out = []
    def tap(f, m, hold=6): out.append((f, m)); out.append((f + hold, 0))
    for line in (DATA / 'yyh' / 'fight1.pad').read_text().splitlines():
        p = line.split()
        if len(p) == 2 and not line.startswith('#') and 0 < int(p[0]) < 6600: out.append((int(p[0]), 0xffff ^ int(p[1], 16)))
    def moves(f, dr, dc):
        for _ in range(abs(dr)): tap(f, D_ if dr > 0 else U); f += 16
        for _ in range(abs(dc)): tap(f, R_ if dc > 0 else L_); f += 16
        return f
    f = moves(6620, r1, c1 - 4) + 40; tap(f, CIR); tap(f + 250, CIR)
    f = moves(f + 400, r2 - r1, c2 - c1) + 40; tap(f, CIR); tap(f + 250, CIR)
    g = f + 700
    for _ in range(st): tap(g, R_); g += 16
    g += 60; tap(g, CIR)
    for k in range(1, 6): tap(g + 300 * k, CIR)
    f = g + 1600; i = 0
    while f < 14000: f = _mash(out, f, i, tap); i += 1
    return pad_text(out), None, 14100

def mash_after(pad, start, end):
    """2.2: a recorded pad script (field + active-low word lines) followed by attacks and motions mashed from field start to end (the _mash pattern)"""
    out = [(int(l.split()[0]), 0xffff ^ int(l.split()[1], 16)) for l in pad.splitlines() if len(l.split()) == 2 and int(l.split()[0]) < start]
    def tap(f, m, hold=8): out.append((f, m)); out.append((f + hold, 0))
    f = start; i = 0
    while f < end: f = _mash(out, f, i, tap); i += 1
    return pad_text(out)

def scenario_table(game):
    """name -> dict(kind boot|quick, pad0, pad1 (text or None), frames). Pad texts come from generators or from files in MASTER-TOOL-MIRROR/tools/ps2recomp/vu1sweep/ (small button scripts, no game data)."""
    S = {}
    def add(name, pad0, pad1, frames, kind='boot', note=''):
        S[name] = dict(kind=kind, pad0=pad0, pad1=pad1, frames=frames, note=note)
    if game == 'SLUS21442':
        p3 = (DATA / 'sdbz' / 'p3.pad').read_text()
        add('p3', p3, None, 12500, note='1.9 CORE proof pad: boot, Training, Goku vs Krillin to KO')
        for r in range(5):
            for c in range(4):
                a, b_, fr = sdbz_roster_pad(r, c); add(f'roster-r{r}c{c}', a, b_, fr, note=f'Training, 1P fighter at roster row {r} col {c}')
        for n in range(1, 10):
            a, b_, fr = sdbz_stage_pads(n); add(f'stage-n{n}', a, b_, fr, note=f'Versus, stage {n} steps right of Random, both pads mash')
        for r in range(4):
            for c in range(2):
                a, b_, fr = sdbz_menu_pad(r, c); add(f'menu-r{r}c{c}', a, b_, fr, note=f'main menu cell row {r} col {c}, CROSS, then a fixed unguided walk (no picture: reports what ran, not which mode)')
        for nm in sorted(p.stem for p in (DATA / 'sdbz').glob('qp-*-1.pad')):
            base = nm[:-2]; p1 = (DATA / 'sdbz' / f'{base}-1.pad'); p2 = (DATA / 'sdbz' / f'{base}-2.pad')
            fr = max(int(l.split()[0]) for pp in (p1, p2) for l in pp.read_text().splitlines() if l.strip()) + 100
            add(base, p1.read_text(), p2.read_text() if p2.is_file() else None, fr, kind='quick', note='Quick Play start state (games/SLUS21442/quick-versus), 1P vs 2P fight')
        for p in sorted((DATA / 'sdbz' / 'modes').glob('*.plan')) if (DATA / 'sdbz' / 'modes').is_dir() else []:
            a, b_, fr = compile_plan(p.read_text()); add('mode-' + p.stem, a, b_, fr, note='plan ' + p.name)
    elif game == 'SLES55605':
        add('fb2', (DATA / 'un5' / 'fb2.pad').read_text(), None, 12100, note='Free Battle from boot, default fighters (Naruto + Sakura vs Naruto), CROSS through the fight')
        add('menu3', (DATA / 'un5' / 'menu3.pad').read_text(), None, 9000, note='Master Mode from boot: the 3D village walk and the item menu')
        add('fb2-ougi', (DATA / 'un5' / 'fb2-ougi.pad').read_text(), None, 9000, note='2.2: Free Battle, Naruto linked ultimate jutsu (about field 5950) and its screen grab (6524), back to the fight')
        add('fb3-ougi', (DATA / 'un5' / 'fb3-ougi.pad').read_text(), None, 9000, note='2.2: Free Battle as Sai, three ultimate jutsu (6100, 7100, 8400)')
        for r in range(2):
            for c in range(10):
                a, b_, fr = un5_roster_pad(r, c); add(f'roster-r{r}c{c}', a, b_, fr, note=f'Free Battle, 1P cursor down {r} right {c} from Naruto, attacks mashed')
        for c in range(0, 10, 2):
            a, b_, fr = un5_roster_pad(1, c, linked=True); add(f'linked-r1c{c}', a, b_, fr, note=f'Free Battle, Linked Character cursor down 1 right {c}')
        for nm in sorted(p.stem for p in (DATA / 'un5').glob('qp-*-1.pad')):
            base = nm[:-2]; p1 = (DATA / 'un5' / f'{base}-1.pad'); p2 = (DATA / 'un5' / f'{base}-2.pad')
            fr = max(int(l.split()[0]) for pp in (p1, p2) if pp.is_file() for l in pp.read_text().splitlines() if l.strip()) + 100
            add(base, p1.read_text(), p2.read_text() if p2.is_file() else None, fr, kind='quick', note='Quick Play start state (games/SLES55605/quick-versus), 1P vs 2P fight')
    elif game == 'SLPS25499':   # 2.4 (OPUS): the provided save's full roster in pairs (every fighter once as 1P, once as COM), every stage
        add('fight1', (DATA / 'yyh' / 'fight1.pad').read_text(), None, 13000, note='Gachinko Fight, Taiman, 1P Yusuke vs COM Kuwabara, First Arena, CIRCLE into the fight (the fight from ~9200)')
        cells = [(r, c) for r in range(2) for c in range(10)]
        for k in range(20):
            (r1, c1), (r2, c2) = cells[k], cells[(k + 1) % 20]
            a, b_, fr = yyh_roster_pad(r1, c1, r2, c2, k % 8); add(f'pair-r{r1}c{c1}-r{r2}c{c2}-s{k % 8}', a, b_, fr, note=f'Taiman, 1P ({r1},{c1}) vs COM ({r2},{c2}), stage {k % 8}, attacks mashed')
    elif game == 'SLUS21678':   # 2.2 (CORE-OUGI): the ~/bt3-port pads (boot with the bundled unlocked card), the fight ones mashed on to field 15000
        for nm, fr in (('title1', 5100), ('newgame1', 6400), ('duel1', 6700), ('fight1', 9500)):
            add(nm, (DATA / 'bt3' / f'{nm}.pad').read_text(), None, fr, note=f'~/bt3-port/pads/{nm}.pad from boot')
        for nm, st in (('duel1', 6700), ('fight1', 9500)):
            add(nm + '-mash', mash_after((DATA / 'bt3' / f'{nm}.pad').read_text(), st, 15000), None, 15100, note=f'{nm}.pad, then attacks and motions mashed to field 15000')
    elif game == 'SLUS21842':
        for p in sorted((DATA / 'iw' / 'plans').glob('*.plan')):
            a, b_, fr = compile_plan(p.read_text()); add('plan-' + p.stem, a, b_, fr + 60, note='1.8 CORE sweep plan ' + p.name)
        for p in sorted((DATA / 'iw').glob('qp-*-1.pad')):
            base = p.stem[:-2]; p2 = DATA / 'iw' / f'{base}-2.pad'
            fr = max(int(l.split()[0]) for pp in (p, p2) if pp.is_file() for l in pp.read_text().splitlines() if l.strip()) + 100
            add(base, p.read_text(), p2.read_text() if p2.is_file() else None, fr, kind='quick', note='Quick Play start state (games/SLUS21842/quick-versus)')
    return S

# ---------------------------------------------------------------------------------------------------- host build and runs
def cmd_devhost(a):
    tree = Path(a.tree).resolve(); out = Path(a.out).resolve(); src = out / 'src'
    if src.exists(): shutil.rmtree(src)
    def cp(rel, dst=None):
        s = tree / rel; d = src / (dst or rel); d.parent.mkdir(parents=True, exist_ok=True)
        if s.is_dir(): shutil.copytree(s, d, ignore=shutil.ignore_patterns('*.bak-pre-*', '__pycache__'))
        else: shutil.copy2(s, d)
    for rel in ('runtime/nimbus-cpu-ps2', 'runtime/nimbus-ps2-hle', 'renderer/base/graphics/gscore/include', 'MASTER-TOOL-MIRROR/third_party/renderer/xxHash-0.8.3', 'host-n6/third_party/monocypher',
                'work/windows/include', 'launcher/network_servers.h',
                'games/SLUS21678/multiplayer', 'launcher/vault', 'runtime/nimbus-session', 'MASTER-TOOL-MIRROR/third_party/renderer/zstd-1.5.7'): cp(rel)   # 2.2: what build-ps2.sh compiles now (BT3 session, vault, card store)
    if (tree / 'work/linux/libboost_context-x86_64.a').is_file(): cp('work/linux/libboost_context-x86_64.a')   # the frozen tree ships it; a dev tree uses the system Boost.Context
    for pat in ('nimbushost-ps2.c', 'nimbushost_ps2_*.c', 'ps2_disc_intake.c', 'nimbushost_netplay.c', 'nimbushost_npnet.c', 'nimbushost_np_*.c', '*.h', 'build-ps2.sh'):   # every host-n6 header: the PS2 host includes several shared ones
        for f in sorted((tree / 'host-n6').glob(pat)): cp('host-n6/' + f.name)
    bl = src / 'work/linux/libboost_context-x86_64.a'
    env = dict(os.environ, C_INCLUDE_PATH=str(src / 'MASTER-TOOL-MIRROR/third_party/renderer/zstd-1.5.7/lib'), OUTBIN='nimbushost-ps2-dev', CC='clang-20', CXX='clang++-20', LTO='0', BOOST_INC=str(src / 'work/windows/include') if bl.is_file() else '', BOOST_LIB=str(bl) if bl.is_file() else '-lboost_context')
    env.pop('RELEASE', None)
    r = subprocess.run(['bash', 'build-ps2.sh'], cwd=src / 'host-n6', env=env, capture_output=True, text=True)
    (out / 'build.log').write_text(r.stdout + r.stderr)
    exe = src / 'host-n6' / 'nimbushost-ps2-dev'
    if r.returncode or not exe.is_file(): die(f'dev host build failed (see {out}/build.log)')
    dst = out / 'nimbushost-ps2-dev'; shutil.copy2(exe, dst)
    print('dev host', dst, re.search(r'src-[0-9a-f]{16}', r.stdout).group(0), 'sha256', sha256_file(dst)[:16], '(RELEASE off: dev check host, VU1 image dump enabled)')

def parse_run(d):
    """one finished run directory -> numbers read from the host's own output; None = the run did not end cleanly"""
    out = (d / 'out.txt').read_text(errors='replace') if (d / 'out.txt').is_file() else ''; err = (d / 'err.txt').read_text(errors='replace') if (d / 'err.txt').is_file() else ''
    r = dict(end=False, frames=0, traps=-1, vu1_runs=0, aot_runs=0, aot_bails=0, aot_miss=0, xgkicks=0, vu0_calls=0, vu0_native=0, vu0_miss=0, loud=len(re.findall(r'LOUD TRAP|no compiled program|VU1 program not compiled', err + out)),
             halted='HALTED' in out, draws_max_per_frame=0.0, heavy_frames=0, digest_points=0)
    ml = re.findall(r'^state \S+ loaded: frame (\d+)', err, re.M)
    r['state_loaded_frame'] = int(ml[-1]) if ml else -1; r['state_refused'] = bool(re.search(r'refused by this core|cannot load state', err))
    m = re.findall(r'^END frame (\d+) .*?draws (\d+)', out, re.M)
    if m: r['end'] = True; r['frames'] = int(m[-1][0]); r['draws'] = int(m[-1][1])
    m = re.findall(r'total traps (\d+); frames (\d+)', out)
    if m: r['traps'] = int(m[-1][0]); r['frames_t'] = int(m[-1][1])
    m = re.search(r'vu1 runs (\d+) xgkicks (\d+) aot runs (\d+) bails (\d+) miss (\d+)', out)
    if m: r['vu1_runs'], r['xgkicks'], r['aot_runs'], r['aot_bails'], r['aot_miss'] = map(int, m.groups())
    m = re.search(r'vu0 micro calls (\d+) native (\d+) miss (\d+)', out)   # 2.4: printed by a host that ran VU0 micro programs (ps2_kernel.c trap report)
    if m: r['vu0_calls'], r['vu0_native'], r['vu0_miss'] = map(int, m.groups())
    pts = [(int(f), int(dr)) for f, dr in re.findall(r'^frame (\d+) t=\S+ ram \w+ .*?draws (\d+)', out, re.M)]
    r['first_trap_frame'] = next((int(f) for f, t in re.findall(r'^frame (\d+) t=\S+ ram .*? traps (\d+)', out, re.M) if int(t) > 0), -1)
    r['digest_points'] = len(pts)
    for (f0, d0), (f1, d1) in zip(pts, pts[1:]):
        if f1 > f0:
            rate = (d1 - d0) / (f1 - f0); r['draws_max_per_frame'] = max(r['draws_max_per_frame'], rate)
            if rate > 100: r['heavy_frames'] += f1 - f0
    return r

def run_ok(r, want_frames, rc=0, kind='boot'):
    if kind == 'quick' and (r['state_loaded_frame'] < 0 or r['state_refused']): return False   # a Quick Play run counts only when the shipped start state really loaded
    return rc == 0 and r['end'] and r['traps'] == 0 and r['loud'] == 0 and r['frames'] >= want_frames and not r['halted']

def build_cmd(game, a, name, sc, d, quick_dir):
    cmd = [str(a.host), '--iso', str(a.iso), '--core', str(a.core), '--memcard', str(d / 'mc'), '--uncapped', '--no-live-pad', '--digest-every', '300',
           '--pad-script', str(d / 'pad0.txt'), '--frames', str(sc['frames'])]
    if sc['pad1']: cmd += ['--pad-script2', str(d / 'pad1.txt')]
    seed = Path(a.tree) / 'games' / game / 'quick-versus' / 'memcard' / GAMES[game]['save']
    if sc['kind'] == 'quick': cmd += ['--quick-versus', str(quick_dir)]
    else: cmd += ['--memcard-seed', str(seed)]
    for fr in sc.get('shots', ()): cmd += ['--shot', f'{fr}:{d}/shot-{fr:06d}.pam']
    return cmd

def cmd_run(a):
    game = a.game; tab = scenario_table(game); work = Path(a.work); work.mkdir(parents=True, exist_ok=True)
    names = [n for n in tab if (not a.only or n in a.only.split(','))]
    if a.list:
        for n in names: print(n, tab[n]['kind'], tab[n]['frames'], tab[n]['note'])
        return
    for p in ('host', 'core', 'iso'):
        if not Path(getattr(a, p)).is_file(): die(f'--{p} {getattr(a, p)} is not a file')
    quick_dir = work / 'quick-versus'
    if any(tab[n]['kind'] == 'quick' for n in names):
        if quick_dir.exists(): shutil.rmtree(quick_dir)
        shutil.copytree(Path(a.tree) / 'games' / game / 'quick-versus', quick_dir)   # a copy: the host writes nothing there, but the frozen tree stays untouched either way
    ident = dict(host=sha256_file(a.host), core=sha256_file(a.core), iso_size=Path(a.iso).stat().st_size)
    (work / 'ident.json').write_text(json.dumps(ident, indent=1))
    pending = list(names); running = []; fails = 0
    def start(n):
        sc = tab[n]; d = work / n
        if d.exists(): shutil.rmtree(d)
        (d / 'dump').mkdir(parents=True)
        (d / 'pad0.txt').write_text(sc['pad0'])
        if sc['pad1']: (d / 'pad1.txt').write_text(sc['pad1'])
        sc = dict(sc, shots=[int(x) for x in a.shots.split(',')] if a.shots else [])
        cmd = build_cmd(game, a, n, sc, d, quick_dir)
        for h in a.hostarg or []: cmd += [x.replace('@', str(d)) for x in h.split()]   # extra host args for one run (dev: --save-state @/s.nps2 --save-state-at N)
        (d / 'cmd.txt').write_text(' '.join(cmd) + '\n')
        env = dict(os.environ, NIMBUS_PS2_VU1_AOT_DUMP=str(d / 'dump'))
        for kv in a.env or []:   # dev knobs for one sweep (e.g. NIMBUS_PS2_VU1_RECORD=@/rec.bin: '@' = this scenario's folder)
            k, _, val = kv.partition('='); env[k] = val.replace('@', str(d))
        t0 = time.time()
        p = subprocess.Popen(['nice', '-n', '10'] + cmd, stdout=open(d / 'out.txt', 'w'), stderr=open(d / 'err.txt', 'w'), env=env, cwd=d)
        return (n, p, t0, d)
    while pending or running:
        while pending and len(running) < a.jobs: running.append(start(pending.pop(0)))
        time.sleep(2)
        for it in list(running):
            n, p, t0, d = it
            if p.poll() is None: continue
            running.remove(it); wall = time.time() - t0; r = parse_run(d)
            sc = tab[n]; ok = run_ok(r, sc['frames'], p.returncode, sc['kind'])
            man = dict(name=n, ok=ok, rc=p.returncode, wall=round(wall, 1), pad0=hashlib.sha256(sc['pad0'].encode()).hexdigest(), pad1=hashlib.sha256((sc['pad1'] or '').encode()).hexdigest(),
                       want_frames=sc['frames'], kind=sc['kind'], **ident, **r)
            (d / 'run.json').write_text(json.dumps(man, indent=1)); fails += not ok
            print(f"{'ok  ' if ok else 'FAIL'} {n:18s} frames {r['frames']}/{sc['frames']} traps {r['traps']} vu1_runs {r['vu1_runs']} aot_miss {r['aot_miss']} loud {r['loud']} heavy_frames {r['heavy_frames']} wall {wall:.0f}s", flush=True)
    print('run done:', len(names), 'scenarios,', fails, 'failed')
    sys.exit(1 if fails else 0)

# ---------------------------------------------------------------------------------------------------- the record
def cmd_record(a, out_path=None):
    game = a.game; g = GAMES[game]; nat = Native(g['native']); work = Path(a.work); tab = scenario_table(game)
    elf = Path(g['elf'])
    if not elf.is_file(): die(f'boot ELF {elf} not found')
    conf = Path(a.tree) / 'games' / game / 'host.conf' if getattr(a, 'tree', None) else None
    elf_sha = sha256_file(elf)
    if conf and conf.is_file():
        want = re.search(r'^elf_sha256\s*=\s*(\w+)', conf.read_text(), re.M)
        if want and want.group(1) != elf_sha: die(f'boot ELF sha256 {elf_sha} is not the one host.conf names ({want.group(1)})')
    core = Path(a.core); core_sha = sha256_file(core)
    ident = json.loads((work / 'ident.json').read_text()) if (work / 'ident.json').is_file() else None
    if not ident or ident['core'] != core_sha: die('the runs in --work were not made with this core (ident.json): run the sweep again with this core')
    lost = core_binds(nat, core)
    nat0 = Native(g['vu0_native']) if g.get('vu0_native') else None   # 2.4 (owner 2026-11-25 "VU0 too ... we do both"): the game's native VU0 micro programs
    lost0 = core_binds(nat0, core, fold_ones=True) if nat0 else []
    runs = []; dirs = []
    partial = bool(getattr(a, 'allow_partial', False))
    if partial and not getattr(a, 'out', None): die('--allow-partial needs --out (a partial record is never written where the gate looks)')
    for n, sc in tab.items():
        d = work / n; rj = d / 'run.json'
        if not rj.is_file():
            if partial: continue
            die(f'scenario {n} has no finished run in {work}: run the sweep first (record never fills in a missing run)')
        m = json.loads(rj.read_text())
        if m['core'] != core_sha or m['host'] != ident['host'] or m['pad0'] != hashlib.sha256(sc['pad0'].encode()).hexdigest() or m['pad1'] != hashlib.sha256((sc['pad1'] or '').encode()).hexdigest():
            die(f'scenario {n}: its run was made with another core, host or pad script than the table now holds: run it again')
        m.update(parse_run(d)); m['ok'] = run_ok(m, m['want_frames'], m['rc'], m['kind'])   # numbers come from the run's own output files, again, now
        runs.append(m); dirs.append(d / 'dump')
    st = static_cover(nat, elf); dyn = check_dumps(nat, dirs)
    ev_dirs = [Path(x) for x in (getattr(a, 'evidence', None) or [])]   # earlier real captures (dump folders) that count as run-time images for the 'on no executed path' evidence only
    unexec, still_open = unexecuted_words(nat, st, dirs + ev_dirs)
    n_gap_words = st['miss_words'] + len(still_open)
    open_set = {(o, pc) for o, a_, n_, pc, w, c in still_open}   # lenient words without the run-time evidence stay gaps
    full_B = sum(1 for off, lens, ngaps in st['block_bad'] if ngaps == 0 and not any((off, x[1]) in open_set for x in lens))
    unexec_lines = sorted(f'UNEXECUTED elf 0x{o:x} load 0x{a:03x}+{n} pc 0x{pc:03x} word {w:016x} images {c}' for o, a, n, pc, w, c in unexec)
    unexec_sha = hashlib.sha256(''.join(l + chr(10) for l in sorted(re.sub(r' images \d+$', '', l) for l in unexec_lines)).encode()).hexdigest()
    clean = [m for m in runs if m['ok']]
    traps = sum(max(m['traps'], 0) for m in runs) + sum(1 for m in runs if m['traps'] < 0) + sum(m['loud'] for m in runs)
    rt_miss = dyn['distinct_misses'] + sum(m['aot_miss'] for m in runs)
    misses = st['miss_words'] + rt_miss
    lines = [f'vu1_native_sha256 {nat.sha}', f'game {game} {g["title"]}', f'native_file {g["native"]}', f'native_programs {nat.nprog} pairs {nat.npairs} entries {len(nat.cases)}',
             f'elf_sha256 {elf_sha}', f'core_sha256 {core_sha}',
             f'core_binds_native {"yes" if not lost else "NO"} ({nat.nprog * (1 if getattr(nat, "fast", False) else 3) - len(lost)} of {nat.nprog * (1 if getattr(nat, "fast", False) else 3)} program arrays found byte for byte in the core{" (--fast form: raw words)" if getattr(nat, "fast", False) else ""})',
             f'host_sha256 {ident["host"]}',
             f'blocks {st["blocks"]}', *([f'blocks_lookalike_not_counted {st["lookalike_skipped"]} (look-alike blocks in lifted CPU code: owner 2026-11-14, SLES55605 only, as core_gate.py)'] if st.get("lookalike_skipped") else []), f'fully_covered {full_B}', f'fully_covered_strict_no_exceptions {st["full"]}', f'fully_covered_lenient_1.8 {st["full_lenient"]}', f'static_words_unexecuted {len(unexec)}', f'unexecuted_list_sha256 {unexec_sha}', f'static_unique_blocks {st["uniq"]}', f'static_blocks_exact {st["exact_full"]}', f'static_words_exact {st["exact_words"]}', f'static_words_immediate_field {st["imm_words"]}', f'static_words_lenient_only {st["lenient_words"]}', f'static_missing_words {n_gap_words}',
             'static_rule strict: a block is covered when each pair equals a compiled pair at that address, or differs only in an immediate field of its lower opcode (branch/load/store imm11, IADDIU/ISUBIU imm15), or is listed below as present in run-time images on no executed path; fully_covered_strict_no_exceptions counts without that list and fully_covered_lenient_1.8 is the old rule (low 11 bits of the whole pair), both printed beside it for one release',
             f'runtime_images {dyn["images"]}', f'runtime_entries {len(dyn["entries"])} of {len(nat.cases)} compiled entries', f'runtime_programs_used {dyn["picked"]} of {nat.nprog}', f'runtime_images_without_program {dyn["distinct_misses"]}',
             f'host_native_miss {sum(m["aot_miss"] for m in runs)}', *( [f'evidence_dump_dirs {" ".join(str(x) for x in ev_dirs)}'] if ev_dirs else [] ),
             f'misses {misses}',
             f'runs {len(clean)}', f'scenarios {len(runs)}', f'frames_total {sum(m["frames"] for m in runs)}', f'vu1_runs_total {sum(m["vu1_runs"] for m in runs)}', f'xgkicks_total {sum(m["xgkicks"] for m in runs)}',
             f'traps {traps}']
    vu0_calls = sum(m.get('vu0_calls', 0) for m in runs); vu0_miss = sum(m.get('vu0_miss', 0) for m in runs)
    if nat0:   # 2.4: the VU0 row: the core binds the VU0 native file, every VU0 micro call ran native code (a miss is also a loud trap, counted in traps)
        lines += [f'vu0_native_file {g["vu0_native"]}', f'vu0_native_sha256 {nat0.sha}', f'vu0_native_programs {nat0.nprog} pairs {nat0.npairs}',
                  f'vu0_core_binds_native {"yes" if not lost0 else "NO"} ({nat0.nprog * 3 - len(lost0)} of {nat0.nprog * 3} program arrays found byte for byte in the core; all-ones msk arrays are folded out by the compiler and not looked for)',
                  f'vu0_micro_calls_total {vu0_calls}', f'vu0_micro_native_total {sum(m.get("vu0_native", 0) for m in runs)}', f'vu0_misses {vu0_miss}']
    for m in runs:
        lines.append(f'run {m["name"]} kind {m["kind"]}' + (f' state_loaded_at_frame {m["state_loaded_frame"]}' if m['kind'] == 'quick' else '') + f' frames {m["frames"]}/{m["want_frames"]} traps {m["traps"]} first_trap_frame {m["first_trap_frame"]} vu1_runs {m["vu1_runs"]} aot_miss {m["aot_miss"]} heavy_frames {m["heavy_frames"]} max_draws_per_frame {m["draws_max_per_frame"]:.0f} ok {int(m["ok"])}')
    if dyn['misses']:
        byent = {}
        for d, key, ent, why in dyn['misses']: byent.setdefault(ent, set()).add(Path(d).parent.name)
        lines.append('missing_entries ' + ' '.join(f'{e:03x}({len(sc)} scenarios)' for e, sc in sorted(byent.items())))
        lines.append('scenarios_with_misses ' + ' '.join(sorted({Path(d).parent.name for d, _, _, _ in dyn['misses']} | {m['name'] for m in runs if m['aot_miss']})))
    if unexec_lines:
        lines.append('present in run-time images, on no executed path (ELF words no compiled program holds, found verbatim in dumped micro-memory images that were all matched by programs without that address; a change of this list must fail the gate):')
        lines.extend(unexec_lines)
    for d, key, ent, why in dyn['misses'][:50]: lines.append(f'MISS runtime {Path(d).parent.name} image {key} entry {ent:03x}: {why}')
    for off, ad, n, bad, first in st['missing'][:50]: lines.append(f'MISS static ELF offset 0x{off:x} load 0x{ad:03x}+{n}: {bad} words not compiled exactly, first at 0x{first:03x}')
    if lost: lines.append('MISS core does not hold: ' + ' '.join(lost[:20]))
    if lost0: lines.append('MISS core does not hold (VU0): ' + ' '.join(lost0[:20]))
    if nat0 and not vu0_calls: lines.append('MISS VU0: no run printed a VU0 micro call (a host without the VU0 counters, or the game never ran VU0 micro code)')
    if partial: lines.append(f'PARTIAL record: {len(runs)} of {len(tab)} scenarios, a development check only; the exit status is 1 and the gate must never be given this file')
    lines.append('tool vu1sweep.py sha256 ' + sha256_file(Path(__file__)))
    lines.append('headless_dev_check yes (no window, no screenshot: fights are shown by the draw counts of the digest lines; see the scenario table)')
    body = ''.join(l + '\n' for l in lines)
    body += f'record_digest {hashlib.sha256(body.encode()).hexdigest()}\n'
    dest = Path(out_path or a.out) if (out_path or getattr(a, 'out', None)) else None
    if dest is None:
        cand = Path(os.environ.get('NIMBUS_CAND') or os.environ.get('NIMBUS_CANDIDATE') or HOME / 'plumb20/cand'); dest = cand / 'build' / g['record']
    dest.parent.mkdir(parents=True, exist_ok=True); dest.write_text(body)
    print(body, end=''); print('wrote', dest)
    bad = (partial or misses != 0 or traps != 0 or lost or (nat0 is not None and (lost0 or vu0_miss != 0 or not vu0_calls)) or full_B != st['blocks'] or not clean or len(clean) != len(runs) or (g['blocks'] and st['blocks'] != g['blocks']) or full_B != st['blocks'])
    if bad: print('VU1 SWEEP FAILED: the record above says the native VU1 code is NOT complete or a run was not clean; the gate will fail on it, as it must', file=sys.stderr)
    sys.exit(1 if bad else 0)

def cmd_staticgen(a):
    """2.0 (ORCH ruling 2026-11-10): ELF upload words that no compiled program holds exactly (and that are not an immediate) are real code at real entries (XTOP at an MSCAL target). For each such word build the micro-memory image
    the game's own chain of uploads leaves up to and including that block and add it, with the word's address as the start, to a generator input folder's static_programs.txt: vu1native.py then compiles the reachable code as a
    static program. Nothing is invented: image = ELF bytes, start = the address of the unmatched word. Idempotent."""
    g = GAMES[a.game]; nat = Native(a.native or g['native']); elf = g['elf']; st = static_cover(nat, elf)
    want = {}
    for off, ad, n, pc, w in st['lenient_list']: want.setdefault(off, []).append(pc)
    if st['miss_words']: print('note: %d gap words that are not lenient-only are not handled here' % st['miss_words'], file=sys.stderr)
    out = Path(a.into); lines = []; seen = set()
    sp = out / 'static_programs.txt'; have = set(l.strip() for l in sp.read_text().splitlines()) if sp.is_file() else set()
    for chain in elf_blocks(elf):
        img = bytearray(16384)
        for off, ad, n, s_, code in chain:
            img[8 * ad:8 * ad + 8 * n] = code
            if off in want:
                key = hashlib.sha256(bytes(img)).hexdigest()[:16]
                (out / (key + '.imem')).write_bytes(bytes(img))
                for pc in sorted(set(want[off])):
                    ln = '%s %03x' % (key, pc)
                    if ln not in have and ln not in seen: seen.add(ln); lines.append(ln)
                    print('ELF block 0x%x load 0x%03x+%d: start %03x image %s' % (off, ad, n, pc, key))
    with open(sp, 'a') as fh:
        for ln in lines: fh.write(ln + chr(10))
    print('static_programs.txt: %d line(s) added to %s' % (len(lines), sp))

def cmd_synth(a):
    """Synthetic proof for programs the sweep never entered: for each static program that came from the staticgen lines, build RUNS records (random registers, random data memory, the program's own micro-memory image, its start
    address) in the vu1diff record format and let MASTER-TOOL-MIRROR/tools/ps2recomp/vu1diff (exact interpreter model against the generated native program, same state, integers and kick sequence exact, floats within vu1diff's tolerance) judge them.
    Also checks (replica of the dispatcher) that the new program is the one chosen for its image. Prints one result line per program."""
    import random, struct as st_
    nat = Native(a.native or GAMES[a.game]['native']); rnd = random.Random(a.seed)
    lines = [l.split() for l in Path(a.lines).read_text().splitlines() if l.strip()]
    prev = Native(a.prev_native) if a.prev_native else None
    tmpl = Path(a.template).read_bytes()
    if tmpl[:8] != b'NVU1REC1': die('template is not a vu1diff record')
    hdr = st_.unpack_from('<4I', tmpl, 8); vsz = hdr[3]; rec_len = 16 + vsz + 32768
    tops = sorted({st_.unpack_from('<2I', tmpl, 8 + 4 + i * rec_len)[0] for i in range(min(200, (len(tmpl) - 8) // rec_len))})
    itops = sorted({st_.unpack_from('<I', tmpl, 8 + 8 + i * rec_len)[0] for i in range(min(200, (len(tmpl) - 8) // rec_len))})
    def fl(): 
        r = rnd.random()
        if r < 0.55: return st_.pack('<f', rnd.uniform(-100, 100))
        if r < 0.70: return st_.pack('<I', rnd.randrange(0, 256))
        if r < 0.80: return st_.pack('<I', 0)
        if r < 0.90: return st_.pack('<f', rnd.choice([1.0, -1.0, 0.5, 2.0, 255.0, 4096.0, 0.0001]))
        return st_.pack('<f', rnd.uniform(-1e4, 1e4))
    total = bad_total = 0; allok = True
    for key, start in lines:
        sp = int(start, 16); im = Path(a.dir, key + '.imem').read_bytes()
        c, why = nat.pick(im, sp)
        newprog = nat.fn[c] if c is not None else None; was = (prev.pick(im, sp)[0] is not None) if prev else None
        rec = Path(a.work) / f'synth-{key}-{start}.rec'; Path(a.work).mkdir(parents=True, exist_ok=True)
        with open(rec, 'wb') as f:
            f.write(b'NVU1REC1')
            for i in range(a.runs):
                v = bytearray(vsz)
                for k in range(1, 32):
                    v[16 * k:16 * k + 16] = b''.join(fl() for _ in range(4))
                v[512:528] = b''.join(fl() for _ in range(4))
                for k in range(1, 16): st_.pack_into('<H', v, 528 + 2 * k, rnd.choice([0, 1, 2, 3, 4, 8, 16, rnd.randrange(0, 1024), rnd.randrange(0, 65536)]))
                st_.pack_into('<IIIIIII', v, 560, rnd.getrandbits(32) & 0x7F7FFFFF if rnd.random() < .5 else 0x3F800000, 0, st_.unpack('<I', fl())[0], 0x3F800000 | rnd.getrandbits(23), rnd.getrandbits(8), rnd.getrandbits(16), rnd.getrandbits(24))
                f.write(st_.pack('<4I', sp, rnd.choice(tops), rnd.choice(itops), vsz)); f.write(bytes(v)); f.write(im)
                f.write(b''.join(fl() for _ in range(4096)))
        r = subprocess.run([a.vu1diff, str(rec), str(a.runs)], capture_output=True, text=True); out = (r.stdout + r.stderr).strip().splitlines()
        res = out[-1] if out else 'no output'; rec.unlink()
        m = re.search(r'(\d+) runs, (\d+) differ .*?, (\d+) no program', res); runs, diff, nop = (map(int, m.groups()) if m else (0, 1, 1))
        total += runs; bad_total += diff + nop
        ok = bool(m) and diff == 0 and nop == 0 and runs >= a.runs // 2 and newprog is not None
        allok &= ok
        print(f'static program {newprog} start {start} image {key} chosen_for_its_image {"yes" if newprog else "NO"}' + (f' held_by_1.9_file {"yes" if was else "no"}' if prev else '') + f' | {res} | {"OK" if ok else "FAIL"}', flush=True)
    print(f'synthetic proof: {len(lines)} programs, {total} runs, {bad_total} differ or without program')
    sys.exit(0 if allok else 1)

def cmd_selftest(a):
    """prove the checker fails when it should: a program removed from the dispatcher, a changed word, a different core"""
    game = a.game; g = GAMES[game]; nat = Native(g['native']); work = Path(a.work); tab = scenario_table(game)
    dirs = []
    for n in tab:
        rj = work / n / 'run.json'
        if rj.is_file() and json.loads(rj.read_text()).get('ok') and (work / n / 'dump').is_dir(): dirs.append(work / n / 'dump')   # clean runs only: they must have no misses
    if not dirs: die('selftest needs finished clean runs in --work')
    base = check_dumps(nat, dirs); print(f'baseline: {base["images"]} images from {len(dirs)} clean runs, {len(base["misses"])} misses')
    if base['misses']: die('baseline already has misses')
    # 1. delete every compiled program that matches one real image: that image must become a miss
    key, ent = next(((k, e) for d in dirs for k, e in read_dump(d)), (None, None))
    im = next((Path(d) / (key + '.imem') for d in dirs if (Path(d) / (key + '.imem')).is_file()), None).read_bytes()
    c, why = nat.pick(im, ent); assert c is not None
    saved = dict(nat.cases); removed = []
    while c is not None:
        removed.append(c); nat.cases = {e: [x for x in l if x != c] for e, l in nat.cases.items()}; c, why2 = nat.pick(im, ent)
    nat.cases = saved; c = removed[0]
    print(f'1 {len(removed)} program(s) matching the image removed from every entry list ->', 'MISS (' + str(why2) + ')' if c is None or why2 else 'NOT CAUGHT'); ok1 = bool(why2)
    # 2. change one covered word of the image: the picker must not accept it
    pcs = nat.pcs[c]; p = pcs[len(pcs) // 2]; bad = bytearray(im); bad[8 * p] ^= 0xFF
    cc, why3 = nat.pick(bytes(bad), ent); print('2 one word of micro memory changed ->', 'MISS (' + str(why3) + ')' if cc != c else 'NOT CAUGHT'); ok2 = cc != c
    # 3. an entry the native_run switch does not know
    missing = next(e for e in range(0x800) if e not in nat.cases); c4, why4 = nat.pick(im, missing)
    print('3 unknown entry %03x ->' % missing, 'MISS (' + str(why4) + ')' if c4 is None else 'NOT CAUGHT'); ok3 = c4 is None
    # 4. the static side: a table without one block's words
    elf = Path(g['elf']); chains = elf_blocks(elf); blk = chains[0][0]; saved_any = {k: set(v) for k, v in nat.any.items()}
    for q in range(blk[2]): nat.any[blk[1] + q] = {x for x in nat.any.get(blk[1] + q, ()) if x[0] != int.from_bytes(blk[4][8 * q:8 * q + 8], 'little')}
    st = static_cover(nat, elf); nat.any = saved_any
    print('4 first ELF block removed from the tables -> %d blocks not covered' % (st['blocks'] - st['full']), 'CAUGHT' if st['full'] < st['blocks'] else 'NOT CAUGHT'); ok4 = st['full'] < st['blocks']
    # 5. a core that is not this code
    other = Path(a.core) if a.core else None
    if other:
        lost = core_binds(nat, other); print('5 core', other.name, '->', 'holds all arrays' if not lost else f'{len(lost)} arrays missing (CAUGHT)'); ok5 = bool(lost) == bool(a.core_other)
    else: ok5 = True
    sys.exit(0 if all((ok1, ok2, ok3, ok4, ok5)) else 1)

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest='cmd', required=True)
    sp.add_parser('games')
    d = sp.add_parser('devhost'); d.add_argument('--tree', required=True); d.add_argument('--out', required=True)
    d2 = sp.add_parser('staticgen'); d2.add_argument('--game', required=True, choices=sorted(GAMES)); d2.add_argument('--native'); d2.add_argument('--into', required=True)
    d3 = sp.add_parser('synth'); d3.add_argument('--game', required=True, choices=sorted(GAMES)); d3.add_argument('--native'); d3.add_argument('--prev-native'); d3.add_argument('--lines', required=True); d3.add_argument('--dir', required=True)
    d3.add_argument('--template', required=True); d3.add_argument('--vu1diff', required=True); d3.add_argument('--work', required=True); d3.add_argument('--runs', type=int, default=2000); d3.add_argument('--seed', type=int, default=20261110)
    for nm in ('run', 'record', 'all', 'selftest'):
        p = sp.add_parser(nm); p.add_argument('--game', required=True, choices=sorted(GAMES)); p.add_argument('--work', required=True); p.add_argument('--tree')
        p.add_argument('--core'); p.add_argument('--host'); p.add_argument('--iso'); p.add_argument('--jobs', type=int, default=3); p.add_argument('--only'); p.add_argument('--list', action='store_true')
        p.add_argument('--evidence', action='append'); p.add_argument('--env', action='append'); p.add_argument('--hostarg', action='append'); p.add_argument('--out'); p.add_argument('--allow-partial', action='store_true'); p.add_argument('--shots', default=''); p.add_argument('--core-other', action='store_true')
    a = ap.parse_args()
    if a.cmd == 'games':
        for k, g in GAMES.items():
            print(k, g['title'], '| native', g['native'], '| elf', g['elf'], '| iso', g['iso'], '| record', g['record'], '| scenarios', len(scenario_table(k)))
    elif a.cmd == 'devhost': cmd_devhost(a)
    elif a.cmd == 'staticgen': cmd_staticgen(a)
    elif a.cmd == 'synth': cmd_synth(a)
    elif a.cmd in ('run', 'all'):
        a.iso = a.iso or str(GAMES[a.game]['iso'])
        if not a.tree or not a.core or not a.host: die('run needs --tree --core --host')
        if a.cmd == 'all':
            try: cmd_run(a)
            except SystemExit as e:
                if e.code: print('some runs failed; the record will say so', file=sys.stderr)
            cmd_record(a)
        else: cmd_run(a)
    elif a.cmd == 'record': cmd_record(a)
    elif a.cmd == 'selftest': cmd_selftest(a)

if __name__ == '__main__':
    main()

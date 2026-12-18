#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""agb_recomp.py: diagnostic recompiler for the SkyEmu-backed oracle runtime.
NOT the production Nimbus native CPU backend. Accepts observed and optional
--static-discovery candidate instruction records over rt/agb_native.h.

  agb_recomp.py ROM COVERAGE OUT.c [--max-run N] [--regions 0,3,8] [--range LO-HI]   (the two filters: bisecting a difference)

COVERAGE: tools/cov_trace output (address, ARM/Thumb, opcode, count, entry) merged over the gate and coverage runs. Every recorded instruction is
translated: game code in ROM (Thumb, ARM), the open replacement BIOS (ARM, bundled with the core, MIT, Cult-of-GBA) and code the game copies into
work RAM (recorded opcodes; guarded by its bytes at every entry). Strict native builds stop on missing translations. Coverage is input evidence, not proof of complete-program discovery.

Each run of consecutive instructions becomes one C function; every instruction is an entry (index switch), so the machine loop can enter anywhere.
Per instruction the generated code does exactly what one interpreter step does (third_party/skyemu arm7_exec_instruction): set PC / prefetch PC,
call the interpreter's own handler with the opcode as a constant (inlined: its decoding folds away), fetch the instruction after next with the same
bus call (wait states, prefetch buffer, open bus), and account the step's clocks to the window (rt/agb_native.h). Pipeline refill and block-transfer phases use the native runtime phase helper without instruction decoding. The interpreter's pipeline registers are
written whenever control may return to it. Gate: tools/native_check.c (per-frame RAM digests and pictures equal to the interpreter)."""
import sys, re, os, collections
import itertools
from pathlib import Path

ROOT = Path(os.environ.get('NIMBUS_SOURCE_ROOT', Path(__file__).resolve().parents[3])) / 'runtime/nimbus-agb'

def parse_classes(src, name):
    m = re.search(r'arm7_instruction_t\s+' + name + r'\[\]\s*=\s*\{(.*?)\{NULL\}', src, re.S)
    out = []
    for h, nm, pat in re.findall(r'\{\s*(\w+)\s*,\s*"([^"]*)"\s*,\s*"([^"]*)"\s*\}', m.group(1)):
        out.append((h, nm, pat))
    return out

def class_lookup(classes, key, bits, width):   # the core's arm_lookup_*_instruction_class: last match wins
    hit = None
    for h, nm, pat in classes:
        ok = True
        for i, b in enumerate(bits):
            v = (key >> i) & 1; c = pat[width - 1 - b]
            if (c == '1' and not v) or (c == '0' and v): ok = False; break
        if ok: hit = h
    return hit

def sext(v, bits): return v - (1 << bits) if v & (1 << (bits - 1)) else v

def bios_bytes():
    src = open(os.path.join(ROOT, 'third_party/skyemu/gba_bios.h')).read()
    body = src[src.index('gba_bios_bin[] = {') + 18: src.index('};')]
    b = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', body))
    assert len(b) == 16384, len(b)
    return b

THUMB_BRANCHY = {'arm7t_hi_reg_op', 'arm7t_cond_branch', 'arm7t_branch', 'arm7t_long_branch_link', 'arm7t_soft_interrupt', 'arm7t_push_pop_reg', 'arm7t_unknown'}
THUMB_PHASED = {'arm7t_push_pop_reg', 'arm7t_mult_ldst'}

def main():
    a = sys.argv[1:]
    if len(a) < 3: print(__doc__); sys.exit(2)
    rom = open(a[0], 'rb').read(); cov = a[1]; out = a[2]
    max_run = int(a[a.index('--max-run') + 1]) if '--max-run' in a else 1500
    regions = set(int(x, 16) for x in a[a.index('--regions') + 1].split(',')) if '--regions' in a else None
    rng = tuple(int(x, 16) for x in a[a.index('--range') + 1].split('-')) if '--range' in a else None
    arm7 = open(os.path.join(ROOT, 'third_party/skyemu-agb/arm7_native.h')).read()
    acls = parse_classes(arm7, 'arm7_instruction_classes'); tcls = parse_classes(arm7, 'arm7t_instruction_classes')
    thandler = [class_lookup(tcls, k, list(range(8, 16)), 16) for k in range(256)]
    ahandler = {}
    bios = bios_bytes()
    recs = {}
    static_cov = a[a.index('--static-discovery') + 1] if '--static-discovery' in a else None
    inputs = [cov] + ([static_cov] if static_cov else [])
    for l in itertools.chain.from_iterable(open(path) for path in inputs):
        if l.startswith('#'): continue
        s = l.split(); ad = int(s[0], 16); t = int(s[1]); op = int(s[2], 16); n = int(s[3])
        key = (ad, t, op)
        recs[key] = recs.get(key, 0) + n
    def image_op(ad, t):   # opcode from a fixed image (ROM, BIOS), else None
        sz = 2 if t else 4
        if ad >> 24 in range(8, 14) and (ad & 0x1ffffff) + sz <= len(rom): return int.from_bytes(rom[ad & 0x1ffffff:(ad & 0x1ffffff) + sz], 'little')
        if ad < 0x4000: return int.from_bytes(bios[ad:ad + sz], 'little')
        return None
    insns = []
    skipped = 0
    for (ad, t, op), n in recs.items():
        reg = ad >> 24
        if reg in range(8, 14) or ad < 0x4000:
            if image_op(ad, t) != op: skipped += 1; continue
        elif reg in (2, 3): pass   # RAM variants: separately translated and guarded at each instruction
        else: skipped += 1; continue   # unsupported executable region
        if regions is not None and (0 if ad < 0x4000 else reg) not in regions: continue
        if rng and not (rng[0] <= ad < rng[1]): continue
        insns.append((ad, t, op, n))
    if skipped: raise ValueError('%d input instruction records could not be translated; refusing incomplete output' % skipped)
    insns.sort(key=lambda r: (r[1], r[0], r[2]))
    runs = []
    for ad, t, op, n in insns:
        sz = 2 if t else 4
        if (ad >> 24) not in (2, 3) and runs and runs[-1][-1][1] == t and runs[-1][-1][0] + sz == ad and (runs[-1][-1][0] >> 24) == (ad >> 24) and len(runs[-1]) < max_run: runs[-1].append((ad, t, op, n))
        else: runs.append([(ad, t, op, n)])
    o = []; w = o.append
    w('// Generated by tools/agb_recomp.py from the game\'s ROM and code coverage: derived from the ROM, never distributed apart from the game.\n')
    w('// %d instructions in %d functions (%d rejected input records)\n' % (len(insns), len(runs), skipped))
    entries = []; fnames = []; guards = []
    rom_ranges = []; bios_ranges = []
    for run in runs:
        t = run[0][1]; base = run[0][0]; sz = 2 if t else 4; reg = base >> 24
        fn = 'agbn_%08x_%s' % (base, 't' if t else 'a')
        if reg in (2, 3): fn += '_%08x' % run[0][2]
        fnames.append(fn)
        ops = {ad: op for ad, _, op, _ in run}
        def nxt_op(x):   # a C expression for the opcode at x as the CPU would fetch it: constants from the fixed images, a read of work RAM
            if reg in (2, 3): return 'agbn_raw(gba, 0x%08xu, %d)' % (x, t)
            v = image_op(x, t); return '0x%xu' % (v if v is not None else 0)
        end = run[-1][0] + sz
        if reg in (2, 3):
            gb = b''.join(op.to_bytes(sz, 'little') for _, _, op, _ in run)
            guards.append(fn)
            w('static const uint8_t %s_bytes[%d] = {%s};\n' % (fn, len(gb), ','.join(str(x) for x in gb)))
        elif reg >= 8: rom_ranges.append((base, end))
        else: bios_ranges.append((base, end))
        w('static int %s(gba_t* gba, uint32_t at) {\n  arm7_t* const cpu = &gba->cpu;\n' % fn)
        if reg in (2, 3): w('  if (memcmp(gba->mem.%s + 0x%x, %s_bytes, sizeof %s_bytes)) return 2;   // match this translated RAM variant\n' % ('wram1' if reg == 3 else 'wram0', base & (0x7fff if reg == 3 else 0x3ffff), fn, fn))
        w('  switch (at) {\n')
        for i, (ad, _, _, _) in enumerate(run): w('  case %d: goto I_%08x;\n' % (i, ad)); entries.append((ad | t, fn, i))
        w('  default: return 2;\n  }\n')
        for ad, _, op, n in run:
            nx = ad + sz
            w('I_%08x:   // %0*x\n' % (ad, 4 if t else 8, op))
            if t:
                h = thandler[op >> 8]
                w('  AGBN_PRE(0x%08xu); %s(cpu, 0x%04xu);\n' % (nx, h, op))
                phased = h in THUMB_PHASED; branchy = h in THUMB_BRANCHY
                target = None
                if h in ('arm7t_cond_branch',): target = (ad + 4 + (sext(op & 0xff, 8) << 1)) | 1
                elif h == 'arm7t_branch': target = (ad + 4 + (sext(op & 0x7ff, 11) << 1)) | 1
                elif h == 'arm7t_long_branch_link' and (op & 0x0800) and (ad - 2) in ops and (ops[ad - 2] & 0xf800) == 0xf000:
                    target = ((ad - 2 + 4 + (sext(ops[ad - 2] & 0x7ff, 11) << 12)) + ((op & 0x7ff) << 1)) | 1
                modesw = h == 'arm7t_hi_reg_op'
            else:
                k = ((op >> 4) & 0xf) | ((op >> 16) & 0xff0)
                if k not in ahandler: ahandler[k] = class_lookup(acls, k, [4, 5, 6, 7] + list(range(20, 28)), 32)
                h = ahandler[k]
                w('  AGBN_PRE(0x%08xu); if (arm7_check_cond_code(cpu, 0x%08xu)) %s(cpu, 0x%08xu);\n' % (nx, op, h, op))
                phased = h == 'arm7_block_transfer'; branchy = True; target = None
                if h == 'arm7_branch' and (op >> 28) != 0xf: target = ad + 8 + (sext(op & 0xffffff, 24) << 2)
                modesw = h == 'arm7_branch_exchange' or h == 'arm7_msr'
            p = (nxt_op(nx), nxt_op(nx + sz), nxt_op(nx + 2 * sz))   # the pipeline after this step: the next three instructions
            goto_t = ('I_%08x' % (target & ~1)) if target is not None and (target & ~1) in ops and (target & 1) == t else None
            if phased:
                w('  if (cpu->phased_op_id) { cpu->prefetch_opcode[0] = %s; cpu->prefetch_opcode[1] = %s; if (agbn_steps(gba)) return 1;\n' % (p[0], p[1]))
                w('    if (!cpu->phased_op_id && cpu->prefetch_pc == cpu->registers[PC] && cpu->registers[PC] == 0x%08xu && %s(cpu->registers[CPSR] & 0x20)) %s; return 0; }\n' % (nx, '' if t else '!', ('goto I_%08x' % nx) if nx in ops else 'return 0'))
            if branchy:   # the interpreter's own refill test: the PC moved, or the handler asked for one (bx sets prefetch_pc to -1, even for a jump to the next address)
                w('  if (SB_UNLIKELY(cpu->prefetch_pc != cpu->registers[PC])) { cpu->phased_op_id = ARM_PHASED_FILL_PIPE; if (agbn_steps(gba)) return 1;%s return 0; }\n'
                  % ((' if (cpu->registers[PC] == 0x%08xu && %s(cpu->registers[CPSR] & 0x20)) goto %s;' % (target & ~1, '' if t else '!', goto_t)) if goto_t else ''))
                if modesw:   # ARM/Thumb switched without a refill (msr): the interpreter fetches with the old mode this step
                    w('  if (SB_UNLIKELY(%s(cpu->registers[CPSR] & 0x20))) return agbn_modeswitch(gba, %d, 0x%08xu);\n' % ('!' if t else '', t, nx))
            if t: w('  arm7_read16_seq(gba, 0x%08xu, cpu->next_fetch_sequential);\n' % (ad + 6))
            else: w('  arm7_read32_seq(gba, 0x%08xu, cpu->next_fetch_sequential);\n' % (ad + 12))
            w('  AGBN_END(%s, %s, %s);\n' % p)
        last_nx = run[-1][0] + sz
        p = (nxt_op(last_nx), nxt_op(last_nx + sz), nxt_op(last_nx + 2 * sz))
        w('  cpu->prefetch_opcode[0] = %s; cpu->prefetch_opcode[1] = %s; cpu->prefetch_opcode[2] = %s; return 0;\n}\n' % p)
    # One dispatch-table entry per PC/mode. RAM may have several recorded byte variants;
    # every target here is translated C, and a mismatch remains a strict-native fault.
    grouped = collections.defaultdict(list)
    for key, fn, idx in entries: grouped[key].append((fn, idx))
    entries = []
    for key, variants in sorted(grouped.items()):
        if len(variants) == 1:
            fn, idx = variants[0]; entries.append((key, fn, idx)); continue
        if (key >> 24) not in (2, 3): raise ValueError('conflicting immutable code at %08x' % key)
        wrapper = 'agbn_variants_%08x' % key
        w('static int %s(gba_t* gba, uint32_t at) {\n  (void)at; int result;\n' % wrapper)
        for fn, idx in variants:
            w('  result = %s(gba, %du); if (result != 2) return result;\n' % (fn, idx))
        w('  return 2;\n}\n')
        entries.append((key, wrapper, 0))
    w('static const AgbnEntry agbn_entries[%d] = {\n' % len(entries))
    for k, fn, i in entries: w('  {0x%08xu, %s, %du},\n' % (k, fn, i))
    w('};\n')
    w('static const uint32_t agbn_rom_ranges[][2] = {%s};\n' % ','.join('{0x%08xu, 0x%08xu}' % r for r in rom_ranges))
    w('static const uint32_t agbn_bios_ranges[][2] = {%s};\n' % (','.join('{0x%08xu, 0x%08xu}' % r for r in bios_ranges) or '{0, 0}'))
    def fnv(chunks):
        h = 0xcbf29ce484222325
        for c in chunks:
            for x in c: h = ((h ^ x) * 0x100000001b3) & 0xffffffffffffffff
        return h
    w('static const uint64_t agbn_rom_fnv = 0x%016xull, agbn_bios_fnv = 0x%016xull;   // FNV-1a over the translated ranges of the images\n'
      % (fnv(rom[s & 0x1ffffff:e - (s & ~0x1ffffff)] for s, e in rom_ranges), fnv(bios[s:e] for s, e in bios_ranges)))
    w('#define AGBN_ROM_RANGES %d\n#define AGBN_BIOS_RANGES %d\n' % (len(rom_ranges), len(bios_ranges)))
    w('#define AGBN_HAVE_CODE 1\n')
    open(out, 'w').write(''.join(o))
    cnt = collections.Counter((r[0] >> 24, r[1]) for r in insns)
    print('%s: %d instructions (%s), %d functions, %d entries; %d rejected input records' % (out, len(insns), ', '.join('%02x/%s %d' % (k[0], 'T' if k[1] else 'A', v) for k, v in sorted(cnt.items())), len(runs), len(entries), skipped))

if __name__ == '__main__': main()

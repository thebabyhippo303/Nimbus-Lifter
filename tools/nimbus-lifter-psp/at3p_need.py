#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# at3p_need.py (lane CORE 2.0): does a PSP game reach ATRAC3plus? Machine-made facts for the packagers' ATRAC3plus gate and for the PSP host's
# per-game table (host-n6/nimbushost_psp_at3p_need.h). Two kinds of evidence, both required for a "yes":
#   1. code: the lifted core's import table (games/<ID>/IMPORTS.tsv, written from the lift: library, nid, name, stub, call_site_count) has a
#      ATRAC entry point with call sites > 0: the high-level sceAtrac API (sceAtracSetData*/sceAtracDecodeData...), the low-level API
#      (sceAtracLowLevelDecode...), sceMpegAtracDecode / sceMpegGetAtracAu (PSMF movie sound), or sceAudiocodec*;
#   2. data: the disc (ISO + games/<ID>/FILES.tsv extents) carries ATRAC3plus: RIFF WAVE files with the ATRAC3plus format (0xFFFE + the
#      ATRAC3plus GUID), OMA/EA3 files with codec 1, or PSMF movies (.pmf files, and since 2.3 PSMF headers found inside any file) whose MPEG-PS packs carry private stream 1 (0xBD) with
#      ATRAC3plus frame headers (0F D0). Every file of the disc is scanned, archives included (signature search).
#   needs = (sceAtrac API reachable and ATRAC3plus RIFF/OMA data on the disc) or (sceMpeg ATRAC reachable and a PSMF with ATRAC3plus sound).
# A low-level-only game whose data is not RIFF/OMA (headerless units) is reported with its codec unknown from data; the HLE refuses an
# ATRAC3plus low-level id loudly (audio_atrac.c), so such a game can never decode ATRAC3plus silently either.
# usage: at3p_need.py --game ID IMPORTS.tsv FILES.tsv DISC.iso [--game ...] [--tsv OUT.tsv] [--header OUT.h]
#                     [--report ID RUN-REPORT.json ...] [--json OUT.json]
# --json writes PLUMB's gate20 table (schema nimbus.atrac-use.v1, MASTER-TOOL-MIRROR/tools/psprecomp/atrac_use.json). Its core_source per game is the lift identity
# (psp-lift-id-v1) read from a host run report of that game's core (nimbushost-psp --run-report); every --game needs a --report for --json.
import sys, struct, argparse, hashlib, json

AT3P_GUID = bytes.fromhex('BFAA23E958CB7144A119FFFA01E4CE62')   # ATRAC3plus KSDATAFORMAT_SUBTYPE (E923AABF-CB58-4471-A119-FFFA01E4CE62), little-endian fields
HL = {'sceAtracSetData', 'sceAtracSetDataAndGetID', 'sceAtracSetHalfwayBuffer', 'sceAtracSetHalfwayBufferAndGetID', 'sceAtracDecodeData',
      'sceAtracSetAA3DataAndGetID', 'sceAtracSetMOutHalfwayBuffer', 'sceAtracSetMOutHalfwayBufferAndGetID', 'sceAtracSetMOutData', 'sceAtracSetMOutDataAndGetID'}
LL = {'sceAtracLowLevelDecode', 'sceAtracLowLevelInitDecoder', 'sceAtracGetAtracID'}
MP = {'sceMpegAtracDecode', 'sceMpegGetAtracAu'}

def imports(path):
    rows = []
    for ln in open(path):
        p = ln.rstrip('\n').split('\t')
        if len(p) < 5 or p[0] == 'library': continue
        try: n = int(p[4])
        except ValueError: continue
        rows.append((p[0], p[1], p[2], n))
    return rows

def files(path):
    out = []
    for ln in open(path):
        p = ln.rstrip('\n').split('\t')
        if len(p) < 3 or p[0] == 'path': continue
        try: out.append((p[0], int(p[1]), int(p[2])))
        except ValueError: pass
    return out

def scan_bytes(b):
    """RIFF/EA3 ATRAC streams inside a byte string: returns (at3p, at3, other) counts."""
    at3p = at3 = 0
    i = b.find(b'RIFF')
    while i >= 0:
        if b[i + 8:i + 16] == b'WAVEfmt ' and i + 20 + 2 <= len(b):
            tag = struct.unpack_from('<H', b, i + 20)[0]
            if tag == 0xFFFE and b[i + 20 + 24:i + 20 + 40] == AT3P_GUID: at3p += 1
            elif tag == 0x0270: at3 += 1
        i = b.find(b'RIFF', i + 4)
    i = b.find(b'EA3')
    while i >= 0:
        if i + 0x24 <= len(b) and b[i + 3] == 1 and b[i + 4:i + 6] in (b'\x00\xff', b'\x00\x01'):   # OMA "EA3\x01" header, codec id at +0x20
            codec = b[i + 0x20]
            if codec == 1: at3p += 1
            elif codec == 0: at3 += 1
        i = b.find(b'EA3', i + 3)
    return at3p, at3

def psmf_audio(b):
    """PSMF: ATRAC3plus sound = MPEG-PS private stream 1 (00 00 01 BD) packets whose payload starts with the 0F D0 frame header."""
    if b[:4] != b'PSMF' or len(b) < 16: return None
    off = struct.unpack_from('>I', b, 8)[0]; n = 0
    i = b.find(b'\x00\x00\x01\xbd', off)
    while i >= 0 and n < 4:
        body = i + 6; hl = b[body + 2] if body + 2 < len(b) else 0; pay = body + 3 + hl + 4
        if b[pay:pay + 2] == b'\x0f\xd0': n += 1
        i = b.find(b'\x00\x00\x01\xbd', i + 4)
    return n > 0

def disc_facts(iso, flist):
    f = open(iso, 'rb'); at3p_files = []; at3_files = []; pmf_at3p = []; pmf_other = []
    for path, size, extent in flist:
        if size <= 0: continue
        f.seek(extent * 2048); b = f.read(size)
        if path.lower().endswith('.pmf'):
            a = psmf_audio(b)
            (pmf_at3p if a else pmf_other).append(path)
            continue
        # 2.3 (after 2.2 shipped NPJH50107 without its component): movies are also looked for INSIDE every file, by signature. A PSMF header is
        # "PSMF" + four ASCII digits, the stream offset at +8 and the stream size at +12 (big endian); an archive may hold many.
        i = b.find(b'PSMF')
        while i >= 0:
            if b[i + 4:i + 8].isdigit() and i + 16 <= len(b):
                off, sz = struct.unpack_from('>II', b, i + 8)
                if 0 < off <= 0x10000 and sz:
                    a = psmf_audio(b[i:i + off + sz])
                    (pmf_at3p if a else pmf_other).append('%s@0x%x' % (path, i))
            i = b.find(b'PSMF', i + 4)
        p, t = scan_bytes(b)
        if p: at3p_files.append((path, p))
        if t: at3_files.append((path, t))
    return at3p_files, at3_files, pmf_at3p, pmf_other

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--game', nargs=4, action='append', metavar=('ID', 'IMPORTS', 'FILES', 'ISO'), required=True)
    ap.add_argument('--tsv'); ap.add_argument('--header'); ap.add_argument('--json')
    ap.add_argument('--report', nargs=2, action='append', default=[], metavar=('ID', 'RUN_REPORT')); a = ap.parse_args()
    reports = {}
    for gid, rp in a.report:
        r = json.load(open(rp))
        if r.get('format') != 'nimbus.psp-run-report.v1' or r.get('game') != gid or r.get('core_source_kind') != 'psp-lift-id-v1':
            sys.exit('at3p_need.py: %s is not a psp-run-report.v1 of %s with a psp-lift-id-v1 core_source' % (rp, gid))
        reports[gid] = r
    if a.json and sorted(reports) != sorted(g[0] for g in a.game): sys.exit('at3p_need.py: --json needs exactly one --report per --game')
    rows = []
    for gid, imp, fl, iso in a.game:
        im = imports(imp); used = lambda S: sorted('%s(%d)' % (n, c) for _, _, n, c in im if n in S and c > 0)
        hl, ll, mp = used(HL), used(LL), used(MP); codec = sorted('%s(%d)' % (n, c) for _, _, n, c in im if n.startswith('sceAudiocodec') and c > 0)
        at3p, at3, pmfp, pmfo = disc_facts(iso, files(fl))
        needs = bool((hl or ll) and at3p) or bool(mp and pmfp) or bool(codec and (at3p or pmfp))
        why = []
        if (hl or ll) and at3p: why.append('sceAtrac API + %d ATRAC3plus RIFF/OMA stream(s) on the disc' % sum(n for _, n in at3p))
        if mp and pmfp: why.append('sceMpeg ATRAC + %d PSMF with ATRAC3plus sound' % len(pmfp))
        if not why: why.append('no reachable ATRAC3plus: ' + ('ATRAC API but no ATRAC3plus data' if (hl or ll or mp) else 'no ATRAC import with call sites'))
        rows.append(dict(game=gid, needs='yes' if needs else 'no', why='; '.join(why), hl=' '.join(hl) or '-', ll=' '.join(ll) or '-', mpeg=' '.join(mp) or '-',
                         audiocodec=' '.join(codec) or '-', at3p_streams=sum(n for _, n in at3p), at3p_files=len(at3p), at3_streams=sum(n for _, n in at3),
                         pmf_at3p=len(pmfp), pmf_other=len(pmfo), at3p_examples=' '.join(p for p, _ in at3p[:4]) or '-', pmf_examples=' '.join(pmfp[:4]) or '-',
                         imports_sha=hashlib.sha256(open(imp, 'rb').read()).hexdigest()[:16],
                         _entry=sorted({n for _, _, n, c in im if c > 0 and (n in HL or n in LL or n in MP or n.startswith('sceAudiocodec'))}),
                         _disc=dict(atrac_files=len(at3p), psmf_with_atrac_audio=len(pmfp))))
    cols = ['game', 'needs', 'why', 'hl', 'll', 'mpeg', 'audiocodec', 'at3p_streams', 'at3p_files', 'at3_streams', 'pmf_at3p', 'pmf_other', 'at3p_examples', 'pmf_examples', 'imports_sha']
    txt = '# at3p_need.py (MASTER-TOOL-MIRROR/tools/psprecomp): does each PSP game reach ATRAC3plus (needs the ME component)? machine-made, do not edit\n' + '\t'.join(cols) + '\n'
    txt += ''.join('\t'.join(str(r[c]) for c in cols) + '\n' for r in rows)
    if a.tsv: open(a.tsv, 'w').write(txt)
    sys.stdout.write(txt)
    if a.header:
        h = ['/* GENERATED by MASTER-TOOL-MIRROR/tools/psprecomp/at3p_need.py (lane CORE 2.0) from each game\'s lifted import table (games/<ID>/IMPORTS.tsv) and disc;',
             ' * do not edit. 1 = the game reaches ATRAC3plus: the host stops loudly when no ME component is attached. */',
             '#ifndef NIMBUSHOST_PSP_AT3P_NEED_H', '#define NIMBUSHOST_PSP_AT3P_NEED_H',
             'static const struct { const char* game; int needs; const char* why; } kPspAt3pNeed[] = {']
        for r in rows: h.append('  { "%s", %d, "%s" },' % (r['game'], 1 if r['needs'] == 'yes' else 0, r['why'].replace('"', "'")))
        h += ['};', '#endif']
        open(a.header, 'w').write('\n'.join(h) + '\n')
    if a.json:
        games = {}
        for r in rows:
            rep = reports[r['game']]
            games[r['game']] = {'needs_atrac3plus': r['needs'] == 'yes', 'why': r['why'], 'entry_points': r['_entry'], 'core_source': rep['core_source'],
                                'core_source_kind': rep['core_source_kind'], 'imports_sha256_16': r['imports_sha'], 'disc': r['_disc'],
                                'at3p_streams': r['at3p_streams']}
        doc = {'schema': 'nimbus.atrac-use.v1', 'generated_by': 'MASTER-TOOL-MIRROR/tools/psprecomp/at3p_need.py', 'games': games}
        open(a.json, 'w').write(json.dumps(doc, indent=1, sort_keys=True) + '\n')

if __name__ == '__main__': main()

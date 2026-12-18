#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""name_merge.py: merge the function names found by the naming tools into one decomp-toolkit symbols file.

Dev-only (name_game.sh runs it; nothing here ships). Inputs are the outputs of existing reverse-engineering tools,
never guesses:
  map      the target's own map/symbols.txt names: decomp-toolkit detections ("target") and sig_name.py passes,
           as told by naming/naming-report.tsv
  fid      Ghidra Function ID, a .fidb built from the reference game's named functions
  bsim     Ghidra BSim (decompiler feature vectors), mutual best matches against the reference / peer games
  vt       Ghidra Auto Version Tracking (exact bytes/instructions/mnemonics, reference and implied correlators)
  strref   the function's own diagnostic strings (CRI 'E1122615: mwPlyRelCurFrm: ...'), strref_name.py
  peer     a name a peer game (same developer) carries, through the target<->peer pairs (vt + bsim + link order)
Every tool proposes (name, weight); the weights add per name and the best name wins when its score reaches 1.5.
Function boundaries are copied from the target symbols.txt unchanged; only names of type:function lines change.
No Dolphin or other GPL input: the library (SDK) range comes from the reference and the target being different
developers' games, so what VT / BSim match exactly between them is library code, plus decomp-toolkit's own
detections, taken where those hits are dense in link order.

  name_merge.py --id ID --symbols map/symbols.txt --report naming/naming-report.tsv
      --fid X.fid.tsv --strref X.strref.tsv --ref-symbols REF/symbols.txt --ref-bsim A__B.bsim.tsv --ref-vt REF__ID.vt.tsv
      [--peer PEERID:peer_symbols_or_sources:A__B.bsim.tsv:PEER__ID.vt.tsv ...]
      --out map/symbols-named.txt --sources map/symbols-named.sources.tsv --pairs-dir DIR
"""
import argparse, collections, csv, os, re

SYM = re.compile(r'^(\S+) = (\.[\w.]+):0x([0-9A-Fa-f]+); // type:function size:0x([0-9A-Fa-f]+)(.*)$')
PLACEHOLDER = re.compile(r'^(fn|func|lbl|zz|sub|FUN|dtor|ctor)_[0-9A-Fa-f]{6,8}$')
VALID = re.compile(r'^[A-Za-z_$@.?<>~][A-Za-z0-9_$@.?<>~:,]*$')
ACCEPT = 1.5
EXACT_VT = ('Exact Function Bytes Match', 'Exact Function Instructions Match')

def load_symbols(path):
    fns = collections.OrderedDict()
    for l in open(path):
        m = SYM.match(l.rstrip('\n'))
        if m: fns[int(m.group(3), 16)] = (m.group(1), int(m.group(4), 16), m.group(2))
    return fns

def clean(name):
    name = name.split('\t')[0].strip()
    if '(' in name: name = name.split('(')[0].strip()
    name = name.replace(' ', '')
    return name if name and VALID.match(name) and not PLACEHOLDER.match(name) else None

def read_tsv(path):
    if not path or not os.path.exists(path): return []
    return list(csv.DictReader(open(path), delimiter='\t'))

def bsim_tops(path, me):
    """{(side, addr): [(sim, sig, other, self)]} with side 'me' = rows whose src is the target."""
    top = collections.defaultdict(list)
    if not path or not os.path.exists(path): return top
    a_is_me = os.path.basename(path).split('__')[0] == me
    for r in read_tsv(path):
        side = 'me' if (r['dir'] == 'AB') == a_is_me else 'other'
        top[(side, int(r['src'], 16))].append((float(r['sim']), float(r['sig']), int(r['dst'], 16), float(r['src_self'])))
    return top

def bsim_mutual(top):
    """target addr -> (other addr, sim, sig, strength). Strict mutual best: the best is unique on both sides."""
    out = {}
    for (side, s), l in top.items():
        if side != 'me': continue
        b = l[0]
        if b[0] < 0.5 or b[3] < 5: continue
        if len(l) > 1 and l[1][0] >= b[0]: continue
        back = top.get(('other', b[2]))
        if not back or back[0][2] != s or (len(back) > 1 and back[1][0] >= back[0][0]): continue
        margin = min(b[0] - (l[1][0] if len(l) > 1 else 0), back[0][0] - (back[1][0] if len(back) > 1 else 0))
        strong = b[0] >= 0.9 and b[3] >= 15 and margin >= 0.02
        out[s] = (b[2], b[0], b[1], 'strong' if strong else 'weak')
    return out

VT_W = {'Exact Function Bytes Match': 3.0, 'Exact Function Instructions Match': 3.0,
        'Combined Function and Data Reference Match': 2.5, 'Exact Function Mnemonics Match': 2.0,
        'Implied Match': 2.0, 'Duplicate Function Instructions Match': 2.0}

def vt_accepted(path, me):
    """target addr -> (other addr, best correlator, similarity, confidence) for ACCEPTED function associations.
    The file is SRC__DST.vt.tsv; either side may be the target."""
    out = {}
    if not path: return out
    me_dst = os.path.basename(path).split('.')[0].split('__')[1] == me
    for r in read_tsv(path):
        if r['status'] != 'ACCEPTED': continue
        d, s = int(r['dst'], 16), int(r['src'], 16)
        if not me_dst: d, s = s, d
        w = VT_W.get(r['correlator'], 1.5)
        if d not in out or w > VT_W.get(out[d][1], 1.5):
            out[d] = (s, r['correlator'], float(r['similarity']), float(r['confidence']))
    return out

def pairs(me_fns, other_fns, bm, vt, top):
    """target<->other pairs: vt and bsim first, then link-order gap fill between agreeing anchors."""
    p = {}
    for a, (o, cor, sim, conf) in vt.items():
        p[a] = {'other': o, 'vt': cor, 'vt_sim': sim, 'vt_conf': conf}
    for a, (o, sim, sig, st) in bm.items():
        if a in p and p[a]['other'] != o:
            p[a]['bsim_conflict'] = '%08X' % o
            continue
        p.setdefault(a, {'other': o})
        p[a].update({'bsim_sim': sim, 'bsim_sig': sig, 'bsim': st})
    # one target function per other function: keep the stronger evidence
    by_o = collections.defaultdict(list)
    for a, e in p.items(): by_o[e['other']].append(a)
    for o, l in by_o.items():
        if len(l) > 1:
            l.sort(key=lambda a: (('vt' in p[a]) + ('bsim' in p[a]), p[a].get('bsim_sim', 0)), reverse=True)
            for a in l[1:]: del p[a]
    # gap fill: between consecutive anchors that keep address order on both sides, pair the functions in order
    # when both gaps hold the same count and BSim lists the pair among its top 5 with similarity >= 0.4
    me_l, ot_l = list(me_fns), list(other_fns)
    mi = {a: i for i, a in enumerate(me_l)}; oi = {a: i for i, a in enumerate(ot_l)}
    anchors = sorted((mi[a], oi[e['other']]) for a, e in p.items() if a in mi and e['other'] in oi)
    sims = {}
    for (side, s), l in top.items():
        for sim, sig, o, _ in l:
            k = (s, o) if side == 'me' else (o, s)
            sims[k] = max(sims.get(k, 0), sim)
    used_o = {e['other'] for e in p.values()}
    for (i1, j1), (i2, j2) in zip(anchors, anchors[1:]):
        if j2 <= j1 or i2 - i1 != j2 - j1 or i2 - i1 < 2: continue
        for k in range(1, i2 - i1):
            a, o = me_l[i1 + k], ot_l[j1 + k]
            if a in p or o in used_o: continue
            sim = sims.get((a, o), 0)
            if sim >= 0.4:
                p[a] = {'other': o, 'order': 'gap', 'bsim_sim': sim}
                used_o.add(o)
    # gap align: where the two gaps differ in length, a monotone alignment (longest chain by BSim similarity,
    # pairs >= 0.6 only) between the same agreeing anchors
    anchors = sorted((mi[a], oi[e['other']]) for a, e in p.items() if a in mi and e['other'] in oi)
    for (i1, j1), (i2, j2) in zip(anchors, anchors[1:]):
        if j2 <= j1 or i2 - i1 < 2 or j2 - j1 < 2 or i2 - i1 > 400 or j2 - j1 > 400: continue
        A = [x for x in me_l[i1 + 1:i2] if x not in p]; B = [y for y in ot_l[j1 + 1:j2] if y not in used_o]
        if not A or not B: continue
        n, m = len(A), len(B)
        dp = [[0.0] * (m + 1) for _ in range(n + 1)]
        for x in range(n - 1, -1, -1):
            for y in range(m - 1, -1, -1):
                sim = sims.get((A[x], B[y]), 0)
                dp[x][y] = max(dp[x + 1][y], dp[x][y + 1], (dp[x + 1][y + 1] + sim) if sim >= 0.6 else 0)
        x = y = 0
        while x < n and y < m:
            sim = sims.get((A[x], B[y]), 0)
            if sim >= 0.6 and dp[x][y] == dp[x + 1][y + 1] + sim:
                p[A[x]] = {'other': B[y], 'order': 'align', 'bsim_sim': sim}; used_o.add(B[y]); x += 1; y += 1
            elif dp[x][y] == dp[x + 1][y]: x += 1
            else: y += 1
    for a, e in p.items():
        s = 0.0
        if 'vt' in e: s += VT_W.get(e['vt'], 1.5)
        if e.get('bsim') == 'strong': s += 2.0
        elif e.get('bsim') == 'weak': s += 1.0
        if e.get('order'): s += 1.0
        e['score'] = s
    return p

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--id', required=True)
    ap.add_argument('--symbols', required=True)
    ap.add_argument('--report')
    ap.add_argument('--fid'); ap.add_argument('--strref')
    ap.add_argument('--ref-id', default='GZEE70')
    ap.add_argument('--ref-symbols'); ap.add_argument('--ref-bsim'); ap.add_argument('--ref-vt')
    ap.add_argument('--peer', action='append', default=[])
    ap.add_argument('--out', required=True); ap.add_argument('--sources', required=True)
    ap.add_argument('--pairs-dir', required=True); ap.add_argument('--stats')
    a = ap.parse_args()

    fns = load_symbols(a.symbols)
    cand = collections.defaultdict(lambda: collections.defaultdict(list))   # addr -> name -> [(tool, w, detail)]
    def add(addr, name, tool, w, detail=''):
        n = clean(name) if name else None
        if n and addr in fns and w > 0: cand[addr][n].append((tool, w, detail))

    how_of = {int(r['address'], 16): r['how'] for r in read_tsv(a.report) if r.get('name')}
    ref = load_symbols(a.ref_symbols) if a.ref_symbols else {}
    rtop = bsim_tops(a.ref_bsim, a.id); rbm = bsim_mutual(rtop); rvt = vt_accepted(a.ref_vt, a.id)

    # library (SDK / runtime) bands. The reference and the target are different developers' games, so a function
    # VT matches exactly, or BSim at >= 0.99 strict mutual best, at >= 0x40 bytes, or sig_name's masked signature, or
    # a unique Function ID hit, is shared library code; where such
    # hits (and decomp-toolkit's own detections) are dense in link order is the library band, on both sides.
    xp = {}
    for t, (o, cor, sim, conf) in rvt.items():
        if cor in EXACT_VT and t in fns and fns[t][1] >= 0x40: xp[t] = o
    for t, (o, sim, sig, st) in rbm.items():
        if st == 'strong' and sim >= 0.99 and t in fns and fns[t][1] >= 0x40: xp.setdefault(t, o)
    # sig_name's masked-signature / call-graph names and unique Function ID hits are cross-developer matches too
    ref_by_name = {v[0]: k for k, v in ref.items()}
    for t, h in how_of.items():
        if h in ('signature', 'call-graph') and t in fns and fns[t][0] in ref_by_name: xp.setdefault(t, ref_by_name[fns[t][0]])
    for r in read_tsv(a.fid):
        t = int(r['addr'], 16)
        if r['nnames'] == '1' and float(r['overall']) >= 30 and r['name'] in ref_by_name: xp.setdefault(t, ref_by_name[r['name']])
    def bands_of(hits, sizes, k=10, span=0x10000, pad=0x2000):
        hits = sorted(set(hits)); out = []
        for i in range(len(hits) - k):
            if hits[i + k] - hits[i] < span:
                e = hits[i + k] + sizes.get(hits[i + k], 0)
                if out and hits[i] <= out[-1][1] + pad: out[-1][1] = max(out[-1][1], e)
                else: out.append([hits[i], e])
        return out
    dtk_named = [k for k, v in fns.items() if v[2] != '.init' and not PLACEHOLDER.match(v[0]) and how_of.get(k) == 'target']
    bands = bands_of(list(xp) + dtk_named, {k: v[1] for k, v in fns.items()})
    lib_start = bands[0][0] if bands else None
    lib_end = bands[-1][1] if bands else None
    ref_bands = bands_of([o for o in xp.values() if o in ref], {k: v[1] for k, v in ref.items()})
    ref_game = {v[0] for k, v in ref.items() if ref_bands and v[2] != '.init' and not any(b0 - 0x4000 <= k <= b1 + 0x4000 for b0, b1 in ref_bands)}
    def in_game(addr): return fns[addr][2] != '.init' and lib_start is not None and addr < lib_start
    def klass(addr):
        # sdk: inside a library band (Nintendo SDK, Metrowerks runtime/MSL/TRK, whatever the reference shares);
        # middleware: library code after the first band that the reference does not share (CRI ADX/Sofdec, MusyX...);
        # game: the code before the libraries
        if fns[addr][2] == '.init': return 'sdk'
        if lib_start is None or addr < lib_start: return 'game'
        return 'sdk' if any(b0 <= addr < b1 for b0, b1 in bands) else 'middleware'
    _add = add
    def add(addr, name, tool, w, detail=''):
        if addr in fns and tool in ('fid', 'bsim', 'vt', 'sig_name') and (name in ref_game or in_game(addr)):
            # the reference names its own game code (another developer's engine), and library names landing in the
            # target's game code are generic shapes: only a long, exact match counts
            exact = 'Exact Function' in detail or re.search(r'sim (1\.000|0\.99)', detail)
            if not (fns[addr][1] >= 0x100 and exact):
                w *= 0.2; detail += ' reference game code' if name in ref_game else ' lands in game code'
        _add(addr, name, tool, w, detail)

    # map: dtk + sig_name (how from the naming report)
    how = {int(r['address'], 16): r['how'] for r in read_tsv(a.report) if r.get('name')}
    HOW_W = {'target': 10.0, 'signature': 3.0, 'call-graph': 2.0, 'anchored-similar': 1.5, 'anchored-order': 1.5}
    for addr, (name, size, sec) in fns.items():
        if PLACEHOLDER.match(name): continue
        h = how.get(addr, 'map')
        add(addr, name, 'dtk' if h == 'target' else 'sig_name', HOW_W.get(h, 1.5), h)

    # fid: Ghidra Function ID against the reference fidb
    for r in read_tsv(a.fid):
        sc = float(r['overall']); uniq = r['nnames'] == '1'
        w = (3.0 if sc >= 30 else 2.0 if sc >= 20 else 1.5) if uniq else 0.5
        add(int(r['addr'], 16), r['name'], 'fid', w, 'score %.1f%s' % (sc, '' if uniq else ' multi:' + r['candidates'][:120]))

    # strref: the function's own diagnostic strings carry its name (strref_name.py)
    if a.strref and os.path.exists(a.strref):
        for l in open(a.strref):
            f = l.rstrip('\n').split('\t')
            add(int(f[0], 16), f[2], 'strref', 1.5, f[4][:60])

    # reference game (named): bsim + vt
    for addr, (o, sim, sig, st) in rbm.items():
        if o in ref: add(addr, ref[o][0], 'bsim', 3.0 if st == 'strong' else 1.0, '%s sim %.3f sig %.1f' % (a.ref_id, sim, sig))
    for addr, (o, cor, sim, conf) in rvt.items():
        if o in ref: add(addr, ref[o][0], 'vt', VT_W.get(cor, 1.5), '%s %s' % (a.ref_id, cor))

    # peers: pairs + names that did not come from this game
    os.makedirs(a.pairs_dir, exist_ok=True)
    peer_pairs = {}; pnames_all = {}
    for spec in a.peer:
        pid, psrc, pbsim, pvt = spec.split(':')
        pnames = {}; pclass = {}; pall = {}
        if psrc.endswith('.tsv'):
            for r in read_tsv(psrc):
                pclass[int(r['address'], 16)] = r['class']; pall[int(r['address'], 16)] = r['name']
                if r['name'] and ('peer:' + a.id) not in r['tools']: pnames[int(r['address'], 16)] = r['name']
            pfns = collections.OrderedDict((int(r['address'], 16), 1) for r in read_tsv(psrc))
        else:
            pf = load_symbols(psrc); pfns = pf
            pnames = {k: v[0] for k, v in pf.items() if not PLACEHOLDER.match(v[0])}; pall = dict(pnames)
        top = bsim_tops(pbsim, a.id)
        pp = pairs(fns, pfns, bsim_mutual(top), vt_accepted(pvt, a.id), top)
        peer_pairs[pid] = pp
        pnames_all[pid] = pall
        lib = lambda c: 'game' if c == 'game' else 'lib'
        for addr, e in pp.items():
            n = pnames.get(e['other'])
            if not n: continue
            w, d = min(e['score'], 3.0), 'pair score %.1f' % e['score']
            pc = pclass.get(e['other'])
            if pc and lib(pc) != lib(klass(addr)) and fns[addr][1] < 0x100:
                w *= 0.2; d += ' class mismatch (%s here, %s in %s)' % (klass(addr), pc, pid)
            add(addr, n, 'peer:' + pid, w, d)

    # vote
    final = {}
    for addr, names in cand.items():
        scored = sorted(((sum(w for _, w, _ in ev), len({t.split(':')[0] for t, _, _ in ev}), n, ev) for n, ev in names.items()), key=lambda x: (x[0], x[1]), reverse=True)
        final[addr] = scored
    chosen = {}
    for addr, sc in final.items():
        if sc[0][0] >= ACCEPT: chosen[addr] = sc[0]
    # one function per name: the best score keeps it
    byname = collections.defaultdict(list)
    for addr, s in chosen.items(): byname[s[2]].append(addr)
    lost = {}
    for n, l in byname.items():
        if len(l) > 1:
            l.sort(key=lambda x: chosen[x][0], reverse=True)
            for x in l[1:]: lost[x] = chosen.pop(x)

    # write symbols-named.txt: the target map with function names replaced
    with open(a.out, 'w') as w:
        for l in open(a.symbols):
            m = SYM.match(l.rstrip('\n'))
            if m:
                addr = int(m.group(3), 16)
                if addr in chosen:
                    l = chosen[addr][2] + l[len(m.group(1)):]
                elif not PLACEHOLDER.match(m.group(1)):
                    l = 'fn_%08X' % addr + l[len(m.group(1)):]
            w.write(l)
    for pid, pp in peer_pairs.items():
        pall = pnames_all[pid]
        with open(os.path.join(a.pairs_dir, '%s__%s.pairs.tsv' % (a.id, pid)), 'w') as w:
            w.write('%s\t%s\tscore\tvt_correlator\tvt_similarity\tbsim_similarity\tbsim_significance\tbsim_class\torder\tclass\t%s_name\t%s_name\n' % (a.id, pid, a.id, pid))
            for addr in sorted(pp):
                e = pp[addr]
                w.write('%08X\t%08X\t%.1f\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' % (addr, e['other'], e['score'], e.get('vt', ''),
                        '%.3f' % e['vt_sim'] if 'vt_sim' in e else '', '%.3f' % e['bsim_sim'] if 'bsim_sim' in e else '',
                        '%.1f' % e['bsim_sig'] if 'bsim_sig' in e else '', e.get('bsim', ''), e.get('order', ''), klass(addr),
                        chosen[addr][2] if addr in chosen else '', pall.get(e['other'], '')))
    conf_of = lambda s: 'high' if s[0] >= 5 or s[1] >= 2 else 'medium' if s[0] >= 2.5 else 'low'
    stats = collections.Counter()
    with open(a.sources, 'w') as w:
        w.write('address\tsize\tname\tclass\tconfidence\tscore\ttools\tevidence\talternatives\n')
        for addr, (old, size, sec) in fns.items():
            s = chosen.get(addr); k = klass(addr)
            alts = ';'.join('%s=%.1f' % (x[2], x[0]) for x in final.get(addr, []) if not s or x[2] != s[2])[:300]
            if addr in lost: alts = 'name-taken:' + lost[addr][2] + ';' + alts
            if s:
                tools = sorted({t for t, _, _ in s[3]})
                ev = ';'.join('%s(%.1f %s)' % (t, wt, d) for t, wt, d in s[3])
                w.write('%08X\t%X\t%s\t%s\t%s\t%.1f\t%s\t%s\t%s\n' % (addr, size, s[2], k, conf_of(s), s[0], ','.join(tools), ev, alts))
                stats['named'] += 1; stats['named_' + k] += 1; stats['conf_' + conf_of(s)] += 1
                for t in {t.split(':')[0] for t in tools}: stats['tool_' + t] += 1
                stats['top_' + max(s[3], key=lambda x: x[1])[0].split(':')[0]] += 1
            else:
                w.write('%08X\t%X\t\t%s\t\t\t\t\t%s\n' % (addr, size, k, alts))
            stats['all_' + k] += 1
    stats['functions'] = len(fns)
    print('%s: %d functions (sdk %d in %s, middleware %d, game %d), named %d (sdk %d, middleware %d, game %d); confidence high %d medium %d low %d'
          % (a.id, len(fns), stats['all_sdk'], ' '.join('%08X-%08X' % tuple(b) for b in bands), stats['all_middleware'], stats['all_game'], stats['named'], stats['named_sdk'], stats['named_middleware'], stats['named_game'],
             stats['conf_high'], stats['conf_medium'], stats['conf_low']))
    print('  functions with a vote from: ' + ', '.join('%s %d' % (k[5:], v) for k, v in sorted(stats.items()) if k.startswith('tool_')))
    print('  strongest single vote from: ' + ', '.join('%s %d' % (k[4:], v) for k, v in sorted(stats.items()) if k.startswith('top_')))
    for pid, pp in peer_pairs.items():
        c = collections.Counter('vt+bsim' if 'vt' in e and 'bsim' in e else 'vt' if 'vt' in e else 'bsim' if 'bsim' in e else e.get('order', '?') for e in pp.values())
        print('  pairs with %s: %d (%s)' % (pid, len(pp), ', '.join('%s %d' % kv for kv in sorted(c.items()))))
    if a.stats:
        with open(a.stats, 'w') as w:
            for k, v in sorted(stats.items()): w.write('%s\t%s\n' % (k, v))

if __name__ == '__main__':
    main()

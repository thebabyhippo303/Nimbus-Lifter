#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""m4a (Sappy) sound data, static walk from the song table: songs, tracks, voicegroups, samples, waves. Reads the ROM only.

  agb_m4a_walk.py ROM SONGTABLE_ADDR OUTDIR [VOICEGROUPS.tsv]

With VOICEGROUPS.tsv (addr, voices per group; e.g. from a decomp's voice_groups.inc) every voice of every group is walked, not only
the ones a track selects, so samples no song plays are still counted (class 'sound-voice-unselected').

Song table entries {u32 header, u16 ms, u16 me} run while the header is a ROM pointer to a valid header {u8 ntracks <= 16, u8 blocks,
u8 prio, u8 reverb, u32 voicegroup, u32 track[ntracks]}. Tracks are parsed byte by byte to FINE (0xB1); GOTO/PATT targets are followed,
VOICE (0xBD) numbers give the voices used. Voices are 12 bytes: 0x00/0x08/0x10/0x18 direct sound -> sample {u32 flags, u32 freq,
u32 loop, u32 size; size+1 bytes of data, the last a copy}; 0x03/0x0b programmable wave -> 16 bytes; 0x40 keysplit -> {voicegroup,
128-byte key map}; 0x80 drum kit -> voicegroup indexed by key; others are PSG with no data. Outputs ranges.tsv (rom, bytes, class:
sound-song-table, -song-header, -track, -voice, -voice-unselected, -sample, -wave, -keymap; the --regions form of agb_rom_inventory.py)
and summary.json. Taught by KirBA B8KE01 (Marrow/OPUSB, count audit 2026-12-01).
"""
import collections, json, os, struct, sys

BASE = 0x08000000
ARGS = {0xBB: 1, 0xBC: 1, 0xBD: 1, 0xBE: 1, 0xBF: 1, 0xC0: 1, 0xC1: 1, 0xC2: 1, 0xC3: 1, 0xC4: 1, 0xC5: 1, 0xC8: 1, 0xBA: 1, 0xB9: 3}


def main():
    rom = open(sys.argv[1], 'rb').read(); table = int(sys.argv[2], 16); outdir = sys.argv[3]
    n = len(rom)
    isrom = lambda v: BASE <= v < BASE + n
    w = lambda a: struct.unpack_from('<I', rom, a - BASE)[0]
    b = lambda a: rom[a - BASE]
    ranges = []   # (addr, bytes, kind)
    def header_ok(hp):
        if not isrom(hp):
            return False
        nt = b(hp)
        if nt > 16 or not isrom(w(hp + 4)) and nt:
            return False
        return all(isrom(w(hp + 8 + 4 * k)) for k in range(nt))
    songs = []; a = table
    while header_ok(w(a)):
        songs.append(w(a)); a += 8
    ranges.append((table, a - table, 'song-table'))
    track_bytes = set(); voices_used = collections.defaultdict(set); headers = set()
    bad = collections.Counter()
    def parse_track(start, vg):
        todo = [start]; done = set()
        while todo:
            p = todo.pop()
            if p in done:
                continue
            done.add(p); last = None
            for _ in range(200000):
                if not isrom(p):
                    bad['track-left-rom'] += 1; break
                c = b(p); track_bytes.add(p)
                if c < 0x80:              # running status: arguments of the last command/note
                    p += 1; continue
                if c == 0xB1 or c == 0xB4:      # FINE, PEND
                    break
                if c in (0xB2, 0xB3):          # GOTO, PATT
                    t = w(p + 1)
                    for k in range(5):
                        track_bytes.add(p + k)
                    if isrom(t):
                        todo.append(t)
                    else:
                        bad['jump-outside-rom'] += 1
                    if c == 0xB2:
                        break
                    p += 5; continue
                if c == 0xB5:                  # REPT count, ptr
                    for k in range(6):
                        track_bytes.add(p + k)
                    todo.append(w(p + 2)); p += 6; continue
                if c == 0xBD:
                    voices_used[vg].add(b(p + 1))
                if c in ARGS:
                    for k in range(1, ARGS[c] + 1):
                        track_bytes.add(p + k)
                    p += 1 + ARGS[c]; continue
                if c == 0xCD:                  # XCMD type + arg
                    for k in range(1, 3):
                        track_bytes.add(p + k)
                    p += 3; continue
                p += 1                          # waits 0x80-0xB0, notes 0xCE-0xFF (their optional args are < 0x80, taken above)
            else:
                bad['track-too-long'] += 1
    for hp in songs:
        if hp in headers:
            continue
        headers.add(hp); nt = b(hp); vg = w(hp + 4)
        ranges.append((hp, 8 + 4 * nt, 'song-header'))
        for k in range(nt):
            parse_track(w(hp + 8 + 4 * k), vg)
    # voicegroups: the voices the tracks select, followed into keysplits and drum kits
    samples = {}; waves = set(); keymaps = set(); voice_recs = set(); kinds = collections.Counter()
    def voice(addr, depth=0):
        if addr in voice_recs or depth > 3:
            return
        voice_recs.add(addr); t = b(addr)
        if t in (0x00, 0x08, 0x10, 0x18):
            s = w(addr + 4); kinds['directsound'] += 1
            if isrom(s) and s not in samples:
                size = w(s + 12)
                samples[s] = 16 + size + 1 if size < 0x400000 else 16
        elif t in (0x03, 0x0B):
            kinds['wave'] += 1; waves.add(w(addr + 4))
        elif t == 0x40:
            kinds['keysplit'] += 1; sub, km = w(addr + 4), w(addr + 8); keymaps.add(km)
            for key in range(128):
                voice(sub + 12 * b(km + key), depth + 1)
        elif t == 0x80:
            kinds['drumkit'] += 1; sub = w(addr + 4)
            for key in range(128):
                voice(sub + 12 * key, depth + 1)
        else:
            kinds['psg'] += 1
    for vg, progs in voices_used.items():
        for pr in progs:
            voice(vg + 12 * pr)
    selected = set(voice_recs); n_unselected_samples = len(samples)
    if len(sys.argv) > 4:
        for line in open(sys.argv[4]):
            ad, cnt = line.split()
            for k in range(int(cnt)):
                voice(int(ad, 16) + 12 * k)
    n_unselected_samples = len(samples) - n_unselected_samples
    for v in voice_recs:
        ranges.append((v, 12, 'voice' if v in selected else 'voice-unselected'))
    for s, l in samples.items():
        ranges.append((s, l, 'sample'))
    for wv in waves:
        ranges.append((wv, 16, 'wave'))
    for km in keymaps:
        ranges.append((km, 128, 'keymap'))
    tb = sorted(track_bytes); start = None
    for i, p in enumerate(tb):
        if start is None:
            start = p
        if i + 1 == len(tb) or tb[i + 1] != p + 1:
            ranges.append((start, p + 1 - start, 'track')); start = None
    os.makedirs(outdir, exist_ok=True)
    with open(os.path.join(outdir, 'ranges.tsv'), 'w') as f:
        f.write('# rom\tbytes\tkind\n')
        for r in sorted(ranges):
            f.write('%08x\t%d\tsound-%s\n' % r)
    rates = collections.Counter(w(s + 4) >> 10 for s in samples)
    out = {'song_table': '%08x' % table, 'songs': len(songs), 'distinct_song_headers': len(headers), 'track_bytes': len(track_bytes),
           'voicegroups_used': len(voices_used), 'voice_records': len(voice_recs), 'voice_kinds': dict(kinds),
           'samples': len(samples), 'samples_only_in_unselected_voices': n_unselected_samples, 'voices_selected_by_tracks': len(selected), 'sample_bytes': sum(samples.values()), 'waves': len(waves), 'keymaps': len(keymaps),
           'sample_rates_hz': {str(k): v for k, v in rates.most_common(6)}, 'problems': dict(bad)}
    json.dump(out, open(os.path.join(outdir, 'summary.json'), 'w'), indent=1)
    print(json.dumps(out, indent=1))


if __name__ == '__main__':
    main()

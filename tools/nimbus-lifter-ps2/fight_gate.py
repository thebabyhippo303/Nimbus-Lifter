#!/usr/bin/env python3
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""fight_gate.py record GAME CORE NATIVE_C SAVE_DIR RUN_DIR... [--platform P] | fight_gate.py check GAME CORE [--platform P]     P = linux | windows | android
1.9: each platform core has its own proof file GAME-P.txt (the same evidence rules for every platform; a proof names one exact core). Without --platform the old single file GAME.txt is used.
Owner 2026-11-08: static ELF coverage only sees the blocks in the ELF. A PS2 core is NOT valid until it has booted with a valid save, played real 3D fights,
had every runtime VU1 memory image and dynamic jump start captured and compiled in, and finished full-length fights with zero traps.
Each RUN_DIR holds out.txt, err.txt and frames.txt (the frame count the run was asked for) and fight.ok (written only after a human or agent has looked at a screenshot of a real 3D fight from that run).
record writes ~/nimbus-builds-proof/GAME.txt; check fails unless that proof names this exact core."""
import hashlib, re, sys
from pathlib import Path
PROOF = Path.home() / 'nimbus-builds-proof'
PLATFORMS = ('linux', 'windows', 'android')
# The fight gate table (2.4, REIGAN; Botan radio #2095): each PS2 game with runtime fight proofs and its real save folder (the seed every proof
# boots with; the same names as in the recorded proofs, ~/nimbus-builds-proof/*.txt "save" lines). record refuses another folder for a game listed here.
SAVE_NAMES = {'SLUS21442': 'BASLUS-21442SDBZ', 'SLUS21678': 'BASLUS-21678DBZT3', 'SLES55605': 'BESLES-55605NARUTO5', 'SLPS25499': 'BISLPS-25499-sys'}
platform = None
if '--platform' in sys.argv:
    i = sys.argv.index('--platform'); platform = sys.argv[i + 1] if i + 1 < len(sys.argv) else ''; del sys.argv[i:i + 2]
    if platform not in PLATFORMS: sys.exit('FIGHT GATE FAILED: unknown platform ' + platform)
def sha(p): return hashlib.sha256(open(p, 'rb').read()).hexdigest()
def die(m): sys.exit('FIGHT GATE FAILED: ' + m)
if sys.argv[1] == 'record':
    game, core, nat, save = sys.argv[2:6]; runs = sys.argv[6:]
    if not runs: die('no fight runs given')
    s = Path(save); 
    if s.name == 'seed' or not re.match(r'B[AEI]S', s.name) or not any(s.iterdir()): die('save folder must be the game\'s real save name, got ' + s.name)
    if game in SAVE_NAMES and s.name != SAVE_NAMES[game]: die(f'{game}: the save folder must be {SAVE_NAMES[game]} (the fight gate table), got {s.name}')   # PS2 save folder: B + region (A USA, E Europe, I Japan) + product code (2.2: UN5's is BESLES-55605NARUTO5)
    lines = []
    for r in runs:
        d = Path(r); out = (d / 'out.txt').read_text(errors='replace'); err = (d / 'err.txt').read_text(errors='replace'); want = int((d / 'frames.txt').read_text().strip())
        m = re.findall(r'total traps (\d+); frames (\d+)', out)
        if not m: die(f'{r}: no end-of-run line')
        traps, got = map(int, m[-1])
        if traps or re.search(r'no compiled program|LOUD TRAP', err): die(f'{r}: traps {traps}')
        if got < want or 'HALTED' in out[out.rfind('total traps'):][:120]: die(f'{r}: stopped at frame {got} of {want}')
        if not (d / 'fight.ok').is_file(): die(f'{r}: no fight.ok, nobody has confirmed a real 3D fight in a screenshot')
        lines.append(f'run {d.name} frames {got} traps 0 fight confirmed')
    PROOF.mkdir(exist_ok=True); (PROOF / (f'{game}-{platform}.txt' if platform else f'{game}.txt')).write_text((f'platform {platform}\n' if platform else '') + f'core_sha256 {sha(core)}\nvu1_native_sha256 {sha(nat)}\nsave {s.name}\n' + '\n'.join(lines) + '\n'); print('fight gate: recorded', len(lines), 'runs for', game)
elif sys.argv[1] == 'check':
    game, core = sys.argv[2:4]; p = PROOF / (f'{game}-{platform}.txt' if platform else f'{game}.txt')
    if platform == 'windows' and not p.is_file() and (PROOF / f'{game}.txt').is_file(): p = PROOF / f'{game}.txt'   # the first proof (1.9, Windows core) predates per-platform files; it still has to name this exact core
    if not p.is_file(): die(f'{game}: no fight proof' + (f' for the {platform} core' if platform else '') + ', core has not completed the runtime fights')
    t = p.read_text()
    if f'core_sha256 {sha(core)}' not in t: die(f'{game}: fight proof is for a different core')
    print('fight gate: pass', game)
else: sys.exit(__doc__)

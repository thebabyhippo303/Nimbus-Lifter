#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# oracle.sh (Nimbus 2.2, lane TOOLS): one PCSX2 oracle script for ANY disc, on the mini PC. Merges TTT/UN5_2_2/oracle/oracle22-minipc.sh
# (no input) and oracle22-pad.sh (pad script played as key presses), themselves copies of the BT3 2.1 scripts (disc as an argument).
#
# usage: oracle.sh NAME ISO [-r sw|vk] [-t SECONDS] [-e EVERY] [-p PADFILE] [-o OFFSET_S] [-s SEED_DIR] [-c CARD.ps2] [-n]
#   NAME      run folder name: ~/pcsx2-oracle/run/NAME (refused if it exists)
#   ISO       the disc image (the argument that was hard-wired per game before)
#   -r        sw = GS software renderer (PCSX2's most exact GS; no texture dumps), vk = hardware Vulkan on the machine's GPU (GS "Dump Textures"
#             works only here). Default vk when -p is given (as oracle22-pad.sh), else sw (as oracle22-minipc.sh)
#   -t / -e   run length in seconds (default 600, with -p 300) / a screenshot of the private display every EVERY s (default 5, with -p 2)
#   -p        pad file of a host run ("<frame> <buttons active-low>" lines, Sony paddata order, host-n6/nimbushost-ps2.c pad_script_step), played as
#             key presses INSIDE the private Xvfb with xdotool at frame / 59.94 s + OFFSET_S (default 1.5) after PCSX2 starts
#   -s        a save FOLDER copied onto the fresh folder memory card first (a folder card holds save folders as they are); env SEED works too
#   -c        a raw 8 MB card file (mkcard.py next to this script: formatted, with save folders) used as slot 1 Mcd001.ps2 (a copy)
#   -n        dry run: print what would be done and which files would be written, change nothing, start nothing
# Always: its own settings copy of cfg-master in the run folder (a shared cfg is rewritten by other runs), a FRESH formatted folder memory
# card, a private Xvfb on the first free display from :57, PCSX2 v2.8.2 as a black box (-batch -fastboot), no input unless -p. Texture dumps
# (cfg/PCSX2/textures/<serial>/dumps/*.png, vk only) are COPIED into run/NAME/texdumps/ at the end. Kills only the PIDs it started.
# Game pictures and dumps stay on the mini PC under ~/pcsx2-oracle/run, never under ~/nimbus. ORACLE_HOME overrides ~/pcsx2-oracle.
set -u
usage() { sed -n '6,20p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
[ $# -ge 2 ] || usage
N=$1; ISO=$2; shift 2
R=; T=; E=; PADF=; OFF=1.5; SEED=${SEED:-}; CARD=; DRY=0
while getopts "r:t:e:p:o:s:c:nh" o; do case $o in r) R=$OPTARG;; t) T=$OPTARG;; e) E=$OPTARG;; p) PADF=$OPTARG;; o) OFF=$OPTARG;; s) SEED=$OPTARG;; c) CARD=$OPTARG;; n) DRY=1;; *) usage;; esac; done
[ -n "$R" ] || { [ -n "$PADF" ] && R=vk || R=sw; }
[ -n "$T" ] || { [ -n "$PADF" ] && T=300 || T=600; }
[ -n "$E" ] || { [ -n "$PADF" ] && E=2 || E=5; }
case $R in sw) RN=13;; vk) RN=14;; *) echo "renderer sw|vk"; exit 2;; esac
B=${ORACLE_HOME:-$HOME/pcsx2-oracle}; O=$B/run/$N; C=$O/cfg; INI=$C/PCSX2/inis/PCSX2.ini
APP=$B/app/pcsx2-v2.8.2.AppImage
[ -e "$O" ] && { echo "exists: $O"; exit 1; }
[ "$DRY" = 1 ] || { [ -f "$ISO" ] || { echo "no such disc: $ISO"; exit 3; }; [ -z "$PADF" ] || [ -f "$PADF" ] || { echo "no such pad file: $PADF"; exit 3; }; [ -z "$SEED" ] || [ -d "$SEED" ] || { echo "SEED is not a folder: $SEED"; exit 3; }; [ -z "$CARD" ] || [ "$(stat -c %s "$CARD" 2>/dev/null)" = 8650752 ] || { echo "CARD is not an 8 MB raw card: $CARD"; exit 3; }; [ -z "$CARD" ] || [ -z "$SEED" ] || { echo "-c and -s do not combine"; exit 3; }; }
# first free display from :57 (an X lock file or socket means taken)
D=57; while [ -e "/tmp/.X$D-lock" ] || [ -e "/tmp/.X11-unix/X$D" ]; do D=$((D + 1)); [ $D -lt 80 ] || { echo "no free display"; exit 4; }; done
DSP=:$D
if [ "$DRY" = 1 ]; then
  echo "oracle.sh DRY RUN (nothing is created or started)"
  echo "  run folder     $O  (exists: no)"
  echo "  disc           $ISO  ($( [ -f "$ISO" ] && echo found || echo 'not found on this machine' ))"
  echo "  renderer       $R (Renderer = $RN); texture dumps $( [ $R = vk ] && echo 'collected into texdumps/' || echo 'NOT produced by the software renderer' )"
  echo "  length         $T s, a screenshot every $E s -> $O/tNNNN.png"
  echo "  pad            ${PADF:-none (no input)}${PADF:+, offset $OFF s, key events -> $O/events.txt, played to $O/keys.log}"
  echo "  seed save      ${SEED:-none}${CARD:+; card file $CARD (copied in as Mcd001.ps2)}"
  echo "  display        $DSP (private Xvfb 1280x1024x24)"
  echo "  steps          1 mkdir $O; 2 cp -r $B/cfg-master/PCSX2 -> $C/PCSX2 (own settings copy); 3 delete its memory card files and old textures"
  echo "                 4 set Renderer = $RN and the config paths in $INI; 5 folder memory card $C/PCSX2/memcards/Mcd001.ps2${SEED:+ + copy of $SEED}"
  echo "                 6 Xvfb $DSP; 7 $APP -batch -fastboot -- \"$ISO\"; ${PADF:+8 python3 builds events.txt from the pad file; 9 xdotool plays it in $DSP only; }screenshots every $E s"
  echo "                 10 at the end: kill only the PIDs this run started; copy $C/PCSX2/textures/*/dumps -> $O/texdumps/ (vk); write run.log"
  [ -f "$B/cfg-master/PCSX2/inis/PCSX2.ini" ] && echo "  cfg-master     found ($(grep -c . "$B/cfg-master/PCSX2/inis/PCSX2.ini") ini lines; DumpReplaceableTextures: $(grep -m1 '^DumpReplaceableTextures' "$B/cfg-master/PCSX2/inis/PCSX2.ini" || echo 'not set'))" || echo "  cfg-master     not found on this machine ($B)"
  exit 0
fi
[ -d "$B/cfg-master/PCSX2" ] && [ -f "$APP" ] || { echo "no $B/cfg-master/PCSX2 or $APP"; exit 5; }
mkdir -p "$O" "$C"; cp -r "$B/cfg-master/PCSX2" "$C/"; rm -f "$C/PCSX2/memcards/"*.ps2; rm -rf "$C/PCSX2/textures/"*
sed -i -e "s/^Renderer = .*/Renderer = $RN/" -e "s#$B/cfg-master/PCSX2#$C/PCSX2#g" "$INI"
[ -z "$PADF" ] || grep -q "Start = Keyboard/Return" "$INI" || { echo "no key bindings in $INI"; exit 4; }
[ $R = sw ] || grep -q '^DumpReplaceableTextures = true' "$INI" || echo "warning: DumpReplaceableTextures is not true in $INI: no texture dumps" | tee -a "$O/run.log"
# 2.2 (UN5, measured): an empty pre-made folder is NOT mounted as a card (the game saw "no data" in slot 1 even for New Game). Without SEED / CARD
# no card file is made: PCSX2 then creates an 8 MB card file itself, but ERASED (all 0xFF, unformatted; measured un5-route4), which UN5 reads as
# "no data" even for New Game. -c CARD: a formatted raw card made by mkcard.py (the save folders inside), copied in as Mcd001.ps2.
# With SEED the folder card holds the save (UNVERIFIED: the un5-pad2 run did not see a seeded save either).
if [ -n "$SEED" ]; then mkdir -p "$C/PCSX2/memcards/Mcd001.ps2"; cp -r "$SEED" "$C/PCSX2/memcards/Mcd001.ps2/"; fi
if [ -n "$CARD" ]; then mkdir -p "$C/PCSX2/memcards"; cp "$CARD" "$C/PCSX2/memcards/Mcd001.ps2"; fi
export XDG_CONFIG_HOME=$C QT_QPA_PLATFORM=xcb
Xvfb $DSP -screen 0 1280x1024x24 -nolisten tcp > "$O/xvfb.log" 2>&1 & XV=$!; sleep 2; export DISPLAY=$DSP
"$APP" -batch -fastboot -- "$ISO" > "$O/pcsx2.log" 2>&1 & P=$!
T0=$(date +%s.%N); echo "xvfb $XV pcsx2 $P display $DSP renderer $R disc $ISO pad ${PADF:-none} offset $OFF seed ${SEED:-none} card ${CARD:-none} start $(date +%T)" >> "$O/run.log"
K=
if [ -n "$PADF" ]; then
python3 -I - "$PADF" "$OFF" > "$O/events.txt" <<'PY'
import sys
keys = {0x0800: 'Return', 0x0040: 'k', 0x0020: 'l', 0x0080: 'j', 0x0010: 'i', 0x1000: 'Up', 0x4000: 'Down', 0x8000: 'Left', 0x2000: 'Right'}
prev = 0xFFFF; off = float(sys.argv[2])
for line in open(sys.argv[1]):
    p = line.split()
    if len(p) < 2: continue
    f = int(p[0]); b = int(p[1], 16)
    for bit, k in keys.items():
        if (prev & bit) and not (b & bit): print(f'{f / 59.94 + off:.3f} keydown {k}')
        if not (prev & bit) and (b & bit): print(f'{f / 59.94 + off:.3f} keyup {k}')
    prev = b
PY
( sleep 4; W=$(xdotool search --pid $P 2>/dev/null | tail -1); xdotool mousemove 500 400; echo "window $W" >> "$O/run.log"
  while read -r t ev k; do now=$(echo "$(date +%s.%N) - $T0" | bc); d=$(echo "$t - $now" | bc); case $d in -*) ;; *) sleep $d;; esac
    W=$(xdotool search --pid $P 2>/dev/null | tail -1); [ -n "$W" ] && xdotool windowfocus $W 2>/dev/null; xdotool $ev $k; echo "$(echo "$(date +%s.%N) - $T0" | bc | cut -c1-7) $ev $k" >> "$O/keys.log"; done < "$O/events.txt" ) &
K=$!
fi
t=0; while [ $t -lt $T ]; do sleep $E; t=$((t + E)); kill -0 $P 2>/dev/null || { echo "pcsx2 ended at $t s" >> "$O/run.log"; break; }
  import -display $DSP -window root "$O/t$(printf %04d $t).png" 2>> "$O/run.log"; done
[ -z "$K" ] || kill $K 2>/dev/null
kill $P 2>/dev/null; sleep 3; kill -9 $P 2>/dev/null; kill $XV 2>/dev/null
nd=0; if [ -d "$C/PCSX2/textures" ]; then mkdir -p "$O/texdumps"; for d in "$C"/PCSX2/textures/*/dumps; do [ -d "$d" ] || continue; s=$(basename "$(dirname "$d")"); mkdir -p "$O/texdumps/$s"; cp -n "$d"/* "$O/texdumps/$s/" 2>/dev/null; done; nd=$(find "$O/texdumps" -type f 2>/dev/null | wc -l); fi
echo "end $(date +%T), $(ls $O/*.png 2>/dev/null | wc -l) screenshots, $(wc -l < "$O/keys.log" 2>/dev/null || echo 0) key events, $nd texture dumps in $O/texdumps" >> "$O/run.log"; tail -2 "$O/run.log"

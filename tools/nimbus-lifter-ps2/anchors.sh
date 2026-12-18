#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# anchors.sh OUTDIR : reruns the regression anchors of the shipped PSP x4 and PS2 x2 games and prints `equal` or `different`
# for each against the 2.0 baseline (TTT/BT3_2_1/BASELINE-2.0.md, step B0 of Nimbus 2.1, lane CORE). Run it after every
# shared lifter / runtime / host edit. HEADLESS DEV CHECK: no renderer, no window; not a proof under lane rule 6.
# Runs on the desktop WSL only (never on the laptop). OUTDIR must not exist. Nothing outside OUTDIR is written.
#
# Defaults = the 2.0 f7 hosts and cores (read-only). Override to test a new build:
#   PS2_HOST PSP_HOST            host binaries
#   CORES                        folder holding <ID>-linux-core-pgo.so and ULUS10234-at3p-me-linux.so
#   CORE_SLUS21842 CORE_SLUS21442 CORE_ULUS10537 CORE_ULUS10234 CORE_ULUS10081 CORE_UCES00422   single core files
#   QUICK=1                      skip the two long PS2 fight series (about 5 minutes of the run)
# Inputs (all already on the desktop, used in place): see BASELINE-2.0.md "Inputs".
# Note: the two PS2 start-state files carry the host and core identity; after a host or core change their bytes are
# expected to differ (states are remade from boot), the ram digests are the anchor then.
set -u
O=${1:?usage: anchors.sh OUTDIR}; [ ! -e "$O" ] || { echo "exists: $O"; exit 1; }; mkdir -p "$O/ps2" "$O/psp"; O=$(cd "$O" && pwd)
F7=$HOME/plumb20/cand-20-f7/build; FZ=$HOME/plumb20/freeze/20261111-092207; K=$HOME/aot20/ps2kit
PS2_HOST=${PS2_HOST:-$F7/out/nimbushost-ps2}; PSP_HOST=${PSP_HOST:-$F7/out/nimbushost-psp}; CORES=${CORES:-$F7/out}
c() { local v=CORE_$1; echo "${!v:-$CORES/$1-linux-core-pgo.so}"; }
ME=${ME:-$CORES/ULUS10234-at3p-me-linux.so}; ART=${ART:-$F7/art/psp_exe.bin.z}
IW=$HOME/Games/PS2/iso/IW.iso; SD="$HOME/Games/PS2/SLUS21442/in-disc/sd.iso"; PD=$HOME/rr2-port/discs
RRISO=$HOME/Games/PSP/UCES00422/intake/UCES00422.iso; RRIN=$HOME/rr2-port/coreopt/tree/games/UCES00422/inputs; RRSTICK=$HOME/rr2-port/save/stick
QA=$FZ/tools/releases/1.8/qa17-inputs
R=$O/RESULTS.txt; : > "$R"
{ date; for f in "$PS2_HOST" "$PSP_HOST" "$(c SLUS21842)" "$(c SLUS21442)" "$(c ULUS10537)" "$(c ULUS10234)" "$(c ULUS10081)" "$(c UCES00422)" "$ME"; do echo "$(sha256sum < "$f" | cut -c1-16) $f"; done; } > "$O/BINARIES.txt"

# cmp NAME GOT WANT
cmpv() { if [ "$2" = "$3" ]; then echo "equal      $1 $2"; else echo "different  $1 got=$2 want=$3"; fi >> "$R"; }

# PS2: series = "frame ram spr vu traps" of every --digest-every 300 line
ps2() { local tag=$1 iso=$2 core=$3 pad=$4 seed=$5 frames=$6 d=$O/ps2/$1; mkdir -p "$d"
  ( cd "$d" && nice -n 5 timeout 3000 "$PS2_HOST" --iso "$iso" --core "$core" --frames $frames --uncapped --no-live-pad --pad-script "$pad" --memcard "$d/mc" --memcard-seed "$seed" --digest-every 300 --log "$d/host.log" > "$d/out.txt" 2> "$d/err.txt"; echo $? > "$d/rc" )
  grep -a '^frame ' "$d/out.txt" | awk '{print $2, $5, $7, $9, $NF}' > "$d/series.txt"; rm -rf "$d/mc"; }
ps2res() { local tag=$1 wantram=$2 wantser=$3 d=$O/ps2/$1
  local ram=$(grep -a '^END frame' "$d/out.txt" | grep -o 'ram [0-9a-f]*' | cut -d' ' -f2) tr=$(tail -n 1 "$d/series.txt" | awk '{print $NF}')
  cmpv "$tag rc" "$(cat "$d/rc")" 0; cmpv "$tag end-ram" "$ram" "$wantram"; cmpv "$tag series-sha256($(wc -l < "$d/series.txt") lines)" "$(sha256sum < "$d/series.txt" | cut -c1-16)" "$wantser"; cmpv "$tag traps" "$tr" 0; }
ps2st() { local tag=$1 id=$2 iso=$3 want=$4 d=$O/ps2/$1; mkdir -p "$d"
  QV_EXTRA="--no-live-pad" bash $FZ/games/$id/quick-versus/make-start.sh "$PS2_HOST" "$(c $id)" "$iso" "$d" > "$d/make.log" 2>&1
  cmpv "$tag start.nps2" "$(sha256sum < "$d/start.nps2" 2>/dev/null | cut -c1-16)" "$want"; }
# PSP: final digest + sha256 of the --digest-every 100 file
psp() { local n=$1 core=$2 iso=$3 stop=$4 inp=$5 stick=$6; shift 6; local d=$O/psp/$n; mkdir -p "$d/ms"; [ "$stick" = - ] || cp -r "$stick/." "$d/ms/"
  "$@" nice -n 10 "$PSP_HOST" --core "$core" --iso "$iso" --exe-from-iso --rtc-base fixed --work "$d/ms" --stop-field $stop --digest-every 100 --digests "$d/digests.txt" --input "$inp" --log "$d/boot.log" > "$d/out.txt" 2>&1
  echo $? > "$d/rc"; rm -rf "$d/ms"; }
pspres() { local n=$1 wantfinal=$2 wantfile=$3 d=$O/psp/$1
  cmpv "$n rc" "$(cat "$d/rc")" 0; cmpv "$n final" "$(grep -a -o 'final digest [0-9a-f]*' "$d/boot.log" | tail -n 1 | cut -d' ' -f3)" "$wantfinal"
  cmpv "$n digest-file($(wc -l < "$d/digests.txt") lines)" "$(sha256sum < "$d/digests.txt" | cut -c1-16)" "$wantfile"; cmpv "$n loud-lines" "$(cat "$d/boot.log" "$d/out.txt" | grep -a -c LOUD)" 0; }

ps2 iw-lock12600 $IW "$(c SLUS21842)" $FZ/games/SLUS21842/quick-versus/charselect.input $FZ/games/SLUS21842/quick-versus/memcard/BASLUS-21842DBZIW 12600 &
ps2st iw-start SLUS21842 $IW d6144d93c1f1050b &
ps2st sd-start SLUS21442 "$SD" 8316ed0867a3b6e3 &
if [ "${QUICK:-0}" != 1 ]; then
  ps2 iw-fight22 $IW "$(c SLUS21842)" $K/rtrain/input/fight22.pad $K/rtrain/BASLUS-21842DBZIW 60100 &
  ps2 sd-sdg1 "$SD" "$(c SLUS21442)" $K/gs19/pads/sdg1.pad $K/ps2-sd/BASLUS-21442SDBZ 24100 &
fi
psp ttt-menu "$(c ULUS10537)" $PD/ULUS10537.iso 2600 $QA/input-bootosk.txt - env NIMBUS_PSP_EXE_ASSET=$ART &
psp ttt-1v1 "$(c ULUS10537)" $PD/ULUS10537.iso 8200 $QA/input-battle.txt - env NIMBUS_PSP_EXE_ASSET=$ART &
psp ar-arcade "$(c ULUS10234)" $PD/ULUS10234.iso 10000 $QA/input-arcade-fight.txt - env NIMBUS_PSP_AT3P_ME=$ME &
psp sb-arcade "$(c ULUS10081)" $PD/ULUS10081.iso 10000 $QA/input-sb-arcade-fight.txt - env NIMBUS_PSP_AT3P_ME=$ME &
psp rr2-race3 "$(c UCES00422)" $RRISO 14000 $RRIN/race3.txt $RRSTICK env NIMBUS_PSP_AT3P_ME=$ME &
psp rr2-arcade12 "$(c UCES00422)" $RRISO 19000 $RRIN/arcade12.txt $RRSTICK env NIMBUS_PSP_AT3P_ME=$ME &
wait

# expected values: BASELINE-2.0.md (f7 host and cores, 2026-11-11)
ps2res iw-lock12600 cd9fd3e9caec5915 d92f4069201fd21a
if [ "${QUICK:-0}" != 1 ]; then
  ps2res iw-fight22 7a28300171ad694a 41f27637ae7dc4ad
  ps2res sd-sdg1 20dfbf0ad06b944f a36695579e6b2245
fi
pspres ttt-menu b593ba80d50255cb 2ec11fe10d716d4d
pspres ttt-1v1 e6b0b9c22401d974 927ccd2939e656d8
pspres ar-arcade d23eb87ee582d70f d2192dc5a8d8acb3
pspres sb-arcade a05e3b731fe1da4c 2bbc526a2c8eb089
pspres rr2-race3 7bcab0114f23b1ae 583916465660b91e
pspres rr2-arcade12 b4e07a9f724581bd 38d89b590d5f37e8
sort -k2 "$R"; echo "SUMMARY equal $(grep -c '^equal' "$R") different $(grep -c '^different' "$R") $( [ "${QUICK:-0}" = 1 ] && echo '(QUICK: fight series skipped)') out $O"
date; echo ANCHORS-DONE

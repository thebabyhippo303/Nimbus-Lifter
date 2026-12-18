#!/bin/sh
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# Reference tables for the Kirby count audit, regenerated from read-only checkouts of the two reference splits (names and addresses only;
# no game bytes). Usage: make_refs.sh KATAM_DIR KNIDL_DIR OUTDIR   (katam 8d621a1e = B8KE01 sha1 274b102b; knidl 628f4d46 = A7KE01 sha1 37a47656)
set -e
K=$1; N=$2; O=$3; HERE=$(dirname "$0"); mkdir -p "$O"
# B8KE01: data labels with addresses ('label:: @ ADDR' and '@ 0xADDR' forms), sample/wave labels by their address suffix
grep -rhoE "^[A-Za-z_][A-Za-z0-9_]*::[[:space:]]*@ (0x)?[0-9A-Fa-f]{8}" "$K/data" "$K/asm" "$K/sound" "$K/src" | sed -E 's/::[[:space:]]*@ (0x)?/ /' \
  | awk '{print toupper($2)"\t"$1}' > "$O/katam_labels.tsv"
grep -rhoE "^[A-Za-z_]*_([0-9A-F]{8})::" "$K/sound" | sed -E 's/::$//' | awk '{a=$1; sub(/.*_/,"",a); print toupper(a)"\t"$1}' >> "$O/katam_labels.tsv"
sort -u -o "$O/katam_labels.tsv" "$O/katam_labels.tsv"
# plus every gUnk_08XXXXXX symbol (its name is its address; C-defined INCBIN objects have no '@' label)
grep -rhoE "\bgUnk_08[0-9A-F]{6}\b" "$K/src" "$K/include" "$K/asm" "$K/data" | sort -u | awk '{a=substr($1,6); print a"\t"$1}' > "$O/.nm"
cat "$O/katam_labels.tsv" "$O/.nm" | sort -u -k1,1 > "$O/katam_labels2.tsv"; rm "$O/.nm"
awk '/^voicegroup[0-9]+::/{if(name)print addr"\t"n; name=$1; addr=$3; n=0} /^\tvoice_/{n++} END{print addr"\t"n}' "$K/sound/voice_groups.inc" \
  | sed 's/^0x//' > "$O/katam_voicegroups.tsv"
python3 -I "$HERE/srccalls.py" "$K" > "$O/srccalls.tsv"
python3 -I "$HERE/copycalls.py" "$K" > "$O/copycalls.tsv"; python3 -I "$HERE/queuecalls.py" "$K" >> "$O/copycalls.tsv"; cat "$HERE/copycalls_extra.tsv" >> "$O/copycalls.tsv"
# A7KE01: every knidl data object (label, exact .incbin extent, pointer words), its labels, voicegroup sizes, segment regions
python3 -I "$HERE/knidl_objs.py" "$N" "$O/knidl_objs.json"
python3 -I -c "
import json,sys; o=json.load(open(sys.argv[1]))
open(sys.argv[2],'w').writelines('%08x\t%s\n'%(x['addr'],x['name']) for x in sorted((x for x in o if x['addr']), key=lambda x: x['addr']))
open(sys.argv[3],'w').writelines('%08x\t%d\n'%(x['addr'],x['size']//12) for x in o if x['seg']=='m4a_voicegroups' and x['addr'] and x['size']>=12 and x['name'].startswith('gVoiceGroup'))
" "$O/knidl_objs.json" "$O/a7k_labels.tsv" "$O/a7k_vg.tsv"
(cd "$O" && python3 -I "$HERE/a7k_regions.py" "$N/docs/analysis/segments.txt")

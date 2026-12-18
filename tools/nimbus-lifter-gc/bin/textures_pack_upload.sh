#!/bin/bash
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# Package the dumped Sagas textures for upscaling and upload them to Google Drive (rclone remote "gdrive").
#   ~/sagas-textures/dump/*.dds  (written by the renderer when SAGAS_TEX_DUMP is set; train_c15.sh sets it)
#   -> ~/sagas-textures/pack/png/*.png + README.txt -> sagas-textures-YYYYMMDD-HHMM.zip -> gdrive:"Sagas Textures"/
# Re-run any time: it converts only new textures and uploads a fresh zip plus the loose PNGs (rclone copy skips
# files already on Drive). One-time setup: ~/.local/bin/rclone config create gdrive drive scope=drive.file
set -e
T=$HOME/sagas-textures; mkdir -p "$T/pack/png"
python3 -I - "$T/dump" "$T/pack/png" <<'EOF'
import os, sys, glob
from PIL import Image
src, dst = sys.argv[1], sys.argv[2]
new = 0
for f in sorted(glob.glob(os.path.join(src, '*.dds'))):
    out = os.path.join(dst, os.path.basename(f)[:-4] + '.png')
    if os.path.exists(out): continue
    Image.open(f).convert('RGBA').save(out, optimize=True); new += 1
print('converted', new, 'new textures;', len(os.listdir(dst)), 'total')
EOF
cat > "$T/pack/README.txt" <<'EOF'
Dragon Ball Z: Sagas (GZEE70) textures, dumped by the native port's renderer as they were drawn.

Names: tex1_{width}x{height}_{texture hash}[_{palette hash}]_{GX format}.png
  - texture hash = XXH64 of the original GameCube texture data; palette hash (paletted formats only) = XXH64 of the
    palette entries the texture uses. This is the Dolphin custom-texture naming scheme.
  - An upscaled replacement must keep the exact file name (any scale factor, e.g. 4x; keep the same aspect ratio).
    Keep alpha (RGBA): many of these use it for cut-outs and effects.
  - GX format numbers: 0 I4, 1 I8, 2 IA4, 3 IA8, 4 RGB565, 5 RGB5A3, 6 RGBA8, 8 C4, 9 C8, 10 C14X2, 14 CMPR.
Movies and other per-frame buffers are excluded. Only textures actually shown in play are here, so playing more
areas adds more; re-running the packer uploads the new ones.
EOF
cd "$T/pack"; Z="$T/sagas-textures-$(date +%Y%m%d-%H%M).zip"; rm -f "$Z"
python3 -I -c "import zipfile,os,sys;z=zipfile.ZipFile(sys.argv[1],'w',zipfile.ZIP_STORED);z.write('README.txt');[z.write(os.path.join('png',f)) for f in sorted(os.listdir('png'))];z.close()" "$Z"
ls -la "$Z"
$HOME/.local/bin/rclone copy "$Z" "gdrive:Sagas Textures" --progress
$HOME/.local/bin/rclone copy "$T/pack" "gdrive:Sagas Textures/pack" --progress
echo "uploaded to Google Drive: Sagas Textures/"

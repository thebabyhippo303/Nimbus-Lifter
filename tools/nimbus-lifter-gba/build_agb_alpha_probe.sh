#!/bin/sh
# Copyright (c) 2026 The Nimbus Project. All rights reserved.
# Build agb_alpha_probe (DEV-ONLY, never packaged; gba #882) straight against a tree's renderer sources, with no test source added to renderer/.
#   build_agb_alpha_probe.sh TREE DAWN_PREBUILT OUT
# TREE = a Nimbus checkout (its renderer/base/native/sagas sources are compiled as they are); DAWN_PREBUILT = the vendored
# dawn-prebuilt-v20260618.032059-nimbus2-linux-x86_64 (renderer/base/cmake/nimbus_offline_deps.cmake:77); OUT = the binary.
set -eu
T=$1; D=$2; O=$3; S="$T/renderer/base/native/sagas"; HERE=$(cd "$(dirname "$0")" && pwd)
c++ -std=c++20 -O2 -DNDEBUG -o "$O" "$HERE/agb_alpha_probe.cpp" "$S/agb_compositor.cpp" "$S/agb_scene.cpp" "$S/agb_assets.cpp" "$S/agb_native_layers.cpp" \
  -I"$S" -I"$T/renderer/base/include" -I"$T/renderer/base/graphics/aurora/lib" -I"$T/renderer/base/graphics/aurora/include" -I"$D/include" \
  "$D/lib/libwebgpu_dawn.a" -lpng -lz -lpthread -ldl
echo "built $O from $(git -C "$T" rev-parse --short HEAD 2>/dev/null || echo "$T")"

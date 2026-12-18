#!/bin/bash
# Renderer (libsagas_live_graphics.so) PGO: gen | use. One build dir (out/pgo) so GCC finds its .gcda next to the objects.
# gen: -fprofile-generate (atomic counters: the renderer is multi-threaded); use: -fprofile-use + LTO.
set -e
cd ~/sagas-gpu-test/native-runtime-wrapper-20261020/vendor/GXRuntime
SRC=out/sagas-linux-all-backends/_deps; B=out/pgo; MODE=$1
case $MODE in
 gen) F="-march=x86-64-v3 -fprofile-generate -fprofile-update=prefer-atomic"; LF="-fprofile-generate";;
 use) F="-march=x86-64-v3 -fprofile-use -fprofile-correction -Wno-missing-profile -Wno-error=coverage-mismatch -Wno-coverage-mismatch -flto=auto"; LF="-fprofile-use -flto=auto";;
 *) echo "usage: renderer_pgo.sh gen|use"; exit 1;;
esac
D=""; for d in abseil-cpp dawn_prebuilt fmt googletest imgui sdl sqlite3 tracy xxhash; do U=$(echo $d | tr 'a-z' 'A-Z'); D="$D -DFETCHCONTENT_SOURCE_DIR_$U=$PWD/$SRC/$d-src"; done
cmake -S . -B $B -G Ninja -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_FULLY_DISCONNECTED=ON $D \
  -DAURORA_CACHE_USE_ZSTD=ON -DAURORA_DAWN_LINKAGE=static -DAURORA_DAWN_PROVIDER=package -DAURORA_DAWN_REF=266c1cf8de969a364afa4fa49311631fc99a881e \
  -DAURORA_DAWN_VERSION=v20260618.032059 -DAURORA_ENABLE_CARD=ON -DAURORA_ENABLE_DVD=OFF -DAURORA_ENABLE_GX=ON -DAURORA_ENABLE_RMLUI=OFF \
  -DAURORA_NOD_LINKAGE=static -DAURORA_NOD_PROVIDER=auto -DAURORA_NOD_VERSION=v2.0.0-alpha.10 -DAURORA_SDL3_LINKAGE=static -DAURORA_SDL3_PROVIDER=vendor \
  -DAURORA_SDL3_REF=refs/tags/release-3.4.10 -DAURORA_SDL3_VERSION=3.4.10 -DGXRUNTIME_ENABLE_AURORA=ON -DGXRUNTIME_ENABLE_AURORA_RECOMP=ON \
  -DGXRUNTIME_ENABLE_SAGAS_PACKETS=ON -DCMAKE_C_FLAGS="$F" -DCMAKE_CXX_FLAGS="$F" -DCMAKE_SHARED_LINKER_FLAGS="$LF" -DCMAKE_EXE_LINKER_FLAGS="$LF" > $B.$MODE.cmake.log 2>&1 \
  || { tail -20 $B.$MODE.cmake.log; exit 1; }
systemd-run --user --scope -q -p MemoryMax=8G nice ninja -C $B -j4 sagas_live_graphics > $B.$MODE.build.log 2>&1 || { grep -E "error|FAILED" $B.$MODE.build.log | head; exit 1; }
ls -la $B/native/sagas/libsagas_live_graphics.so

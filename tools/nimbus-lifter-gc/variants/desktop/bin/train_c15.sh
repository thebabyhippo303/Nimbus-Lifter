#!/bin/bash
# Play the instrumented C15 core to train its Clang PGO profile (paced, normal play).
# Play as long and as varied as you like (fights, transformations, menus, cutscenes, several areas); the profile
# is written to llvm-core-20261022/profiles-c15/ when you close the window. Run it as many times as you want:
# every session adds a profile. Waits until the instrumented build (c15-gen) exists.
L=$HOME/sagas-gpu-test/llvm-core-20261022; M=$L/c15-gen/GZEE70.so; P=$L/profiles-c15; mkdir -p "$P"
until [ -f "$M" ] && ! pgrep -f "build.py --mode generate" >/dev/null; do echo "waiting for the C15 training build..."; sleep 30; done
[ -f "$P/play-card.raw" ] || cp "$L/profiles-c12s/play-card.raw" "$P/play-card.raw"   # continue from your C12S training saves
mkdir -p "$HOME/sagas-textures/dump"   # also collect every texture you see (for the upscale pack)
SAGAS_TEX_DUMP="$HOME/sagas-textures/dump" SAGAS_HUD_CORE=C15-train SAGAS_MODULE=$M LLVM_PROFILE_FILE="$P/play-%m-%p.profraw" SAGAS_HUGETEXT=0 \
  exec "$(dirname "$0")/run.sh" --graphics $HOME/sagas-gpu-test/native-runtime-wrapper-20261020/vendor/GXRuntime/out/sagas-linux-all-backends/native/sagas/libsagas_live_graphics.so --api vulkan --memcard "$P/play-card.raw" "$@"

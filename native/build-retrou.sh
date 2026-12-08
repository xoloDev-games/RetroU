#!/usr/bin/env bash
# Build and stage the complete RetroU set, including the integrated RetroU64.
set -euo pipefail
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
: "${DEVKITPRO:=/opt/devkitpro}"
: "${CMAKE_WIIU:=${DEVKITPRO}/portlibs/wiiu/bin/powerpc-eabi-cmake}"
: "${BUILD_TYPE:=Release}"
: "${JOBS:=4}"
export DEVKITPRO
"$CMAKE_WIIU" -S "$here" -B "$here/build" -DCMAKE_BUILD_TYPE="$BUILD_TYPE" -DRETROU_N64_ONLY=OFF "$@"
cmake --build "$here/build" --target stage_apps -j"$JOBS"

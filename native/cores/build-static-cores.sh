#!/bin/bash
# Build the static Libretro cores used by the RPX apps.
set -euo pipefail

here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
root=$(CDPATH= cd -- "$here/../.." && pwd)
cores="$root/.cores"

: "${DEVKITPRO:=/opt/devkitpro}"
: "${DEVKITPPC:=${DEVKITPRO}/devkitPPC}"
export DEVKITPRO DEVKITPPC

mkdir -p "$cores" "$root/native/build/logs"
build_log="$root/native/build/logs/static-cores-$(date +%Y%m%d-%H%M%S).log"
exec > >(tee "$build_log") 2>&1
set -x
trap 'result=$?; set +x; find "$cores" -name "*_libretro*.a" -not -path "*/build/*" -exec sha256sum {} +; exit "$result"' EXIT
if [ -z "${PYTHON:-}" ]; then
    if command -v python3 >/dev/null 2>&1; then PYTHON=python3
    elif command -v python >/dev/null 2>&1; then PYTHON=python
    else echo "Set PYTHON to a Python 3 interpreter"; exit 1; fi
fi
targets=" ${*:-nes snes gba msx fbneo atari} "
want() { case "$targets" in *" $1 "*) return 0;; *) return 1;; esac; }

if want atari; then targets="$targets atari2600 atari5200 atari7800 "; fi

clone() {
    name=$1
    url=$2
    revision=$3
    if [ -f "$cores/$name/.retrou-source-revision" ] && [ ! -d "$cores/$name/.git" ]; then
        test "$(cat "$cores/$name/.retrou-source-revision")" = "$revision"
        return
    fi
    if [ ! -d "$cores/$name/.git" ]; then
        git clone "$url" "$cores/$name"
    fi
    if [ "$(git -C "$cores/$name" rev-parse HEAD)" != "$revision" ]; then
        test -z "$(git -C "$cores/$name" status --porcelain)"
        git -C "$cores/$name" checkout --detach "$revision"
    fi
}

if want atari5200; then
    clone a5200 https://github.com/libretro/a5200.git 40c6f2f1ad4a3145b328d5baaf010fae6c7e752b
    make -C "$cores/a5200" platform=wiiu -j4
fi
if want atari7800; then
    clone prosystem https://github.com/libretro/prosystem-libretro.git 8a88014287c7a01cd568067e5a557d0a2b2a051f
    make -C "$cores/prosystem" platform=wiiu -j4
fi
if want atari2600; then
    clone stella2014 https://github.com/libretro/stella2014-libretro.git 7d1361e407e63f29e52892655069e5fb4096e691
    make -C "$cores/stella2014" platform=wiiu -j4
fi
if want nes; then
    clone fceumm https://github.com/libretro/libretro-fceumm.git e0f3086a8104f8fbbe49a2615b10401504a9533f
    make -C "$cores/fceumm" platform=wiiu -j4
fi
if want snes; then
    clone snes9x https://github.com/libretro/snes9x.git fae2fea08f74180759ef540ee94259213f503480
    make -C "$cores/snes9x/libretro" platform=wiiu -j4
fi
if want msx; then
    clone bluemsx https://github.com/libretro/blueMSX-libretro.git 75de53a3c851e1e951f09add6b59314cdf06b46b
    make -C "$cores/bluemsx" platform=wiiu -j4
fi
if want fbneo; then
    clone fbneo https://github.com/libretro/FBNeo.git 20acf9f515c7e3f6efa48c10b5dd5b180db709af
    # The upstream Wii U archive command exceeds Windows' argument limit.
    # Its SPLIT_UP_LINK rule also needs a platform-specific NEWLINE value.
    # A response file works on every host without patching upstream sources.
    mkdir -p "$root/native/build"
    archive_rules="$root/native/build/fbneo-archive.mk"
    printf '%s\n' '$(TARGET): $(OBJS)' \
        '$(eval response_file := $(TARGET).objects)' \
        '$(file >$(response_file),$(OBJS))' \
        '$(TARGET):;$(AR) rcs $@ @$(response_file)' > "$archive_rules"
    make -C "$cores/fbneo/src/burner/libretro" -f Makefile -f "$archive_rules" platform=wiiu -j4
    "${PYTHON:-python}" "$root/tools/generate_fbneo_catalog.py" "$cores/fbneo" "$root/native/build/generated/fbneo_catalog.inc"
fi
if want gba; then
clone mgba https://github.com/libretro/mgba.git 7a12d6d4b9acb14c0ae62c9166b6a2f3d08007f6

# mgba's bundled minizip assumes fopen64 on this newlib; use fopen.
if ! grep -q "define USE_FILE32API" "$cores/mgba/src/third-party/zlib/contrib/minizip/ioapi.c"; then
    sed -i '1i #define USE_FILE32API' "$cores/mgba/src/third-party/zlib/contrib/minizip/ioapi.c"
fi

"${DEVKITPRO}/portlibs/wiiu/bin/powerpc-eabi-cmake" \
    -S "$cores/mgba" -B "$cores/mgba/build" \
    -DCMAKE_BUILD_TYPE=Release -DBUILD_LIBRETRO=ON -DSKIP_LIBRARY=ON
cmake --build "$cores/mgba/build" --target mgba_libretro -j"$(nproc 2>/dev/null || echo 4)"
fi

echo "OK:"
echo "  $cores/fceumm/fceumm_libretro_wiiu.a"
echo "  $cores/snes9x/libretro/snes9x_libretro_wiiu.a"
echo "  $cores/mgba/build/mgba_libretro.a"
echo "  $cores/bluemsx/bluemsx_libretro_wiiu.a"
echo "  $cores/fbneo/src/burner/libretro/fbneo_libretro_wiiu.a"

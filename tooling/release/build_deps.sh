#!/usr/bin/env bash
# Builds the native libraries a release links, from pinned sources, into
# <prefix>: SDL3 and SDL3_mixer as static libraries (so players need neither
# installed; on Linux SDL still loads X11, Wayland, PulseAudio and the like at
# run time) and the GLM headers. Runs on macOS, Linux and, for the Windows
# release, in MSYS2's MINGW64 shell. Each library's licence goes in
# <prefix>/share/licenses/<package>, the layout third_party.py reads.
#
#   tooling/release/build_deps.sh <prefix>
#
# SDL3_mixer is built with only what the game plays, through the decoders it
# carries itself: MP3 (dr_mp3), OGG Vorbis (stb_vorbis) and WAV. On macOS,
# CMAKE_OSX_ARCHITECTURES and CMAKE_OSX_DEPLOYMENT_TARGET in the environment
# pick what it is built for. SDL3 is built without iconv everywhere, so it
# converts text with its own code and no LGPL libiconv ships on Windows.
# GOLFPP_DEPS_WORK moves the unpacked sources and builds: SDL3's build
# fails under a long path on Windows, where the release script points it at
# a short one.
set -euo pipefail

SDL3_VERSION=3.4.20
SDL3_SHA256=f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f
SDL3_MIXER_VERSION=3.2.4
SDL3_MIXER_SHA256=182a07c745375e113dc740d43964ff21b0be29f29f59876c4dbc4db3d32f6901
GLM_VERSION=1.0.1
GLM_SHA256=9f3174561fd26904b23f0db5e560971cbf9b3cbda0b280f04d5c379d03bf234c

if [ $# -ne 1 ]; then
    echo "usage: $0 <prefix>" >&2
    exit 2
fi
mkdir -p "$1"
# Native Windows CMake reads Windows paths, not MSYS2's /c/... ones.
case "$(uname -s)" in
    MINGW*|MSYS*) pwd_native() { pwd -W; } ;;
    *) pwd_native() { pwd; } ;;
esac
prefix=$(cd "$1" && pwd_native)
work="${GOLFPP_DEPS_WORK:-$prefix/src}"
mkdir -p "$work"
work=$(cd "$work" && pwd_native)

# Downloads <url> to <file> in the work folder and checks its SHA-256.
fetch() {
    local url=$1 file=$2 sha=$3
    if [ ! -f "$work/$file" ]; then
        curl -sSfL -o "$work/$file.part" "$url"
        mv "$work/$file.part" "$work/$file"
    fi
    local actual
    if command -v sha256sum >/dev/null; then
        actual=$(sha256sum "$work/$file" | cut -d' ' -f1)
    else
        actual=$(shasum -a 256 "$work/$file" | cut -d' ' -f1)
    fi
    if [ "$actual" != "$sha" ]; then
        echo "$file: SHA-256 $actual, expected $sha" >&2
        exit 1
    fi
    # Unpacked fresh each run: tar cannot overwrite the tarballs' symlinks.
    rm -rf "$work/${file%.tar.gz}"
    (cd "$work" && tar -xzf "$file")
}

cmake_args=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_PREFIX_PATH="$prefix")
if [ -n "${CMAKE_OSX_ARCHITECTURES:-}" ]; then
    cmake_args+=(-DCMAKE_OSX_ARCHITECTURES="$CMAKE_OSX_ARCHITECTURES")
fi
if [ -n "${CMAKE_OSX_DEPLOYMENT_TARGET:-}" ]; then
    cmake_args+=(-DCMAKE_OSX_DEPLOYMENT_TARGET="$CMAKE_OSX_DEPLOYMENT_TARGET")
fi

# Configures, builds and installs the CMake project in <source>.
build() {
    local source=$1
    shift
    cmake -S "$source" -B "$source/build" "${cmake_args[@]}" "$@"
    cmake --build "$source/build"
    cmake --install "$source/build"
}

licence() {
    local package=$1
    shift
    mkdir -p "$prefix/share/licenses/$package"
    cp "$@" "$prefix/share/licenses/$package/"
}

fetch "https://github.com/libsdl-org/SDL/releases/download/release-$SDL3_VERSION/SDL3-$SDL3_VERSION.tar.gz" \
    "SDL3-$SDL3_VERSION.tar.gz" "$SDL3_SHA256"
sdl="$work/SDL3-$SDL3_VERSION"
build "$sdl" -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TESTS=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_EXAMPLES=OFF -DSDL_SYSTEM_ICONV=OFF -DSDL_LIBICONV=OFF
licence SDL3 "$sdl/LICENSE.txt"
cp "$sdl/src/hidapi/LICENSE-bsd.txt" "$prefix/share/licenses/SDL3/hidapi-LICENSE-bsd.txt"
cp "$sdl/src/video/yuv2rgb/LICENSE" "$prefix/share/licenses/SDL3/yuv2rgb-LICENSE.txt"

fetch "https://github.com/libsdl-org/SDL_mixer/releases/download/release-$SDL3_MIXER_VERSION/SDL3_mixer-$SDL3_MIXER_VERSION.tar.gz" \
    "SDL3_mixer-$SDL3_MIXER_VERSION.tar.gz" "$SDL3_MIXER_SHA256"
mixer="$work/SDL3_mixer-$SDL3_MIXER_VERSION"
build "$mixer" -DBUILD_SHARED_LIBS=OFF -DSDLMIXER_DEPS_SHARED=OFF -DSDLMIXER_VENDORED=OFF \
    -DSDLMIXER_TESTS=OFF -DSDLMIXER_EXAMPLES=OFF \
    -DSDLMIXER_WAVE=ON -DSDLMIXER_VORBIS_STB=ON -DSDLMIXER_MP3=ON -DSDLMIXER_MP3_DRMP3=ON \
    -DSDLMIXER_MP3_MPG123=OFF -DSDLMIXER_VORBIS_VORBISFILE=OFF -DSDLMIXER_VORBIS_TREMOR=OFF \
    -DSDLMIXER_AIFF=OFF -DSDLMIXER_VOC=OFF -DSDLMIXER_AU=OFF -DSDLMIXER_FLAC=OFF \
    -DSDLMIXER_GME=OFF -DSDLMIXER_MOD=OFF -DSDLMIXER_MIDI=OFF -DSDLMIXER_OPUS=OFF \
    -DSDLMIXER_WAVPACK=OFF
licence SDL3_mixer "$mixer/LICENSE.txt"
cp "$mixer/src/dr_libs/LICENSE" "$prefix/share/licenses/SDL3_mixer/dr_mp3-LICENSE.txt"
# stb_vorbis's licence is the end of its header, from "This software is
# available under 2 licenses".
sed -n '/This software is available under 2 licenses/,$p' "$mixer/src/stb_vorbis/stb_vorbis.h" \
    > "$prefix/share/licenses/SDL3_mixer/stb_vorbis-LICENSE.txt"

fetch "https://github.com/g-truc/glm/archive/refs/tags/$GLM_VERSION.tar.gz" "glm-$GLM_VERSION.tar.gz" "$GLM_SHA256"
glm="$work/glm-$GLM_VERSION"
build "$glm" -DGLM_BUILD_LIBRARY=OFF -DGLM_BUILD_TESTS=OFF -DGLM_BUILD_INSTALL=ON
licence glm "$glm/copying.txt"

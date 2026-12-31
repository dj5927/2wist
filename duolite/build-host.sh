#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
export PATH="$X/bin:$PATH"
src="$1/work/core"
build=$2
sysroot="$X/aarch64-buildroot-linux-gnu/sysroot"
aarch64-linux-g++ -std=c++17 -Wall -Wextra -fPIC -march=armv8-a+crc+crypto -mtune=cortex-a73 -O3 -I"$src/3rdparty/libretro" -I"$sysroot/usr/include" "${@:3}" "$here/host.cpp" -L"$build" -l:2wist_libretro.so -lSDL3 -lGLESv2 -lEGL -ldl -pthread -Wl,-rpath,'$ORIGIN' -Wl,-rpath-link,"$sysroot/usr/lib" -o "$build/2wist"
aarch64-linux-strip --strip-unneeded "$build/2wist"
aarch64-linux-readelf -d "$build/2wist"|grep NEEDED

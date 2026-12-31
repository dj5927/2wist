#!/usr/bin/env bash
set -euo pipefail
work=$(realpath "${1:?source release directory}")
build=$(realpath -m "${2:?build directory}")
export PATH="${X:?Duo Lite Buildroot host tools}/bin:$PATH"
source_dir="$work/work/core"
test -s "$work/core/patches.zip"
here=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$build"
llvm=${LLVM86:-/usr}
gcc_dir=$(dirname "$(realpath "$(aarch64-linux-gcc -print-libgcc-file-name)")")
export LD_LIBRARY_PATH="$llvm/lib/x86_64-linux-gnu:${LD_LIBRARY_PATH:-}"
test -f "$gcc_dir/libgcc.a"
xz -dc "$work/core/dev.profdata.xz" >"$build/2wist.profdata"
flags="--target=aarch64-linux-gnu --gcc-install-dir=$gcc_dir -pipe -march=armv8-a+crypto+crc -mtune=cortex-a73 -mno-outline-atomics -D_FILE_OFFSET_BITS=64 -D_LARGEFILE_SOURCE -D_LARGEFILE64_SOURCE -O3 -g0 -Wno-unused-command-line-argument"
strip=$(($(tr -cd / <<<"$source_dir" | wc -c)+1))
flags+=" -fprofile-use=$build/2wist.profdata -mllvm -disable-preinline -mllvm -static-func-strip-dirname-prefix=$strip -mllvm -partial-profile=true -Wno-backend-plugin -Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date"
link="--ld-path=$llvm/bin/ld.lld-18"
python3 "$here/adapt.py" "$source_dir"
# Cross-build against the bundled vector libraries, never the host.
sed -i 's|^find_package(plutovg 1.1.0 REQUIRED)$|add_subdirectory(3rdparty/plutovg EXCLUDE_FROM_ALL)|;s|^find_package(plutosvg 0.0.7 REQUIRED)$|add_subdirectory(3rdparty/plutosvg EXCLUDE_FROM_ALL)|' "$source_dir/cmake/SearchForStuff.cmake"
cmake -DCMAKE_C_COMPILER="$llvm/bin/clang-18" -DCMAKE_CXX_COMPILER="$llvm/bin/clang++-18" -DCMAKE_ASM_COMPILER="$llvm/bin/clang-18" -DCMAKE_ASM_FLAGS="--target=aarch64-linux-gnu --gcc-install-dir=$gcc_dir" -DCMAKE_SHARED_LINKER_FLAGS="$link" -DCMAKE_EXE_LINKER_FLAGS="$link" -DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON -DPLUTOVG_BUILD_EXAMPLES=OFF -DPLUTOSVG_BUILD_EXAMPLES=OFF -DPLUTOSVG_ENABLE_FREETYPE=ON -DCMAKE_POSITION_INDEPENDENT_CODE=ON -S "$source_dir" -B "$build" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$X/share/buildroot/toolchainfile.cmake" \
 -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS="$flags" -DCMAKE_CXX_FLAGS="$flags" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
 -DARMSX2_PATCHES_ZIP="$work/core/patches.zip" -DENABLE_QT_UI=OFF -DENABLE_SDL_FRONTEND=OFF -DENABLE_LIBRETRO=ON \
 -DENABLE_GSRUNNER=OFF -DENABLE_TESTS=OFF -DENABLE_RECOMPILER_TEST_HOOKS=OFF -DENABLE_SETCAP=OFF \
 -DUSE_BACKTRACE=OFF -DX11_API=OFF -DWAYLAND_API=OFF -DDISABLE_ADVANCE_SIMD=OFF -DUSE_VULKAN=OFF -DUSE_OPENGL=ON -DUSE_GLES=ON -DLTO_PCSX2_CORE=OFF
ninja -j "${JOBS:-11}" -C "$build" pcsx2-libretro
aarch64-linux-strip --strip-unneeded -o "$build/2wist_libretro.so" "$build/bin/armsx2_libretro.so"
aarch64-linux-readelf -d "$build/2wist_libretro.so" |grep NEEDED

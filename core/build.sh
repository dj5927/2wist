#!/usr/bin/env bash
# Build the emulator core for the handheld. Usage: build.sh <work folder>   after drivers/mesa/build.sh and core/deps.sh with the same folder.
# Result: <work>/armsx2_libretro.so
# dev.profdata.xz beside this script is the execution profile of the release (in the source archive only). Without it the core works the same, but slower.
# patches.zip beside it: the game patches that go into the core. Without it the build downloads the newest ones.
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd); work=$(realpath -m "${1:?work folder}"); cd "$work"
[[ -f mesa-out/libEGL.so.1 && -d deps/lib ]] || { echo "Run drivers/mesa/build.sh and core/deps.sh first" >&2; exit 1; }
src=$work/core; [[ -d $src ]] || bash "$here/../tools/source.sh" "$here" "$src"
# The core links with the EGL and OpenGL ES of our own driver.
mkdir -p gl/lib; for n in libEGL.so.1 libGLESv2.so.2; do cp mesa-out/$n gl/lib/; ln -sf $n "gl/lib/${n%.*}"; done
mkdir -p gl/include; cp -r mesa/include/EGL mesa/include/GLES2 mesa/include/GLES3 mesa/include/KHR gl/include/
cat > core.cmake <<EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER clang-18)
set(CMAKE_CXX_COMPILER clang++-18)
set(CMAKE_C_COMPILER_TARGET aarch64-linux-gnu)
set(CMAKE_CXX_COMPILER_TARGET aarch64-linux-gnu)
set(CMAKE_LIBRARY_ARCHITECTURE aarch64-linux-gnu)
set(CMAKE_FIND_ROOT_PATH $work/deps /usr/aarch64-linux-gnu /)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
EOF
f="-pipe -march=armv8.2-a+fp16+dotprod+rcpc -mtune=cortex-a55 -I$work/gl/include"
ld="-L$work/gl/lib --ld-path=/usr/bin/ld.lld-18"
if [[ -s $here/dev.profdata.xz ]]; then
	xz -dc "$here/dev.profdata.xz" > dev.profdata
	# The profile names file-local functions by their path from pcsx2/ on: drop the folders before it.
	strip=$(($(tr -cd / <<<"$src" | wc -c) + 1))
	f+=" -fprofile-use=$work/dev.profdata -mllvm -disable-preinline -mllvm -static-func-strip-dirname-prefix=$strip -mllvm -partial-profile=true"
	f+=" -Wno-backend-plugin -Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date"
	ld+=" -Wl,-mllvm,-partial-profile=true -Wl,-mllvm,-split-machine-functions"
fi
zip=(); [[ -f $here/patches.zip ]] && zip=("-DARMSX2_PATCHES_ZIP=$here/patches.zip")
export PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig:$work/deps/lib/pkgconfig PKG_CONFIG_SYSROOT_DIR=/
[[ -f core-build/build.ninja ]] || cmake -S "$src" -B core-build -G Ninja "${zip[@]}" -DCMAKE_TOOLCHAIN_FILE="$work/core.cmake" -DCMAKE_BUILD_TYPE=Release \
	-DCMAKE_PREFIX_PATH="$work/deps" -DCMAKE_C_FLAGS="$f" -DCMAKE_CXX_FLAGS="$f" -DCMAKE_SHARED_LINKER_FLAGS="$ld" \
	-DENABLE_QT_UI=OFF -DENABLE_SDL_FRONTEND=OFF -DENABLE_LIBRETRO=ON -DENABLE_GSRUNNER=OFF -DENABLE_TESTS=OFF -DENABLE_RECOMPILER_TEST_HOOKS=OFF \
	-DENABLE_SETCAP=OFF -DUSE_BACKTRACE=OFF -DX11_API=OFF -DWAYLAND_API=OFF -DDISABLE_ADVANCE_SIMD=OFF -DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON \
	-DUSE_VULKAN=OFF -DUSE_OPENGL=ON -DUSE_GLES=ON -DLTO_PCSX2_CORE=ON
ninja -C core-build -j "${JOBS:-$(nproc)}" pcsx2-libretro
llvm-strip-18 -o armsx2_libretro.so core-build/bin/armsx2_libretro.so; ls -la armsx2_libretro.so

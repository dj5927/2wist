#!/usr/bin/env bash
# Build the graphics driver for the handheld. Usage: build.sh <work folder>
# Result: <work>/mesa-out (the files of app/mesa) and <work>/mesa (the patched sources).
# mesa.profdata.xz beside this script is the execution profile of the release (in the source archive only). Without it the driver works the same, but slower.
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd); work=$(realpath -m "${1:?work folder}"); mkdir -p "$work"; cd "$work"
[[ $(meson --version) == 1.12.1 ]] || { echo "Meson 1.12.1 needed (tools/setup-ubuntu.sh)" >&2; exit 1; }
jobs=${JOBS:-$(nproc)}; LL=/usr/lib/llvm-18/bin
[[ -d mesa ]] || bash "$here/../../tools/source.sh" "$here" "$work/mesa"
# Mesa compiles its own GPU programs while it is built, with tools for the PC from the same sources.
if [[ ! -x host-bin/panfrost_compile ]]; then
	meson setup host-build mesa --buildtype=release -Dgallium-drivers= -Dvulkan-drivers=panfrost -Dplatforms= -Dglx=disabled -Degl=disabled \
		-Dgles1=disabled -Dgles2=disabled -Dopengl=false -Dgbm=disabled -Dllvm=enabled -Dmesa-clc=enabled -Dinstall-mesa-clc=true \
		-Dinstall-precomp-compiler=true -Dvideo-codecs= -Dtools=
	host="src/compiler/clc/mesa_clc src/compiler/spirv/vtn_bindgen2 src/panfrost/clc/panfrost_compile"
	ninja -C host-build -j "$jobs" $host; mkdir -p host-bin; for t in $host; do cp "host-build/$t" host-bin/; done
fi
export PATH=$work/host-bin:$PATH
prof=()
if [[ -s $here/mesa.profdata.xz ]]; then xz -dc "$here/mesa.profdata.xz" > mesa.profdata; prof=("-fprofile-use=$work/mesa.profdata"); fi
arr() { local o= a; for a in "$@"; do o+="'$a',"; done; echo "[$o]"; }
c=(--target=aarch64-linux-gnu -mcpu=cortex-a55 -fno-semantic-interposition -ftls-model=initial-exec -ffunction-sections -fno-omit-frame-pointer -flto=full)
l=(--target=aarch64-linux-gnu -Wl,-Bsymbolic -Wl,-z,now -flto=full -O3 -ffunction-sections -Wl,--undefined-version --ld-path=$LL/ld.lld)
if ((${#prof[@]})); then c+=("${prof[@]}" -mllvm -disable-preinline -fsplit-machine-functions); l+=("${prof[@]}" -fsplit-machine-functions); fi
cat > cross.ini <<EOF
[binaries]
c = '$LL/clang'
cpp = '$LL/clang++'
ar = '$LL/llvm-ar'
strip = '$LL/llvm-strip'
pkg-config = 'pkg-config'
[built-in options]
c_args = $(arr "${c[@]}")
cpp_args = $(arr "${c[@]}")
c_link_args = $(arr "${l[@]}")
cpp_link_args = $(arr "${l[@]}")
[properties]
pkg_config_libdir = '/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig'
[host_machine]
system = 'linux'
cpu_family = 'aarch64'
cpu = 'cortex-a55'
endian = 'little'
EOF
# Inside the source folder: the profile names file-local functions by the path that the compiler gets, ../src/...
[[ -f mesa/build-release/build.ninja ]] || meson setup mesa/build-release mesa --cross-file cross.ini -Dbuildtype=release -Dprefix=/data/2wist/app/mesa -Dlibdir=lib -Db_ndebug=true \
	-Dgallium-drivers=panfrost -Dvulkan-drivers= -Dplatforms= -Dllvm=disabled -Dglx=disabled -Dglvnd=disabled -Degl=enabled -Dgbm=enabled -Dopengl=true \
	-Dgles1=disabled -Dgles2=enabled -Dgallium-va=disabled -Dgallium-rusticl=false -Dmicrosoft-clc=disabled -Dvideo-codecs= -Dxmlconfig=disabled \
	-Dexpat=disabled -Dzstd=disabled -Dvalgrind=disabled -Dlibunwind=disabled -Dlmsensors=disabled -Dbuild-tests=false -Dtools= -Dmesa-clc=system \
	-Dprecomp-compiler=system -Dinstall-mesa-clc=false -Dinstall-precomp-compiler=false
ninja -C mesa/build-release -j "$jobs"
rm -rf mesa-out; mkdir -p mesa-out/gbm; s=mesa/build-release/src
cp -L $s/gallium/targets/dri/libgallium-26.3.1.so $s/egl/libEGL.so.1 $s/gbm/libgbm.so.1 $s/mesa/glapi/es2api/libGLESv2.so.2 mesa-out/; cp -L $s/gbm/backends/dri/dri_gbm.so mesa-out/gbm/
$LL/llvm-strip --strip-unneeded mesa-out/*.so* mesa-out/gbm/*.so; ls -la mesa-out mesa-out/gbm

#!/usr/bin/env bash
# Build the libraries that the core links in (static, for Cortex-A55). Usage: deps.sh <work folder>
# Versions and checksums are the ones of ARMSX2's build-dependencies-runner.sh. Archives that lie in <work>/deps-src already are not downloaded again.
set -euo pipefail
work=$(realpath -m "${1:?work folder}"); PREFIX=$work/deps WORK=$work/deps-src TC=$work/deps.cmake; mkdir -p "$PREFIX" "$WORK"
export CMAKE_BUILD_PARALLEL_LEVEL=${JOBS:-$(nproc)}
FREETYPE=2.14.1 HARFBUZZ=12.2.0 LIBPNG=1.6.51 LIBWEBP=1.6.0 SDL=SDL3-3.2.26 LZ4=1.10.0 ZSTD=1.5.7
PLUTOVG=1.3.2 PLUTOSVG=0.0.7 JPEGTURBO=3.2.0 LIBPCAP=libpcap-1.10.5

cat > "$TC" <<EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)
set(CMAKE_LIBRARY_ARCHITECTURE aarch64-linux-gnu)
set(CMAKE_FIND_ROOT_PATH $PREFIX /usr/aarch64-linux-gnu /)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_C_FLAGS_INIT "-mcpu=cortex-a55")
set(CMAKE_CXX_FLAGS_INIT "-mcpu=cortex-a55")
EOF

cd "$WORK"
if ! (sha256sum --check --strict --quiet SHASUMS) 2>/dev/null; then
	curl -L --fail --remove-on-error \
		-O "https://sourceforge.net/projects/freetype/files/freetype2/$FREETYPE/freetype-$FREETYPE.tar.xz" \
		-O "https://github.com/harfbuzz/harfbuzz/archive/$HARFBUZZ/harfbuzz-$HARFBUZZ.tar.gz" \
		-O "https://downloads.sourceforge.net/project/libpng/libpng16/$LIBPNG/libpng-$LIBPNG.tar.xz" \
		-O "https://download.sourceforge.net/libpng-apng/libpng-$LIBPNG-apng.patch.gz" \
		-O "https://storage.googleapis.com/downloads.webmproject.org/releases/webp/libwebp-$LIBWEBP.tar.gz" \
		-O "https://github.com/lz4/lz4/releases/download/v$LZ4/lz4-$LZ4.tar.gz" \
		-O "https://libsdl.org/release/$SDL.tar.gz" \
		-O "https://github.com/facebook/zstd/releases/download/v$ZSTD/zstd-$ZSTD.tar.gz" \
		-O "https://github.com/sammycage/plutovg/archive/v$PLUTOVG/plutovg-$PLUTOVG.tar.gz" \
		-O "https://github.com/sammycage/plutosvg/archive/v$PLUTOSVG/plutosvg-$PLUTOSVG.tar.gz" \
		-O "https://github.com/libjpeg-turbo/libjpeg-turbo/releases/download/$JPEGTURBO/libjpeg-turbo-$JPEGTURBO.tar.gz" \
		-O "https://github.com/the-tcpdump-group/libpcap/archive/$LIBPCAP/$LIBPCAP.tar.gz"
	grep . > SHASUMS <<EOF
32427e8c471ac095853212a37aef816c60b42052d4d9e48230bab3bdf2936ccc  freetype-$FREETYPE.tar.xz
f63fc519f150465bd0bdafcdf3d0e9c23474f4c474171cd515ea1b3a72c081fb  harfbuzz-$HARFBUZZ.tar.gz
a050a892d3b4a7bb010c3a95c7301e49656d72a64f1fc709a90b8aded192bed2  libpng-$LIBPNG.tar.xz
e4ab7009bf0629fd11982d4c2aa83964cf244cffba7347ecd39019a9e38c4564  libwebp-$LIBWEBP.tar.gz
dad488474a51a0b01d547cd2834893d6299328d2e30f479a3564088b5476bae2  $SDL.tar.gz
9c16ec5654be709f062a705d0c6f529193f1c2123fe7f102fda6733913689023  libpng-$LIBPNG-apng.patch.gz
537512904744b35e232912055ccf8ec66d768639ff3abe5788d90d792ec5f48b  lz4-$LZ4.tar.gz
eb33e51f49a15e023950cd7825ca74a4a2b43db8354825ac24fc1b7ee09e6fa3  zstd-$ZSTD.tar.gz
7bd4e79ce18b1d47517e7e91fbb7cf19d4f01942804a519bc7c0bf32b6325dd5  plutovg-$PLUTOVG.tar.gz
78561b571ac224030cdc450ca2986b4de915c2ba7616004a6d71a379bffd15f3  plutosvg-$PLUTOSVG.tar.gz
6f30092cef9fb839779646608f4ee14ae3cbac989c47fa05e841b0841f09878e  libjpeg-turbo-$JPEGTURBO.tar.gz
6cd9835338ca334b699b1217e2aee2b873463c76aafd19b8b9d4710554f025ac  $LIBPCAP.tar.gz
EOF
fi

sha256sum --check --strict --quiet SHASUMS
C="cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE=$TC -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$PREFIX -DCMAKE_INSTALL_PREFIX=$PREFIX -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DBUILD_SHARED_LIBS=OFF"
step() { echo "=== $1"; }
fresh() { rm -rf "$1"; tar xf "$2"; cd "$1"; }

step libpng; fresh libpng-$LIBPNG libpng-$LIBPNG.tar.xz
gzip -kd -f ../libpng-$LIBPNG-apng.patch.gz; patch -p1 < ../libpng-$LIBPNG-apng.patch
$C -DPNG_TESTS=OFF -DPNG_STATIC=ON -DPNG_SHARED=OFF -DPNG_TOOLS=OFF -B build; ninja -C build install; cd ..

step lz4; fresh lz4-$LZ4 lz4-$LZ4.tar.gz
$C -DBUILD_STATIC_LIBS=ON -DLZ4_BUILD_CLI=OFF -DLZ4_BUILD_LEGACY_LZ4C=OFF -B build-dir build/cmake; ninja -C build-dir install; cd ..

step zstd; fresh zstd-$ZSTD zstd-$ZSTD.tar.gz
$C -DZSTD_BUILD_SHARED=OFF -DZSTD_BUILD_STATIC=ON -DZSTD_BUILD_PROGRAMS=OFF -B build build/cmake; ninja -C build install; cd ..

FT="-DFT_REQUIRE_ZLIB=ON -DFT_REQUIRE_PNG=ON -DFT_DISABLE_BZIP2=TRUE -DFT_DISABLE_BROTLI=TRUE"
step freetype-nohb; fresh freetype-$FREETYPE freetype-$FREETYPE.tar.xz
$C $FT -DFT_DISABLE_HARFBUZZ=TRUE -B build; ninja -C build install; cd ..

step harfbuzz; fresh harfbuzz-$HARFBUZZ harfbuzz-$HARFBUZZ.tar.gz
$C -DHB_BUILD_UTILS=OFF -DHB_HAVE_FREETYPE=ON -B build; ninja -C build install; cd ..

step webp; fresh libwebp-$LIBWEBP libwebp-$LIBWEBP.tar.gz
$C -DWEBP_BUILD_ANIM_UTILS=OFF -DWEBP_BUILD_CWEBP=OFF -DWEBP_BUILD_DWEBP=OFF -DWEBP_BUILD_GIF2WEBP=OFF -DWEBP_BUILD_IMG2WEBP=OFF \
	-DWEBP_BUILD_VWEBP=OFF -DWEBP_BUILD_WEBPINFO=OFF -DWEBP_BUILD_WEBPMUX=OFF -DWEBP_BUILD_EXTRAS=OFF -B build; ninja -C build install; cd ..

step freetype-hb; fresh freetype-$FREETYPE freetype-$FREETYPE.tar.xz
$C $FT -DFT_REQUIRE_HARFBUZZ=TRUE -DFT_DYNAMIC_HARFBUZZ=OFF -B build; ninja -C build install; cd ..

step sdl; fresh $SDL $SDL.tar.gz
$C -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_VIDEO=OFF -DSDL_POWER=OFF -DSDL_SENSOR=OFF -DSDL_DIALOG=OFF -DSDL_TRAY=OFF \
	-DSDL_TEST_LIBRARY=OFF -DSDL_UNIX_CONSOLE_BUILD=ON -B build; ninja -C build install; cd ..

step plutovg; fresh plutovg-$PLUTOVG plutovg-$PLUTOVG.tar.gz
$C -DPLUTOVG_BUILD_EXAMPLES=OFF -B build; ninja -C build install; cd ..

step plutosvg; fresh plutosvg-$PLUTOSVG plutosvg-$PLUTOSVG.tar.gz
$C -DPLUTOSVG_ENABLE_FREETYPE=ON -DPLUTOSVG_BUILD_EXAMPLES=OFF -B build; ninja -C build install; cd ..

step jpeg; fresh libjpeg-turbo-$JPEGTURBO libjpeg-turbo-$JPEGTURBO.tar.gz
$C -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_TURBOJPEG=OFF -B build; ninja -C build install; cd ..

step pcap; fresh libpcap-$LIBPCAP $LIBPCAP.tar.gz
$C -DDISABLE_DBUS=ON -DDISABLE_RDMA=ON -DDISABLE_DAG=ON -DDISABLE_SEPTEL=ON -DDISABLE_SNF=ON -DDISABLE_TC=ON -DDISABLE_NETMAP=ON \
	-DDISABLE_DPDK=ON -DDISABLE_BLUETOOTH=ON -DDISABLE_LINUX_USBMON=ON -DBUILD_WITH_LIBNL=OFF -DENABLE_REMOTE=OFF -B build
ninja -C build install; cd ..

echo "=== done"; ls "$PREFIX/lib"

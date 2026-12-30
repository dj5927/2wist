#!/usr/bin/env bash
# Build the program that runs a game and the game list. Usage: build.sh <work folder>   (the patched core sources must be in <work>/core, see tools/source.sh)
# Result: <work>/launcher: app/2wist, menu/ (2wist-menu, 2wist-id, pictures, fonts)
set -euo pipefail
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd); work=$(realpath -m "${1:?work folder}"); core=$work/core
[[ -f $core/3rdparty/libretro/libretro.h ]] || { echo "No core sources in $core" >&2; exit 1; }
out=$work/launcher; b=$work/launcher-build; rm -rf "$out" "$b"; mkdir -p "$out/app" "$out/menu/fonts" "$b/inc" "$b/o"
# Only these headers of the PC: the others would hide the ones for arm64.
cp -r /usr/include/alsa /usr/include/libdrm /usr/include/xf86drm.h /usr/include/xf86drmMode.h "$b/inc/"
cp "$core"/3rdparty/libretro/libretro*.h "$b/inc/"; cp -r "$core/3rdparty/vulkan/include/vulkan" "$core/3rdparty/vulkan/include/vk_video" "$b/inc/"
cc=aarch64-linux-gnu-gcc lib=/usr/lib/aarch64-linux-gnu; w="-Wall -Wextra -Wno-unused-parameter"
cd "$here"
$cc -pipe -O2 -mcpu=cortex-a55 $w -o "$b/2wist" 2wist.c menu/dash.c menu/draw.c menu/ui_lang.c menu/guide.c menu/notice.c \
	-isystem "$b/inc" -isystem "$b/inc/libdrm" -L$lib -ldrm -lasound -ldl -lm -lpthread
cd menu; w="-std=gnu11 $w -Wno-format-truncation -Wno-misleading-indentation"; a="-pipe -O3 -mcpu=cortex-a55 -ffunction-sections -fdata-sections -Wl,--gc-sections"
$cc $a $w -o "$b/2wist-menu" main.c sound.c menu.c notice.c words.c ui_lang.c guide.c resume.c data.c bios.c bios_page.c update.c update_page.c search.c fetch.c upper.c cover.c thumbs.c draw.c \
	-isystem "$b/inc" -isystem "$b/inc/libdrm" -L$lib -ldrm -lm
i="-I3rd/libchdr -I3rd/lzma -I3rd/zstd"
for f in 3rd/libchdr/*.c 3rd/lzma/LzmaDec.c 3rd/zstd/zstddeclib.c; do $cc ${a% *} -fwrapv -w $i -c "$f" -o "$b/o/$(basename "$f" .c).o"; done
$cc $a $w $i -o "$b/2wist-id" id.c "$b"/o/*.o -L$lib -l:libz.a -lm
aarch64-linux-gnu-strip -o "$out/app/2wist" "$b/2wist"; for f in 2wist-menu 2wist-id; do aarch64-linux-gnu-strip -o "$out/menu/$f" "$b/$f"; done
cp -r 2wist.sh update.py assets LICENSES.txt "$out/menu/"; cp ../design/fonts/* "$out/menu/fonts/"
chmod 755 "$out/app/2wist" "$out/menu/2wist-menu" "$out/menu/2wist-id" "$out/menu/2wist.sh"; ls -la "$out/app" "$out/menu"

#!/usr/bin/env bash
# Make the source archive of a release. Usage: source-archive.sh <work folder after build.sh> <folder with dev.profdata.xz, mesa.profdata.xz, patches.zip> <output folder>
# It holds this repository, the profiles and in work/ the patched sources of the core and the driver and the archives of the libraries, so nothing is downloaded.
# Left out of the core: platforms/ and pcsx2-qt/, the apps of ARMSX2 for Android, iOS and the desktop. 2wist does not build them.
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd); work=$(realpath "$1") extra=$(realpath "$2") out=$(realpath "$3"); v=$(cat "$root/VERSION"); n=2wist-$v
t=$(mktemp -d); trap 'rm -rf -- "$t"' EXIT; mkdir -p "$t/$n/work/deps-src"
git -C "$root" -c safe.directory='*' archive HEAD | tar -x -C "$t/$n"
cp "$extra/dev.profdata.xz" "$extra/patches.zip" "$t/$n/core/"; cp "$extra/mesa.profdata.xz" "$t/$n/drivers/mesa/"
bash "$root/tools/source.sh" "$root/drivers/mesa" "$t/$n/work/mesa"; bash "$root/tools/source.sh" "$root/core" "$t/$n/work/core"
rm -rf "$t/$n/work/core/platforms" "$t/$n/work/core/pcsx2-qt"
cp "$work"/deps-src/*.tar.* "$work"/deps-src/*.patch.gz "$work"/deps-src/SHASUMS "$t/$n/work/deps-src/"
f=$out/2wist-v$v-source.tar.xz
tar -C "$t" --sort=name --mtime="$(cat "$root/RELEASE_DATE") 00:00Z" --owner=0 --group=0 --numeric-owner -cf - "$n" | xz -T8 -6 > "$f"
ls -la "$f"

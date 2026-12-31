# Duo Lite · 2wist 0.1.6

This directory adds an SM6125 target to the RG DS project. It uses the 2wist ARMSX2 libretro backend and 2wist's CPU, GS and game switches. Banana UI keeps the library and lower screen. The original RG DS target is unchanged.

## Build

1. Check out upstream commit `2c37844911ec4d69c9377e4a688c66eec32277f0` with this directory. Download [2wist-v0.1.6-source.tar.xz](https://github.com/ievy3/2wist/releases/tag/v0.1.6) and check SHA-256 `9d54c444d33a97f6bdc835ed5059576e5620609d729e194c67705680ddd93010`. Extract it to a separate writable folder. Keep its prepatched `work/core`, `core/dev.profdata.xz` and `core/patches.zip`.
2. Set `X` to the Duo Lite Buildroot host tools directory with the matching GCC 14.3 sysroot, `LLVM86` to the Clang and LLD 18 prefix and `F` to the extracted folder. Set `N` to a new out-of-tree build folder. Use absolute paths without spaces.
3. Run `bash duolite/build-core.sh "$F" "$N"` and `bash duolite/build-host.sh "$F" "$N"`. The Buildroot wrapper supplies target dependencies. The core uses an ARMv8-A baseline with the crypto and CRC features of SM6125. The compile profile and patch database come from the pinned 2wist source. The host links against the library's original SONAME.
4. Run `python3 duolite/install.py "$OUT" "$BETA85_ROOT" "$N" "$F/work/core"` to prepare an overlay in an empty output directory. Apply only to the matching SM6125 image with the PS2 chooser changes in Banana UI. The firmware carries the matching source bundle in `/usr/share/licenses/duolite86/`. The included core snapshot is already adapted. Do not execute an RG DS app install script on Duo Lite.

## Runtime

The stock PS2 supervisor validates the board, ROM, BIOS and game session before choosing an engine. 2wist runs on the upper DRM lease, samples the fenced GS texture directly and uses the device's GLES driver. No RG DS Mesa binaries or global driver changes are used. The lower menu retains the pause acknowledgement, save and load slots, fast forward and quit commands. Hotkey commands take effect through the core's CPU queue.

The profile is stored under `/data/banana/ps2-engine`. Explicit per-game values win over the global default. A missing profile keeps ARMSX2. The game key uses the relative path below the PS2 ROM folder. 2wist stores its own cards under `/data/saves/ps2/2wist/memcards` and states under `/data/states/ps2/2wist`. Existing ARMSX2 data is kept separate. The launcher uses working copies of user-provided BIOS images. No games, BIOS images or user data are included.

The log in `/data/banana/logs/2wist.log` distinguishes accepted panel swaps per second from core vsync speed and flip counts. Static scenes may have very few swaps. Half drawing defaults to automatic, as in the upstream normal profile.

See the repository license and third-party notices. The core changes and the launcher are provided under GPL-3.0-or-later.

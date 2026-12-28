# Core

The emulator core is [ARMSX2](https://github.com/ARMSX2/ARMSX2) at the commit in [sources.lock](sources.lock), plus [our patch](patches/01-2wist-core.patch), built as a libretro core with the OpenGL ES renderer.

The patch lowers the work for the Cortex-A55: the main processor and vector units, transfers, sound and drawing. Most changes are off unless an environment variable turns them on; the ones 2wist uses are in [switches.env](../device/app/switches.env). The patch also holds the tests for these changes.

Please report problems with 2wist [here](https://github.com/ievy3/2wist/issues), not to ARMSX2 or PCSX2.

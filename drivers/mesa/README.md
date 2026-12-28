# Graphics driver

2wist brings its own Mesa 26.3.1 with the Panfrost driver for the Mali-G52. It is used only while 2wist runs; the driver of the system stays as it is.

[sources.lock](sources.lock) pins the upstream commit and [our patch](patches/01-2wist-panfrost.patch). The patch lowers the processor work per draw, joins small jobs for the GPU and keeps compiled shaders. Most changes are off unless an environment variable turns them on; the ones 2wist uses are in [switches.env](../../device/app/switches.env) and [run-2wist.sh](../../device/app/run-2wist.sh).

The patch is made for this one handheld and is not meant for upstream Mesa. Please report problems [here](https://github.com/ievy3/2wist/issues), not to Mesa.

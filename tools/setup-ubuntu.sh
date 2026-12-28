#!/usr/bin/env bash
# Install what the build needs on Ubuntu 24.04 (x86-64). Needs root. arm64 packages must be reachable by apt (docs/build.md).
set -euo pipefail
. /etc/os-release; [[ ${ID:-}:${VERSION_ID:-} == ubuntu:24.04 ]] || { echo "This script is for Ubuntu 24.04" >&2; exit 1; }
dpkg --add-architecture arm64; apt-get update -q
apt-get install -y -q --no-install-recommends ca-certificates curl git patch xz-utils zip unzip python3 python3-venv python3-mako python3-packaging python3-yaml \
	cmake ninja-build pkg-config flex bison clang-18 lld-18 llvm-18 llvm-18-dev libclang-18-dev libclang-cpp18-dev libclc-18-dev libllvmspirvlib-18-dev \
	spirv-tools-dev gcc g++ gcc-aarch64-linux-gnu g++-aarch64-linux-gnu zlib1g-dev libdrm-dev \
	libc6-dev:arm64 zlib1g-dev:arm64 libdrm-dev:arm64 libasound2-dev:arm64 libcurl4-openssl-dev:arm64 libudev-dev:arm64
python3 -m venv --system-site-packages /opt/2wist-meson
/opt/2wist-meson/bin/pip install -q --ignore-installed --no-deps meson==1.12.1
echo "Add /opt/2wist-meson/bin to PATH"

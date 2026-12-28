#!/usr/bin/env bash
# Build everything and pack it. Usage: build.sh <work folder>    see docs/build.md
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"; w=${1:?work folder}
bash drivers/mesa/build.sh "$w"; bash core/deps.sh "$w"; bash core/build.sh "$w"; bash launcher/build.sh "$w"; python3 tools/package.py "$w"

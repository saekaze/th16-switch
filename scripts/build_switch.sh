#!/bin/bash
# Build touhou16.nro for Nintendo Switch.
#
# Needs devkitPro (devkitA64, libnx, switch-sdl2, switch-mesa,
# switch-libdrm_nouveau, switch-freetype, switch-harfbuzz, switch-libpng,
# switch-zlib, switch-bzip2, switch-pkg-config), CMake, Ninja, Python 3 and
# git. switch.specs (libnx) expands DEVKITPRO on every compiler and linker
# call, so it must be set at configure and build time.
#
# Usage: scripts/build_switch.sh [build-dir] [extra ninja args...]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${1:-${ROOT}/build-switch}"
shift 2>/dev/null || true

export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
TOOLCHAIN="${DEVKITPRO}/cmake/Switch.cmake"
if [ ! -f "${TOOLCHAIN}" ]; then
    echo "devkitPro not found in ${DEVKITPRO}." >&2
    exit 1
fi
[ -f "${ROOT}/upstream/.patched" ] || "${ROOT}/scripts/fetch_upstream.sh"

mkdir -p "${BUILD_DIR}"
cd "${BUILD_DIR}"
if [ ! -f build.ninja ]; then
    cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE="${TOOLCHAIN}" -DCMAKE_BUILD_TYPE=Release "${ROOT}"
fi
exec ninja "$@"

#!/bin/bash
# Fetch the TH16 reconstruction and its portable build
# (github.com/johnthreekay/th16, branch "port") at the commit in
# UPSTREAM_COMMIT into upstream/ and apply patches/switch.patch.
#
# Only src/ (the game), port/ (the SDL2/OpenGL layer), LICENSE and README.md
# are checked out. Local changes in upstream/ are discarded.
#
# Usage: scripts/fetch_upstream.sh [dest-dir]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEST="${1:-${ROOT}/upstream}"
COMMIT="$(tr -d ' \r\n' < "${ROOT}/UPSTREAM_COMMIT")"
URL="${TH16_UPSTREAM_URL:-https://github.com/johnthreekay/th16.git}"

if [ ! -d "${DEST}/.git" ]; then
    git init -q "${DEST}"
    git -C "${DEST}" remote add origin "${URL}"
fi
git -C "${DEST}" config core.sparseCheckout true
printf '%s\n' '/src/' '/port/' '/LICENSE' '/README.md' > "${DEST}/.git/info/sparse-checkout"
git -C "${DEST}" fetch -q --depth 1 --filter=blob:none origin "${COMMIT}"
git -C "${DEST}" checkout -q --force FETCH_HEAD
[ ! -s "${ROOT}/patches/switch.patch" ] || git -C "${DEST}" apply --whitespace=nowarn "${ROOT}/patches/switch.patch"
touch "${DEST}/.patched"
echo "upstream ${COMMIT} ready in ${DEST}"

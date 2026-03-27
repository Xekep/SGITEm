#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRC="$ROOT/src"
BUILD="$SRC/.state/cmake-linux-release"
QT_PREFIX="${QT_PREFIX:-/root/Qt/6.10.2-static-ssl}"
QT_CMAKE_DIR="$QT_PREFIX/lib/cmake/Qt6"
APP_OUTPUT_DIR="${APP_OUTPUT_DIR:-$SRC/.state/output-linux-release}"
JOBS="${JOBS:-$(nproc)}"

if ! command -v cmake >/dev/null 2>&1; then
    echo "[ERROR] cmake not found in PATH"
    exit 1
fi

if ! command -v ninja >/dev/null 2>&1; then
    echo "[ERROR] ninja not found in PATH"
    exit 1
fi

if [[ ! -f "$QT_CMAKE_DIR/Qt6Config.cmake" ]]; then
    echo "[ERROR] Qt6Config.cmake not found under \"$QT_PREFIX\""
    echo "[INFO] Set QT_PREFIX to your Linux Qt 6.10 installation prefix."
    exit 1
fi

echo "[INFO] Configure Release: \"$BUILD\""
cmake -S "$SRC" -B "$BUILD" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DAPP_OUTPUT_DIR="$APP_OUTPUT_DIR" \
    -DQt6_DIR="$QT_CMAKE_DIR"

echo "[INFO] Build Release"
cmake --build "$BUILD" --parallel "$JOBS"

echo "[OK] Release build completed."

#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT_DIR="${OUT_DIR:-$SCRIPT_DIR/out}"
STATE_DIR="${STATE_DIR:-$SCRIPT_DIR/.state}"
DOWNLOAD_DIR="${DOWNLOAD_DIR:-$STATE_DIR/downloads}"
QT_VERSION="${QT_VERSION:-6.12.1}"
QT_VERSION_SERIES="${QT_VERSION_SERIES:-${QT_VERSION%.*}}"
QT_ARCHIVE_NAME="qt-everywhere-src-${QT_VERSION}.tar.xz"
QT_SOURCE_URL="${QT_SOURCE_URL:-https://download.qt.io/official_releases/qt/${QT_VERSION_SERIES}/${QT_VERSION}/single/${QT_ARCHIVE_NAME}}"
QT_SOURCE_ARCHIVE="${QT_SOURCE_ARCHIVE:-$DOWNLOAD_DIR/$QT_ARCHIVE_NAME}"
QT_SOURCE_DIR="${QT_SOURCE_DIR:-$STATE_DIR/qt-everywhere-src-${QT_VERSION}}"
QT_BUILD_DIR="${QT_BUILD_DIR:-$STATE_DIR/qt-build-static-${QT_VERSION}}"
QT_INSTALL_PREFIX="${QT_INSTALL_PREFIX:-$STATE_DIR/qt-${QT_VERSION}-static-minimal}"
QT_ARCHIVE_BASENAME="qt-${QT_VERSION}-static-minimal-linux-x86_64"
QT_ARCHIVE_OUTPUT="${QT_ARCHIVE_OUTPUT:-$OUT_DIR/${QT_ARCHIVE_BASENAME}.tar.xz}"
QT_ARCHIVE_SHA256="${QT_ARCHIVE_SHA256:-$OUT_DIR/${QT_ARCHIVE_BASENAME}.tar.xz.sha256}"
JOBS="${JOBS:-$(nproc)}"
DOWNLOAD_ONLY="${DOWNLOAD_ONLY:-0}"
CONFIGURE_ONLY="${CONFIGURE_ONLY:-0}"

require_tool() {
    local name="$1"
    if ! command -v "$name" >/dev/null 2>&1; then
        echo "[ERROR] Required tool not found: $name" >&2
        exit 1
    fi
}

download_source_archive() {
    mkdir -p "$DOWNLOAD_DIR"
    if [[ -f "$QT_SOURCE_ARCHIVE" ]]; then
        echo "[INFO] Reusing source archive: $QT_SOURCE_ARCHIVE"
        return 0
    fi

    echo "[INFO] Download Qt source archive"
    curl -L "$QT_SOURCE_URL" -o "$QT_SOURCE_ARCHIVE"
}

prepare_source_tree() {
    rm -rf "$QT_SOURCE_DIR"
    mkdir -p "$STATE_DIR"
    echo "[INFO] Extract Qt source archive"
    tar -C "$STATE_DIR" -xf "$QT_SOURCE_ARCHIVE"
}

configure_qt() {
    rm -rf "$QT_BUILD_DIR" "$QT_INSTALL_PREFIX"
    mkdir -p "$QT_BUILD_DIR" "$OUT_DIR"

    echo "[INFO] Configure minimal static Qt ${QT_VERSION}"
    cd "$QT_BUILD_DIR"
    "$QT_SOURCE_DIR/configure" \
        -prefix "$QT_INSTALL_PREFIX" \
        -release \
        -static \
        -opensource \
        -confirm-license \
        -nomake examples \
        -nomake tests \
        -submodules qtbase,qtserialport,qtsvg \
        -- \
        -DQT_BUILD_EXAMPLES=OFF \
        -DQT_BUILD_TESTS=OFF
}

build_and_package_qt() {
    echo "[INFO] Build Qt"
    cmake --build "$QT_BUILD_DIR" --parallel "$JOBS"

    echo "[INFO] Install Qt"
    cmake --install "$QT_BUILD_DIR"

    echo "[INFO] Package Qt toolchain archive"
    mkdir -p "$OUT_DIR"
    tar -C "$(dirname "$QT_INSTALL_PREFIX")" -cJf "$QT_ARCHIVE_OUTPUT" "$(basename "$QT_INSTALL_PREFIX")"
    (
        cd "$OUT_DIR"
        sha256sum "$(basename "$QT_ARCHIVE_OUTPUT")" > "$(basename "$QT_ARCHIVE_SHA256")"
    )
}

require_tool curl
require_tool tar
require_tool cmake
require_tool ninja

download_source_archive
if [[ "$DOWNLOAD_ONLY" == "1" ]]; then
    echo "[OK] Qt source archive downloaded:"
    echo "  $QT_SOURCE_ARCHIVE"
    exit 0
fi

prepare_source_tree
configure_qt
if [[ "$CONFIGURE_ONLY" == "1" ]]; then
    echo "[OK] Qt configure completed:"
    echo "  source:  $QT_SOURCE_DIR"
    echo "  build:   $QT_BUILD_DIR"
    echo "  install: $QT_INSTALL_PREFIX"
    exit 0
fi

build_and_package_qt

echo "[OK] Minimal static Qt toolchain created:"
echo "  $QT_ARCHIVE_OUTPUT"
echo "  $QT_ARCHIVE_SHA256"

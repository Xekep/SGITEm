#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
TOOLS_DIR="$SCRIPT_DIR/tools"
APPIMAGETOOL_URL="${APPIMAGETOOL_URL:-https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage}"
APPIMAGE_RUNTIME_URL="${APPIMAGE_RUNTIME_URL:-https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-x86_64}"

mkdir -p "$TOOLS_DIR"

if [[ ! -x "$TOOLS_DIR/appimagetool-x86_64.AppImage" ]]; then
    echo "[INFO] Download appimagetool"
    curl -L "$APPIMAGETOOL_URL" -o "$TOOLS_DIR/appimagetool-x86_64.AppImage"
    chmod +x "$TOOLS_DIR/appimagetool-x86_64.AppImage"
fi

if [[ ! -x "$TOOLS_DIR/runtime-x86_64" ]]; then
    echo "[INFO] Download AppImage runtime"
    curl -L "$APPIMAGE_RUNTIME_URL" -o "$TOOLS_DIR/runtime-x86_64"
    chmod +x "$TOOLS_DIR/runtime-x86_64"
fi

echo "[INFO] Build Linux release"
bash "$REPO_ROOT/build_release.sh"

echo "[INFO] Run Linux tests"
QT_QPA_PLATFORM=offscreen \
QT_PLUGIN_PATH="${QT_PREFIX}/plugins" \
LD_LIBRARY_PATH="${QT_PREFIX}/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}" \
ctest --test-dir "$REPO_ROOT/src/.state/cmake-linux-release" --output-on-failure --no-tests=error

echo "[INFO] Build portable bundle"
bash "$SCRIPT_DIR/build_portable_bundle.sh"

echo "[INFO] Build AppImage"
bash "$SCRIPT_DIR/build_appimage.sh"

echo "[OK] Linux artifacts created in:"
echo "  $SCRIPT_DIR/out"

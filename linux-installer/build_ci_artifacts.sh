#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
TOOLS_DIR="$SCRIPT_DIR/tools"
APPIMAGETOOL_URL="${APPIMAGETOOL_URL:-https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage}"
APPIMAGE_RUNTIME_URL="${APPIMAGE_RUNTIME_URL:-https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-x86_64}"

mkdir -p "$TOOLS_DIR"

run_smoke_test() {
    local binary="$1"
    local test_path="$REPO_ROOT/src/.state/output-linux-release/$binary"

    if [[ ! -x "$test_path" ]]; then
        echo "[ERROR] Smoke test not found: $test_path"
        exit 1
    fi

    echo "[INFO] Run smoke test: $binary"
    QT_QPA_PLATFORM=offscreen \
    QT_PLUGIN_PATH="${QT_PREFIX}/plugins" \
    LD_LIBRARY_PATH="${QT_PREFIX}/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}" \
    "$test_path"
}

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

run_smoke_test appsettings_smoketest
run_smoke_test keygenconfig_smoketest
run_smoke_test keycaps_smoketest

echo "[INFO] Build portable bundle"
bash "$SCRIPT_DIR/build_portable_bundle.sh"

echo "[INFO] Build AppImage"
bash "$SCRIPT_DIR/build_appimage.sh"

echo "[OK] Linux artifacts created in:"
echo "  $SCRIPT_DIR/out"

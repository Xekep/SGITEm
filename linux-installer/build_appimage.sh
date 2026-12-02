#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
SRC_DIR="$REPO_ROOT/src"
BUILD_OUTPUT_DIR="${BUILD_OUTPUT_DIR:-$SRC_DIR/.state/output-linux-release}"
MANUAL_PDF="${MANUAL_PDF:-$REPO_ROOT/manual/.state/manual.pdf}"
OUT_DIR="${OUT_DIR:-$SCRIPT_DIR/out}"
WORK_ROOT="${WORK_ROOT:-$SCRIPT_DIR/.state}"
BUILD_FIRST="${BUILD_FIRST:-0}"
PREPARE_ONLY="${PREPARE_ONLY:-0}"
APP_VERSION="${APP_VERSION:-$(git -C "$REPO_ROOT" rev-parse --short HEAD 2>/dev/null || date +%Y%m%d)}"
ARCH="${ARCH:-x86_64}"
APPDIR="$WORK_ROOT/AppDir"
APPIMAGE_NAME="SGITEM-${APP_VERSION}-${ARCH}.AppImage"

require_file() {
    local path="$1"
    if [[ ! -f "$path" ]]; then
        echo "[ERROR] Required file not found: $path" >&2
        exit 1
    fi
}

copy_runtime_libs() {
    local target_bin="$1"
    local lib_dir="$2"

    ldd "$target_bin" | awk '
        /=> \// { print $3 }
        /^\// { print $1 }
    ' | sort -u | while read -r lib_path; do
        [[ -n "$lib_path" ]] || continue
        local base
        base="$(basename "$lib_path")"
        case "$base" in
            ld-linux*.so.*|libc.so.*|libm.so.*|libdl.so.*|librt.so.*|libpthread.so.*|libresolv.so.*|libutil.so.*|libanl.so.*|libnsl.so.*)
                ;;
            libEGL.so.*|libGL.so.*|libGLX.so.*|libOpenGL.so.*|libGLdispatch.so.*|libdrm.so.*|libgbm.so.*)
                ;;
            *)
                install -Dm755 "$lib_path" "$lib_dir/$base"
                ;;
        esac
    done
}

find_appimagetool() {
    if [[ -n "${APPIMAGETOOL:-}" && -x "${APPIMAGETOOL}" ]]; then
        printf '%s\n' "${APPIMAGETOOL}"
        return 0
    fi

    if command -v appimagetool >/dev/null 2>&1; then
        command -v appimagetool
        return 0
    fi

    if [[ -x "$SCRIPT_DIR/tools/appimagetool-x86_64.AppImage" ]]; then
        printf '%s\n' "$SCRIPT_DIR/tools/appimagetool-x86_64.AppImage"
        return 0
    fi

    return 1
}

find_runtime_file() {
    if [[ -n "${APPIMAGE_RUNTIME_FILE:-}" && -f "${APPIMAGE_RUNTIME_FILE}" ]]; then
        printf '%s\n' "${APPIMAGE_RUNTIME_FILE}"
        return 0
    fi

    if [[ -f "$SCRIPT_DIR/tools/runtime-x86_64" ]]; then
        printf '%s\n' "$SCRIPT_DIR/tools/runtime-x86_64"
        return 0
    fi

    return 1
}

if [[ "$BUILD_FIRST" == "1" ]]; then
    echo "[INFO] Running release build before packaging"
    bash "$REPO_ROOT/build_release.sh"
fi

require_file "$BUILD_OUTPUT_DIR/SGITEM"
require_file "$MANUAL_PDF"
require_file "$SRC_DIR/resources/icons/logo/logo2.png"

rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" \
         "$APPDIR/usr/lib" \
         "$APPDIR/usr/share/applications" \
         "$APPDIR/usr/share/icons/hicolor/256x256/apps"

install -Dm755 "$BUILD_OUTPUT_DIR/SGITEM" "$APPDIR/usr/bin/sgitem.bin"
copy_runtime_libs "$BUILD_OUTPUT_DIR/SGITEM" "$APPDIR/usr/lib"

cat > "$APPDIR/usr/bin/sgitem" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
APPDIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
export LD_LIBRARY_PATH="$APPDIR/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$APPDIR/usr/bin/sgitem.bin" "$@"
EOF
chmod +x "$APPDIR/usr/bin/sgitem"

cat > "$APPDIR/AppRun" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
APPDIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export LD_LIBRARY_PATH="$APPDIR/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$APPDIR/usr/bin/sgitem.bin" "$@"
EOF
chmod +x "$APPDIR/AppRun"

cat > "$APPDIR/sgitem.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=SGITEM
Comment=Опрос и настройка датчиков SGITEM
Exec=AppRun
Icon=sgitem
Terminal=false
Categories=Utility;Science;Electronics;
StartupNotify=true
Keywords=SGITEM;датчик;градуировка;опрос;
EOF

cp "$APPDIR/sgitem.desktop" "$APPDIR/usr/share/applications/sgitem.desktop"
install -Dm644 "$MANUAL_PDF" "$APPDIR/usr/share/doc/sgitem/manual.pdf"
install -Dm644 "$SRC_DIR/resources/icons/logo/logo2.png" "$APPDIR/sgitem.png"
install -Dm644 "$SRC_DIR/resources/icons/logo/logo2.png" \
    "$APPDIR/usr/share/icons/hicolor/256x256/apps/sgitem.png"

mkdir -p "$OUT_DIR"

if [[ "$PREPARE_ONLY" == "1" ]]; then
    echo "[OK] AppDir prepared:"
    echo "  $APPDIR"
    exit 0
fi

if ! APPIMAGETOOL_BIN="$(find_appimagetool)"; then
    echo "[ERROR] appimagetool not found." >&2
    echo "[INFO] Put it in PATH, set APPIMAGETOOL=/path/to/appimagetool, or place it at:" >&2
    echo "       $SCRIPT_DIR/tools/appimagetool-x86_64.AppImage" >&2
    echo "[INFO] AppDir is ready for manual packaging:" >&2
    echo "       $APPDIR" >&2
    exit 1
fi

chmod +x "$APPIMAGETOOL_BIN" || true

if [[ "$APPIMAGETOOL_BIN" == *.AppImage ]]; then
    if RUNTIME_FILE="$(find_runtime_file)"; then
        "$APPIMAGETOOL_BIN" --appimage-extract-and-run --runtime-file "$RUNTIME_FILE" "$APPDIR" "$OUT_DIR/$APPIMAGE_NAME"
    else
        "$APPIMAGETOOL_BIN" --appimage-extract-and-run "$APPDIR" "$OUT_DIR/$APPIMAGE_NAME"
    fi
else
    if RUNTIME_FILE="$(find_runtime_file)"; then
        "$APPIMAGETOOL_BIN" --runtime-file "$RUNTIME_FILE" "$APPDIR" "$OUT_DIR/$APPIMAGE_NAME"
    else
        "$APPIMAGETOOL_BIN" "$APPDIR" "$OUT_DIR/$APPIMAGE_NAME"
    fi
fi

echo "[OK] AppImage created:"
echo "  $OUT_DIR/$APPIMAGE_NAME"

#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
SRC_DIR="$REPO_ROOT/src"
BUILD_OUTPUT_DIR="${BUILD_OUTPUT_DIR:-$SRC_DIR/build}"
OUT_DIR="${OUT_DIR:-$SCRIPT_DIR/out}"
WORK_ROOT="${WORK_ROOT:-$SCRIPT_DIR/.state}"
BUILD_FIRST="${BUILD_FIRST:-0}"
APP_VERSION="${APP_VERSION:-$(git -C "$REPO_ROOT" rev-parse --short HEAD 2>/dev/null || date +%Y%m%d)}"
ARCH="${ARCH:-x86_64}"
BUNDLE_NAME="SGITEm-linux-${ARCH}-${APP_VERSION}"
BUNDLE_DIR="$WORK_ROOT/$BUNDLE_NAME"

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
            libssl.so.*|libcrypto.so.*|libstdc++.so.*|libgcc_s.so.*|libz.so.*|libbrotlidec.so.*|libbrotlicommon.so.*)
                install -Dm755 "$lib_path" "$lib_dir/$base"
                ;;
        esac
    done
}

write_wrapper() {
    local target_path="$1"
    local executable_name="$2"
    cat > "$target_path" <<EOF
#!/usr/bin/env bash
set -euo pipefail
APP_ROOT="\$(cd "\$(dirname "\${BASH_SOURCE[0]}")/.." && pwd)"
export LD_LIBRARY_PATH="\$APP_ROOT/lib\${LD_LIBRARY_PATH:+:\$LD_LIBRARY_PATH}"
exec "\$APP_ROOT/bin/$executable_name" "\$@"
EOF
    chmod +x "$target_path"
}

if [[ "$BUILD_FIRST" == "1" ]]; then
    echo "[INFO] Running release build before packaging"
    bash "$REPO_ROOT/build_release.sh"
fi

require_file "$BUILD_OUTPUT_DIR/SGITEM"
require_file "$BUILD_OUTPUT_DIR/KeyGen"
require_file "$SCRIPT_DIR/install_bundle.sh"
require_file "$SCRIPT_DIR/uninstall_bundle.sh"
require_file "$SCRIPT_DIR/sgitem.desktop"
require_file "$SCRIPT_DIR/sgitem-keygen.desktop"
require_file "$SRC_DIR/resources/icons/logo/logo2.png"
require_file "$SRC_DIR/resources/icons/key.png"

rm -rf "$BUNDLE_DIR"
mkdir -p "$BUNDLE_DIR/bin" "$BUNDLE_DIR/lib" "$BUNDLE_DIR/share/applications" \
         "$BUNDLE_DIR/share/icons/hicolor/256x256/apps"

install -Dm755 "$BUILD_OUTPUT_DIR/SGITEM" "$BUNDLE_DIR/bin/sgitem.bin"
install -Dm755 "$BUILD_OUTPUT_DIR/KeyGen" "$BUNDLE_DIR/bin/keygen.bin"
write_wrapper "$BUNDLE_DIR/bin/sgitem" "sgitem.bin"
write_wrapper "$BUNDLE_DIR/bin/sgitem-keygen" "keygen.bin"

copy_runtime_libs "$BUILD_OUTPUT_DIR/SGITEM" "$BUNDLE_DIR/lib"
copy_runtime_libs "$BUILD_OUTPUT_DIR/KeyGen" "$BUNDLE_DIR/lib"

install -Dm755 "$SCRIPT_DIR/install_bundle.sh" "$BUNDLE_DIR/install.sh"
install -Dm755 "$SCRIPT_DIR/uninstall_bundle.sh" "$BUNDLE_DIR/uninstall.sh"
install -Dm644 "$SCRIPT_DIR/sgitem.desktop" "$BUNDLE_DIR/share/applications/sgitem.desktop"
install -Dm644 "$SCRIPT_DIR/sgitem-keygen.desktop" "$BUNDLE_DIR/share/applications/sgitem-keygen.desktop"
install -Dm644 "$SRC_DIR/resources/icons/logo/logo2.png" \
    "$BUNDLE_DIR/share/icons/hicolor/256x256/apps/sgitem.png"
install -Dm644 "$SRC_DIR/resources/icons/key.png" \
    "$BUNDLE_DIR/share/icons/hicolor/256x256/apps/sgitem-keygen.png"

cat > "$BUNDLE_DIR/README.txt" <<EOF
SGITEm Linux bundle
===================

Version: $APP_VERSION
Architecture: $ARCH

Contents:
- SGITEM
- SGITEM KeyGen
- install.sh for installation
- uninstall.sh for removal

Quick start:
1. Extract the archive on the target Linux system.
2. Run ./install.sh

Default installation mode:
- without root: ~/.local/opt/SGITEm
- with root: /opt/SGITEm

Notes:
- the bundle contains application binaries and critical runtime libraries
- system GUI/GLIBC/OpenGL libraries stay system-provided
- for maximum compatibility, build the bundle on a not-too-new Linux base
EOF

mkdir -p "$OUT_DIR"
tar -C "$WORK_ROOT" -czf "$OUT_DIR/${BUNDLE_NAME}.tar.gz" "$BUNDLE_NAME"

(cd "$OUT_DIR" && sha256sum "${BUNDLE_NAME}.tar.gz" > "${BUNDLE_NAME}.tar.gz.sha256")

echo "[OK] Portable bundle created:"
echo "  $OUT_DIR/${BUNDLE_NAME}.tar.gz"
echo "  $OUT_DIR/${BUNDLE_NAME}.tar.gz.sha256"

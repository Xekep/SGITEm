#!/usr/bin/env bash
set -euo pipefail

SOURCE_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

PREFIX=""
MODE="auto"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --user)
            MODE="user"
            shift
            ;;
        --system)
            MODE="system"
            shift
            ;;
        --prefix)
            PREFIX="${2:-}"
            shift 2
            ;;
        *)
            echo "[ERROR] Unknown argument: $1" >&2
            echo "Usage: $0 [--user|--system] [--prefix <path>]" >&2
            exit 1
            ;;
    esac
done

if [[ -z "$PREFIX" ]]; then
    case "$MODE" in
        system)
            PREFIX="/opt/SGITEm"
            ;;
        user)
            PREFIX="$HOME/.local/opt/SGITEm"
            ;;
        auto)
            if [[ ${EUID:-$(id -u)} -eq 0 ]]; then
                PREFIX="/opt/SGITEm"
            else
                PREFIX="$HOME/.local/opt/SGITEm"
            fi
            ;;
    esac
fi

if [[ ${EUID:-$(id -u)} -eq 0 ]]; then
    BIN_LINK_DIR="/usr/local/bin"
    DESKTOP_DIR="/usr/local/share/applications"
    ICON_DIR="/usr/local/share/icons/hicolor/256x256/apps"
else
    BIN_LINK_DIR="$HOME/.local/bin"
    DESKTOP_DIR="$HOME/.local/share/applications"
    ICON_DIR="$HOME/.local/share/icons/hicolor/256x256/apps"
fi

mkdir -p "$PREFIX" "$BIN_LINK_DIR" "$DESKTOP_DIR" "$ICON_DIR"

echo "[INFO] Installing bundle to: $PREFIX"

rm -rf "$PREFIX/bin" "$PREFIX/lib" "$PREFIX/share"
cp -a "$SOURCE_DIR/bin" "$PREFIX/"
cp -a "$SOURCE_DIR/lib" "$PREFIX/"
cp -a "$SOURCE_DIR/share" "$PREFIX/"
install -Dm755 "$SOURCE_DIR/uninstall.sh" "$PREFIX/uninstall.sh"

ln -sfn "$PREFIX/bin/sgitem" "$BIN_LINK_DIR/sgitem"
ln -sfn "$PREFIX/bin/sgitem-keygen" "$BIN_LINK_DIR/sgitem-keygen"

install -Dm644 "$PREFIX/share/applications/sgitem.desktop" "$DESKTOP_DIR/sgitem.desktop"
install -Dm644 "$PREFIX/share/applications/sgitem-keygen.desktop" "$DESKTOP_DIR/sgitem-keygen.desktop"
install -Dm644 "$PREFIX/share/icons/hicolor/256x256/apps/sgitem.png" "$ICON_DIR/sgitem.png"
install -Dm644 "$PREFIX/share/icons/hicolor/256x256/apps/sgitem-keygen.png" "$ICON_DIR/sgitem-keygen.png"

cat > "$PREFIX/.install-manifest" <<EOF
PREFIX=$PREFIX
BIN_LINK_DIR=$BIN_LINK_DIR
DESKTOP_DIR=$DESKTOP_DIR
ICON_DIR=$ICON_DIR
EOF

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$DESKTOP_DIR" >/dev/null 2>&1 || true
fi

if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -q "$ICON_DIR/../.." >/dev/null 2>&1 || true
fi

echo "[OK] Installation completed."
echo "[INFO] Launchers:"
echo "  sgitem"
echo "  sgitem-keygen"

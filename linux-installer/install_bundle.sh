#!/usr/bin/env bash
set -euo pipefail

SOURCE_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROFILE_MARKER_BEGIN="# >>> SGITEM PATH >>>"
PROFILE_MARKER_END="# <<< SGITEM PATH <<<"

resolve_desktop_shortcut_dir() {
    if command -v xdg-user-dir >/dev/null 2>&1; then
        local xdg_dir
        xdg_dir="$(xdg-user-dir DESKTOP 2>/dev/null || true)"
        if [[ -n "$xdg_dir" ]]; then
            printf '%s\n' "$xdg_dir"
            return 0
        fi
    fi

    local user_dirs_file="$HOME/.config/user-dirs.dirs"
    if [[ -f "$user_dirs_file" ]]; then
        local configured_dir
        configured_dir="$(
            awk -F= '/XDG_DESKTOP_DIR/ {gsub(/"/, "", $2); print $2}' "$user_dirs_file" \
            | sed "s|\\$HOME|$HOME|g" \
            | head -n 1
        )"
        if [[ -n "$configured_dir" ]]; then
            printf '%s\n' "$configured_dir"
            return 0
        fi
    fi

    printf '%s\n' "$HOME/Desktop"
}

PREFIX=""
MODE="auto"
PROFILE_FILE=""
PROFILE_UPDATED=0
DESKTOP_SHORTCUT_FILE=""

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

if [[ ${EUID:-$(id -u)} -ne 0 && ":$PATH:" != *":$BIN_LINK_DIR:"* ]]; then
    PROFILE_FILE="$HOME/.profile"
    touch "$PROFILE_FILE"
    if ! grep -Fq "$PROFILE_MARKER_BEGIN" "$PROFILE_FILE"; then
        {
            echo
            echo "$PROFILE_MARKER_BEGIN"
            echo 'case ":$PATH:" in'
            echo '    *":$HOME/.local/bin:"*) ;;'
            echo '    *) export PATH="$HOME/.local/bin:$PATH" ;;'
            echo 'esac'
            echo "$PROFILE_MARKER_END"
        } >> "$PROFILE_FILE"
        PROFILE_UPDATED=1
    fi
fi

install -Dm644 "$PREFIX/share/applications/sgitem.desktop" "$DESKTOP_DIR/sgitem.desktop"
install -Dm644 "$PREFIX/share/icons/hicolor/256x256/apps/sgitem.png" "$ICON_DIR/sgitem.png"

if [[ ${EUID:-$(id -u)} -ne 0 ]]; then
    DESKTOP_SHORTCUT_DIR="$(resolve_desktop_shortcut_dir)"
    mkdir -p "$DESKTOP_SHORTCUT_DIR"
    DESKTOP_SHORTCUT_FILE="$DESKTOP_SHORTCUT_DIR/SGITEM.desktop"
    cat > "$DESKTOP_SHORTCUT_FILE" <<EOF
[Desktop Entry]
Type=Application
Name=SGITEM
Comment=Опрос и настройка датчиков SGITEM
Exec=$BIN_LINK_DIR/sgitem
Icon=$PREFIX/share/icons/hicolor/256x256/apps/sgitem.png
Terminal=false
Categories=Utility;Science;Electronics;
StartupNotify=true
Keywords=SGITEM;датчик;градуировка;опрос;
EOF
    chmod +x "$DESKTOP_SHORTCUT_FILE"
fi

cat > "$PREFIX/.install-manifest" <<EOF
PREFIX=$PREFIX
BIN_LINK_DIR=$BIN_LINK_DIR
DESKTOP_DIR=$DESKTOP_DIR
ICON_DIR=$ICON_DIR
PROFILE_FILE=$PROFILE_FILE
DESKTOP_SHORTCUT_FILE=$DESKTOP_SHORTCUT_FILE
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
if [[ -n "$DESKTOP_SHORTCUT_FILE" ]]; then
    echo "[INFO] Desktop shortcut:"
    echo "  $DESKTOP_SHORTCUT_FILE"
fi
if [[ "$PROFILE_UPDATED" == "1" ]]; then
    echo "[INFO] Added ~/.local/bin to PATH in ~/.profile"
    echo "[INFO] Open a new shell session or run: source ~/.profile"
fi

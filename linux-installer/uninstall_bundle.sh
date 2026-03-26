#!/usr/bin/env bash
set -euo pipefail

SCRIPT_PATH="$(readlink -f "${BASH_SOURCE[0]}")"
PREFIX="$(cd "$(dirname "$SCRIPT_PATH")" && pwd)"
MANIFEST="$PREFIX/.install-manifest"
PROFILE_MARKER_BEGIN="# >>> SGITEM PATH >>>"
PROFILE_MARKER_END="# <<< SGITEM PATH <<<"

if [[ ! -f "$MANIFEST" ]]; then
    echo "[ERROR] Install manifest not found: $MANIFEST" >&2
    exit 1
fi

set -a
source "$MANIFEST"
set +a

echo "[INFO] Removing launchers and desktop integration"
rm -f "$BIN_LINK_DIR/sgitem" \
      "$DESKTOP_DIR/sgitem.desktop" \
      "$ICON_DIR/sgitem.png"

if [[ -n "${DESKTOP_SHORTCUT_FILE:-}" ]]; then
    rm -f "$DESKTOP_SHORTCUT_FILE"
fi

remove_path_block() {
    local target_file="$1"
    [[ -n "$target_file" && -f "$target_file" ]] || return 0
    local tmp_file="${target_file}.sgitem.tmp"
    awk -v begin="$PROFILE_MARKER_BEGIN" -v end="$PROFILE_MARKER_END" '
        $0 == begin { skip = 1; next }
        $0 == end { skip = 0; next }
        !skip { print }
    ' "$target_file" > "$tmp_file"
    mv "$tmp_file" "$target_file"
}

if [[ -n "${PROFILE_FILES:-}" ]]; then
    OLD_IFS="$IFS"
    IFS=':'
    for profile_file in $PROFILE_FILES; do
        remove_path_block "$profile_file"
    done
    IFS="$OLD_IFS"
else
    remove_path_block "$HOME/.profile"
    remove_path_block "$HOME/.bashrc"
    remove_path_block "$HOME/.zshrc"
fi

echo "[INFO] Removing install prefix: $PREFIX"
rm -rf "$PREFIX"

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$DESKTOP_DIR" >/dev/null 2>&1 || true
fi

if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -q "$ICON_DIR/../.." >/dev/null 2>&1 || true
fi

echo "[OK] SGITEm removed."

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

if [[ -n "${PROFILE_FILE:-}" && -f "$PROFILE_FILE" ]]; then
    TMP_PROFILE="${PROFILE_FILE}.sgitem.tmp"
    awk -v begin="$PROFILE_MARKER_BEGIN" -v end="$PROFILE_MARKER_END" '
        $0 == begin { skip = 1; next }
        $0 == end { skip = 0; next }
        !skip { print }
    ' "$PROFILE_FILE" > "$TMP_PROFILE"
    mv "$TMP_PROFILE" "$PROFILE_FILE"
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

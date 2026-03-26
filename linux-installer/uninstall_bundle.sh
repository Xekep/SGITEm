#!/usr/bin/env bash
set -euo pipefail

SCRIPT_PATH="$(readlink -f "${BASH_SOURCE[0]}")"
PREFIX="$(cd "$(dirname "$SCRIPT_PATH")" && pwd)"
MANIFEST="$PREFIX/.install-manifest"

if [[ ! -f "$MANIFEST" ]]; then
    echo "[ERROR] Install manifest not found: $MANIFEST" >&2
    exit 1
fi

set -a
source "$MANIFEST"
set +a

echo "[INFO] Removing launchers and desktop integration"
rm -f "$BIN_LINK_DIR/sgitem" \
      "$BIN_LINK_DIR/sgitem-keygen" \
      "$DESKTOP_DIR/sgitem.desktop" \
      "$DESKTOP_DIR/sgitem-keygen.desktop" \
      "$ICON_DIR/sgitem.png" \
      "$ICON_DIR/sgitem-keygen.png"

echo "[INFO] Removing install prefix: $PREFIX"
rm -rf "$PREFIX"

if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$DESKTOP_DIR" >/dev/null 2>&1 || true
fi

if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -q "$ICON_DIR/../.." >/dev/null 2>&1 || true
fi

echo "[OK] SGITEm removed."

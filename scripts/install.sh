#!/usr/bin/env bash
set -euo pipefail

# Installs lyte into $HOME: binary, desktop entry and scalable icon.
# Without an argument builds via blood; with a path installs that prebuilt binary.

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN_DIR="$HOME/.local/bin"
APPS_DIR="$HOME/.local/share/applications"
ICON_DIR="$HOME/.local/share/icons/hicolor/scalable/apps"
LIB_DIR="$HOME/.local/lib/lyte"
BIN="$BIN_DIR/lyte"

if [ "$#" -gt 0 ]; then
    SRC="$1"
    if [ ! -f "$SRC" ]; then
        echo "lyte install: binary not found: $SRC" >&2
        exit 1
    fi
    mkdir -p "$BIN_DIR"
    cp "$SRC" "$BIN"
    chmod +x "$BIN"
else
    if ! command -v blood >/dev/null 2>&1; then
        echo "lyte install: blood not found in PATH (pass a prebuilt binary path)" >&2
        exit 1
    fi
    mkdir -p "$BIN_DIR"
    (cd "$ROOT" && blood build lyte.main -o "$BIN")
fi

mkdir -p "$APPS_DIR" "$ICON_DIR" "$LIB_DIR"
sed "s|^Exec=.*|Exec=${BIN} %F|" "$ROOT/assets/lyte.desktop" > "$APPS_DIR/lyte.desktop"
cp "$ROOT/assets/lyte.svg" "$ICON_DIR/lyte.svg"
cp "$ROOT/scripts/portal_file_dialog.py" "$LIB_DIR/portal_file_dialog.py"
cp "$ROOT/assets/lucide.ttf" "$LIB_DIR/lucide.ttf"
echo "installed lyte to $BIN"

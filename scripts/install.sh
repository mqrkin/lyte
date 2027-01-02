#!/usr/bin/env bash
set -euo pipefail

# Installs blyte into $HOME: binary, desktop entry and scalable icon.
# Without an argument builds via blood; with a path installs that prebuilt binary.

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN_DIR="$HOME/.local/bin"
APPS_DIR="$HOME/.local/share/applications"
ICON_DIR="$HOME/.local/share/icons/hicolor/scalable/apps"
BIN="$BIN_DIR/blyte"

if [ "$#" -gt 0 ]; then
    SRC="$1"
    if [ ! -f "$SRC" ]; then
        echo "blyte install: binary not found: $SRC" >&2
        exit 1
    fi
    mkdir -p "$BIN_DIR"
    cp "$SRC" "$BIN"
    chmod +x "$BIN"
else
    if ! command -v blood >/dev/null 2>&1; then
        echo "blyte install: blood not found in PATH (pass a prebuilt binary path)" >&2
        exit 1
    fi
    mkdir -p "$BIN_DIR"
    (cd "$ROOT" && blood build blyte.main -o "$BIN")
fi

mkdir -p "$APPS_DIR" "$ICON_DIR"
sed "s|^Exec=.*|Exec=${BIN} %F|" "$ROOT/assets/blyte.desktop" > "$APPS_DIR/blyte.desktop"
cp "$ROOT/assets/blyte.svg" "$ICON_DIR/blyte.svg"
echo "installed blyte to $BIN"

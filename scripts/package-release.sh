#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
OUT_DIR="$REPO_ROOT/dist"

usage() {
    cat <<'EOF'
Usage: package-release.sh [--out-dir <dir>] [--help]

Build a stripped Release binary of lyte, verify CPack TGZ generation,
stage a portable .tar.gz archive + SHA256SUMS.txt, and print footprint details.
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --out-dir)
            if [[ $# -lt 2 || -z "$2" ]]; then
                echo "error: --out-dir requires a directory argument" >&2
                exit 2
            fi
            OUT_DIR="$2"
            shift 2
            ;;
        --out-dir=*)
            OUT_DIR="${1#*=}"
            if [[ -z "$OUT_DIR" ]]; then
                echo "error: --out-dir requires a directory argument" >&2
                exit 2
            fi
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "error: unknown option: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

VERSION="$(sed -nE 's/^[[:space:]]*project\(lyte[[:space:]]+VERSION[[:space:]]+([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' "$REPO_ROOT/CMakeLists.txt" | head -n1)"
if [[ -z "$VERSION" ]]; then
    echo "error: could not parse project version from CMakeLists.txt" >&2
    exit 1
fi

ARCH="$(uname -m)"
PKG_NAME="lyte-v${VERSION}-${ARCH}-linux"
TARBALL_NAME="${PKG_NAME}.tar.gz"

tmp="$(mktemp -d "${TMPDIR:-/tmp}/lyte-package-XXXXXX")"
trap 'rm -rf "$tmp"' EXIT

cmake -S "$REPO_ROOT" -B "$tmp/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DLYTE_BUILD_TESTS=OFF
cmake --build "$tmp/build"

# Verify CPack TGZ packaging metadata succeeds alongside staged archive.
cpack --config "$tmp/build/CPackConfig.cmake" -G TGZ -B "$tmp/cpack" >/dev/null

DESTDIR="$tmp/stage" cmake --install "$tmp/build" --prefix /usr >/dev/null

BIN_PATH="$tmp/stage/usr/bin/lyte"
strip --strip-unneeded "$BIN_PATH"

BUNDLE_DIR="$tmp/bundle/$PKG_NAME"
mkdir -p "$BUNDLE_DIR/bin" \
         "$BUNDLE_DIR/share/applications" \
         "$BUNDLE_DIR/share/icons/hicolor/scalable/apps"

install -m755 "$BIN_PATH" "$BUNDLE_DIR/bin/lyte"
install -m644 "$tmp/stage/usr/share/applications/lyte.desktop" "$BUNDLE_DIR/share/applications/lyte.desktop"
install -m644 "$tmp/stage/usr/share/icons/hicolor/scalable/apps/lyte.svg" "$BUNDLE_DIR/share/icons/hicolor/scalable/apps/lyte.svg"
install -m644 "$REPO_ROOT/LICENSE" "$BUNDLE_DIR/LICENSE"
if [[ -f "$REPO_ROOT/README.md" ]]; then
    install -m644 "$REPO_ROOT/README.md" "$BUNDLE_DIR/README.md"
fi

mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"

tar --sort=name --owner=0 --group=0 --numeric-owner -C "$tmp/bundle" -czf "$OUT_DIR/$TARBALL_NAME" "$PKG_NAME"
(
    cd "$OUT_DIR"
    sha256sum "$TARBALL_NAME" > SHA256SUMS.txt
    sha256sum -c SHA256SUMS.txt
)

BIN_BYTES="$(stat -c%s "$BUNDLE_DIR/bin/lyte")"
TAR_BYTES="$(stat -c%s "$OUT_DIR/$TARBALL_NAME")"
echo "Packaged: $OUT_DIR/$TARBALL_NAME (${TAR_BYTES} bytes)"
echo "Stripped binary: ${BIN_BYTES} bytes ($(awk -v b="$BIN_BYTES" 'BEGIN { printf "%.1f KiB", b / 1024 }'))"
echo "Dynamic dependencies (ldd):"
ldd "$BUNDLE_DIR/bin/lyte" | sed 's/^[[:space:]]*/  /'

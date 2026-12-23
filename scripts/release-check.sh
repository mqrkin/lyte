#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
ALLOW_DIRTY=0

usage() {
    cat <<'EOF'
Usage: release-check.sh [--allow-dirty] [--help]

Run all 6 pre-release verification gates for lyte:
  1. Git working tree cleanliness (unless --allow-dirty)
  2. Secret and personal-path scan
  3. Packaging metadata validation (.desktop, bash -n, PKGBUILD .SRCINFO)
  4. Clean Release build (-Wall -Wextra -Werror)
  5. Offscreen Qt6::Test CTest suite
  6. Prebuilt tarball + SHA256SUMS.txt verification
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --allow-dirty)
            ALLOW_DIRTY=1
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

cd "$REPO_ROOT"

echo "[1/6] Checking git working tree..."
if [[ "$ALLOW_DIRTY" -eq 0 ]]; then
    if [[ -n "$(git status --porcelain)" ]]; then
        echo "FAIL: git working tree is dirty (pass --allow-dirty to override)" >&2
        git status -sb >&2
        exit 1
    fi
else
    echo "  --allow-dirty enabled; skipping clean-tree requirement"
fi

echo "[2/6] Scanning for secrets and personal paths..."
SCAN_PATHS=()
for p in src tests assets scripts packaging .github CMakeLists.txt README.md CHANGELOG.md LICENSE; do
    if [[ -e "$p" ]]; then
        SCAN_PATHS+=("$p")
    fi
done

SECRET_PATTERN='(ghp_[A-Za-z0-9]{20,}|github_pat_[A-Za-z0-9_]{20,}|AIza[0-9A-Za-z_-]{20,}|sk-[A-Za-z0-9]{20,}|BEGIN (RSA |OPENSSH |EC |DSA )?PRIVATE KEY|/home/[A-Za-z0-9._-]+(/|$)|/Users/[A-Za-z0-9._-]+(/|$)|mqq-|waybar-theme)'
if rg -n --hidden --glob '!scripts/release-check.sh' -e "$SECRET_PATTERN" "${SCAN_PATHS[@]}"; then
    echo "FAIL: forbidden secret token or personal path detected" >&2
    exit 1
fi

echo "[3/6] Validating packaging metadata..."
desktop-file-validate assets/lyte.desktop
bash -n scripts/package-release.sh scripts/release-check.sh packaging/aur/PKGBUILD
if command -v makepkg >/dev/null 2>&1; then
    (cd packaging/aur && makepkg --printsrcinfo >/dev/null)
else
    echo "  note: makepkg not installed on this host; skipped .SRCINFO generation"
fi

tmp="$(mktemp -d "${TMPDIR:-/tmp}/lyte-release-check-XXXXXX")"
trap 'rm -rf "$tmp"' EXIT

echo "[4/6] Building clean Release target with tests (-Wall -Wextra -Werror)..."
cmake -S "$REPO_ROOT" -B "$tmp/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DLYTE_BUILD_TESTS=ON
cmake --build "$tmp/build"

echo "[5/6] Running offscreen Qt6::Test CTest suite..."
QT_QPA_PLATFORM=offscreen WAYLAND_DISPLAY= DISPLAY= \
    ctest --test-dir "$tmp/build" --output-on-failure

echo "[6/6] Packaging release tarball and verifying SHA256SUMS.txt..."
QT_QPA_PLATFORM=offscreen WAYLAND_DISPLAY= DISPLAY= \
    "$REPO_ROOT/scripts/package-release.sh" --out-dir "$tmp/dist"
(cd "$tmp/dist" && sha256sum -c SHA256SUMS.txt)

echo "PASS: all release checks succeeded"

<p align="center">
  <img src="assets/lyte.svg" alt="Lyte Logo" width="84" height="84" />
</p>

<h1 align="center">Lyte</h1>

<p align="center">
  Lightweight native Linux text and Markdown editor built with C++20, Qt6 Widgets, and <code>md4c-html</code> — <strong>~260 KiB</strong> stripped, zero Electron, zero WebKit.
</p>

<p align="center">
  <img src="docs/assets/edit-dark.png" alt="Lyte Dark Mode Editor" width="49%" />
  <img src="docs/assets/preview-light.png" alt="Lyte Light Mode Markdown Preview" width="49%" />
</p>

## Highlights

- **Fast native binary**: C++20 + Qt6 Widgets + `md4c-html`, no embedded browser engine.
- **Zed-style Markdown preview**: press `Ctrl+Shift+V` to open or toggle a synchronized GFM preview tab (tables, task lists, strikethrough, code blocks).
- **Live Dark & Light themes**: follows `xdg-desktop-portal` color-scheme changes in real time, with manual override (`Ctrl+Shift+T`, `--dark`, `--light`) persisted via `QSettings` (`themeMode`).
- **Safe file editing**: atomic saves via `QSaveFile` plus a `QFileSystemWatcher` Reload / Dismiss banner when an open file is modified externally on disk.
- **Portable Linux defaults**: runtime UI/monospace font fallback resolution and scoped `qt6ct` isolation that respects native KDE, GNOME, and LXQt themes.
- **Non-Latin keyboard support**: core editing and preview shortcuts work reliably across non-Latin XKB layouts.

## Keyboard Shortcuts

- `Ctrl+N` — New tab
- `Ctrl+O` — Open file
- `Ctrl+S` / `Ctrl+Shift+S` — Save / Save As (atomic write via `QSaveFile`)
- `Ctrl+W` — Close current tab
- `Ctrl+Tab` / `Ctrl+Shift+Tab` — Switch next / previous tab
- `Ctrl+Shift+V` — Toggle Markdown preview tab
- `Ctrl+F` / `Ctrl+H` — Find / Find & Replace (`Esc` closes the find bar)
- `Ctrl+B` / `Ctrl+I` / `Ctrl+K` — Wrap selection in `**bold**`, `*italic*`, or `` `code` ``
- `Ctrl+L` — Toggle line numbers
- `Alt+Z` — Toggle word wrap
- `Ctrl+Shift+T` — Toggle Dark / Light theme
- `Ctrl++` / `Ctrl+-` / `Ctrl+0` — Zoom in / out / reset (11 pt)
- `Ctrl+Q` — Quit

## CLI Options

```sh
lyte [options] [files...]
```

- `-h`, `--help` — Show help message and exit
- `-v`, `--version` — Print version (`0.1.0`) and exit
- `--dark` — Force dark theme for this session
- `--light` — Force light theme for this session
- `--preview` — Open the initial file in Markdown preview mode
- `--screenshot-edit <path>` — Render an editor screenshot to `<path>` and exit
- `--screenshot-preview <path>` — Render a Markdown preview screenshot to `<path>` and exit
- `--` — End of options (open filenames starting with `-`)

## Installation

### Prebuilt Releases (GitHub Releases)

Every tagged release publishes SHA-256 checksums (`SHA256SUMS.txt`), native packages for Debian/Ubuntu (`.deb`), Fedora/openSUSE (`.rpm`), Arch/CachyOS (`.pkg.tar.zst`), a portable `AppImage`, and a `.tar.gz` archive at `https://github.com/mqrkin/lyte/releases`.

**Debian / Ubuntu / Mint (`.deb`):**

```sh
sha256sum -c SHA256SUMS.txt --ignore-missing
sudo apt install ./lyte_*.deb
```

**Fedora / RHEL / openSUSE (`.rpm`):**

```sh
sha256sum -c SHA256SUMS.txt --ignore-missing
sudo dnf install ./lyte-*.rpm
```

**Arch Linux / CachyOS / Manjaro (`.pkg.tar.zst`):**

```sh
sha256sum -c SHA256SUMS.txt --ignore-missing
sudo pacman -U ./lyte-*.pkg.tar.zst
```

**Any Linux distro (`AppImage` — self-contained Qt6 + md4c):**

```sh
sha256sum -c SHA256SUMS.txt --ignore-missing
chmod +x lyte-v0.1.0-x86_64.AppImage
./lyte-v0.1.0-x86_64.AppImage
```

**Tarball (`.tar.gz`):**

```sh
sha256sum -c SHA256SUMS.txt --ignore-missing
tar -xzf lyte-v0.1.0-x86_64-linux.tar.gz
cd lyte-v0.1.0-x86_64-linux
install -Dm755 bin/lyte ~/.local/bin/lyte
install -Dm644 share/applications/lyte.desktop ~/.local/share/applications/lyte.desktop
install -Dm644 share/icons/hicolor/scalable/apps/lyte.svg ~/.local/share/icons/hicolor/scalable/apps/lyte.svg
```

### Arch Linux / CachyOS (`PKGBUILD`)

```sh
cd packaging/aur
makepkg -si
```

## Build From Source

### Dependencies

- **Arch Linux / CachyOS**: `sudo pacman -S cmake ninja pkgconf qt6-base md4c`
- **Fedora**: `sudo dnf install cmake ninja-build pkgconf-pkg-config qt6-qtbase-devel md4c-devel`
- **Debian / Ubuntu**: `sudo apt install cmake ninja-build pkg-config qt6-base-dev libmd4c-dev libmd4c-html0-dev libxkbcommon-dev`

### Configure, Build, Test & Install

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
sudo cmake --install build --prefix /usr/local
```

### Local Release Verification & Packaging

```sh
./scripts/package-release.sh --out-dir dist
./scripts/release-check.sh
```

## Footprint & Verification

- **Stripped Release binary (`x86_64` Linux, GCC 16.2.1, Qt 6.12.1, md4c 0.6.0)**: `264,056` bytes (`257.9 KiB`)
- **Offscreen test suite (`QT_QPA_PLATFORM=offscreen`)**: `3` CTest suites (`test_lyte_core`, `test_lyte_window`, `test_lyte_cli`), `16` passing QtTest checks, `0` failures
- **Compiler gate**: `-O2 -Wall -Wextra -Werror` (`0` warnings)

## License

MIT — see [LICENSE](LICENSE).

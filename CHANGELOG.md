# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.1.0] - 2026-12-23

### Added

- Native C++20/Qt6 + `md4c-html` text and Markdown editor split into modular `lyte_core` static library and thin `lyte` executable.
- Zed-style `Ctrl+Shift+V` Markdown preview tab with GFM tables, strikethrough, task lists, and syntax-styled code blocks.
- Live `xdg-desktop-portal` Dark/Light theme synchronization with persisted `themeMode` (`system`, `dark`, `light`) in `QSettings`.
- Portable runtime font fallback resolution for UI and monospace fonts across Linux distributions, plus scoped `qt6ct` platform-theme isolation that preserves native KDE/GNOME/LXQt themes.
- Atomic file saving via `QSaveFile` to prevent data loss on write failures.
- External file modification detection (`QFileSystemWatcher`) with a non-intrusive inline Reload / Dismiss banner so externally modified files are not silently overwritten.
- Non-Latin keyboard layout shortcut support (`Ctrl+Shift+V` and `Ctrl+S/Shift+S/F/H/W/O/N/L/B/I/K` via XKB scan codes).
- Standard `QCommandLineParser` CLI supporting `--help`, `--version`, `--dark`, `--light`, `--preview`, `--screenshot-edit`, `--screenshot-preview`, and `--`.
- Offscreen `Qt6::Test` CTest suite covering core Markdown/theme/font helpers, window/tab/save/reload/find workflows, and CLI behavior.
- Release packaging and verification tooling: CPack (`TGZ` + conditional `DEB`), `scripts/package-release.sh` (`.tar.gz` + `SHA256SUMS.txt`), Arch/AUR `packaging/aur/PKGBUILD`, `scripts/release-check.sh`, and GitHub Actions CI (`ci.yml`) and tag release (`release.yml`) workflows.

# lyte

A native text and Markdown editor written in [Blood](https://github.com/anomalyco/blood) with the `ui` package. The Blood rewrite of the original C++/Qt lyte editor: a single binary, a GPU window, no Electron or WebKit.

## Features

- Text buttons in the toolbar, find bar, change banner, and dialogs carry matching monochrome Lucide icons (via 21st.dev, ISC license; see `assets/lucide.LICENSE`).
- Editor tabs with a close button, ellipsis for long names, a dot for unsaved files, and `Ctrl+Tab` switching.
- Markdown preview in a separate tab bound to its editor: `Ctrl+Shift+V` opens the preview, pressing it again returns to the source; closing the editor closes the preview.
- Native preview rendering: headings, paragraphs, lists, checkboxes, quotes with a bar, tables, code blocks in a card, horizontal rules.
- Mouse wheel and trackpad scrolling in the editor view (including Markdown source) without moving the caret or selection; the preview scrolls the same way.
- Opening and saving files through the desktop default dialog via xdg-desktop-portal `FileChooser` (the same dialog other apps use; falls back to a built-in file browser when the portal is unavailable, e.g. headless/tests); writes are atomic (`std.sys.Fs.write_atomic`). `Ctrl+S` on an untitled buffer proposes `~/untitled.txt` (or the current file's directory), and `Save As` asks for confirmation before overwriting an existing file.
- Case-insensitive find and replace: `Ctrl+F` for find only, `Ctrl+H` with replace; counter `1 / 3`, `3 found`, `No results`, wrapping forward and backward.
- Dark and light themes persisted in `~/.config/lyte/lyte.conf` (`themeMode`, `fontPt`, default 14 pt); in `system` mode the theme follows the portal/GNOME/GTK preference and is polled live. `--dark`/`--light` override the theme for the session.
- External file changes: disk polling and a `File changed on disk` banner with Reload/Dismiss buttons; after Dismiss the same content does not reappear, while new content does.
- Dialogs for unsaved changes on tab close/quit, open/save errors, and overwrite confirmation.
- Status bar: name, line and character counts, `Ln X, Col Y` (1-based, UTF-8 character column), encoding, mode hint; the window title shows the file name, dirty marker, and preview mode.
- Markdown selection wrappers: `Ctrl+B` (`**bold**`), `Ctrl+I` (`*italic*`), `Ctrl+K` (`` `code` ``), one undo step, scroll position preserved.
- Non-Latin layout: primary shortcuts are duplicated for Russian keys.
- CLI: `-h/--help`, `-v/--version`, `--dark`, `--light` (mutually exclusive), `--preview`, `--screenshot-edit P`, `--screenshot-preview P`, `--`, list of files.
- Headless frame rendering through the `ui` runtime: `--headless-render out.png --frames 3`.

## Keyboard shortcuts

- `Ctrl+N` — new tab
- `Ctrl+O` — open file
- `Ctrl+S` / `Ctrl+Shift+S` — save / save as
- `Ctrl+W` — close tab (prompts if there are unsaved changes)
- `Ctrl+Tab` / `Ctrl+Shift+Tab` — next / previous tab
- `Ctrl+F` / `Ctrl+H` — find / find and replace
- `Ctrl+B` / `Ctrl+I` / `Ctrl+K` — wrap selection in `**`, `*`, `` ` `` (Russian layout: `и`/`ш`/`л`)
- `Ctrl+Shift+V` — preview / source
- `Ctrl+Shift+T` — toggle theme
- `Ctrl++` / `Ctrl+-` / `Ctrl+0` — zoom 8–24 pt, reset to 14 pt
- `Ctrl+Q` — quit (prompts to save each dirty tab in turn)
- `Esc` — close dialog or find bar

## Build and run

Requires the Blood `0.0.30` toolchain and the `ui` package dependencies (Clang 19+, Vulkan, `wgpu-native` v29, Wayland/XCB/xkbcommon/FreeType/HarfBuzz/Fontconfig).

```sh
export PATH="$HOME/.blood/bin:$PATH"
cd ~/projects/lyte
blood run
blood run -- docs/demo.md --preview
```

Build the binary:

```sh
blood build lyte.main -o lyte
./lyte docs/demo.md
```

Install into `~/.local` (binary, desktop file, icon):

```sh
./scripts/install.sh                # build with blood and install
./scripts/install.sh path/to/lyte  # install a prebuilt binary (no blood needed)
```

## Checks

```sh
blood check
blood test
blood lint
```

29 tests cover paths/suffixes, CLI parsing, case-insensitive find and replace, the Markdown block parser, tabs and preview slots, external-change polling, unsaved/overwrite/error dialogs, real read/write via `TempDir`, theme/font config, `Ln/Col`, `Ctrl+B/I/K` wrappers (Latin and Cyrillic, undo, find-field focus), wheel scrolling, headless rendering, icon buttons, and message handlers.

## `ui` package limitations (not faked)

These lyte features cannot be implemented through the public `pkg/ui` API without forking the library, so they are intentionally not emulated. Upstream issues for each:

- Line-number gutter (`Ctrl+L`) — `View.editor` has no such option ([#15172](https://github.com/anomalyco/blood/issues/15172)); disabling word wrap (`Alt+Z`) and horizontal scroll — [#9219](https://github.com/anomalyco/blood/issues/9219), [#8549](https://github.com/anomalyco/blood/issues/8549), [#11632](https://github.com/anomalyco/blood/issues/11632);
- File drag & drop — `HostCap.FileDrop` in `ui` is reserved, but events are not delivered ([#166](https://github.com/anomalyco/blood/issues/166));
- Clickable links and inline bold/italic in the preview — rendered as native blocks without an HTML engine ([#3273](https://github.com/anomalyco/blood/issues/3273), [#6568](https://github.com/anomalyco/blood/issues/6568));
- Copy/paste through `ui` commands and public `SharedDocument` history state — [#9218](https://github.com/anomalyco/blood/issues/9218), [#2552](https://github.com/anomalyco/blood/issues/2552).

## Screenshots

![Editor, dark theme](docs/assets/edit-dark.png)

![Editor, light theme](docs/assets/edit-light.png)

![Preview, dark theme](docs/assets/preview-dark.png)

![Preview, light theme](docs/assets/preview-light.png)

## Files

- `main.blood` — state, UI, preview parser, and handlers.
- `main_tests.blood` — tests.
- `docs/demo.md` — demo Markdown for the preview.
- `assets/lyte.desktop`, `assets/lyte.svg` — desktop integration.
- `package.blood`, `package.lock` — manifest and dependencies.

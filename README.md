# TriMark

<p align="left">
  <a href="https://github.com/Zheng-Bote/trimark/releases/latest">
    <img src="https://img.shields.io/github/v/release/Zheng-Bote/trimark?color=2B6CB0&label=Release" alt="Latest Release">
  </a>
  <a href="#windows-msvc">
    <img src="https://img.shields.io/badge/Windows_11-x64_%7C_MSVC-0078D4?logo=windows&logoColor=white" alt="Windows 11">
  </a>
  <a href="#linux">
    <img src="https://img.shields.io/badge/Linux-x86__64_%7C_AppImage-FCC624?logo=linux&logoColor=black" alt="Linux">
  </a>
  <a href="#macos">
    <img src="https://img.shields.io/badge/macOS-Apple_Clang-000000?logo=apple&logoColor=white" alt="macOS">
  </a>
  <img src="https://img.shields.io/badge/C%2B%2B-23-00599C?logo=cplusplus&logoColor=white" alt="C++23">
  <img src="https://img.shields.io/badge/Qt-6.10%2B-41CD52?logo=qt&logoColor=white" alt="Qt 6.10+">
  <a href="LICENSE">
    <img src="https://img.shields.io/badge/License-Apache_2.0-blue.svg" alt="License: Apache-2.0">
  </a>
</p>

**TriMark** is a fast, privacy-first, cross-platform desktop Markdown reader and
editor (`Explorer | Preview | Source`) built with **C++23** and **Qt 6**. Open a
documentation folder, browse its Markdown files and heading outline, edit source
text with atomic auto-save, and see a live, sandboxed GitHub-Flavored Markdown
(GFM) preview.

<!-- START doctoc -->
<!-- END doctoc -->

## Screenshots

| Linux (Dark Mode & Custom Editor Colours) | Windows 11 (Light Mode, Three-Panel View) |
| :---: | :---: |
| ![TriMark on Linux in dark mode](docs/img/Linux_dark-mode.png) | ![TriMark on Windows 11 in light mode](docs/img/win_01.png) |

| Document Outline & Preferences Dialog | Swapped Panels & Custom Editor Colours |
| :---: | :---: |
| ![Document outline and Preferences dialog on Windows 11](docs/img/win_03.png) | ![Swapped panels and custom source editor colours on Windows 11](docs/img/win_05.png) |

## Downloads

Pre-built binaries for **v0.4.0** are available on the
[GitHub Releases](https://github.com/Zheng-Bote/trimark/releases/latest) page:

| Platform | Artifact | Notes |
|---|---|---|
| **Windows 11** (`x64`) | `TriMark.Markdown.Viewer.and.Editor_x86_amd64_v0.4.0_setup.exe` | Self-contained installer; or [build with MSVC](#windows-msvc) |
| **Linux** (`x86_64`) | `TriMark-0.4.0-x86_64.AppImage` | `chmod +x` and run; native Wayland + X11/XWayland fallback; or [build AppImage](#linux-appimage) |
| **macOS** (`arm64` / `x86_64`) | `TriMark-0.4.0-macos-<arch>.dmg` (+ `.sha256`) | Self-contained, ad-hoc signed DMG (see [Gatekeeper note](#macos-release-dmg)); or [build DMG](#macos-release-dmg) |

## Features

### Workspace & Layout
- **Flexible three-panel layout:** switch between Explorer, Preview, Source,
  Preview + Source, or all three panels via the View menu, toolbar, or
  `Ctrl+1`–`Ctrl+5`; swap Preview and Source (`Ctrl+6`), reorder panels in
  Preferences, or reset the layout.
- **Session persistence:** window geometry, maximised state, panel layout,
  last folder, active Explorer tab and preferences persist via `QSettings`.
- **Drag & drop:** drop any single local Markdown file onto the window to open
  it (switching the folder root automatically if it lies outside the current
  folder).

### Live GitHub-Flavored Markdown Preview & Security
- **Faithful GFM rendering:** powered by `cmark-gfm` (tables, task lists,
  strikethrough, autolinks, tagfilter) and vendored `github-markdown-css`
  (light & dark) in a centred 860 px column with configurable base font size
  (12–24 px, default 15 px).
- **YAML front matter:** leading `---` … `---`/`...` blocks are rendered as a
  compact, collapsed, HTML-escaped "Front matter" `<details>` block (or hidden
  in Preferences) without touching the source text or file.
- **Debounced, scroll-preserving updates:** rendering runs off the GUI thread
  and replaces the preview body through a read-only `QWebChannel` bridge without
  reloading the page.
- **Hardened sandbox:** dedicated off-the-record Qt WebEngine profile, strict
  Content Security Policy (no remote loads, no `unsafe-inline`), restricted
  `trimark:` URL scheme allowing only images inside the document's directory,
  and safe link routing (external URLs open in the system browser; local
  Markdown links open in TriMark).

### Document Outline & Navigation
- **Files & Contents tabs:** switch between the Markdown file tree ("Files",
  `Ctrl+7`) and the live heading outline ("Contents", `Ctrl+8`).
- **Single-pass AST outline:** H1–H6 headings are extracted during the same
  `cmark-gfm` render pass and receive stable GitHub-style anchors
  (`user-content-<slug>`) for both outline jumps and in-page `#anchor` links.
- **Synced navigation:** clicking or pressing `Enter` on an outline entry
  scrolls both the preview and the source editor to that heading without
  stealing keyboard focus.

### Safe Editing, Persistence & File Operations
- **Atomic off-thread saving:** auto-save after configurable inactivity delay
  (default 2 s) plus explicit **Save** (`Ctrl+S`) and **Save As**
  (`Ctrl+Shift+S`), written atomically through `QSaveFile`.
- **Conflict & external change protection:** `QFileSystemWatcher` combined with
  a pre-save SHA-256 hash check guarantees a file modified or deleted by another
  program is never overwritten silently — clean documents reload automatically,
  dirty documents present a single conflict dialog ("Reload from disk", "Keep
  my version", "Cancel"), and deleted files stay in the editor until saved.
- **Create & trash Markdown files:** **New Markdown File…** (`Ctrl+N` / `Cmd+N`,
  first toolbar button, or Explorer right-click menu) validates filenames across
  Linux, macOS and Windows rules, appends `.md` automatically, and never
  overwrites existing files (`QIODevice::NewOnly`). Right-clicking a file in the
  Explorer offers **Move to Trash** with confirmation (warning on unsaved
  changes; moves to the system trash only, never deletes permanently).
- **Status bar:** displays temporary status messages on the left and the
  running version (`TriMark <version>`) permanently on the right.
- **Update check:** asynchronously checks GitHub at most once a day after start
  for a newer release, shows `Version X.Y.Z available` next to the version in
  the status bar (clicking opens the latest release page in the default
  browser), and can be switched off in Preferences (default on).

### Appearance, Custom Colours & Localisation
- **App-wide theme:** choose **System**, **Light**, or **Dark** in Preferences
  to theme the entire window (Explorer, Contents, source editor, menus,
  toolbar, dialogs and preview) live without restarting, including a full
  fallback palette on platforms that ignore `QStyleHints::setColorScheme`.
- **Per-panel custom colours:** pick independent background and text colours for
  the preview and the source editor. TriMark derives readable secondary colours
  (links, code, borders, block quotes, selection) with contrast guarantees and
  shows a non-blocking hint whenever the chosen pair is below WCAG 4.5:1.
- **Source editor typography:** configurable editor font size (8–32 pt, default:
  system fixed-width font size) with preserved cursor and scroll position.
- **Custom icons & localisation:** palette-tinted SVG toolbar icons
  (`IconProvider`), dedicated cross-platform application icon, and automatic
  system-locale UI in **English** and **German** (`i18n/trimark_de.ts`).

## Open with TriMark

TriMark accepts Markdown file paths on the command line and from the system file
manager. TriMark reuses a running instance per user over a local channel (a
socket in the user's runtime directory on Linux — usually `/run/user/<uid>`,
mode `0700`, never `/tmp` — the per-user `$TMPDIR` on macOS, or a named pipe on
Windows): if TriMark is already open, a second start hands the file over to the
running window and brings it to the front (saving any pending edits of the
current document first, and switching the folder root when the file lies outside
it). If a request cannot be forwarded (for example a path containing a newline
or NUL byte, or a request larger than 64 KiB), or if simultaneous starts race
and the live instance keeps the channel, the new process opens the file itself
instead of exiting.

- **macOS (Finder):** right-click a Markdown file (`.md`, `.markdown`, `.mdown`)
  → **Open With** → **TriMark** (or drop it onto the Dock icon). TriMark is
  offered as an alternate editor and never made the default automatically; to
  make it the default, use **Get Info** → **Open with** → **Change All…**.
- **Linux (Dolphin and other file managers):** `trimark.desktop` declares
  `MimeType=text/markdown;text/x-markdown;` and `Exec=TriMark %F`. For an
  AppImage, the desktop entry must be installed first (for example by an
  AppImage integration tool or by placing `trimark.desktop` in
  `~/.local/share/applications/`).
- **Windows:** for now, right-click a Markdown file → **Open with** → **Choose
  another app** → `TriMark.exe`. Automatic "Open with" registration will follow
  with the Windows installer script.
- **Command line:** run `TriMark <file.md>` (relative paths are resolved against
  the current working directory; when several paths are given, the first valid
  Markdown file opens).

## Update check

After start, TriMark asks the GitHub REST API
(`https://api.github.com/repos/Zheng-Bote/trimark/releases/latest`) at most once
a day (every 24 hours) in the background whether a newer release exists. Drafts
and pre-releases are ignored, and only the version number (`tag_name`) is read
from the response. When a newer release is available, **Version X.Y.Z
available** appears in the status bar next to the running version; clicking it
(or activating it with the keyboard) opens
`https://github.com/Zheng-Bote/trimark/releases/latest` in the default browser.
TriMark never downloads or installs updates automatically, and any failure
(offline, timeout, HTTP error, rate limit, or invalid answer) fails silently
without changing anything visible.

- **Privacy & GitHub rate limit:** the unauthenticated HTTPS request carries
  only what HTTPS itself sends (your IP address) and the `User-Agent:
  TriMark/<version>` header — no account, no token, no cookies, and no
  telemetry. GitHub limits unauthenticated REST API calls to 60 requests per
  hour per IP address, which is irrelevant at once a day (behind a shared IP
  address, a refused check fails silently and is retried the next day).
- **How to switch it off:** open **Settings → Preferences → Updates** and untick
  **Check for updates at start** (on by default). When switched off, no network
  request is sent and any update notice in the status bar is hidden.

## Keyboard Shortcuts

| Action | Shortcut |
|---|---|
| New Markdown File | `Ctrl+N` (`Cmd+N` on macOS) |
| Save / Save As | `Ctrl+S` / `Ctrl+Shift+S` |
| Reload | `Ctrl+R` / Refresh |
| Explorer / Preview / Source only | `Ctrl+1` / `Ctrl+2` / `Ctrl+3` |
| Preview + Source / All three panels | `Ctrl+4` / `Ctrl+5` |
| Swap Preview and Source | `Ctrl+6` |
| Side panel: Files / Contents tab | `Ctrl+7` / `Ctrl+8` |

## Requirements

- **CMake** 3.28 or newer
- **C++23 compiler:** Apple Clang, Clang, GCC, or MSVC (MinGW is excluded
  because Qt WebEngine requires MSVC on Windows)
- **Qt 6.10 or newer** (developed with Qt 6.12.1), installed via the Qt online
  installer or system packages, including **Widgets**, **WebEngineWidgets**,
  **WebChannel**, **Svg**, **Concurrent**, **Network**, **LinguistTools**, and
  **Test** (Qt is never fetched through Conan)
- **Git**, to fetch `cmark-gfm` (`0.29.0.gfm.13`, BSD-2-Clause, linked
  statically) via CMake `FetchContent`

## Build & Packaging

```sh
git clone https://github.com/Zheng-Bote/trimark.git && cd trimark
```

Point CMake at your Qt installation with `CMAKE_PREFIX_PATH`:

### macOS

```sh
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH="$HOME/Qt/6.12.1/macos" \
  -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON
cmake --build build -j
```

#### macOS Release DMG

Build a self-contained, signed `TriMark-<version>-macos-<arch>.dmg` with
`tools/package-macos-dmg.sh` (ADR 0004):

```sh
tools/package-macos-dmg.sh            # ad-hoc signed, output in dist/
tools/package-macos-dmg.sh --dry-run  # print every step, change nothing
```

The script builds TriMark in Release without tests into
`build-release-macos/`, stages the bundle in a temporary folder, deploys the Qt
frameworks, plug-ins, WebEngine resources and translations and
`QtWebEngineProcess.app` with `macdeployqt`, and refuses any Mach-O reference
outside the bundle and the system. It signs the bundle ad-hoc and writes
`dist/TriMark-<version>-macos-<arch>.dmg` with `TriMark.app`, a link to
`/Applications`, `LICENSE` and `THIRD_PARTY_NOTICES.md`, plus a `.sha256` next
to it; `hdiutil verify` checks the image and `dist/` is ignored by git. `--qt
<prefix>` (or `QT_PREFIX`), `--build-dir`, `--output` and `--skip-build` adjust
the run, and `shasum -c TriMark-<version>-macos-<arch>.dmg.sha256` checks a
copy.

TriMark macOS releases are **ad-hoc signed** (Developer ID signing and Apple
notarization are not pursued for project releases). Because Gatekeeper does not
trust an ad-hoc signed app downloaded on another Mac, open the DMG, drag
`TriMark.app` to `Applications` and launch it with **right-click → Open**, or
remove the quarantine attribute with
`xattr -d com.apple.quarantine /Applications/TriMark.app`. The script also
provides `--sign "Developer ID Application: …"` (nested code with hardened
runtime and secure timestamp) and `--notarize <profile>` (`notarytool` keychain
profile) for custom downstream builds (untested in this project); certificates
and credentials never enter the repository.

### Linux

```bash
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH="$HOME/Qt/<version>/gcc_64" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

#### Linux AppImage

Build a portable `TriMark-<version>-x86_64.AppImage` with `linuxdeploy` and
`linuxdeploy-plugin-qt` (bundles the Wayland platform + `wayland-egl` plugins
and an AppRun hook for X11/XWayland):

```bash
QT_ROOT="$HOME/Qt/6.12.1/gcc_64" ./build_appimage.sh
```

`QT_ROOT` defaults to `$HOME/Qt/6.12.0/gcc_64` when unset.

### Windows (MSVC)

Use the MSVC Qt kit (for example `C:/Qt/6.12.1/msvc2022_64`) as
`CMAKE_PREFIX_PATH`. The Visual Studio generator is multi-config, so select the
build type with `--config` (`CMAKE_BUILD_TYPE` has no effect). A Release build
without tests in PowerShell:

```powershell
cmake -S . -B build-release -G "Visual Studio 18 2026" -A x64 `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.12.1/msvc2022_64" `
  -DBUILD_TESTING=OFF
cmake --build build-release --config Release --parallel
```

The executable is `build-release\src\Release\TriMark.exe`. To run it outside
the build environment, deploy the Qt runtime (including Qt WebEngine) next to
it:

```powershell
C:\Qt\6.12.1\msvc2022_64\bin\windeployqt.exe --release build-release\src\Release\TriMark.exe
```

### Build Notes

- `BUILD_TESTING` and `CMAKE_PREFIX_PATH` are cached by CMake; delete the build
  folder or pass the new values explicitly to change them.
- Pass `-DTRIMARK_WARNINGS_AS_ERRORS=ON` to treat compiler warnings as errors.
- Application icon assets under `resources/app-icon/` are committed, so normal
  builds require no icon tools. After editing `resources/app-icon/trimark.svg`,
  regenerate them with `tools/render-app-icon.sh` (`rsvg-convert`, ImageMagick
  `magick`, plus macOS `iconutil` for `.icns`).

### Conan (optional)

No non-Qt Conan dependency exists yet. When one is added, install it into the
build directory and pass the generated toolchain file to CMake:

```sh
conan install . --output-folder=build --build=missing -s compiler.cppstd=23
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake \
  -DCMAKE_PREFIX_PATH="$HOME/Qt/6.12.1/macos" -DBUILD_TESTING=ON
```

## Tests

The Qt Test suites are registered with CTest and run completely headless
(`QT_QPA_PLATFORM=offscreen`, plus headless Chromium flags for WebEngine
suites):

```sh
ctest --test-dir build --output-on-failure
```

## Platform Notes for File Watching

External file changes are monitored with `QFileSystemWatcher` and resolved by
`DocumentManager`. Every save first re-hashes the file on disk, protecting
against silent overwrites even when no watcher notification arrives:

- **macOS:** uses kqueue/FSEvents; because `QSaveFile` replaces the inode via
  atomic rename, TriMark removes and re-adds the path after every save.
- **Linux:** inotify follows the inode; TriMark re-adds the path after each
  save and after `fileChanged` notifications while the file exists. Editors
  that unlink and recreate the file lose the watch, but the pre-save hash check
  still prevents silent overwrites.
- **Windows:** `ReadDirectoryChangesW` reports attribute and size changes; the
  same remove/add cycle re-arms the watch after each save.
- **Network and virtual file systems** (SMB/NFS, cloud-sync folders) may emit
  no or delayed notifications; the pre-save hash check still protects the file.

## Documentation & Project Layout

- **Architecture:** [`docs/arc42.md`](docs/arc42.md) (arc42) and diagrams in
  [`docs/architecture/`](docs/architecture/README.md)
- **Project constitution:** [`constitution.md`](constitution.md)
- **MVP shared design:** [`docs/notes/mvp-reader-architecture.md`](docs/notes/mvp-reader-architecture.md)
- **Changelog:** [`CHANGELOG.md`](CHANGELOG.md)

```text
src/core/          documents, rendering, outline, layout, settings, theme, colours, file ops, policies, extension interfaces
src/extensions/    built-in extensions: GitHub Markdown CSS assets, YAML front matter block
src/widgets/       Explorer (Files/Contents), Preview and Source panels
src/ui/            main window, layout, appearance, menus, dialogs and icon provider
src/app/           composition root (Application, OpenRequest, SingleInstance, UpdateChecker)
resources/         preview shell, script and stylesheet, vendored/page CSS, toolbar & app icons, third-party notices
i18n/              translations (German and English)
tools/             packaging & generator scripts (macOS DMG packager, application icon renderer)
tests/             Qt Test suites (one executable per tst_*.cpp)
docs/              arc42, D2/Structurizr diagrams, ADRs, screenshots, PRDs, Tech Specs and plans
build_appimage.sh  Linux x86_64 AppImage build script (with trimark.desktop)
```

## Licence

Licensed under **Apache-2.0** (see [`LICENSE`](LICENSE)). Third-party notices
are in [`resources/licenses/THIRD_PARTY_NOTICES.md`](resources/licenses/THIRD_PARTY_NOTICES.md):
`github-markdown-css` 5.9.0 (MIT), `cmark-gfm` (BSD-2-Clause) and Qt (LGPLv3,
dynamically linked).
